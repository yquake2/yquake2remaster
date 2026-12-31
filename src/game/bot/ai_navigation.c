/*
 * Copyright (C) 1997-2001 Id Software, Inc.
 * Copyright (C) 2001 Steve Yeager
 * Copyright (C) 2001-2004 Pat AfterMoon
 * Copyright (c) ZeniMax Media Inc.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA
 * 02111-1307, USA.
 *
 * --------------------------------------------------------------
 * The ACE Bot is a product of Steve Yeager, and is available from
 * the ACE Bot homepage, at http://www.axionfx.com/ace.
 *
 * This program is a modification of the ACE Bot, and is therefore
 * in NO WAY supported by Steve Yeager.
 */

#include "../header/local.h"
#include "ai_local.h"

//==========================================
// AI_FindCost
// Determine cost of moving from one node to another
//==========================================
int AI_FindCost(int from, int to, int movetypes)
{
	astarpath_t path = {0};
	int cost;

	if (!AStar_GetPath( from, to, movetypes, &path))
		return -1;

	cost = path.numNodes;
	AStar_FreePath(&path);
	return cost;
}

//==========================================
// AI_FindClosestReachableNode
// Find the closest node to the player within a certain range
//==========================================
int
AI_FindClosestReachableNode( vec3_t origin, edict_t *passent, int range, int flagsmask )
{
	size_t i;
	float closest = 99999;
	int node = -1;
	vec3_t v;
	float rng;
	vec3_t maxs,mins;

	VectorSet( mins, -15, -15, -15 );
	VectorSet( maxs, 15, 15, 15 );

	// For Ladders, do not worry so much about reachability
	if (flagsmask & NODEFLAGS_LADDER)
	{
		VectorCopy(vec3_origin,maxs);
		VectorCopy(vec3_origin,mins);
	}

	rng = (float)(range * range); // square range for distance comparison (eliminate sqrt)

	for(i = 0; i < nav.num_nodes; i++)
	{
		if (flagsmask == NODE_ALL || nodes[i].flags & flagsmask)
		{
			float dist;

			VectorSubtract(nodes[i].origin, origin, v);

			dist = v[0]*v[0] + v[1]*v[1] + v[2]*v[2];

			if (dist < closest && dist < rng)
			{
				trace_t tr;

				// make sure it is visible
				tr = gi.trace( origin, mins, maxs, nodes[i].origin, passent, MASK_AISOLID);
				if (tr.fraction == 1.0)
				{
					node = i;
					closest = dist;
				}
			}
		}
	}
	return node;
}

qboolean
AI_GetTraversal(int from, int to, ai_traversal_t *traversal)
{
	int i;

	if (from < 0 || from >= nav.num_nodes || to < 0 || to >= nav.num_nodes ||
		!AI_PlinkExists(from, to))
	{
		return false;
	}

	memset(traversal, 0, sizeof(*traversal));
	traversal->type = AI_PlinkMoveType(from, to);
	VectorCopy(nodes[from].origin, traversal->start);
	VectorCopy(nodes[to].origin, traversal->end);
	if ((nodes[from].flags | nodes[to].flags) & NODEFLAGS_PLATFORM)
	{
		for (i = 0; i < nav.num_ents; i++)
		{
			if (nav.ents[i].node == from || nav.ents[i].node == to)
			{
				traversal->mover = nav.ents[i].ent;
				break;
			}
		}
	}
	return true;
}

qboolean
AI_TraversalAllowed(edict_t *ent, int from, int to, int type, edict_t **blocker)
{
	edict_t *touch[MAX_EDICTS];
	ai_traversal_t traversal;
	vec3_t mins, maxs, start, end, lower, upper;
	trace_t trace;
	int i, count;

	if (blocker)
	{
		*blocker = NULL;
	}
	if (from < 0 || from >= nav.num_nodes || to < 0 || to >= nav.num_nodes)
	{
		return false;
	}
	if (!AI_GetTraversal(from, to, &traversal))
	{
		return false;
	}

	VectorCopy(nodes[to].origin, end);
	if (gi.pointcontents(end) & (CONTENTS_LAVA | CONTENTS_SLIME))
	{
		return false;
	}

	VectorAdd(end, ent->mins, lower);
	VectorAdd(end, ent->maxs, upper);
	count = gi.BoxEdicts(lower, upper, touch, MAX_EDICTS, AREA_TRIGGERS);
	for (i = 0; i < count; i++)
	{
		if (touch[i]->inuse && touch[i]->solid == SOLID_TRIGGER &&
			touch[i]->classname && !Q_stricmp(touch[i]->classname, "trigger_hurt") &&
			!(ent->client && (touch[i]->spawnflags & SPAWNFLAG_HURT_NO_PLAYERS)) &&
			!((ent->svflags & SVF_MONSTER) &&
				(touch[i]->spawnflags & SPAWNFLAG_HURT_NO_MONSTERS)))
		{
			if (blocker)
			{
				*blocker = touch[i];
			}
			return false;
		}
	}

	/* Traversals may intentionally cross empty space or wait for a mover. */
	if (type & (LINK_TELEPORT | LINK_JUMPPAD | LINK_PLATFORM | LINK_LADDER))
	{
		return true;
	}

	VectorCopy(nodes[from].origin, start);
	start[2] += STEPSIZE;
	end[2] += STEPSIZE;
	VectorCopy(ent->mins, mins);
	VectorCopy(ent->maxs, maxs);
	if ((type & LINK_CROUCH) && maxs[2] > 4)
	{
		maxs[2] = 4;
	}
	trace = gi.trace(start, mins, maxs, end, ent, MASK_PLAYERSOLID);
	if (trace.ent && trace.ent != traversal.mover && trace.ent->inuse &&
		trace.ent->solid == SOLID_BSP &&
		(trace.ent->movetype == MOVETYPE_PUSH || trace.ent->movetype == MOVETYPE_STOP))
	{
		edict_t *obstacle = trace.ent;
		edict_t *master = obstacle->teammaster ? obstacle->teammaster : obstacle;
		qboolean door = obstacle->classname &&
			(!Q_stricmp(obstacle->classname, "func_door") ||
			 !Q_stricmp(obstacle->classname, "func_door_rotating"));

		if (!door || (master->flags & FL_LOCKED) ||
			master->targetname || master->health)
		{
			if (blocker)
			{
				*blocker = obstacle;
			}
			return false;
		}
	}

	if (!(type & (LINK_FALL | LINK_JUMP | LINK_WATER | LINK_WATERJUMP)) &&
		!(nodes[to].flags & (NODEFLAGS_FLOAT | NODEFLAGS_WATER | NODEFLAGS_SERVERLINK)))
	{
		VectorCopy(nodes[to].origin, start);
		start[2] += STEPSIZE;
		VectorCopy(start, end);
		end[2] -= STEPSIZE * 2;
		trace = gi.trace(start, ent->mins, ent->maxs, end, ent, MASK_PLAYERSOLID);
		if (trace.startsolid || trace.fraction == 1.0)
		{
			return false;
		}
	}
	return true;
}

qboolean
AI_FilterTraversal(int from, int to, int type, void *context)
{
	return AI_TraversalAllowed(context, from, to, type, NULL);
}

//==========================================
// AI_SetGoal
// set the goal //jabot092
//==========================================
void AI_SetGoal(edict_t *self, int goal_node)
{
	int			node;

	self->ai->goal_node = goal_node;
	node = AI_FindClosestReachableNode( self->s.origin, self, NODE_DENSITY*3, NODE_ALL );

	if (node == -1) {
		AI_SetUpMoveWander(self);
		return;
	}

	if (node == goal_node)
	{
		self->ai->current_node = node;
		self->ai->next_node = node;
		self->ai->node_timeout = 0;
		return;
	}

	//------- ASTAR -----------
	if (!AStar_GetPathFiltered(node, goal_node, self->ai->pers.moveTypesMask,
		&self->ai->path, AI_FilterTraversal, self))
	{
		AI_SetUpMoveWander(self);
		return;
	}
	self->ai->current_node = self->ai->path.nodes[self->ai->path.numNodes];
	//-------------------------

//	if (AIDevel.debugChased && bot_showlrgoal->value)
//		gi.cprintf(AIDevel.chaseguy, PRINT_HIGH, "%s: GOAL: new START NODE selected %d\n", self->ai->pers.netname, node);

	self->ai->next_node = self->ai->current_node; // make sure we get to the nearest node first
	self->ai->node_timeout = 0;
}

//==========================================
// AI_FollowPath
// Move closer to goal by pointing the bot to the next node
// that is closer to the goal //jabot092 (path-> to path.)
//==========================================
qboolean
AI_FollowPath(edict_t *self)
{
	vec3_t v;
	float dist;

	// Show the path
	/*
	if (bot_showpath->value)
	{
		if (AIDevel.debugChased)
			AITools_DrawPath(self, self->ai->current_node, self->ai->goal_node);
	}
	*/

	if ((self->ai->goal_node < 0) || (self->ai->goal_node >= nav.num_nodes))
	{
		if (bot_debugmonster->value)
		{
			Com_Printf("WARNING: %s - incorrect goal node %d\n",
				__func__, self->ai->goal_node);
		}

		return false;
	}

	/* Try again? */
	if (self->ai->node_timeout++ > 30)
	{
		if (self->ai->tries++ > 3)
		{
			return false;
		}
		else
		{
			AI_SetGoal(self, self->ai->goal_node);
		}
	}

	if (self->ai->current_node == -1 || self->ai->next_node == -1)
	{
		return false;
	}

	/* Are we there yet? */
	VectorSubtract( self->s.origin, nodes[self->ai->next_node].origin, v );
	dist = VectorLength(v);

	/* special lower plat reached check */
	if (dist < 64 &&
		nodes[self->ai->current_node].flags & NODEFLAGS_PLATFORM &&
		nodes[self->ai->next_node].flags & NODEFLAGS_PLATFORM &&
		self->groundentity && self->groundentity->use == Use_Plat)
	{
		dist = 16;
	}

	if ((dist < 32 &&
		nodes[self->ai->next_node].flags != NODEFLAGS_JUMPPAD &&
		nodes[self->ai->next_node].flags != NODEFLAGS_TELEPORTER_IN
		) ||
		(self->ai->status.jumpadReached && nodes[self->ai->next_node].flags & NODEFLAGS_JUMPPAD) ||
		(self->ai->status.TeleportReached && nodes[self->ai->next_node].flags & NODEFLAGS_TELEPORTER_IN))
	{
		/* reset timeout */
		self->ai->node_timeout = 0;

		if (self->ai->next_node == self->ai->goal_node)
		{
			if (self->ai->autopilot)
			{
				return true;
			}
			//if (AIDevel.debugChased && bot_showlrgoal->value)
			//	gi.cprintf(AIDevel.chaseguy, PRINT_HIGH, "%s: GOAL REACHED!\n", self->ai->pers.netname);

			// Pick a new goal
			AI_PickLongRangeGoal(self);
		}
		else
		{
			self->ai->current_node = self->ai->next_node;
			if (self->ai->path.numNodes)
				self->ai->path.numNodes--;

			self->ai->next_node = self->ai->path.nodes[self->ai->path.numNodes];
		}
	}

	if (self->ai->current_node == -1 || self->ai->next_node == -1)
	{
		return false;
	}

	if (self->ai->current_node != self->ai->next_node)
	{
		ai_traversal_t traversal;

		if (!AI_GetTraversal(self->ai->current_node, self->ai->next_node, &traversal) ||
			!AI_TraversalAllowed(self, self->ai->current_node, self->ai->next_node,
				traversal.type, NULL))
		{
			if (self->ai->autopilot)
			{
				return false;
			}
			AI_SetGoal(self, self->ai->goal_node);
			if (self->ai->goal_node == INVALID)
			{
				return false;
			}
		}
	}

	// Set bot's movement vector
	VectorSubtract( nodes[self->ai->next_node].origin, self->s.origin , self->ai->move_vector );
	return true;
}
