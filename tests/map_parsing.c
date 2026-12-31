/* cc -std=gnu11 -DYQ2OSTYPE='"Linux"' -DYQ2ARCH='"x86_64"'
 * -ffunction-sections -fdata-sections tests/map_parsing.c
 * -Wl,--gc-sections -lm -o build/map-parsing-tests && build/map-parsing-tests */
#include <assert.h>
#include <setjmp.h>
#include <stddef.h>

#include "../src/common/maps.c"

static jmp_buf error_jump;

void
Com_Error(int code, const char *fmt, ...)
{
	longjmp(error_jump, 1);
}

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

static void
check_q1_textures(void)
{
	struct {
		int count;
		int offset;
		dq1miptex_t texture;
		dq1texinfo_t texinfo;
	} input = {0};
	struct {
		dheader_t header;
		xtexinfo_t texinfo;
	} output = {0};
	lump_t lumps[HEADER_Q1LUMPS] = {{0}};

	input.count = 1;
	input.offset = offsetof(typeof(input), texture);
	memcpy(input.texture.name, "skytest", 8);
	lumps[LUMP_BSP29_MIPTEX].filelen = offsetof(typeof(input), texinfo);
	lumps[LUMP_BSP29_TEXINFO].fileofs = offsetof(typeof(input), texinfo);
	lumps[LUMP_BSP29_TEXINFO].filelen = sizeof(input.texinfo);
	output.header.lumps[LUMP_TEXINFO].fileofs = offsetof(typeof(output), texinfo);

	Mod_Load2QBSP_IBSP29_TEXINFO((byte *)&output, &output.header,
		(const byte *)&input, lumps, sizeof(input.texinfo), map_quake1,
		LUMP_TEXINFO, LUMP_BSP29_TEXINFO);
	assert(output.texinfo.flags == SURF_SKY);

	input.texinfo.texture_id = -1;
	if (!setjmp(error_jump))
	{
		Mod_Load2QBSP_IBSP29_TEXINFO((byte *)&output, &output.header,
			(const byte *)&input, lumps, sizeof(input.texinfo), map_quake1,
			LUMP_TEXINFO, LUMP_BSP29_TEXINFO);
		assert(0);
	}
	input.texinfo.texture_id = 0;
	input.offset = lumps[LUMP_BSP29_MIPTEX].filelen - 1;
	if (!setjmp(error_jump))
	{
		Mod_Load2QBSP_IBSP29_TEXINFO((byte *)&output, &output.header,
			(const byte *)&input, lumps, sizeof(input.texinfo), map_quake1,
			LUMP_TEXINFO, LUMP_BSP29_TEXINFO);
		assert(0);
	}
	input.offset = -1;
	Mod_Load2QBSP_IBSP29_TEXINFO((byte *)&output, &output.header,
		(const byte *)&input, lumps, sizeof(input.texinfo), map_quake1,
		LUMP_TEXINFO, LUMP_BSP29_TEXINFO);
	input.count = 100;
	if (!setjmp(error_jump))
	{
		Mod_Load2QBSP_IBSP29_TEXINFO((byte *)&output, &output.header,
			(const byte *)&input, lumps, sizeof(input.texinfo), map_quake1,
			LUMP_TEXINFO, LUMP_BSP29_TEXINFO);
		assert(0);
	}
}

static void
read_row(const byte *in, byte *out, size_t len)
{
	size_t i = 0;

	while (i < len)
	{
		byte value = *in++;
		if (value)
		{
			out[i++] = value;
		}
		else
		{
			size_t count = *in++;
			assert(count && count <= len - i);
			memset(out + i, 0, count);
			i += count;
		}
	}
}

static void
check_q3_visibility(void)
{
	struct {
		dq3leaf_t leafs[10];
		int dimensions[2];
		byte rows[20];
	} input = {0};
	union {
		int alignment;
		byte bytes[512];
	} output = {0};
	lump_t lumps[HEADER_Q3LUMPS] = {{0}};
	int *vis = (int *)output.bytes;
	byte row[2];
	size_t size;
	int i;

	for (i = 0; i < 10; i++)
	{
		input.leafs[i].cluster = i;
	}
	input.dimensions[0] = 10;
	input.dimensions[1] = 2;
	input.rows[1] = 2;
	lumps[LUMP_BSP46_LEAFS].filelen = sizeof(input.leafs);
	lumps[LUMP_BSP46_VISIBILITY].fileofs = offsetof(typeof(input), dimensions);
	lumps[LUMP_BSP46_VISIBILITY].filelen = sizeof(input.dimensions) + sizeof(input.rows);

	size = Mod_Load2QBSP_IBSP46_Visibility("test", (const byte *)&input, lumps, NULL);
	assert(size < sizeof(output.bytes));
	assert(Mod_Load2QBSP_IBSP46_Visibility("test", (const byte *)&input, lumps,
		output.bytes) == size);
	assert(vis[0] == 10);
	read_row(output.bytes + vis[1 + 2 * 0 + DVIS_PVS], row, sizeof(row));
	assert(row[0] == 1 && row[1] == 2);
	read_row(output.bytes + vis[1 + 2 * 9 + DVIS_PVS], row, sizeof(row));
	assert(row[0] == 0 && row[1] == 2);
	read_row(output.bytes + vis[1 + 2 * 0 + DVIS_PHS], row, sizeof(row));
	assert(row[0] == 255 && row[1] == 255);

	lumps[LUMP_BSP46_VISIBILITY].filelen--;
	if (!setjmp(error_jump))
	{
		Mod_Load2QBSP_IBSP46_Visibility("test", (const byte *)&input, lumps, NULL);
		assert(0);
	}
	input.dimensions[0] = 0;
	input.dimensions[1] = 0;
	lumps[LUMP_BSP46_VISIBILITY].filelen = sizeof(input.dimensions);
	assert(Mod_Load2QBSP_IBSP46_Visibility("test", (const byte *)&input, lumps, NULL) == 0);
}

static void
check_q3_surface_indices(void)
{
	struct {
		dq3surface_t surface;
		int indexes[3];
		q3drawvert_t vertices[4];
	} input = {0};
	lump_t lumps[HEADER_Q3LUMPS] = {{0}};

	lumps[LUMP_BSP46_SURFACES].filelen = sizeof(input.surface);
	lumps[LUMP_BSP46_DRAWINDEXES].fileofs = offsetof(typeof(input), indexes);
	lumps[LUMP_BSP46_DRAWINDEXES].filelen = sizeof(input.indexes);
	lumps[LUMP_BSP46_DRAWVERTS].fileofs = offsetof(typeof(input), vertices);
	lumps[LUMP_BSP46_DRAWVERTS].filelen = sizeof(input.vertices);
	input.surface.type = 3;
	input.surface.numverts = 3;
	input.surface.numindexes = 3;
	input.indexes[0] = 0;
	input.indexes[1] = 1;
	input.indexes[2] = 2;
	Mod_Load2QBSP_IBSP46_ValidateSurfaces("test", (const byte *)&input, lumps);

	input.indexes[2] = 3;
	if (!setjmp(error_jump))
	{
		Mod_Load2QBSP_IBSP46_ValidateSurfaces("test", (const byte *)&input, lumps);
		assert(0);
	}
	input.surface.type = 2;
	input.surface.patch_width = 131;
	input.surface.patch_height = 3;
	if (!setjmp(error_jump))
	{
		Mod_Load2QBSP_IBSP46_ValidateSurfaces("test", (const byte *)&input, lumps);
		assert(0);
	}
}

int
main(int argc, char **argv)
{
	int arg;

	check_q1_textures();
	check_q3_visibility();
	check_q3_surface_indices();
	for (arg = 1; arg < argc; arg++)
	{
		FILE *file;
		byte *input, *output, *row;
		lump_t lumps[HEADER_Q3LUMPS];
		int *dimensions, *vis, clusters, stride, i;
		long length;
		size_t size, rowbytes, j;

		file = fopen(argv[arg], "rb");
		assert(file);
		assert(!fseek(file, 0, SEEK_END));
		length = ftell(file);
		assert(length > (long)(8 + sizeof(lumps)));
		rewind(file);
		input = malloc(length);
		assert(input && fread(input, 1, length, file) == (size_t)length);
		fclose(file);
		memcpy(lumps, input + 8, sizeof(lumps));
		for (i = 0; i < HEADER_Q3LUMPS; i++)
		{
			assert((size_t)lumps[i].fileofs <= (size_t)length);
			assert((size_t)lumps[i].filelen <= (size_t)length - lumps[i].fileofs);
		}
		dimensions = (int *)(input + lumps[LUMP_BSP46_VISIBILITY].fileofs);
		clusters = dimensions[0];
		stride = dimensions[1];
		assert(clusters > 0 && stride > 0);
		rowbytes = ((size_t)clusters + 7) / 8;
		size = Mod_Load2QBSP_IBSP46_Visibility(argv[arg], input, lumps, NULL);
		output = malloc(size);
		row = malloc(rowbytes);
		assert(output && row);
		assert(Mod_Load2QBSP_IBSP46_Visibility(argv[arg], input, lumps, output) == size);
		vis = (int *)output;
		assert(vis[0] == clusters);
		for (i = 0; i < clusters; i++)
		{
			const byte *source = (const byte *)(dimensions + 2) + (size_t)i * stride;

			read_row(output + vis[1 + 2 * i + DVIS_PVS], row, rowbytes);
			for (j = 0; j < rowbytes; j++)
			{
				byte expected = source[j];

				if (j == (size_t)i / 8)
				{
					expected |= 1u << (i & 7);
				}
				assert(row[j] == expected);
			}
		}
		free(row);
		free(output);
		free(input);
	}
	return 0;
}
