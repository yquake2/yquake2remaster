/* cc -std=gnu11 -ffunction-sections -fdata-sections tests/medic_reinforcements.c
 * -Wl,--gc-sections -lm -o build/medic-reinforcements-tests && build/medic-reinforcements-tests */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>

#include "../src/game/monster/medic/medic.c"

game_import_t gi;
level_locals_t level;
cvar_t *coop;
static edict_t spawned[5];
static int spawn_count, grow_count, attempts;
static qboolean block_first;
static float checked_widths[5], grown_widths[5];

static void
log_message(const char *format, ...)
{
	(void)format;
}

int
Q_strlcpy(char *dst, const char *src, size_t size)
{
	size_t length = strlen(src);
	if (size)
	{
		size_t copied = length < size - 1 ? length : size - 1;
		memcpy(dst, src, copied);
		dst[copied] = '\0';
	}
	return (int)length;
}

qboolean
DynamicSpawnGetBounds(const char *classname, vec3_t mins, vec3_t maxs)
{
	float width;

	if (!strcmp(classname, "monster_small"))
	{
		width = 16;
	}
	else if (!strcmp(classname, "monster_big"))
	{
		width = 40;
	}
	else
	{
		return false;
	}
	VectorSet(mins, -width, -width, -24);
	VectorSet(maxs, width, width, 32);
	return true;
}

void
AngleVectors(const vec3_t angles, vec3_t forward, vec3_t right, vec3_t up)
{
	(void)angles;
	(void)up;
	VectorSet(forward, 1, 0, 0);
	VectorSet(right, 0, 1, 0);
}

float anglemod(float angle) { return angle; }

void
M_ProjectFlashSource(const edict_t *self, const vec3_t offset,
		const vec3_t forward, const vec3_t right, vec3_t result)
{
	(void)self;
	(void)forward;
	(void)right;
	VectorCopy(offset, result);
}

qboolean
FindSpawnPoint(vec3_t start, const vec3_t mins, const vec3_t maxs,
		vec3_t result, float max_move)
{
	(void)mins;
	(void)maxs;
	(void)max_move;
	if (block_first && attempts++ == 0)
	{
		return false;
	}
	VectorCopy(start, result);
	return true;
}

qboolean
CheckSpawnPoint(const vec3_t origin, const vec3_t mins, const vec3_t maxs)
{
	(void)origin;
	checked_widths[spawn_count] = maxs[0] - mins[0];
	return true;
}

qboolean
CheckGroundSpawnPoint(const vec3_t origin, const vec3_t mins,
		const vec3_t maxs, float height, float gravity)
{
	(void)origin;
	(void)height;
	(void)gravity;
	grown_widths[grow_count] = maxs[0] - mins[0];
	return true;
}

void SpawnGrow_Spawn(const vec3_t origin, int size)
{
	(void)origin;
	(void)size;
	grow_count++;
}

static void stand(edict_t *self) { (void)self; }

edict_t *
CreateGroundMonster(const vec3_t origin, const vec3_t angles, const vec3_t mins,
		const vec3_t maxs, const char *classname, int height)
{
	edict_t *ent = &spawned[spawn_count++];
	(void)origin;
	(void)angles;
	(void)height;
	assert(maxs[0] - mins[0] == checked_widths[spawn_count - 1]);
	ent->classname = !strcmp(classname, "monster_big") ? "monster_big" : "monster_small";
	ent->inuse = true;
	ent->svflags = SVF_MONSTER;
	ent->monsterinfo.stand = stand;
	return ent;
}

void G_FreeEdict(edict_t *ent) { ent->inuse = false; }
void FoundTarget(edict_t *ent) { (void)ent; }
edict_t *PickCoopTarget(const edict_t *ent) { (void)ent; return NULL; }

int
main(void)
{
	edict_t commander = {0};
	medic_reinforcement_t entry;

	gi.dprintf = log_message;
	assert(medic_get_reinforcement(&commander, 6, &entry));
	assert(!strcmp(entry.classname, "monster_gladiator"));
	assert(entry.maxs[0] == 32);

	commander.reinforcements =
		"monster_missing 3;monster_small 1;monster_big 5;monster_big 1";
	assert(medic_get_reinforcement(&commander, 1, &entry));
	assert(!strcmp(entry.classname, "monster_small"));
	assert(medic_get_reinforcement(&commander, 3, &entry));
	assert(!strcmp(entry.classname, "monster_small"));
	assert(medic_get_reinforcement(&commander, 6, &entry));
	assert(!strcmp(entry.classname, "monster_big"));

	commander.reinforcements =
		"monster_small;monster_big nope;monster_big -1;"
		"monster_big 999999999999999999999999; monster_small 2; ";
	assert(medic_get_reinforcement(&commander, 2, &entry));
	assert(!strcmp(entry.classname, "monster_small"));
	commander.reinforcements = "monster_big ;monster_small 3junk";
	assert(!medic_get_reinforcement(&commander, 3, &entry));

	commander.reinforcements = "monster_small 1;monster_big 5";
	commander.plat2flags = 5;
	commander.monsterinfo.monster_slots = 2;
	medic_spawngrows(&commander);
	assert(grow_count == 2 && grown_widths[0] == 80 && grown_widths[1] == 32);
	medic_finish_spawn(&commander);
	assert(spawn_count == 2 && commander.monsterinfo.monster_slots == 0);
	assert(!strcmp(spawned[0].classname, "monster_big"));
	assert(!strcmp(spawned[1].classname, "monster_small"));
	assert(checked_widths[0] == 80 && checked_widths[1] == 32);
	assert(spawned[0].monsterinfo.commander == &commander);
	assert(spawned[1].monsterinfo.commander == &commander);
	spawn_count = 0;
	commander.monsterinfo.monster_slots = 2;
	block_first = true;
	medic_finish_spawn(&commander);
	assert(attempts == 2 && spawn_count == 1);
	assert(commander.monsterinfo.monster_slots == 1);
	assert(!strcmp(spawned[0].classname, "monster_small"));
	return 0;
}
