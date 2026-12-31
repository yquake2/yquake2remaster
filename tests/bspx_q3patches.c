/* cc -std=gnu11 -DYQ2OSTYPE='"Linux"' -DYQ2ARCH='"x86_64"'
 * -ffunction-sections -fdata-sections tests/bspx_q3patches.c
 * -Wl,--gc-sections -lm -o build/bspx-q3patches-tests && build/bspx-q3patches-tests */
#include <assert.h>
#include <stddef.h>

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
		bspx_q3patch_header_t header;
		bspx_q3patch_t records[2];
		q3drawvert_t controls[18];
	} lump = {0};
	size_t cells = 99;
	int i;

	lump.header.version = BSPX_Q3PATCH_VERSION;
	lump.header.numpatches = 2;
	lump.header.flags = BSPX_Q3PATCH_DEFERRED;
	for (i = 0; i < 2; i++)
	{
		lump.records[i].firstface = i * 2;
		lump.records[i].numfaces = 1;
		lump.records[i].control_offset = offsetof(typeof(lump), controls) +
			i * 9 * sizeof(q3drawvert_t);
		lump.records[i].surface.type = 2;
		lump.records[i].surface.patch_width = 3;
		lump.records[i].surface.patch_height = 3;
		lump.records[i].surface.numverts = 9;
		lump.records[i].surface.lightmapnum = -1;
	}
	assert(Mod_ValidateBSPXQ3Patches((byte *)&lump, sizeof(lump), 3, &cells));
	assert(cells == 2);
	lump.records[0].surface.lightmapnum = -3;
	assert(Mod_ValidateBSPXQ3Patches((byte *)&lump, sizeof(lump), 3, &cells));

	lump.header.flags = 0;
	lump.records[0].numfaces = 32;
	lump.records[1].firstface = 32;
	lump.records[1].numfaces = 32;
	assert(Mod_ValidateBSPXQ3Patches((byte *)&lump, sizeof(lump), 64, &cells));
	assert(cells == 2);
	lump.records[1].numfaces = 31;
	assert(!Mod_ValidateBSPXQ3Patches((byte *)&lump, sizeof(lump), 64, &cells));
	lump.records[0].numfaces = 1;
	lump.records[1].firstface = 2;
	lump.records[1].numfaces = 1;
	lump.header.flags = BSPX_Q3PATCH_DEFERRED;

	assert(!Mod_ValidateBSPXQ3Patches((byte *)&lump, sizeof(lump) - 1, 3, &cells));
	assert(cells == 2);
	lump.header.flags = 2;
	assert(!Mod_ValidateBSPXQ3Patches((byte *)&lump, sizeof(lump), 3, &cells));
	lump.header.flags = BSPX_Q3PATCH_DEFERRED;
	lump.header.numpatches = -1;
	assert(!Mod_ValidateBSPXQ3Patches((byte *)&lump, sizeof(lump), 3, &cells));
	lump.header.numpatches = 2;
	lump.records[1].firstface = 0;
	assert(!Mod_ValidateBSPXQ3Patches((byte *)&lump, sizeof(lump), 3, &cells));
	lump.records[1].firstface = 2;
	lump.records[0].control_offset++;
	assert(!Mod_ValidateBSPXQ3Patches((byte *)&lump, sizeof(lump), 3, &cells));
	lump.records[0].control_offset--;
	lump.records[0].surface.patch_width = 4;
	assert(!Mod_ValidateBSPXQ3Patches((byte *)&lump, sizeof(lump), 3, &cells));
	lump.records[0].surface.patch_width = 3;
	lump.controls[17].lightmap[0] = NAN;
	assert(!Mod_ValidateBSPXQ3Patches((byte *)&lump, sizeof(lump), 3, &cells));
	lump.controls[17].lightmap[0] = 0;
	assert(!Mod_ValidateBSPXQ3Patches((byte *)&lump, sizeof(lump), 2, &cells));
	return 0;
}
