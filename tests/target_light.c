/* cc -std=gnu11 -ffunction-sections -fdata-sections tests/target_light.c
 * -Wl,--gc-sections -lm -o build/target-light-tests && build/target-light-tests */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>

#include "../src/game/g_target.c"

game_import_t gi;
level_locals_t level;
static const char *light_style;
static int warnings;
static char warning[256];

int randk(void) { return 0; }

static const char *
get_configstring(int index)
{
	assert(index == CS_LIGHTS + 14);
	return light_style;
}

static void
log_warning(const char *format, ...)
{
	va_list args;

	va_start(args, format);
	vsnprintf(warning, sizeof(warning), format, args);
	va_end(args);
	warnings++;
}

int
main(void)
{
	edict_t light = {0}, target = {0};

	gi.GetConfigString = get_configstring;
	gi.dprintf = log_warning;
	light.style = 14;
	light.chain = &target;
	light.speed = 0.5f;
	light.count = 0x10000000;
	light.s.skinnum = light.count;
	target.s.skinnum = 0x64000000;
	light_style = "";

	level.time = 1;
	target_light_think(&light);
	assert(light.s.skinnum == light.count);
	assert(fabsf(light.nextthink - (level.time + FRAMETIME)) < 0.00001f);
	assert(warnings == 1 && strstr(warning, "14"));

	level.time = 2;
	target_light_think(&light);
	assert(warnings == 1);
	assert(fabsf(light.nextthink - (level.time + FRAMETIME)) < 0.00001f);

	light_style = "z";
	level.time = 3;
	target_light_think(&light);
	assert(light.s.skinnum == target.s.skinnum);
	assert(fabsf(light.nextthink - (level.time + FRAMETIME)) < 0.00001f);

	light_style = NULL;
	level.time = 4;
	target_light_think(&light);
	assert(warnings == 2);
	assert(light.s.skinnum == target.s.skinnum);
	assert(fabsf(light.nextthink - (level.time + FRAMETIME)) < 0.00001f);

	light_style = "az";
	light.delay = 0;
	level.time = 5;
	target_light_think(&light);
	assert(light.s.skinnum == 0x3a000000);
	light.spawnflags = SPAWNFLAG_TARGET_LIGHT_NO_LERP;
	light.delay = 0;
	target_light_think(&light);
	assert(light.s.skinnum == light.count);

	light_style = "z";
	target.s.skinnum = (int)0xaa000000u;
	target_light_think(&light);
	assert(light.s.skinnum == target.s.skinnum);

	light.style = MAX_LIGHTSTYLES;
	target_light_think(&light);
	assert(warnings == 3);
	assert(light.s.skinnum == target.s.skinnum);

	light.style = 14;
	light_style = "";
	light.spawnflags = SPAWNFLAG_TARGET_LIGHT_FLICKER;
	light.svflags = 0;
	level.time = 6;
	target_light_think(&light);
	assert(light.svflags & SVF_NOCLIENT);
	assert(fabsf(light.nextthink - (level.time + FRAMETIME)) < 0.00001f);
	return 0;
}
