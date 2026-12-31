/* cc -std=gnu11 -DYQ2OSTYPE='"Linux"' -DYQ2ARCH='"x86_64"'
 * -ffunction-sections -fdata-sections tests/bspx_brushlist.c
 * -Wl,--gc-sections -lm -o build/bspx-brushlist-tests && build/bspx-brushlist-tests */
#include <assert.h>
#include <setjmp.h>

#include "../src/common/collision.c"

static jmp_buf error_jump;

void
Com_Error(int code, const char *fmt, ...)
{
	longjmp(error_jump, 1);
}

void
Com_DPrintf(const char *fmt, ...)
{
}

void
Hunk_Free(void *base)
{
	free(base);
}

int
LittleLong(int value)
{
	return value;
}

short
LittleShort(short value)
{
	return value;
}

float
LittleFloat(float value)
{
	return value;
}

static void
write_int(byte *p, int value)
{
	memcpy(p, &value, 4);
}

static void
write_brush(byte *p, float x, short contents)
{
	float bounds[6] = {x, 0, 0, x + 10, 10, 10};
	short planes = 0;

	memcpy(p, bounds, sizeof(bounds));
	memcpy(p + 24, &contents, 2);
	memcpy(p + 26, &planes, 2);
}

static trace_t
trace_brushes(model_t *model, int root, float startx, float endx, int mask)
{
	vec3_t bounds_min = {Q_min(startx, endx), 5, 5};
	vec3_t bounds_max = {Q_max(startx, endx), 5, 5};

	cmod = model;
	memset(&trace_trace, 0, sizeof(trace_trace));
	trace_trace.fraction = 1;
	VectorClear(trace_mins);
	VectorClear(trace_maxs);
	VectorSet(trace_start, startx, 5, 5);
	VectorSet(trace_end, endx, 5, 5);
	trace_contents = mask;
	trace_ispoint = true;
	CM_BSPXTraceNode(root, bounds_min, bounds_max, false);
	return trace_trace;
}

int
main(int argc, char **argv)
{
	byte data[16 + 28 * 2 + 16 + 28] = {0};
	model_t model = {0};
	trace_t trace;
	int i;

	model.numcmodels = 2;
	model.map_cmodels[0].headnode = 0;
	model.map_cmodels[1].headnode = 1;
	write_int(data, 1);
	write_int(data + 8, 2);
	write_brush(data + 16, 0, -2);
	write_brush(data + 44, 20, -8);
	write_int(data + 72, 1);
	write_int(data + 76, 1);
	write_int(data + 80, 1);
	write_brush(data + 88, 40, -2);
	CM_LoadBSPXBrushList(&model, data, sizeof(data));
	assert(model.bspx_brushlist);
	trace = trace_brushes(&model, model.bspx_roots[0], -5, 15, CONTENTS_SOLID);
	assert(trace.fraction > 0.2 && trace.fraction < 0.3);
	trace = trace_brushes(&model, model.bspx_roots[0], 15, 35, CONTENTS_SOLID);
	assert(trace.fraction == 1);
	trace = trace_brushes(&model, model.bspx_roots[0], 15, 35, CONTENTS_PLAYERCLIP);
	assert(trace.fraction < 1);
	trace = trace_brushes(&model, model.bspx_roots[1], 35, 55, CONTENTS_SOLID);
	assert(trace.fraction < 1);
	trace = trace_brushes(&model, model.bspx_roots[0], 35, 55, CONTENTS_SOLID);
	assert(trace.fraction == 1);
	{
		vec3_t solid = {5, 5, 5}, clip = {25, 5, 5};
		vec3_t outside = {50, 5, 5};

		assert(CM_BSPXPointContentsNode(model.bspx_roots[0], solid) == CONTENTS_SOLID);
		assert(CM_BSPXPointContentsNode(model.bspx_roots[0], clip) ==
			(CONTENTS_PLAYERCLIP | CONTENTS_MONSTERCLIP));
		assert(CM_BSPXPointContentsNode(model.bspx_roots[0], outside) == 0);
	}
	{
		vec3_t bounds_min = {-3, 4, 4}, bounds_max = {1, 6, 6};

		cmod = &model;
		memset(&trace_trace, 0, sizeof(trace_trace));
		trace_trace.fraction = 1;
		trace_contents = CONTENTS_SOLID;
		VectorSet(trace_start, -1, 5, 5);
		VectorSet(trace_mins, -2, -1, -1);
		VectorSet(trace_maxs, 2, 1, 1);
		CM_BSPXTraceNode(model.bspx_roots[0], bounds_min, bounds_max, true);
		assert(trace_trace.startsolid && trace_trace.allsolid);
	}
	CM_ModFree(&model);

	{
		byte many[16 + 28 * 8] = {0};
		vec3_t p = {145, 5, 5};

		model.numcmodels = 1;
		write_int(many, 1);
		write_int(many + 8, 8);
		for (i = 0; i < 8; i++)
			write_brush(many + 16 + i * 28, i * 20, -2);
		CM_LoadBSPXBrushList(&model, many, sizeof(many));
		cmod = &model;
		assert(CM_BSPXPointContentsNode(model.bspx_roots[0], p) == CONTENTS_SOLID);
		trace = trace_brushes(&model, model.bspx_roots[0], 130, 160, CONTENTS_SOLID);
		assert(trace.fraction < 1);
		CM_ModFree(&model);
	}

	{
		byte sloped[16 + 28 + 16] = {0};
		float plane[4] = {0.70710678f, 0.70710678f, 0, 7.0710678f};
		short one = 1;
		vec3_t inside = {2, 2, 5}, outside = {9, 9, 5};

		model.numcmodels = 1;
		write_int(sloped, 1);
		write_int(sloped + 8, 1);
		write_int(sloped + 12, 1);
		write_brush(sloped + 16, 0, -2);
		memcpy(sloped + 42, &one, sizeof(one));
		memcpy(sloped + 44, plane, sizeof(plane));
		CM_LoadBSPXBrushList(&model, sloped, sizeof(sloped));
		cmod = &model;
		assert(CM_BSPXPointContentsNode(model.bspx_roots[0], inside) == CONTENTS_SOLID);
		assert(CM_BSPXPointContentsNode(model.bspx_roots[0], outside) == 0);
		CM_ModFree(&model);
	}

	model.numcmodels = 2;
	model.map_cmodels[1].headnode = 1;
	if (!setjmp(error_jump))
	{
		CM_LoadBSPXBrushList(&model, data, sizeof(data) - 1);
		assert(0);
	}
	CM_ModFree(&model);

	for (i = 1; i < argc; i++)
	{
		FILE *f = fopen(argv[i], "rb");
		byte *file;
		long len;
		size_t end = 0, lump_size;
		int j;
		const byte *brushlist = NULL;

		assert(f);
		assert(!fseek(f, 0, SEEK_END));
		len = ftell(f);
		assert(len > 124 && !fseek(f, 0, SEEK_SET));
		file = malloc(len);
		assert(file && fread(file, 1, len, f) == (size_t)len);
		fclose(f);
		for (j = 0; j < 15; j++)
		{
			size_t ofs = CM_BSPXReadInt(file + 4 + j * 8);
			size_t sz = CM_BSPXReadInt(file + 8 + j * 8);
			assert(ofs <= (size_t)len && sz <= (size_t)len - ofs);
			end = Q_max(end, (ofs + sz + 3) & ~(size_t)3);
		}
		assert(end + 8 <= (size_t)len && !memcmp(file + end, "BSPX", 4));
		for (j = 0; j < (int)CM_BSPXReadInt(file + end + 4); j++)
		{
			const byte *entry = file + end + 8 + j * 32;
			if (!strncmp((const char *)entry, "BRUSHLIST", 24))
			{
				size_t ofs = CM_BSPXReadInt(entry + 24);
				lump_size = CM_BSPXReadInt(entry + 28);
				assert(ofs <= (size_t)len && lump_size <= (size_t)len - ofs);
				brushlist = file + ofs;
			}
		}
		assert(brushlist);
		model.numcmodels = CM_BSPXReadInt(file + 8 + 14 * 8) / 64;
		assert(model.numcmodels > 0 && model.numcmodels <= MAX_MAP_MODELS);
		for (j = 0; j < model.numcmodels; j++)
			model.map_cmodels[j].headnode = j;
		CM_LoadBSPXBrushList(&model, brushlist, lump_size);
		assert(model.bspx_brushlist);
		CM_ModFree(&model);
		free(file);
	}
	return 0;
}
