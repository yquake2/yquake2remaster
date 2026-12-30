/* On Linux: cc -std=gnu11 -ffunction-sections -fdata-sections tests/autopilot.c
 * -Wl,--gc-sections -lm -o build/autopilot-tests && build/autopilot-tests */
#include <assert.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "../src/game/bot/ai_autopilot.c"

level_locals_t level;
game_import_t gi;
game_export_t globals;
static edict_t entities[8];
edict_t *g_edicts = entities;
ai_navigation_t nav;
static nav_node_t node_storage[8];
nav_node_t *nodes = node_storage;
vec3_t vec3_origin;
static edict_t *blocked_monster;
static edict_t *navigation_blocker;
static edict_t *lift;
static edict_t *closed_door;

void AI_CategorizePosition(edict_t *ent) { (void)ent; }
void AI_ChangeAngle(edict_t *ent) { (void)ent; }
qboolean AI_FollowPath(edict_t *ent) { (void)ent; return true; }
void AI_SetGoal(edict_t *ent, int node) { ent->ai->goal_node = node; }
int AI_FindClosestReachableNode(vec3_t origin, edict_t *ent, int range, int flags)
{
	(void)origin;
	(void)ent;
	(void)range;
	(void)flags;
	return 0;
}
void BOT_DMclass_ChooseWeapon(edict_t *ent) { (void)ent; }
void BOT_DMclass_FireWeapon(edict_t *ent, usercmd_t *cmd) { (void)ent; (void)cmd; }
void BOT_DMclass_CombatMovement(edict_t *ent, usercmd_t *cmd) { (void)ent; (void)cmd; }
void BOT_DMclass_Move(edict_t *ent, usercmd_t *cmd) { (void)ent; (void)cmd; }
void G_FreeAI(edict_t *ent) { ent->ai = NULL; }

int
Q_stricmp(const char *a, const char *b)
{
	return strcasecmp(a, b);
}

int
Q_strlcpy(char *dst, const char *src, size_t size)
{
	size_t len = strlen(src);
	if (size)
	{
		size_t count = len < size - 1 ? len : size - 1;
		memcpy(dst, src, count);
		dst[count] = '\0';
	}
	return len;
}

void
VectorScale(const vec3_t in, const vec_t scale, vec3_t out)
{
	int i;

	for (i = 0; i < 3; i++)
	{
		out[i] = in[i] * scale;
	}
}

vec_t
VectorLength(const vec3_t v)
{
	return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

edict_t *
G_Find(edict_t *from, int fieldofs, const char *match)
{
	edict_t *ent = from ? from + 1 : g_edicts;

	for (; ent < g_edicts + globals.num_edicts; ent++)
	{
		const char *value = *(const char **)((const char *)ent + fieldofs);
		if (ent->inuse && value && !Q_stricmp(value, match))
		{
			return ent;
		}
	}
	return NULL;
}

qboolean
AStar_GetPath(int origin, int goal, int movetypes, astarpath_t *path)
{
	(void)origin;
	(void)movetypes;
	if (goal == 2)
	{
		return false;
	}
	if (!path->nodes)
	{
		path->nodes = calloc(1, sizeof(*path->nodes));
		path->capacity = 1;
	}
	path->numNodes = 0;
	path->nodes[0] = goal;
	return true;
}

void
AStar_FreePath(astarpath_t *path)
{
	free(path->nodes);
	memset(path, 0, sizeof(*path));
}

qboolean
AStar_GetPathFiltered(int origin, int goal, int movetypes, astarpath_t *path,
	ai_link_filter_t filter, void *context)
{
	(void)filter;
	(void)context;
	return AStar_GetPath(origin, goal, movetypes, path);
}

qboolean
AI_GetTraversal(int from, int to, ai_traversal_t *traversal)
{
	(void)from; (void)to;
	memset(traversal, 0, sizeof(*traversal));
	traversal->type = LINK_MOVE;
	return true;
}

qboolean
AI_TraversalAllowed(edict_t *ent, int from, int to, int type, edict_t **blocker)
{
	(void)ent; (void)from; (void)to; (void)type;
	if (blocker)
	{
		*blocker = NULL;
	}
	return true;
}

static void
TestPrint(const edict_t *ent, int levelnum, const char *format, ...)
{
	(void)ent;
	(void)levelnum;
	(void)format;
}

static trace_t
TestTrace(const vec3_t start, const vec3_t mins, const vec3_t maxs,
	const vec3_t end, const edict_t *passent, int mask)
{
	trace_t result = {0};
	int i;

	(void)start;
	(void)mins;
	(void)maxs;
	(void)passent;
	result.fraction = 1;
	if (mask == MASK_PLAYERSOLID && navigation_blocker)
	{
		result.fraction = 0.5;
		result.ent = navigation_blocker;
	}
	if (mask == MASK_SHOT)
	{
		for (i = 1; i < globals.num_edicts; i++)
		{
			edict_t *ent = &g_edicts[i];
			if ((ent->svflags & SVF_MONSTER) &&
				ent->s.origin[0] == end[0] && ent != blocked_monster)
			{
				result.ent = ent;
			}
		}
	}
	return result;
}

static void
ButtonTouch(edict_t *self, edict_t *other, const cplane_t *plane,
	const csurface_t *surf)
{
	(void)self;
	(void)other;
	(void)plane;
	(void)surf;
}

/* the button is entities[4], closed_door is a wall at x = 140 */
static trace_t
ButtonTrace(const vec3_t start, const vec3_t mins, const vec3_t maxs,
	const vec3_t end, const edict_t *passent, int mask)
{
	trace_t result = {0};

	(void)mins;
	(void)maxs;
	(void)passent;
	(void)mask;
	result.fraction = 1;
	VectorCopy(end, result.endpos);
	if (end[2] < start[2])
	{
		result.ent = lift;
	}
	else if (end[0] == (entities[4].absmin[0] + entities[4].absmax[0]) / 2)
	{
		result.ent = &entities[4];
	}
	else if (closed_door && start[0] < 140 && end[0] > 140)
	{
		result.ent = closed_door;
	}
	if (result.ent)
	{
		result.fraction = 0.5;
	}
	return result;
}

static qboolean
TestPVS(vec3_t a, vec3_t b)
{
	(void)a;
	(void)b;
	return true;
}

static void
Reset(void)
{
	memset(entities, 0, sizeof(entities));
	memset(nodes, 0, sizeof(node_storage));
	memset(&nav, 0, sizeof(nav));
	memset(&level, 0, sizeof(level));
	previous_map[0] = previous_destination[0] = '\0';
	transition_expected = false;
	blocked_monster = NULL;
	navigation_blocker = NULL;
	lift = NULL;
	closed_door = NULL;
	globals.num_edicts = 8;
	gi.cprintf = TestPrint;
	gi.trace = TestTrace;
	gi.inPVS = TestPVS;
	Q_strlcpy(level.mapname, "current", sizeof(level.mapname));
}

static qboolean
FindExit(const char *requested, edict_t **trigger, int *goal, char *map)
{
	autopilot_plan_t plan;

	if (!Autopilot_FindExit(&entities[1], requested, 0, &plan))
	{
		return false;
	}
	*trigger = plan.trigger;
	*goal = plan.node;
	strcpy(map, plan.map);
	return true;
}

static void
TestExitSelection(void)
{
	edict_t *trigger;
	int goal;
	char map[MAX_QPATH];

	Reset();
	nav.num_nodes = 3;
	nodes[1].origin[0] = 100;
	nodes[2].origin[0] = 200;
	entities[1].inuse = true;
	entities[2].inuse = true;
	entities[2].classname = "trigger_multiple";
	entities[2].solid = SOLID_TRIGGER;
	entities[2].target = "relay";
	VectorSet(entities[2].absmin, 148, -5, -5);
	VectorSet(entities[2].absmax, 152, 5, 5);
	entities[3].inuse = true;
	entities[3].classname = "trigger_relay";
	entities[3].targetname = "relay";
	entities[3].target = "exit1";
	entities[4].inuse = true;
	entities[4].classname = "target_changelevel";
	entities[4].targetname = "exit1";
	entities[4].map = "*next$entry";

	assert(FindExit("", &trigger, &goal, map));
	assert(trigger == &entities[2] && goal == 1 && !strcmp(map, "next"));
	entities[7].inuse = true;
	entities[7].svflags = SVF_MONSTER;
	entities[7].solid = SOLID_BBOX;
	entities[7].takedamage = DAMAGE_YES;
	entities[7].health = 100;
	navigation_blocker = &entities[7];
	assert(FindExit("", &trigger, &goal, map));
	entities[7].health = 0;
	assert(!FindExit("", &trigger, &goal, map));
	navigation_blocker = NULL;

	entities[5].inuse = true;
	entities[5].classname = "trigger_once";
	entities[5].solid = SOLID_TRIGGER;
	entities[5].target = "exit2";
	VectorSet(entities[5].absmin, -2, -2, -2);
	VectorSet(entities[5].absmax, 2, 2, 2);
	entities[6].inuse = true;
	entities[6].classname = "target_changelevel";
	entities[6].targetname = "exit2";
	entities[6].map = "other";

	assert(!FindExit("", &trigger, &goal, map));
	assert(FindExit("other", &trigger, &goal, map));
	assert(trigger == &entities[5] && goal == 0 && !strcmp(map, "other"));

	Q_strlcpy(previous_map, "other", sizeof(previous_map));
	Q_strlcpy(previous_destination, "current", sizeof(previous_destination));
	assert(FindExit("", &trigger, &goal, map));
	assert(!strcmp(map, "next"));
	transition_expected = true;
	AI_AutopilotMapSpawn("current");
	assert(previous_map[0]);
	AI_AutopilotMapSpawn("current");
	assert(!previous_map[0]);

	Q_strlcpy(previous_map, "other", sizeof(previous_map));
	Q_strlcpy(previous_destination, "current", sizeof(previous_destination));
	entities[2].spawnflags = AUTOPILOT_TRIGGER_NOT_PLAYER;
	assert(!FindExit("", &trigger, &goal, map));

	entities[2].spawnflags = 0;
	VectorSet(entities[2].absmin, 300, -5, -5);
	VectorSet(entities[2].absmax, 304, 5, 5);
	assert(!FindExit("next", &trigger, &goal, map));
}

/*
 * entities[2]: exit trigger out of walking range, [3]: exit,
 * [4]: button, [5]: door or lift operated by the button
 */
static void
ResetButtonMap(void)
{
	static const moveinfo_t empty;

	Reset();
	gi.trace = ButtonTrace;
	nav.loaded = true;
	nav.num_nodes = 2;
	nodes[1].origin[0] = 100;
	entities[1].inuse = true;
	VectorSet(entities[1].mins, -16, -16, -24);
	VectorSet(entities[1].maxs, 16, 16, 32);
	entities[2].inuse = true;
	entities[2].classname = "trigger_multiple";
	entities[2].solid = SOLID_TRIGGER;
	entities[2].target = "exit";
	entities[3].inuse = true;
	entities[3].classname = "target_changelevel";
	entities[3].targetname = "exit";
	entities[3].map = "next";
	entities[4].inuse = true;
	entities[4].classname = "func_button";
	entities[4].target = "mover";
	entities[4].touch = ButtonTouch;
	entities[4].moveinfo = empty;
	entities[4].moveinfo.state = STATE_BOTTOM;
	VectorSet(entities[4].absmin, 156, -8, -8);
	VectorSet(entities[4].absmax, 164, 8, 8);
	entities[5].inuse = true;
	entities[5].classname = "func_door";
	entities[5].targetname = "mover";
	entities[5].solid = SOLID_BSP;
	entities[5].moveinfo.state = STATE_BOTTOM;
}

static void
TestLift(void)
{
	autopilot_plan_t plan;
	ai_handle_t ai = {0};
	gclient_t client = {0};
	usercmd_t cmd = {0};

	ResetButtonMap();
	lift = &entities[5];
	VectorSet(entities[2].absmin, 100, -50, -180);
	VectorSet(entities[2].absmax, 200, 50, -140);
	/* the lift goes up, away from the trigger */
	entities[5].moveinfo.end_origin[2] = 128;
	assert(!Autopilot_FindExit(&entities[1], "", 0, &plan));
	entities[5].moveinfo.end_origin[2] = -128;
	assert(Autopilot_FindExit(&entities[1], "", 0, &plan));
	assert(plan.trigger == &entities[2] && plan.button == &entities[4]);
	assert(plan.mover == &entities[5] && plan.ride);

	/* press the button, then stay in the middle of the lift */
	entities[1].health = 100;
	entities[1].client = &client;
	entities[1].ai = &ai;
	entities[1].s.origin[0] = 100;
	VectorSet(entities[5].absmin, 100, -40, -30);
	VectorSet(entities[5].absmax, 160, 40, 80);
	ai.autopilot = true;
	ai.autopilot_exit = plan.trigger;
	ai.autopilot_button = plan.button;
	ai.autopilot_mover = plan.mover;
	ai.autopilot_ride = plan.ride;
	ai.goal_node = ai.current_node = ai.next_node = 1;
	level.framenum = 1;
	AI_AutopilotMove(&entities[1], &cmd);
	assert(ai.autopilot_arrived && ai.move_vector[0] == 60);

	entities[4].moveinfo.state = STATE_UP;
	level.framenum = 2;
	AI_AutopilotMove(&entities[1], &cmd);
	assert(!ai.autopilot_button && ai.move_vector[0] == 30);
}

static void
TestDoorButton(void)
{
	autopilot_plan_t plan;

	ResetButtonMap();
	closed_door = &entities[5];
	entities[4].absmin[0] = -64;
	entities[4].absmax[0] = -56;
	VectorSet(entities[2].absmin, 180, -5, -5);
	VectorSet(entities[2].absmax, 184, 5, 5);
	/* the door is between the nodes and the trigger */
	assert(Autopilot_FindExit(&entities[1], "", 0, &plan));
	assert(!plan.trigger && plan.button == &entities[4]);
	assert(plan.mover == &entities[5] && !plan.ride && plan.node == 0);

	entities[5].moveinfo.state = STATE_TOP;
	closed_door = NULL;
	assert(Autopilot_FindExit(&entities[1], "", 0, &plan));
	assert(plan.trigger == &entities[2] && !plan.button);
}

static void
TestMonsterSelection(void)
{
	Reset();
	entities[1].inuse = true;
	entities[2].inuse = entities[3].inuse = true;
	entities[2].svflags = entities[3].svflags = SVF_MONSTER;
	entities[2].solid = entities[3].solid = SOLID_BBOX;
	entities[2].takedamage = entities[3].takedamage = DAMAGE_YES;
	entities[2].health = entities[3].health = 100;
	entities[2].s.origin[0] = 100;
	entities[3].s.origin[0] = 200;

	assert(Autopilot_FindMonster(&entities[1]) == &entities[2]);
	blocked_monster = &entities[2];
	assert(Autopilot_FindMonster(&entities[1]) == &entities[3]);
	entities[3].monsterinfo.aiflags = AI_GOOD_GUY;
	assert(Autopilot_FindMonster(&entities[1]) == NULL);
}

static void
TestCommandAngles(void)
{
	ai_handle_t ai = {0};
	gclient_t client = {0};
	usercmd_t cmd = {0};

	Reset();
	nav.loaded = true;
	nav.num_nodes = 1;
	level.framenum = 10;
	entities[1].inuse = true;
	entities[1].health = 100;
	entities[1].client = &client;
	entities[1].ai = &ai;
	entities[2].inuse = true;
	entities[2].classname = "trigger_once";
	entities[2].solid = SOLID_TRIGGER;
	ai.autopilot = true;
	ai.autopilot_exit = &entities[2];
	ai.autopilot_frame = level.framenum;
	ai.autopilot_cmd.forwardmove = 200;
	ai.autopilot_cmd.angles[YAW] = ANGLE2SHORT(90);
	cmd.msec = 16;
	cmd.angles[YAW] = ANGLE2SHORT(20);

	AI_AutopilotMove(&entities[1], &cmd);
	assert(cmd.forwardmove == 200 && cmd.msec == 16);
	assert(cmd.angles[YAW] == ANGLE2SHORT(20));
	assert(client.ps.pmove.delta_angles[YAW] == ANGLE2SHORT(90) - ANGLE2SHORT(20));
}

int
main(void)
{
	TestExitSelection();
	TestLift();
	TestDoorButton();
	TestMonsterSelection();
	TestCommandAngles();
	puts("autopilot tests passed");
	return 0;
}
