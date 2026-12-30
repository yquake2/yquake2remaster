/* cc -std=gnu11 -ffunction-sections -fdata-sections tests/traversal.c src/game/bot/astar.c
 * -Wl,--gc-sections -lm -o build/traversal-tests && build/traversal-tests */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>

#include "../src/game/bot/ai_navigation.c"

game_import_t gi;
ai_navigation_t nav;
static nav_node_t node_storage[4];
static nav_plink_t link_storage[4];
nav_node_t *nodes = node_storage;
nav_plink_t *pLinks = link_storage;
static cvar_t debug;
cvar_t *bot_debugmonster = &debug;
static int contents;
static qboolean floor_present = true;
static edict_t *obstacle;
static edict_t *hazard;
static qboolean block_first_edge_only;
vec3_t vec3_origin;
static void *TagMalloc(int size, int tag) { (void)tag; return calloc(1, size); }
static void TagFree(void *p) { free(p); }

int Q_stricmp(const char *a, const char *b) { return strcasecmp(a, b); }
void Com_Printf(const char *format, ...) { (void)format; }
vec_t VectorLength(const vec3_t v) { return sqrtf(v[0]*v[0] + v[1]*v[1] + v[2]*v[2]); }
void AI_SetUpMoveWander(edict_t *ent) { ent->ai->goal_node = INVALID; }
void AI_PickLongRangeGoal(edict_t *ent) { (void)ent; }
void Use_Plat(edict_t *ent, edict_t *other, edict_t *activator)
{ (void)ent; (void)other; (void)activator; }
qboolean
AI_PlinkExists(int a, int b)
{
	int i;
	for (i = 0; i < pLinks[a].numLinks; i++)
	{
		if (pLinks[a].nodes[i] == b)
		{
			return true;
		}
	}
	return false;
}
int
AI_PlinkMoveType(int a, int b)
{
	int i;
	for (i = 0; i < pLinks[a].numLinks; i++)
	{
		if (pLinks[a].nodes[i] == b)
		{
			return pLinks[a].moveType[i];
		}
	}
	return LINK_INVALID;
}
static int Contents(const vec3_t point) { (void)point; return contents; }

static int
BoxEdicts(const vec3_t mins, const vec3_t maxs, edict_t **list, int maxcount, int area)
{
	(void)mins; (void)maxs; (void)maxcount; (void)area;
	if (hazard && hazard->solid == SOLID_TRIGGER)
	{
		list[0] = hazard;
		return 1;
	}
	return 0;
}

static trace_t
Trace(const vec3_t start, const vec3_t mins, const vec3_t maxs,
	const vec3_t end, const edict_t *passent, int mask)
{
	trace_t trace = {0};
	(void)mins; (void)maxs; (void)passent; (void)mask;
	trace.fraction = 1;
	if (end[2] < start[2])
	{
		trace.fraction = floor_present ? 0.5f : 1;
	}
	else if (obstacle && (!block_first_edge_only ||
		(start[0] == 0 && start[1] == 0 && end[0] == 100 && end[1] == 0)))
	{
		trace.fraction = 0.5f;
		trace.ent = obstacle;
	}
	return trace;
}

static void
AddEdge(int from, int to)
{
	int index = pLinks[from].numLinks++;
	pLinks[from].nodes[index] = to;
	pLinks[from].dist[index] = 10;
	pLinks[from].moveType[index] = LINK_MOVE;
}

int
main(void)
{
	edict_t player = {0}, door = {0}, trap = {0}, platform = {0}, *blocked;
	ai_traversal_t traversal;
	ai_handle_t ai = {0};
	astarpath_t path = {0};
	gclient_t client = {0};

	nav.num_nodes = 2;
	nodes[1].origin[0] = 100;
	AddEdge(0, 1);
	VectorSet(player.mins, -16, -16, -24);
	VectorSet(player.maxs, 16, 16, 32);
	gi.trace = Trace;
	gi.pointcontents = Contents;
	gi.BoxEdicts = BoxEdicts;
	gi.TagMalloc = TagMalloc;
	gi.TagFree = TagFree;

	assert(AI_GetTraversal(0, 1, &traversal));
	assert(traversal.type == LINK_MOVE && traversal.end[0] == 100);
	assert(AI_TraversalAllowed(&player, 0, 1, LINK_MOVE, NULL));
	floor_present = false;
	assert(!AI_TraversalAllowed(&player, 0, 1, LINK_MOVE, NULL));
	pLinks[0].moveType[0] = LINK_JUMP;
	assert(AI_TraversalAllowed(&player, 0, 1, LINK_JUMP, NULL));
	floor_present = true;
	pLinks[0].moveType[0] = LINK_MOVE;

	door.inuse = true;
	door.solid = SOLID_BSP;
	door.movetype = MOVETYPE_PUSH;
	door.classname = "func_door";
	obstacle = &door;
	assert(AI_TraversalAllowed(&player, 0, 1, LINK_MOVE, NULL));
	door.targetname = "locked";
	assert(!AI_TraversalAllowed(&player, 0, 1, LINK_MOVE, &blocked));
	assert(blocked == &door);
	obstacle = NULL;

	trap.inuse = true;
	trap.classname = "trigger_hurt";
	trap.solid = SOLID_TRIGGER;
	hazard = &trap;
	assert(!AI_TraversalAllowed(&player, 0, 1, LINK_MOVE, &blocked));
	assert(blocked == &trap);
	player.client = &client;
	trap.spawnflags = SPAWNFLAG_HURT_NO_PLAYERS;
	assert(AI_TraversalAllowed(&player, 0, 1, LINK_MOVE, NULL));
	trap.spawnflags = 0;
	trap.solid = SOLID_NOT;
	assert(AI_TraversalAllowed(&player, 0, 1, LINK_MOVE, NULL));
	contents = CONTENTS_LAVA;
	assert(!AI_TraversalAllowed(&player, 0, 1, LINK_MOVE, NULL));
	contents = 0;

	nodes[1].flags = NODEFLAGS_PLATFORM;
	nav.num_ents = 1;
	nav.ents[0].node = 1;
	nav.ents[0].ent = &platform;
	assert(AI_GetTraversal(0, 1, &traversal) && traversal.mover == &platform);

	memset(pLinks, 0, sizeof(link_storage));
	memset(nodes, 0, sizeof(node_storage));
	nav.num_nodes = 4;
	nodes[1].origin[0] = 100;
	nodes[2].origin[1] = 100;
	nodes[3].origin[0] = 200;
	AddEdge(0, 1);
	AddEdge(0, 2);
	AddEdge(1, 3);
	AddEdge(2, 3);
	obstacle = &door;
	block_first_edge_only = true;
	assert(AStar_GetPathFiltered(0, 3, LINK_MOVE, &path, AI_FilterTraversal, &player));
	assert(path.numNodes == 1 && path.nodes[1] == 2);
	obstacle = NULL;
	assert(AStar_GetPathFiltered(0, 3, LINK_MOVE, &path, AI_FilterTraversal, &player));
	assert(path.numNodes == 1 && path.nodes[1] == 1);

	player.ai = &ai;
	ai.pers.moveTypesMask = LINK_MOVE;
	ai.goal_node = 3;
	ai.current_node = 0;
	ai.next_node = 1;
	ai.path = path;
	obstacle = &door;
	assert(AI_FollowPath(&player));
	assert(ai.goal_node == 3 && ai.next_node == 2);
	AStar_FreePath(&ai.path);
	AStar_FreeWorkspace();
	puts("traversal tests passed");
	return 0;
}
