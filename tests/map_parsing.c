/* cc -std=gnu11 -DYQ2OSTYPE='"Linux"' -DYQ2ARCH='"x86_64"'
 * -ffunction-sections -fdata-sections tests/map_parsing.c src/client/refresh/files/maps.c
 * -Wl,--gc-sections -lm -o build/map-parsing-tests && build/map-parsing-tests */
#include <assert.h>
#include <setjmp.h>
#include <stddef.h>

#include "../src/common/maps.c"

extern qboolean Mod_ValidateBSPXQ3Patches(const byte *data, size_t size,
	int numsurfaces, size_t *numcells);

static jmp_buf error_jump;

void
Com_Error(int code, const char *fmt, ...)
{
	longjmp(error_jump, 1);
}

void
Com_Printf(const char *fmt, ...)
{
}

void
Com_DPrintf(const char *fmt, ...)
{
}

short
LittleShort(short value)
{
	return value;
}

int
LittleLong(int value)
{
	return value;
}

int
FS_LoadFile(const char *path, void **buffer)
{
	*buffer = NULL;
	return -1;
}

void
FS_FreeFile(void *buffer)
{
	free(buffer);
}

int
Q_strlcpy(char *dst, const char *src, size_t size)
{
	size_t len = strlen(src);
	if (size)
	{
		size_t copy = len < size - 1 ? len : size - 1;
		memcpy(dst, src, copy);
		dst[copy] = 0;
	}
	return (int)len;
}

void
Q_replacebackslash(char *str)
{
	while (*str)
	{
		if (*str == '\\')
		{
			*str = '/';
		}
		str++;
	}
}

void
CrossProduct(const vec3_t a, const vec3_t b, vec3_t out)
{
	out[0] = a[1] * b[2] - a[2] * b[1];
	out[1] = a[2] * b[0] - a[0] * b[2];
	out[2] = a[0] * b[1] - a[1] * b[0];
}

vec_t
VectorNormalize(vec3_t v)
{
	float length = sqrtf(DotProduct(v, v));
	if (length)
	{
		v[0] /= length;
		v[1] /= length;
		v[2] /= length;
	}
	return length;
}

float
LittleFloat(float value)
{
	return value;
}

static void
check_high_flag_bit(void)
{
	int convert[32] = {0};

	convert[0] = 1;
	convert[31] = 2;
	assert(Mod_LoadConvertFlags(INT_MIN | 1, convert) == 3);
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

static void
check_q3_patch_bspx(void)
{
	struct {
		dq3surface_t surfaces[2];
		q3drawvert_t verts[12];
		bspx_header_t header;
		bspx_lump_t entry;
		byte data[3];
	} input = {0};
	lump_t lumps[HEADER_Q3LUMPS] = {{0}};
	byte output[1024] = {0};
	bspx_header_t *header = (bspx_header_t *)(output + 16);
	bspx_lump_t *entries = (bspx_lump_t *)(header + 1);
	bspx_q3patch_header_t *patchheader;
	bspx_q3patch_t *record;
	size_t size;

	lumps[LUMP_BSP46_SURFACES].fileofs = offsetof(typeof(input), surfaces);
	lumps[LUMP_BSP46_SURFACES].filelen = sizeof(input.surfaces);
	lumps[LUMP_BSP46_DRAWVERTS].fileofs = offsetof(typeof(input), verts);
	lumps[LUMP_BSP46_DRAWVERTS].filelen = sizeof(input.verts);
	input.surfaces[0].type = 1;
	input.surfaces[0].numverts = 3;
	input.surfaces[1].type = 2;
	input.surfaces[1].firstvert = 3;
	input.surfaces[1].numverts = 9;
	input.surfaces[1].patch_width = 3;
	input.surfaces[1].patch_height = 3;
	input.verts[3].xyz[1] = 42.0f;
	input.verts[11].lightmap[0] = 0.75f;
	input.header.ident = BSPXHEADER;
	input.header.numlumps = 1;
	memcpy(input.entry.lumpname, "OTHER", sizeof("OTHER"));
	input.entry.fileofs = offsetof(typeof(input), data);
	input.entry.filelen = sizeof(input.data);
	memcpy(input.data, "abc", sizeof(input.data));

	Mod_Load2QBSP_IBSP46_ValidateSurfaces("test", (const byte *)&input, lumps);
	size = Mod_Load2QBSP_IBSP46_PatchBSPX("test", (const byte *)&input,
		sizeof(input), lumps, offsetof(typeof(input), header), NULL, 0, false);
	assert(size < sizeof(output) - 16);
	assert(Mod_Load2QBSP_IBSP46_PatchBSPX("test", (const byte *)&input,
		sizeof(input), lumps, offsetof(typeof(input), header), output, 16, false) == size);
	assert(header->ident == BSPXHEADER && header->numlumps == 2);
	assert(!memcmp(output + entries[0].fileofs, "abc", 3));
	assert(!strcmp(entries[1].lumpname, BSPX_Q3PATCH_NAME));
	patchheader = (bspx_q3patch_header_t *)(output + entries[1].fileofs);
	record = (bspx_q3patch_t *)(patchheader + 1);
	assert(patchheader->version == BSPX_Q3PATCH_VERSION && patchheader->numpatches == 1);
	assert(record->firstface == 1 && record->numfaces == 32);
	assert(record->surface.patch_width == 3 && record->surface.patch_height == 3);
	assert(!memcmp((byte *)patchheader + record->control_offset, input.verts + 3,
		9 * sizeof(q3drawvert_t)));

	input.entry.fileofs = sizeof(input);
	if (!setjmp(error_jump))
	{
		Mod_Load2QBSP_IBSP46_PatchBSPX("test", (const byte *)&input,
			sizeof(input), lumps, offsetof(typeof(input), header), NULL, 0, false);
		assert(0);
	}
	input.entry.fileofs = offsetof(typeof(input), data);
	memset(input.entry.lumpname, 0, sizeof(input.entry.lumpname));
	memcpy(input.entry.lumpname, BSPX_Q3PATCH_NAME, sizeof(BSPX_Q3PATCH_NAME));
	if (!setjmp(error_jump))
	{
		Mod_Load2QBSP_IBSP46_PatchBSPX("test", (const byte *)&input,
			sizeof(input), lumps, offsetof(typeof(input), header), NULL, 0, false);
		assert(0);
	}
}

static void
check_q3_conversion(const char *name, byte *input, size_t length,
	const lump_t *lumps, qboolean existing_bspx, qboolean defer_patches)
{
	maptype_t maptype = map_quake2;
	dheader_t *converted;
	bspx_header_t *header;
	bspx_lump_t *entries;
	bspx_q3patch_header_t *patchheader;
	bspx_q3patch_t *records;
	const dq3surface_t *surfaces = (const dq3surface_t *)(input +
		lumps[LUMP_BSP46_SURFACES].fileofs);
	const q3drawvert_t *verts = (const q3drawvert_t *)(input +
		lumps[LUMP_BSP46_DRAWVERTS].fileofs);
	size_t surface_count = lumps[LUMP_BSP46_SURFACES].filelen / sizeof(*surfaces);
	size_t *firstfaces = calloc(surface_count, sizeof(*firstfaces));
	size_t *facecounts = calloc(surface_count, sizeof(*facecounts));
	size_t converted_size, xofs = 0, n, face = 0, patch = 0;
	int i;

	assert(firstfaces && facecounts);
	converted = (dheader_t *)Mod_Load2QBSP(name, input, length,
		&converted_size, &maptype, defer_patches);
	assert(converted && maptype == map_quake3);
	for (i = 0; i < HEADER_LUMPS; i++)
	{
		size_t end = converted->lumps[i].fileofs + converted->lumps[i].filelen;
		if (converted->lumps[i].filelen)
		{
			assert(!(converted->lumps[i].fileofs & 3));
		}
		if (end > xofs)
		{
			xofs = end;
		}
	}
	xofs = (xofs + 3) & ~(size_t)3;
	assert(xofs + sizeof(*header) + sizeof(*entries) <= converted_size);
	header = (bspx_header_t *)((byte *)converted + xofs);
	entries = (bspx_lump_t *)(header + 1);
	assert(header->ident == BSPXHEADER && header->numlumps == 1 + existing_bspx);
	if (existing_bspx)
	{
		assert(!strcmp(entries[0].lumpname, "TEST_DATA"));
		assert(entries[0].filelen == 3);
		assert(!memcmp((byte *)converted + entries[0].fileofs,
			input + lumps[LUMP_BSP46_ENTITIES].fileofs, 3));
	}
	entries += existing_bspx;
	assert(!strcmp(entries->lumpname, BSPX_Q3PATCH_NAME));
	assert((size_t)entries->fileofs + entries->filelen <= converted_size);
	patchheader = (bspx_q3patch_header_t *)((byte *)converted + entries->fileofs);
	assert(patchheader->version == BSPX_Q3PATCH_VERSION);
	assert(patchheader->numpatches > 0);
	assert(patchheader->flags == (defer_patches ? BSPX_Q3PATCH_DEFERRED : 0));
	records = (bspx_q3patch_t *)(patchheader + 1);
	for (n = 0; n < surface_count; n++)
	{
		size_t numfaces = 0;

		if (surfaces[n].type == 2)
		{
			size_t bytes = surfaces[n].patch_width * surfaces[n].patch_height *
				sizeof(*verts);
			size_t cells = ((surfaces[n].patch_width - 1) / 2) *
				((surfaces[n].patch_height - 1) / 2);
			numfaces = cells * (defer_patches ? 1 : 32);
			assert(patch < (size_t)patchheader->numpatches);
			assert(records[patch].firstface == face);
			assert(records[patch].numfaces == numfaces);
			assert(!memcmp(&records[patch].surface, &surfaces[n], sizeof(*surfaces)));
			assert((size_t)records[patch].control_offset + bytes <= (size_t)entries->filelen);
			assert(!memcmp((byte *)patchheader + records[patch].control_offset,
				verts + surfaces[n].firstvert, bytes));
			patch++;
		}
		else if (surfaces[n].type == 1 || surfaces[n].type == 3)
		{
			numfaces = surfaces[n].numindexes >= 3 ? surfaces[n].numindexes / 3 :
				(surfaces[n].numverts >= 3 ? surfaces[n].numverts - 2 : 0);
		}
		firstfaces[n] = face;
		facecounts[n] = numfaces;
		face += numfaces;
	}
	assert(patch == (size_t)patchheader->numpatches);
	assert(converted->lumps[LUMP_FACES].filelen == face * sizeof(dqface_t));
	{
		size_t cells;

		assert(Mod_ValidateBSPXQ3Patches((byte *)patchheader, entries->filelen,
			(int)face, &cells));
		assert(cells > 0);
		if (defer_patches)
		{
			assert(converted->lumps[LUMP_VERTEXES].filelen ==
				lumps[LUMP_BSP46_DRAWVERTS].filelen / sizeof(q3drawvert_t) * sizeof(dvertex_t));
		}
	}
	{
		const dq3leaf_t *source_leafs = (const dq3leaf_t *)(input +
			lumps[LUMP_BSP46_LEAFS].fileofs);
		const int *source_refs = (const int *)(input +
			lumps[LUMP_BSP46_LEAFSURFACES].fileofs);
		const dqleaf_t *leafs = (const dqleaf_t *)((byte *)converted +
			converted->lumps[LUMP_LEAFS].fileofs);
		const int *refs = (const int *)((byte *)converted +
			converted->lumps[LUMP_LEAFFACES].fileofs);
		size_t leafcount = lumps[LUMP_BSP46_LEAFS].filelen / sizeof(*source_leafs);
		size_t refcount = converted->lumps[LUMP_LEAFFACES].filelen / sizeof(*refs);

		assert(converted->lumps[LUMP_LEAFS].filelen == leafcount * sizeof(*leafs));
		for (n = 0; n < leafcount; n++)
		{
			size_t j, pos = leafs[n].firstleafface;
			assert(pos <= refcount && leafs[n].numleaffaces <= refcount - pos);
			for (j = 0; j < source_leafs[n].numleaffaces; j++)
			{
				int surface = source_refs[source_leafs[n].firstleafface + j];
				size_t k;
				assert(surface >= 0 && (size_t)surface < surface_count);
				for (k = 0; k < facecounts[surface]; k++)
				{
					assert(pos < refcount);
					assert(refs[pos++] == firstfaces[surface] + k);
				}
			}
			assert(pos == leafs[n].firstleafface + leafs[n].numleaffaces);
		}
	}
	{
		const dq3model_t *source_models = (const dq3model_t *)(input +
			lumps[LUMP_BSP46_MODELS].fileofs);
		const dmodel_t *models = (const dmodel_t *)((byte *)converted +
			converted->lumps[LUMP_MODELS].fileofs);
		size_t modelcount = lumps[LUMP_BSP46_MODELS].filelen / sizeof(*source_models);

		assert(converted->lumps[LUMP_MODELS].filelen == modelcount * sizeof(*models));
		for (n = 0; n < modelcount; n++)
		{
			size_t first = source_models[n].firstface;
			size_t last = first + source_models[n].numfaces;
			size_t expected_first = first < surface_count ? firstfaces[first] : face;
			size_t expected_end = last < surface_count ? firstfaces[last] : face;

			assert(first <= last && last <= surface_count);
			assert(models[n].firstface == expected_first);
			assert(models[n].numfaces == expected_end - expected_first);
		}
	}
	free(firstfaces);
	free(facecounts);
	free(converted);
}

int
main(int argc, char **argv)
{
	int arg;

	check_high_flag_bit();
	check_q1_textures();
	check_q3_visibility();
	check_q3_surface_indices();
	check_q3_patch_bspx();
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
		Mod_Load2QBSP_IBSP46_ValidateSurfaces(argv[arg], input, lumps);
		{
			size_t bspx_size = Mod_Load2QBSP_IBSP46_PatchBSPX(argv[arg], input,
				length, lumps, length, NULL, 0, false);
			byte *bspx = malloc(bspx_size);
			bspx_header_t *header;
			bspx_lump_t *entry;
			bspx_q3patch_header_t *patchheader;

			assert(bspx_size && bspx);
			assert(Mod_Load2QBSP_IBSP46_PatchBSPX(argv[arg], input, length, lumps,
				length, bspx, 0, false) == bspx_size);
			header = (bspx_header_t *)bspx;
			entry = (bspx_lump_t *)(header + 1);
			patchheader = (bspx_q3patch_header_t *)(bspx + entry->fileofs);
			assert(header->numlumps == 1);
			assert(patchheader->numpatches > 0);
			free(bspx);
		}
		check_q3_conversion(argv[arg], input, length, lumps, false, false);
		check_q3_conversion(argv[arg], input, length, lumps, false, true);
		{
			size_t xofs = 0, extended_length;
			byte *extended;
			bspx_header_t *header;
			bspx_lump_t *entry;

			for (i = 0; i < HEADER_Q3LUMPS; i++)
			{
				size_t end = lumps[i].fileofs + lumps[i].filelen;
				if (end > xofs)
				{
					xofs = end;
				}
			}
			xofs = (xofs + 3) & ~(size_t)3;
			extended_length = xofs + sizeof(*header) + sizeof(*entry);
			extended = calloc(1, extended_length);
			assert(extended);
			memcpy(extended, input, (size_t)length < xofs ? (size_t)length : xofs);
			header = (bspx_header_t *)(extended + xofs);
			header->ident = BSPXHEADER;
			header->numlumps = 1;
			entry = (bspx_lump_t *)(header + 1);
			memcpy(entry->lumpname, "TEST_DATA", sizeof("TEST_DATA"));
			entry->fileofs = lumps[LUMP_BSP46_ENTITIES].fileofs;
			entry->filelen = 3;
			check_q3_conversion(argv[arg], extended, extended_length, lumps, true, false);
			check_q3_conversion(argv[arg], extended, extended_length, lumps, true, true);
			free(extended);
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
