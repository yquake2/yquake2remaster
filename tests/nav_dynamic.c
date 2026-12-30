/* cc -std=gnu11 -ffunction-sections -fdata-sections tests/nav_dynamic.c
 * -Wl,--gc-sections -lm -o build/nav-dynamic-tests && build/nav-dynamic-tests */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../src/game/bot/ai_nodes.c"

game_import_t gi;
static char directory[] = "/tmp/yq2-nav-XXXXXX";

static void *TagMalloc(int size, int tag) { (void)tag; return calloc(1, size); }
static void TagFree(void *p) { free(p); }
static const char *Gamedir(void) { return directory; }
void Com_Printf(const char *format, ...) { (void)format; }

void
Com_sprintf(char *dest, int size, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	vsnprintf(dest, size, format, args);
	va_end(args);
}

int
main(void)
{
	char subdir[256], filename[256];
	int count = 3001, version = NAV_FILE_VERSION, i;
	nav_node_t node = {0};
	nav_plink_t links = {0};
	FILE *file;

	assert(mkdtemp(directory));
	snprintf(subdir, sizeof(subdir), "%s/navigation", directory);
	assert(mkdir(subdir, 0700) == 0);
	snprintf(filename, sizeof(filename), "%s/base1.nav", subdir);
	file = fopen(filename, "wb");
	assert(file);
	assert(fwrite(&version, sizeof(version), 1, file) == 1);
	assert(fwrite(&count, sizeof(count), 1, file) == 1);
	for (i = 0; i < count; i++)
	{
		node.origin[0] = i;
		assert(fwrite(&node, sizeof(node), 1, file) == 1);
	}
	for (i = 0; i < count; i++)
	{
		links.numLinks = i < count - 1;
		links.nodes[0] = i + 1;
		links.dist[0] = 1;
		links.moveType[0] = LINK_MOVE;
		assert(fwrite(&links, sizeof(links), 1, file) == 1);
	}
	assert(fclose(file) == 0);
	gi.TagMalloc = TagMalloc;
	gi.TagFree = TagFree;
	gi.Gamedir = Gamedir;
	assert(AI_LoadPLKFile("base1"));
	assert(nav.num_nodes == 3001 && nodes[3000].origin[0] == 3000);
	assert(pLinks[2999].nodes[0] == 3000);
	AI_ReserveNodes(5000);
	assert(nav.node_capacity >= 8001 && nodes[3000].origin[0] == 3000);
	assert(pLinks[2999].nodes[0] == 3000);
	AI_ReserveItems(1);
	AI_ReserveEntities(1);
	nav.items[0].node = 1;
	nav.ents[0].node = 2;
	nav.num_items = 1;
	nav.num_ents = 1;
	AI_ReserveItems(MAX_EDICTS + 1);
	AI_ReserveEntities(MAX_EDICTS + 1);
	assert(nav.item_capacity > MAX_EDICTS && nav.ent_capacity > MAX_EDICTS);
	assert(nav.items[0].node == 1 && nav.ents[0].node == 2);
	nav.items[MAX_EDICTS].node = 3000;
	nav.ents[MAX_EDICTS].node = 2999;
	AI_CleanNodesAndLinks();
	assert(nodes == NULL && pLinks == NULL && nav.node_capacity == 0);
	assert(nav.items == NULL && nav.ents == NULL);
	assert(nav.item_capacity == 0 && nav.ent_capacity == 0);

	file = fopen(filename, "wb");
	assert(file);
	assert(fwrite(&version, sizeof(version), 1, file) == 1);
	assert(fwrite(&count, sizeof(count), 1, file) == 1);
	assert(fclose(file) == 0);
	assert(!AI_LoadPLKFile("base1"));
	assert(nav.num_nodes == 0 && nodes == NULL);

	file = fopen(filename, "wb");
	assert(file);
	count = 1;
	links.numLinks = NODES_MAX_PLINKS + 1;
	assert(fwrite(&version, sizeof(version), 1, file) == 1);
	assert(fwrite(&count, sizeof(count), 1, file) == 1);
	assert(fwrite(&node, sizeof(node), 1, file) == 1);
	assert(fwrite(&links, sizeof(links), 1, file) == 1);
	assert(fclose(file) == 0);
	assert(!AI_LoadPLKFile("base1"));
	assert(nav.num_nodes == 0 && nodes == NULL && pLinks == NULL);
	assert(remove(filename) == 0);
	assert(rmdir(subdir) == 0);
	assert(rmdir(directory) == 0);
	puts("dynamic navigation tests passed");
	return 0;
}
