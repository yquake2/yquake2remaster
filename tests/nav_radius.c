/* cc -std=gnu11 -ffunction-sections -fdata-sections tests/nav_radius.c
 * -Wl,--gc-sections -lm -o build/nav-radius-tests && build/nav-radius-tests */
#include <assert.h>
#include <math.h>
#include <stdio.h>

#include "../src/game/bot/ai_links.c"

ai_navigation_t nav;
static nav_node_t node_storage[2];
nav_node_t *nodes = node_storage;

vec_t
VectorLengthSquared(vec3_t v)
{
	return v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
}

int
main(void)
{
	vec3_t origin = {0, 0, 0};

	nav.num_nodes = 2;
	nodes[1].origin[0] = 10;
	assert(AI_findNodeInRadius(-1, origin, 20, false) == 0);
	assert(AI_findNodeInRadius(0, origin, 20, false) == 1);
	assert(AI_findNodeInRadius(1, origin, 20, false) == INVALID);
	assert(AI_findNodeInRadius(-2, origin, 20, false) == INVALID);
	puts("navigation radius tests passed");
	return 0;
}
