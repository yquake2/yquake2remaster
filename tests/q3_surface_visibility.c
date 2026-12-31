/* cc -std=gnu11 -DYQ2OSTYPE='"Linux"' -DYQ2ARCH='"x86_64"'
 * -ffunction-sections -fdata-sections tests/q3_surface_visibility.c
 * -Wl,--gc-sections -lm -o /tmp/q3-surface-visibility-tests && /tmp/q3-surface-visibility-tests */
#include <assert.h>

#include "../src/client/refresh/files/surf.c"

cvar_t *r_cull;
refdef_t r_newrefdef;
int r_framecount;

int
BoxOnPlaneSide(const vec3_t mins, const vec3_t maxs, const cplane_t *plane)
{
	return 1;
}

void
Com_Error(int code, const char *fmt, ...)
{
	abort();
}

void
Com_Printf(const char *fmt, ...)
{
}

static msurface_t *faces;
static int draws[2];

static void
record_face(entity_t *entity, msurface_t *surface, int clipflags)
{
	int index = surface - faces;
	assert(index >= 0 && index < 2);
	draws[index]++;
}

int
main(void)
{
	cvar_t cull = {0};
	cplane_t plane = {0};
	mnode_t root = {0};
	mleaf_t leaves[2] = {{0}};
	msurface_t surfaces[2] = {{0}};
	msurface_t *marks[2] = {&surfaces[0], &surfaces[1]};
	model_t model = {0}, world = {0};
	entity_t entity = {0};
	int i;

	r_cull = &cull;
	r_visframecount = 1;
	r_framecount = 1;
	plane.type = PLANE_X;
	root.contents = CONTENTS_NODE;
	root.visframe = r_visframecount;
	root.plane = &plane;
	root.numsurfaces = 2;
	for (i = 0; i < 2; i++)
	{
		leaves[i].visframe = r_visframecount;
		leaves[i].firstmarksurface = &marks[i];
		leaves[i].nummarksurfaces = 1;
		root.children[i] = (mnode_t *)&leaves[i];
	}
	model.nodes = &root;
	model.surfaces = surfaces;
	model.numsurfaces = 2;
	model.submodels = &world;
	model.numsubmodels = 1;
	world.nummodelsurfaces = 2;
	entity.model = &model;
	entity.origin[0] = 1;
	faces = surfaces;

	model.q3_surface_visibility = true;
	R_RecursiveWorldNode(&entity, &root, 0, record_face);
	assert(draws[0] == 1 && draws[1] == 1);

	draws[0] = draws[1] = 0;
	r_framecount++;
	model.q3_surface_visibility = false;
	R_RecursiveWorldNode(&entity, &root, 0, record_face);
	assert(draws[0] == 1 && draws[1] == 0);
	return 0;
}
