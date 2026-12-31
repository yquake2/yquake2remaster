/* cc -std=gnu11 -DYQ2OSTYPE='"Linux"' -DYQ2ARCH='"x86_64"'
 * -ffunction-sections -fdata-sections tests/bspx_facenormals.c
 * -Wl,--gc-sections -lm -o build/bspx-facenormals-tests && build/bspx-facenormals-tests */
#include <assert.h>

#include "../src/client/refresh/files/maps.c"

int
LittleLong(int value)
{
	return value;
}

float
LittleFloat(float value)
{
	return value;
}

int
main(void)
{
	struct {
		int numvectors;
		float vectors[3][3];
		int indices[7][3];
	} lump = {
		3,
		{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
		{{0, 1, 2}, {1, 1, 2}, {2, 1, 2}, {2, 1, 0},
		 {2, 1, 0}, {2, 1, 0}, {2, 1, 0}}
	};
	model_t model = {0};
	msurface_t surfaces[2] = {{0}};
	mpoly_t polygons[2] = {{0}};

	model.surfaces = surfaces;
	model.numsurfaces = 2;
	surfaces[0].numedges = polygons[0].numverts = 3;
	surfaces[1].numedges = polygons[1].numverts = 4;
	surfaces[0].polys = &polygons[0];
	surfaces[1].polys = &polygons[1];
	surfaces[1].flags = SURF_DRAWTURB;
	polygons[1].verts[0].normal[0] = 7;

	assert(Mod_ApplyBSPXFaceNormals(&model, (const byte *)&lump, sizeof(lump)));
	assert(polygons[0].verts[0].normal[0] == 1);
	assert(polygons[0].verts[1].normal[1] == 1);
	assert(polygons[0].verts[2].normal[2] == 1);
	assert(polygons[1].verts[0].normal[0] == 7);

	polygons[0].verts[0].normal[0] = 9;
	lump.indices[6][1] = 3;
	assert(!Mod_ApplyBSPXFaceNormals(&model, (const byte *)&lump, sizeof(lump)));
	assert(polygons[0].verts[0].normal[0] == 9);
	lump.indices[6][1] = 1;
	assert(!Mod_ApplyBSPXFaceNormals(&model, (const byte *)&lump, sizeof(lump) - 1));
	lump.vectors[0][0] = 0;
	assert(!Mod_ApplyBSPXFaceNormals(&model, (const byte *)&lump, sizeof(lump)));
	lump.numvectors = -1;
	assert(!Mod_ApplyBSPXFaceNormals(&model, (const byte *)&lump, sizeof(lump)));
	return 0;
}
