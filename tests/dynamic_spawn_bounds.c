/* cc -std=gnu11 -ffunction-sections -fdata-sections tests/dynamic_spawn_bounds.c
 * -Wl,--gc-sections -lm -o build/dynamic-spawn-bounds-tests && build/dynamic-spawn-bounds-tests */
#include <assert.h>
#include <strings.h>

#include "../src/game/g_spawn.c"

int Q_stricmp(const char *a, const char *b) { return strcasecmp(a, b); }

int
main(void)
{
	dynamicentity_t entries[2] = {0};
	vec3_t mins, maxs;

	assert(!DynamicSpawnGetBounds("monster_a", mins, maxs));
	dynamicentities = entries;
	ndynamicentities = 2;
	strcpy(entries[0].classname, "monster_a");
	strcpy(entries[1].classname, "monster_b");
	VectorSet(entries[0].mins, -16, -24, -32);
	VectorSet(entries[0].maxs, 16, 24, 32);
	assert(DynamicSpawnGetBounds("MONSTER_A", mins, maxs));
	assert(mins[0] == -16 && mins[1] == -24 && mins[2] == -32);
	assert(maxs[0] == 16 && maxs[1] == 24 && maxs[2] == 32);
	assert(!DynamicSpawnGetBounds("monster_missing", mins, maxs));
	assert(!DynamicSpawnGetBounds("monster_b", mins, maxs));
	entries[0].maxs[0] = NAN;
	assert(!DynamicSpawnGetBounds("monster_a", mins, maxs));
	return 0;
}
