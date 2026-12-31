/* cc -std=gnu11 -DYQ2OSTYPE='"Linux"' -DYQ2ARCH='"x86_64"'
 * -ffunction-sections -fdata-sections tests/q3_patch_cache.c
 * -Wl,--gc-sections -lm -o /tmp/q3-patch-cache-tests && /tmp/q3-patch-cache-tests */
#include <assert.h>

#include "../src/common/collision.c"

static int conversions;

byte *
Mod_Load2QBSP(const char *name, byte *input, size_t length, size_t *out_len,
	maptype_t *type, qboolean defer)
{
	byte *output;

	assert(!strcmp(name, "maps/example.bsp"));
	assert(length == 1 && input[0] == 42);
	assert(*type == map_quake3 && !defer);
	conversions++;
	output = malloc(1);
	assert(output);
	output[0] = 23;
	*out_len = 1;
	return output;
}

void *
Z_Malloc(size_t size)
{
	void *result = calloc(1, size);
	assert(result);
	return result;
}

void
Hunk_Free(void *base)
{
	assert(!"unexpected hunk");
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

int
main(void)
{
	byte compact = 7;
	void *buffer = NULL;
	const byte *saved;
	int length;

	strcpy(models[0].name, "maps/example.bsp");
	models[0].cache = &compact;
	models[0].cache_size = 1;
	models[0].extradatasize = 1;
	models[0].q3_source = malloc(1);
	assert(models[0].q3_source);
	models[0].q3_source[0] = 42;
	models[0].q3_source_size = 1;
	cmod = &models[0];

	assert(CM_LoadFileDeferred(models[0].name, &buffer) == 1);
	assert(*(byte *)buffer == 7 && conversions == 0);
	free(buffer);

	assert(CM_LoadFile(models[0].name, &buffer) == 1);
	assert(*(byte *)buffer == 23 && conversions == 1);
	free(buffer);
	saved = CM_GetRawMap(&length);
	assert(length == 1 && saved[0] == 23 && conversions == 1);

	assert(CM_LoadFileDeferred(models[0].name, &buffer) == 1);
	assert(*(byte *)buffer == 7 && conversions == 1);
	free(buffer);
	CM_ModFree(&models[0]);

	strcpy(models[1].name, "maps/native.bsp");
	models[1].cache = &compact;
	models[1].cache_size = 1;
	models[1].extradatasize = 1;
	buffer = NULL;
	assert(CM_LoadFileDeferred(models[1].name, &buffer) == -1 && !buffer);
	assert(CM_LoadFile(models[1].name, &buffer) == 1);
	assert(*(byte *)buffer == 7 && conversions == 1);
	free(buffer);
	CM_ModFree(&models[1]);
	return 0;
}
