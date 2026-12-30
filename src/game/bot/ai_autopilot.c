/*
 * Copyright (C) 2026
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 */

#include "../header/local.h"
#include "ai_local.h"

#define AUTOPILOT_MOVE_TYPES (LINK_MOVE | LINK_STAIRS | LINK_FALL | LINK_WATER | \
	LINK_WATERJUMP | LINK_JUMPPAD | LINK_PLATFORM | LINK_TELEPORT | \
	LINK_LADDER | LINK_JUMP | LINK_CROUCH)
#define AUTOPILOT_TRIGGER_NOT_PLAYER 2
#define AUTOPILOT_MAX_TARGET_DEPTH 8
#define AUTOPILOT_MAX_BLOCKERS 8
/* the last straight walk to a button, same radius as for the start node */
#define AUTOPILOT_BUTTON_RANGE (NODE_DENSITY * 3)

typedef struct
{
	edict_t *trigger;
	edict_t *button;
	edict_t *mover;
	qboolean ride;
	int node;
	float cost;
	qboolean ambiguous;
	char map[MAX_QPATH];
} autopilot_plan_t;

static char previous_map[MAX_QPATH];
static char previous_destination[MAX_QPATH];
static char pending_destination[MAX_QPATH];
static qboolean transition_expected;

/* closed doors found in the way while planning */
static edict_t *blockers[AUTOPILOT_MAX_BLOCKERS];
static int num_blockers;

static qboolean
Autopilot_IsHostileMonster(const edict_t *ent)
{
	return ent && ent->inuse && (ent->svflags & SVF_MONSTER) &&
		!(ent->svflags & SVF_NOCLIENT) && ent->health > 0 && !ent->deadflag &&
		!(ent->monsterinfo.aiflags & AI_GOOD_GUY) && ent->solid != SOLID_NOT &&
		ent->takedamage != DAMAGE_NO;
}

static void
Autopilot_MapName(const char *map, char *out, size_t size)
{
	size_t i = 0;

	if (!map)
	{
		out[0] = '\0';
		return;
	}

	if (*map == '*')
	{
		map++;
	}

	while (*map && *map != '$' && *map != '+' && i + 1 < size)
	{
		out[i++] = *map++;
	}
	out[i] = '\0';
}

static qboolean
Autopilot_Targets(const edict_t *source, const edict_t *exit, int depth)
{
	edict_t *target = NULL;

	if (!source->target || depth >= AUTOPILOT_MAX_TARGET_DEPTH)
	{
		return false;
	}

	while ((target = G_Find(target, FOFS(targetname), source->target)) != NULL)
	{
		if (target == exit)
		{
			return true;
		}

		if (target != source && target->classname &&
			!Q_stricmp(target->classname, "trigger_relay") &&
			Autopilot_Targets(target, exit, depth + 1))
		{
			return true;
		}
	}
	return false;
}

static void
Autopilot_TriggerPoint(const edict_t *trigger, const vec3_t origin, vec3_t point)
{
	int i;

	for (i = 0; i < 2; i++)
	{
		point[i] = Q_clamp(origin[i], trigger->absmin[i] + 1, trigger->absmax[i] - 1);
	}
	point[2] = Q_clamp(origin[2], trigger->absmin[2], trigger->absmax[2]);
}

static float
Autopilot_PathCost(int start, int end, const astarpath_t *path)
{
	float cost = 0;
	int previous = start;
	int i;

	if (start == end)
	{
		return 0;
	}

	for (i = path->numNodes; i >= 0; i--)
	{
		vec3_t delta;

		VectorSubtract(nodes[path->nodes[i]].origin, nodes[previous].origin, delta);
		cost += VectorLength(delta);
		previous = path->nodes[i];
	}
	return cost;
}

/* Doors with their own touch trigger open when the player comes close. */
static qboolean
Autopilot_IsDoor(const edict_t *ent)
{
	return ent && ent->inuse && ent->classname &&
		(!Q_stricmp(ent->classname, "func_door") ||
		 !Q_stricmp(ent->classname, "func_door_rotating"));
}

static edict_t *
Autopilot_DoorMaster(edict_t *door)
{
	return door->teammaster ? door->teammaster : door;
}

static void
Autopilot_RememberDoor(edict_t *ent)
{
	int i;

	if (!Autopilot_IsDoor(ent))
	{
		return;
	}
	ent = Autopilot_DoorMaster(ent);
	if (!ent->targetname || ent->moveinfo.state == STATE_TOP)
	{
		return;
	}
	for (i = 0; i < num_blockers; i++)
	{
		if (blockers[i] == ent)
		{
			return;
		}
	}
	if (num_blockers < AUTOPILOT_MAX_BLOCKERS)
	{
		blockers[num_blockers++] = ent;
	}
}

/* Take automatic doors out of the world while planning, and put them back. */
static void
Autopilot_HideAutoDoors(qboolean hide)
{
	static byte hidden[MAX_EDICTS];
	int i;

	for (i = 1; i < globals.num_edicts; i++)
	{
		edict_t *ent = &g_edicts[i];

		if (hide)
		{
			edict_t *master;

			hidden[i] = 0;
			if (!Autopilot_IsDoor(ent) || ent->solid != SOLID_BSP)
			{
				continue;
			}
			master = Autopilot_DoorMaster(ent);
			if (master->targetname || master->health)
			{
				continue;
			}
			hidden[i] = 1;
			ent->solid = SOLID_NOT;
			gi.linkentity(ent);
		}
		else if (hidden[i])
		{
			ent->solid = SOLID_BSP;
			gi.linkentity(ent);
		}
	}
}

/*
 * Is the walk between two points free of closed doors which need to be
 * operated first? Those found are remembered in blockers[].
 */
static qboolean
Autopilot_ClearOfDoors(edict_t *player, const vec3_t from, const vec3_t to)
{
	vec3_t mins = {-4, -4, 0};
	vec3_t maxs = {4, 4, 16};
	edict_t *door;
	trace_t trace;

	trace = gi.trace(from, mins, maxs, to, player, MASK_PLAYERSOLID);
	if (!Autopilot_IsDoor(trace.ent))
	{
		return true;
	}

	door = Autopilot_DoorMaster(trace.ent);
	if (!door->targetname || door->moveinfo.state == STATE_TOP)
	{
		return true;
	}

	Autopilot_RememberDoor(door);
	return false;
}

static qboolean
Autopilot_FilterTraversal(int from, int to, int type, void *context)
{
	edict_t *blocker;

	if (AI_TraversalAllowed(context, from, to, type, &blocker))
	{
		return true;
	}
	Autopilot_RememberDoor(blocker);
	return false;
}

static qboolean
Autopilot_Route(edict_t *player, int start, int end, float *cost)
{
	astarpath_t path = {0};
	const vec_t *from = player->s.origin;
	int i;
	qboolean clear = true;

	if (start != end && !AStar_GetPathFiltered(start, end, AUTOPILOT_MOVE_TYPES,
		&path, Autopilot_FilterTraversal, player))
	{
		return false;
	}
	*cost = Autopilot_PathCost(start, end, &path);

	if (!Autopilot_ClearOfDoors(player, from, nodes[start].origin))
	{
		clear = false;
	}
	from = nodes[start].origin;
	for (i = (start == end || !clear) ? -1 : path.numNodes; i >= 0; i--)
	{
		if (!Autopilot_ClearOfDoors(player, from, nodes[path.nodes[i]].origin))
		{
			clear = false;
			break;
		}
		from = nodes[path.nodes[i]].origin;
	}
	AStar_FreePath(&path);
	return clear;
}

static void
Autopilot_Consider(autopilot_plan_t *plan, const char *map, float cost,
	edict_t *trigger, edict_t *button, edict_t *mover, int node)
{
	if (plan->map[0] && Q_stricmp(plan->map, map))
	{
		plan->ambiguous = true;
	}
	if (!plan->map[0] || cost < plan->cost)
	{
		plan->cost = cost;
		plan->trigger = trigger;
		plan->button = button;
		plan->mover = mover;
		plan->ride = button != NULL;
		plan->node = node;
		Q_strlcpy(plan->map, map, sizeof(plan->map));
	}
}

/* Only buttons which are pressed by walking into them are supported. */
static qboolean
Autopilot_IsReadyButton(const edict_t *ent)
{
	return ent->inuse && ent->classname && ent->touch &&
		!Q_stricmp(ent->classname, "func_button") &&
		ent->moveinfo.state == STATE_BOTTOM;
}

/* Can the player walk straight from a node into the button? */
static qboolean
Autopilot_ButtonReach(edict_t *player, const edict_t *button, int node,
	vec3_t press, float *distance)
{
	vec3_t start, end, delta;
	trace_t trace;
	int i;

	for (i = 0; i < 2; i++)
	{
		end[i] = (button->absmin[i] + button->absmax[i]) * 0.5f;
	}
	end[2] = nodes[node].origin[2];

	VectorSubtract(end, nodes[node].origin, delta);
	*distance = VectorLength(delta);
	if (*distance > AUTOPILOT_BUTTON_RANGE)
	{
		return false;
	}

	/* nodes touch the floor, trace a step above it */
	VectorCopy(nodes[node].origin, start);
	start[2] += STEPSIZE;
	end[2] += STEPSIZE;
	trace = gi.trace(start, player->mins, player->maxs, end,
		player, MASK_PLAYERSOLID);
	if (trace.startsolid || trace.ent != button)
	{
		return false;
	}
	VectorCopy(trace.endpos, press);
	press[2] = nodes[node].origin[2];
	return true;
}

/*
 * Would a player standing at the button be carried by the mover
 * through the trigger?
 */
static qboolean
Autopilot_Carries(edict_t *player, const edict_t *mover,
	const edict_t *trigger, const vec3_t press)
{
	vec3_t above, below, travel;
	trace_t trace;
	int i;

	VectorSubtract(mover->moveinfo.end_origin, mover->s.origin, travel);
	if (fabsf(travel[2]) < 1)
	{
		return false;
	}

	VectorCopy(press, above);
	above[2] += STEPSIZE;
	VectorCopy(press, below);
	below[2] -= 64;
	trace = gi.trace(above, player->mins, player->maxs, below, player,
		MASK_PLAYERSOLID);
	if (trace.ent != mover)
	{
		return false;
	}

	for (i = 0; i < 3; i++)
	{
		float low = press[i] + fminf(travel[i], 0) + player->mins[i];
		float high = press[i] + fmaxf(travel[i], 0) + player->maxs[i];

		if (low > trigger->absmax[i] || high < trigger->absmin[i])
		{
			return false;
		}
	}
	return true;
}

/* Walk into the trigger straight from a node. */
static void
Autopilot_PlanWalk(edict_t *player, int start_node, edict_t *trigger,
	const char *map, autopilot_plan_t *plan)
{
	int node;

	for (node = 0; node < nav.num_nodes; node++)
	{
		vec3_t point, delta;
		float cost, distance;
		trace_t trace;

		Autopilot_TriggerPoint(trigger, nodes[node].origin, point);
		VectorSubtract(point, nodes[node].origin, delta);
		distance = VectorLength(delta);
		if (distance > NODE_DENSITY)
		{
			continue;
		}
		trace = gi.trace(nodes[node].origin, player->mins, player->maxs,
			point, player, MASK_PLAYERSOLID);
		if (trace.startsolid ||
			(trace.fraction < 1.0 && !Autopilot_IsHostileMonster(trace.ent)))
		{
			/* note a door which has to be opened first */
			if (Autopilot_IsDoor(trace.ent))
			{
				Autopilot_ClearOfDoors(player, nodes[node].origin, point);
			}
			continue;
		}
		if (Autopilot_Route(player, start_node, node, &cost))
		{
			Autopilot_Consider(plan, map, cost + distance, trigger,
				NULL, NULL, node);
		}
	}
}

/* Press a button on a lift and ride it into the trigger. */
static void
Autopilot_PlanRide(edict_t *player, int start_node, edict_t *trigger,
	const char *map, autopilot_plan_t *plan)
{
	edict_t *button, *mover;

	for (button = g_edicts + 1; button < g_edicts + globals.num_edicts; button++)
	{
		if (!Autopilot_IsReadyButton(button))
		{
			continue;
		}
		for (mover = g_edicts + 1; mover < g_edicts + globals.num_edicts; mover++)
		{
			int node;

			if (!Autopilot_IsDoor(mover) ||
				mover->moveinfo.state != STATE_BOTTOM ||
				!Autopilot_Targets(button, mover, 0))
			{
				continue;
			}
			for (node = 0; node < nav.num_nodes; node++)
			{
				vec3_t press;
				float cost, distance;

				if (Autopilot_ButtonReach(player, button, node, press, &distance) &&
					Autopilot_Carries(player, mover, trigger, press) &&
					Autopilot_Route(player, start_node, node, &cost))
				{
					Autopilot_Consider(plan, map, cost + distance, trigger,
						button, mover, node);
				}
			}
		}
	}
}

/* Open a door which is in the way. */
static qboolean
Autopilot_PlanDoor(edict_t *player, int start_node, autopilot_plan_t *plan)
{
	/* the search for a route may find further doors, don't handle those */
	int count = num_blockers;
	qboolean found = false;
	int i;

	for (i = 0; i < count; i++)
	{
		edict_t *button;

		for (button = g_edicts + 1; button < g_edicts + globals.num_edicts; button++)
		{
			int node;

			if (!Autopilot_IsReadyButton(button) ||
				!Autopilot_Targets(button, blockers[i], 0))
			{
				continue;
			}
			for (node = 0; node < nav.num_nodes; node++)
			{
				vec3_t press;
				float cost, distance;

				if (Autopilot_ButtonReach(player, button, node, press, &distance) &&
					Autopilot_Route(player, start_node, node, &cost) &&
					(!found || cost + distance < plan->cost))
				{
					found = true;
					plan->cost = cost + distance;
					plan->button = button;
					plan->mover = blockers[i];
					plan->ride = false;
					plan->node = node;
				}
			}
		}
	}
	return found;
}

/*
 * Find the way to an exit: walking into its trigger, riding a lift into it,
 * or first pressing the button of a door which is in the way.
 */
static qboolean
Autopilot_FindExit(edict_t *player, const char *requested, int start_node,
	autopilot_plan_t *plan)
{
	edict_t *exit;
	int pass;
	qboolean know_previous = previous_destination[0] &&
		!Q_stricmp(previous_destination, level.mapname);

	memset(plan, 0, sizeof(*plan));
	num_blockers = 0;
	Autopilot_HideAutoDoors(true);

	/* lifts are only considered if no trigger can be walked into */
	for (pass = 0; pass < 2 && !plan->map[0]; pass++)
	{
		for (exit = g_edicts + 1; exit < g_edicts + globals.num_edicts; exit++)
		{
			edict_t *trigger;
			char map[MAX_QPATH];

			if (!exit->inuse || !exit->classname ||
				Q_stricmp(exit->classname, "target_changelevel"))
			{
				continue;
			}
			Autopilot_MapName(exit->map, map, sizeof(map));
			if (!map[0] || !Q_stricmp(map, level.mapname) ||
				(requested[0] && Q_stricmp(map, requested)) ||
				(!requested[0] && know_previous && !Q_stricmp(map, previous_map)))
			{
				continue;
			}

			for (trigger = g_edicts + 1; trigger < g_edicts + globals.num_edicts; trigger++)
			{
				if (!trigger->inuse || !trigger->classname ||
					(Q_stricmp(trigger->classname, "trigger_once") &&
					 Q_stricmp(trigger->classname, "trigger_multiple")) ||
					trigger->solid != SOLID_TRIGGER ||
					(trigger->spawnflags & AUTOPILOT_TRIGGER_NOT_PLAYER) ||
					!Autopilot_Targets(trigger, exit, 0))
				{
					continue;
				}

				if (pass == 0)
				{
					Autopilot_PlanWalk(player, start_node, trigger, map, plan);
				}
				else
				{
					Autopilot_PlanRide(player, start_node, trigger, map, plan);
				}
			}
		}
	}

	if (!requested[0] && !know_previous && plan->ambiguous)
	{
		Autopilot_HideAutoDoors(false);
		gi.cprintf(player, PRINT_HIGH,
			"Autopilot: previous map unknown; use autopilot start <destination>.\n");
		return false;
	}

	if (!plan->map[0] && !Autopilot_PlanDoor(player, start_node, plan))
	{
		Autopilot_HideAutoDoors(false);
		gi.cprintf(player, PRINT_HIGH,
			"Autopilot: no reachable supported exit%s%s.\n",
			requested[0] ? " to " : "", requested);
		return false;
	}

	Autopilot_HideAutoDoors(false);
	return true;
}

static void
Autopilot_Stop(edict_t *ent, const char *reason)
{
	int i;
	ai_handle_t *ai = ent->ai;

	if (!ai || !ai->autopilot)
	{
		return;
	}

	for (i = 0; i < 3; i++)
	{
		ent->client->ps.pmove.delta_angles[i] =
			ANGLE2SHORT(ent->client->ps.viewangles[i]) - ai->autopilot_input_angles[i];
	}
	ent->yaw_speed = ai->autopilot_yaw_speed;
	ent->enemy = NULL;
	ent->movetarget = NULL;
	ent->client->ps.pmove.pm_flags &= ~PMF_NO_PREDICTION;
	G_FreeAI(ent);
	gi.cprintf(ent, PRINT_HIGH, "Autopilot: %s\n", reason);
}

/* Start moving along a plan, returns false if the autopilot was stopped. */
static qboolean
Autopilot_Follow(edict_t *ent, int start_node, const autopilot_plan_t *plan)
{
	ai_handle_t *ai = ent->ai;

	ai->autopilot_exit = plan->trigger;
	ai->autopilot_button = plan->button;
	ai->autopilot_mover = plan->mover;
	ai->autopilot_ride = plan->ride;
	ai->autopilot_arrived = false;
	/* a door on the way has no destination, keep the requested one */
	if (plan->map[0])
	{
		Q_strlcpy(ai->autopilot_destination, plan->map,
			sizeof(ai->autopilot_destination));
	}
	ai->autopilot_progress_time = level.time;
	ai->goal_node = plan->node;
	ai->current_node = start_node;
	ai->next_node = start_node;
	if (start_node != plan->node)
	{
		AI_SetGoal(ent, plan->node);
		if (ai->goal_node == INVALID)
		{
			Autopilot_Stop(ent, "could not establish a route.");
			return false;
		}
	}
	ai->state = BOT_STATE_MOVE;
	return true;
}

/* The door is open now, look for the way to the exit again. */
static qboolean
Autopilot_Replan(edict_t *ent)
{
	autopilot_plan_t plan;
	char requested[MAX_QPATH];
	int start_node;

	Q_strlcpy(requested, ent->ai->autopilot_destination, sizeof(requested));
	start_node = AI_FindClosestReachableNode(ent->s.origin, ent,
		NODE_DENSITY * 3, NODE_ALL);
	if (start_node == INVALID ||
		!Autopilot_FindExit(ent, requested, start_node, &plan))
	{
		Autopilot_Stop(ent, "no route around the obstacle.");
		return false;
	}
	return Autopilot_Follow(ent, start_node, &plan);
}

static void
Autopilot_WalkTo(edict_t *ent, const vec3_t point, usercmd_t *cmd)
{
	VectorSubtract(point, ent->s.origin, ent->ai->move_vector);
	AI_ChangeAngle(ent);
	cmd->forwardmove = 200;
}

void
AI_AutopilotCommand(edict_t *ent, const char *action, const char *destination)
{
	autopilot_plan_t plan;
	int start_node;
	int i;

	if (!Q_stricmp(action, "stop"))
	{
		if (!ent->ai || !ent->ai->autopilot)
		{
			gi.cprintf(ent, PRINT_HIGH, "Autopilot: not active.\n");
		}
		else
		{
			Autopilot_Stop(ent, "stopped.");
		}
		return;
	}
	if (Q_stricmp(action, "start"))
	{
		gi.cprintf(ent, PRINT_HIGH, "Usage: autopilot start [destination] | autopilot stop\n");
		return;
	}
	if (deathmatch->value || coop->value || ent != g_edicts + 1)
	{
		gi.cprintf(ent, PRINT_HIGH, "Autopilot: only available for the single-player client.\n");
		return;
	}
	if (ent->ai || ent->deadflag || ent->health <= 0 ||
		level.intermissiontime || ent->movetype != MOVETYPE_WALK)
	{
		gi.cprintf(ent, PRINT_HIGH, "Autopilot: player is not available.\n");
		return;
	}
	if (!nav.loaded || !nav.num_nodes)
	{
		gi.cprintf(ent, PRINT_HIGH, "Autopilot: no JABot navigation loaded for this map.\n");
		return;
	}
	start_node = AI_FindClosestReachableNode(ent->s.origin, ent, NODE_DENSITY * 3, NODE_ALL);
	if (start_node == INVALID)
	{
		gi.cprintf(ent, PRINT_HIGH, "Autopilot: no navigation node near the player.\n");
		return;
	}
	if (!Autopilot_FindExit(ent, destination, start_node, &plan))
	{
		return;
	}

	G_SpawnAI(ent);
	ent->ai->autopilot = true;
	ent->ai->autopilot_yaw_speed = ent->yaw_speed;
	ent->ai->autopilot_frame = -1;
	ent->ai->pers.moveTypesMask = AUTOPILOT_MOVE_TYPES;
	ent->ai->pers.skillLevel = MAX_BOT_SKILL;
	ent->ai->autopilot_start_time = level.time;
	VectorCopy(ent->s.origin, ent->ai->autopilot_progress_origin);
	Q_strlcpy(ent->ai->autopilot_destination, destination,
		sizeof(ent->ai->autopilot_destination));
	for (i = 0; i < 3; i++)
	{
		ent->ai->autopilot_input_angles[i] = ANGLE2SHORT(ent->client->resp.cmd_angles[i]);
	}
	ent->yaw_speed = 100;
	if (!Autopilot_Follow(ent, start_node, &plan))
	{
		return;
	}
	gi.cprintf(ent, PRINT_HIGH, "Autopilot: %s%s. Use autopilot stop to take control.\n",
		plan.map[0] ? "heading to " : "opening a door on the way out",
		plan.map);
}

static edict_t *
Autopilot_FindMonster(edict_t *player)
{
	edict_t *ent, *best = NULL;
	float best_distance = 1200;

	for (ent = g_edicts + 1; ent < g_edicts + globals.num_edicts; ent++)
	{
		vec3_t delta, start, target;
		float distance;
		trace_t trace;

		if (!Autopilot_IsHostileMonster(ent))
		{
			continue;
		}
		VectorSubtract(ent->s.origin, player->s.origin, delta);
		distance = VectorLength(delta);
		if (distance >= best_distance || !gi.inPVS(player->s.origin, ent->s.origin))
		{
			continue;
		}
		VectorCopy(player->s.origin, start);
		start[2] += player->viewheight;
		VectorCopy(ent->s.origin, target);
		target[2] += (ent->mins[2] + ent->maxs[2]) * 0.5f;
		trace = gi.trace(start, vec3_origin, vec3_origin, target, player, MASK_SHOT);
		if (trace.ent != ent)
		{
			continue;
		}
		best = ent;
		best_distance = distance;
	}
	return best;
}

void
AI_AutopilotMove(edict_t *ent, usercmd_t *cmd)
{
	ai_handle_t *ai = ent->ai;
	int i;
	byte msec = cmd->msec;
	byte lightlevel = cmd->lightlevel;

	for (i = 0; i < 3; i++)
	{
		ai->autopilot_input_angles[i] = cmd->angles[i];
	}
	if (ent->deadflag || ent->health <= 0)
	{
		Autopilot_Stop(ent, "player died.");
		memset(cmd, 0, sizeof(*cmd));
		cmd->msec = msec;
		return;
	}
	if (level.intermissiontime)
	{
		char map[MAX_QPATH];

		Autopilot_MapName(level.changemap, map, sizeof(map));
		if (Q_stricmp(map, ai->autopilot_destination))
		{
			Autopilot_Stop(ent, "unexpected level transition.");
			return;
		}
		memset(cmd, 0, sizeof(*cmd));
		cmd->msec = msec;
		cmd->buttons = BUTTON_ANY;
		return;
	}
	if (level.time - ai->autopilot_start_time > 300)
	{
		Autopilot_Stop(ent, "timed out after 300 seconds.");
		return;
	}
	if (!nav.loaded || ai->goal_node < 0 || ai->goal_node >= nav.num_nodes ||
		ai->current_node < 0 || ai->current_node >= nav.num_nodes ||
		ai->next_node < 0 || ai->next_node >= nav.num_nodes)
	{
		Autopilot_Stop(ent, "navigation data changed.");
		return;
	}
	/* there is no exit trigger while a door on the way is being opened */
	if (ai->autopilot_exit &&
		(!ai->autopilot_exit->inuse || !ai->autopilot_exit->classname ||
		(Q_stricmp(ai->autopilot_exit->classname, "trigger_once") &&
		 Q_stricmp(ai->autopilot_exit->classname, "trigger_multiple")) ||
		ai->autopilot_exit->solid != SOLID_TRIGGER))
	{
		Autopilot_Stop(ent, "exit trigger is no longer available.");
		return;
	}
	if ((ai->autopilot_button && !ai->autopilot_button->inuse) ||
		(ai->autopilot_mover && !ai->autopilot_mover->inuse))
	{
		Autopilot_Stop(ent, "button or door is no longer available.");
		return;
	}

	if (ai->autopilot_frame != level.framenum)
	{
		vec3_t delta, point;
		usercmd_t *out = &ai->autopilot_cmd;
		qboolean riding;

		ai->autopilot_frame = level.framenum;
		memset(out, 0, sizeof(*out));
		VectorCopy(ent->client->ps.viewangles, ent->s.angles);
		AI_CategorizePosition(ent);
		ai->status.TeleportReached = !!(ent->client->ps.pmove.pm_flags & PMF_TIME_TELEPORT);
		if (ai->autopilot_button &&
			ai->autopilot_button->moveinfo.state != STATE_BOTTOM)
		{
			ai->autopilot_button = NULL;
			ai->autopilot_progress_time = level.time;
		}
		if (!ai->autopilot_button && ai->autopilot_mover && !ai->autopilot_ride)
		{
			if (ai->autopilot_mover->moveinfo.state == STATE_TOP)
			{
				if (!Autopilot_Replan(ent))
				{
					return;
				}
			}
			else if (ai->autopilot_mover->moveinfo.state == STATE_UP)
			{
				ai->autopilot_progress_time = level.time;
			}
		}
		riding = !ai->autopilot_button && ai->autopilot_mover && ai->autopilot_ride;
		ent->enemy = Autopilot_FindMonster(ent);
		ent->movetarget = NULL;
		if (ent->enemy)
		{
			BOT_DMclass_ChooseWeapon(ent);
			BOT_DMclass_FireWeapon(ent, out);
			/* don't step off a lift */
			if (!riding)
			{
				BOT_DMclass_CombatMovement(ent, out);
			}
			ai->autopilot_progress_time = level.time;
		}
		else if (riding)
		{
			vec3_t center;

			VectorAdd(ai->autopilot_mover->absmin,
				ai->autopilot_mover->absmax, center);
			VectorScale(center, 0.5f, center);
			Autopilot_TriggerPoint(ai->autopilot_exit, center, point);
			point[2] = ent->s.origin[2];
			VectorSubtract(point, ent->s.origin, delta);
			if (VectorLength(delta) > 8)
			{
				Autopilot_WalkTo(ent, point, out);
			}
		}
		else if (ai->autopilot_button || !ai->autopilot_mover)
		{
			float distance;

			if (!ai->autopilot_arrived && ai->current_node != ai->next_node)
			{
				ai_traversal_t traversal;

				if (!AI_GetTraversal(ai->current_node, ai->next_node, &traversal) ||
					!AI_TraversalAllowed(ent, ai->current_node, ai->next_node,
						traversal.type, NULL))
				{
					if (!Autopilot_Replan(ent))
					{
						return;
					}
				}
			}
			VectorSubtract(nodes[ai->goal_node].origin, ent->s.origin, delta);
			distance = VectorLength(delta);
			/* once there, leave the path and don't get pulled back to it */
			if (distance > AUTOPILOT_BUTTON_RANGE)
			{
				ai->autopilot_arrived = false;
			}
			else if (ai->next_node == ai->goal_node && distance < 32)
			{
				ai->autopilot_arrived = true;
			}

			if (ai->autopilot_arrived)
			{
				if (ai->autopilot_button)
				{
					VectorAdd(ai->autopilot_button->absmin,
						ai->autopilot_button->absmax, point);
					VectorScale(point, 0.5f, point);
					point[2] = ent->s.origin[2];
				}
				else
				{
					Autopilot_TriggerPoint(ai->autopilot_exit, ent->s.origin, point);
				}
				Autopilot_WalkTo(ent, point, out);
			}
			else if (!AI_FollowPath(ent) || ai->goal_node == INVALID)
			{
				ai_traversal_t traversal;

				if (ai->current_node != ai->next_node &&
					(!AI_GetTraversal(ai->current_node, ai->next_node, &traversal) ||
					 !AI_TraversalAllowed(ent, ai->current_node, ai->next_node,
						traversal.type, NULL)))
				{
					if (!Autopilot_Replan(ent))
					{
						return;
					}
				}
				else
				{
					Autopilot_Stop(ent, "navigation failed.");
					return;
				}
			}
			else
			{
				BOT_DMclass_Move(ent, out);
			}
		}

		VectorSubtract(ent->s.origin, ai->autopilot_progress_origin, delta);
		if (VectorLength(delta) >= 48)
		{
			VectorCopy(ent->s.origin, ai->autopilot_progress_origin);
			ai->autopilot_progress_time = level.time;
		}
		else if (level.time - ai->autopilot_progress_time > 15)
		{
			Autopilot_Stop(ent, "no progress for 15 seconds.");
			return;
		}
		for (i = 0; i < 3; i++)
		{
			out->angles[i] = ANGLE2SHORT(ent->s.angles[i]);
		}
	}
	*cmd = ai->autopilot_cmd;
	cmd->msec = msec;
	cmd->lightlevel = lightlevel;
	for (i = 0; i < 3; i++)
	{
		ent->client->ps.pmove.delta_angles[i] =
			cmd->angles[i] - ai->autopilot_input_angles[i];
		cmd->angles[i] = ai->autopilot_input_angles[i];
	}
}

void
AI_AutopilotMapExit(void)
{
	edict_t *player = g_edicts + 1;

	Q_strlcpy(previous_map, level.mapname, sizeof(previous_map));
	Autopilot_MapName(level.changemap, previous_destination, sizeof(previous_destination));
	transition_expected = true;
	pending_destination[0] = '\0';
	if (player->inuse && player->ai && player->ai->autopilot)
	{
		Q_strlcpy(pending_destination, player->ai->autopilot_destination,
			sizeof(pending_destination));
	}
}

void
AI_AutopilotMapSpawn(const char *mapname)
{
	if (!transition_expected || Q_stricmp(mapname, previous_destination))
	{
		previous_map[0] = '\0';
		previous_destination[0] = '\0';
	}
	transition_expected = false;
}

void
AI_AutopilotClientBegin(edict_t *ent)
{
	if (ent != g_edicts + 1 || !pending_destination[0])
	{
		return;
	}
	if (!Q_stricmp(level.mapname, pending_destination))
	{
		gi.cprintf(ent, PRINT_HIGH, "Autopilot: reached %s.\n", level.mapname);
	}
	else
	{
		gi.cprintf(ent, PRINT_HIGH, "Autopilot: expected %s, loaded %s.\n",
			pending_destination, level.mapname);
	}
	pending_destination[0] = '\0';
}
