/* cc -std=gnu11 -ffunction-sections -fdata-sections tests/player_spawn.c
 * -Wl,--gc-sections -lm -o build/player-spawn-tests && build/player-spawn-tests */
#include <assert.h>

#include "../src/game/player/client.c"

game_import_t gi;
static edict_t teleporter, landmark;
static int corrections;

edict_t *
G_Find(edict_t *from, int fieldofs, const char *match)
{
	assert(fieldofs == FOFS(classname));
	assert(!strcmp(match, "trigger_teleport"));
	return from ? NULL : &teleporter;
}

edict_t *
G_PickTarget(const char *targetname)
{
	(void)targetname;
	return &landmark;
}

void
FixEntityPosition(const vec3_t mins, const vec3_t maxs, const edict_t *passedict,
		vec3_t origin, int contentmask)
{
	(void)mins; (void)maxs; (void)passedict; (void)contentmask;
	corrections++;
	origin[0] += 48;
}

void
RotatePointAroundVector(vec3_t dst, const vec3_t dir, const vec3_t point,
		float degrees)
{
	(void)dir; (void)degrees;
	VectorCopy(point, dst);
}

static trace_t
trace_clear(const vec3_t start, const vec3_t mins, const vec3_t maxs,
		const vec3_t end, const edict_t *passent, int mask)
{
	trace_t trace = {0};
	(void)start; (void)mins; (void)maxs; (void)end; (void)passent; (void)mask;
	return trace;
}

int
main(void)
{
	edict_t player = {0};
	gclient_t client = {0};
	vec3_t origin, angles = {0};

	player.client = &client;
	gi.trace = trace_clear;
	teleporter.solid = SOLID_TRIGGER;
	teleporter.targetname = "teleport";
	teleporter.target = "destination";
	VectorSet(teleporter.absmin, -16, -16, -16);
	VectorSet(teleporter.absmax, 16, 16, 16);

	VectorClear(origin);
	assert(!TryLandmarkSpawn(&player, origin, angles));
	assert(corrections == 0 && origin[0] == 0);

	VectorSet(origin, 100, 0, 0);
	assert(!TryLandmarkSpawn(&player, origin, angles));
	assert(corrections == 1 && origin[0] == 148);

	teleporter.targetname = NULL;
	VectorClear(origin);
	assert(!TryLandmarkSpawn(&player, origin, angles));
	assert(corrections == 2 && origin[0] == 48);

	teleporter.targetname = "teleport";
	client.landmark_name = "landmark";
	VectorClear(origin);
	assert(TryLandmarkSpawn(&player, origin, angles));
	assert(corrections == 3 && origin[0] == 48);
	return 0;
}
