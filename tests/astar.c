/* cc -std=gnu11 -ffunction-sections -fdata-sections tests/astar.c
 * -Wl,--gc-sections -lm -o build/astar-tests && build/astar-tests */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "../src/game/bot/astar.c"

game_import_t gi;
ai_navigation_t nav;
static nav_plink_t link_storage[3001];
static nav_node_t node_storage[3001];
nav_plink_t *pLinks = link_storage;
nav_node_t *nodes = node_storage;
static cvar_t debug;
cvar_t *bot_debugmonster = &debug;
void Com_Printf(const char *format, ...) { (void)format; }
static void *TagMalloc(int size, int tag) { (void)tag; return calloc(1, size); }
static void TagFree(void *p) { free(p); }

static void
AddEdge(int from, int to)
{
	int index = pLinks[from].numLinks++;
	pLinks[from].nodes[index] = to;
	pLinks[from].dist[index] = 10;
	pLinks[from].moveType[index] = LINK_MOVE;
}

static qboolean
Filter(int from, int to, int type, void *context)
{
	(void)from;
	(void)type;
	return to != *(int *)context;
}

int
main(void)
{
	astarpath_t path = {0};
	int blocked = 1;
	int i;

	gi.TagMalloc = TagMalloc;
	gi.TagFree = TagFree;
	nav.num_nodes = 4;
	nodes[1].origin[0] = 10;
	nodes[2].origin[1] = 10;
	nodes[3].origin[0] = 20;
	AddEdge(0, 1);
	AddEdge(0, 2);
	AddEdge(1, 3);
	AddEdge(2, 3);
	assert(AStar_GetPathFiltered(0, 3, LINK_MOVE, &path, Filter, &blocked));
	assert(path.numNodes == 1 && path.nodes[1] == 2 && path.nodes[0] == 3);
	assert(AStar_GetPath(0, 3, LINK_MOVE, &path));
	assert(path.numNodes == 1 && path.nodes[1] == 1);
	memset(pLinks, 0, sizeof(link_storage));
	nav.num_nodes = 3001;
	for (i = 0; i < nav.num_nodes - 1; i++)
	{
		nodes[i].origin[0] = i;
		AddEdge(i, i + 1);
	}
	nodes[3000].origin[0] = 3000;
	assert(AStar_GetPath(0, 3000, LINK_MOVE, &path));
	assert(path.numNodes == 2999 && path.nodes[0] == 3000 && path.nodes[2999] == 1);
	AStar_FreePath(&path);
	AStar_FreeWorkspace();
	assert(AStar_GetPath(0, 3, LINK_MOVE, &path));
	AStar_FreePath(&path);
	AStar_FreeWorkspace();
	puts("astar tests passed");
	return 0;
}
