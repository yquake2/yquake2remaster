/* On Linux: cc -std=gnu11 -ffunction-sections -fdata-sections tests/navigation.c
 * -Wl,--gc-sections -lm -o build/navigation-tests && build/navigation-tests */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/game/bot/ai_dropnodes.c"

level_locals_t level;
game_import_t gi;
ai_navigation_t nav;
#define TEST_NODE_CAPACITY 4096
static nav_node_t node_storage[TEST_NODE_CAPACITY];
static nav_plink_t link_storage[TEST_NODE_CAPACITY];
nav_node_t *nodes = node_storage;
nav_plink_t *pLinks = link_storage;
static cvar_t off;
cvar_t *deathmatch = &off;
cvar_t *bot_debugmonster = &off;
static edict_t world_entity;
edict_t *g_edicts = &world_entity;

vec_t
VectorLength(const vec3_t v)
{
	return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

vec_t
VectorLengthSquared(vec3_t v)
{
	return v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
}

const float *
tv(float x, float y, float z)
{
	static vec3_t vectors[8];
	static int index;
	float *v = vectors[index++ & 7];

	v[0] = x;
	v[1] = y;
	v[2] = z;
	return v;
}

qboolean AI_DropNodeOriginToFloor(vec3_t o, edict_t *e) { (void)o; (void)e; return true; }
void AI_ReserveNodes(int additional) { assert(nav.num_nodes + additional <= TEST_NODE_CAPACITY); }
int AI_FlagsForNode(vec3_t o, edict_t *e) { (void)o; (void)e; return 0; }
int AI_FindLinkType(int n1, int n2) { return n1 == n2 ? LINK_INVALID : LINK_MOVE; }

qboolean
AI_PlinkExists(int n1, int n2)
{
	int i;

	for (i = 0; i < pLinks[n1].numLinks; i++)
	{
		if (pLinks[n1].nodes[i] == n2)
		{
			return true;
		}
	}
	return false;
}

int AI_PlinkMoveType(int n1, int n2) { (void)n1; (void)n2; return LINK_MOVE; }
char *AI_LinkString(int type) { (void)type; return "test"; }

qboolean
AI_AddLink(int n1, int n2, int type)
{
	if (type == LINK_INVALID)
	{
		return false;
	}
	pLinks[n1].nodes[pLinks[n1].numLinks] = n2;
	pLinks[n1].moveType[pLinks[n1].numLinks] = type;
	pLinks[n1].numLinks++;
	return true;
}

static trace_t
Trace(const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end,
	const edict_t *passent, int mask)
{
	trace_t trace = {0};

	(void)start; (void)mins; (void)maxs; (void)end; (void)passent; (void)mask;
	trace.fraction = 1;
	return trace;
}

void Com_Printf(const char *format, ...) { (void)format; }
/* only used with a graph which isn't loaded */
void AI_CleanNodesAndLinks(void) {}
void AI_InitNavigationData(void) {}
int AI_LinkCloseNodes(void) { return 0; }
int AI_LinkCloseNodes_JumpPass(int start) { (void)start; return 0; }
static const char *Gamedir(void) { return "build"; }
static void CreatePath(const char *path) { (void)path; }
static void *TagMalloc(int size, int tag) { (void)tag; return calloc(1, size); }
static void TagFree(void *p) { free(p); }
FILE *Q_fopen(const char *file, const char *mode) { (void)file; return fopen("build/navigation-test.nav", mode); }

void
Com_sprintf(char *dest, int size, const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	vsnprintf(dest, size, fmt, args);
	va_end(args);
}

static void
Walk(edict_t *monster, float x)
{
	monster->s.origin[0] = x;
	level.time += 1;
	AI_MonsterDropNodes(monster);
}

int
main(void)
{
	edict_t monster = {0}, player = {0};
	int version, count, i;
	nav_node_t node;
	nav_plink_t links;
	FILE *file;

	gi.trace = Trace;
	gi.Gamedir = Gamedir;
	gi.CreatePath = CreatePath;
	gi.TagMalloc = TagMalloc;
	gi.TagFree = TagFree;

	AI_UpdateNodeEdge(0, 1);
	AI_UpdateNodeEdge(0, 1);
	assert(pLinks[0].numLinks == 1 && pLinks[0].nodes[0] == 1);
	memset(pLinks, 0, sizeof(link_storage));

	monster.svflags = SVF_MONSTER;
	monster.health = 100;
	monster.movetype = MOVETYPE_STEP;
	monster.groundentity = g_edicts;
	monster.mins[2] = -24;
	monster.enemy = &player;

	/* an empty graph is left for the player to record */
	Walk(&monster, 0);
	assert(nav.num_nodes == 0);

	/* one saved node and one entity node */
	nav.loaded = true;
	nav.num_nodes = 2;
	nav.ent_nodes_start = 1;
	nav.ent_nodes_end = 2;
	nodes[1].origin[1] = 1000;
	AI_AddLink(0, 1, LINK_MOVE);

	Walk(&monster, 150);
	assert(nav.num_nodes == 3 && monster.last_node == 2);
	assert(pLinks[2].numLinks == 1 && pLinks[2].nodes[0] == 0);
	Walk(&monster, 200);
	assert(nav.num_nodes == 3);
	Walk(&monster, 300);
	assert(nav.num_nodes == 4 && monster.last_node == 3);

	monster.flags = FL_FLY;
	Walk(&monster, 600);
	monster.flags = 0;
	monster.enemy = NULL;
	Walk(&monster, 600);
	assert(nav.num_nodes == 4);

	/* the entity node is not saved and links are renumbered */
	AITools_SaveNodes();
	file = fopen("build/navigation-test.nav", "rb");
	assert(file);
	assert(fread(&version, sizeof(version), 1, file) == 1);
	assert(fread(&count, sizeof(count), 1, file) == 1 && count == 3);
	for (i = 0; i < count; i++)
	{
		assert(fread(&node, sizeof(node), 1, file) == 1);
	}
	assert(fread(&links, sizeof(links), 1, file) == 1);
	assert(links.numLinks == 1 && links.nodes[0] == 1);
	fclose(file);
	remove("build/navigation-test.nav");

	memset(nodes, 0, sizeof(node_storage));
	memset(pLinks, 0, sizeof(link_storage));
	nav.num_nodes = 3001;
	nav.ent_nodes_start = nav.ent_nodes_end = 0;
	nodes[3000].origin[0] = 3000;
	AI_AddLink(0, 3000, LINK_MOVE);
	AITools_SaveNodes();
	file = fopen("build/navigation-test.nav", "rb");
	assert(file);
	assert(fread(&version, sizeof(version), 1, file) == 1);
	assert(fread(&count, sizeof(count), 1, file) == 1 && count == 3001);
	for (i = 0; i < count; i++)
	{
		assert(fread(&node, sizeof(node), 1, file) == 1);
	}
	assert(node.origin[0] == 3000);
	assert(fread(&links, sizeof(links), 1, file) == 1);
	assert(links.numLinks == 1 && links.nodes[0] == 3000);
	fclose(file);
	remove("build/navigation-test.nav");

	nav.num_nodes = 0;
	assert(AI_SavePLKFile("base1"));
	file = fopen("build/navigation-test.nav", "rb");
	assert(file);
	assert(fread(&version, sizeof(version), 1, file) == 1);
	assert(fread(&count, sizeof(count), 1, file) == 1 && count == 0);
	fclose(file);
	remove("build/navigation-test.nav");

	puts("navigation tests passed");
	return 0;
}
