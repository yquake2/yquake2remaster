/* cc -std=gnu11 -ffunction-sections -fdata-sections tests/poi_hud.c
 * -Wl,--gc-sections -lm -o build/poi-hud-tests && build/poi-hud-tests */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>

#include "../src/game/player/hud.c"

game_import_t gi;
level_locals_t level;
gitem_t itemlist[1];
size_t itemlist_len = 1;
static cvar_t zero;
cvar_t *deathmatch = &zero, *ctf = &zero;
static edict_t *selected_poi;
static char sent_layout[256];
static int sent_type, sent_count;

int FirstPersonWeaponIcon(const gitem_t *item) { (void)item; return 0; }
int PowerArmorType(const edict_t *ent) { (void)ent; return 0; }
int ArmorIndex(const edict_t *ent) { (void)ent; return 0; }
gitem_t *FindItem(const char *name) { (void)name; return NULL; }
gitem_t *GetItemByIndex(int index) { (void)index; return NULL; }
void SetCTFStats(edict_t *ent) { (void)ent; }
edict_t *findradius(edict_t *from, const vec3_t org, float rad)
{
	(void)from; (void)org; (void)rad;
	return NULL;
}
edict_t *G_SelectPOI(const edict_t *client) { (void)client; return selected_poi; }
vec_t VectorLength(const vec3_t v)
{
	return sqrtf(DotProduct(v, v));
}
void AngleVectors(const vec3_t angles, vec3_t forward, vec3_t right, vec3_t up)
{
	(void)angles; (void)up;
	VectorSet(forward, 1, 0, 0);
	VectorSet(right, 0, 1, 0);
}
void Com_sprintf(char *dest, int size, const char *fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	vsnprintf(dest, size, fmt, args);
	va_end(args);
}
static void write_byte(int value) { sent_type = value; }
static void write_string(const char *value)
{
	snprintf(sent_layout, sizeof(sent_layout), "%s", value);
}
static void unicast(const edict_t *ent, qboolean reliable)
{
	(void)ent;
	assert(reliable);
	sent_count++;
}

int
main(void)
{
	edict_t player = {0}, poi = {0};
	gclient_t client = {0};
	char horizontal[8], vertical[8], command[8], image[64];
	int x, y;

	player.client = &client;
	gi.WriteByte = write_byte;
	gi.WriteString = write_string;
	gi.unicast = unicast;
	VectorSet(poi.s.origin, 100, 0, 0);
	selected_poi = &poi;

	G_SetStats(&player);
	assert(sent_count == 1 && sent_type == svc_layout);
	assert(client.ps_rrstats[STAT_LAYOUTS] & LAYOUTS_LAYOUT);
	assert(sscanf(sent_layout, "%7s %d %7s %d %7s %63s",
			horizontal, &x, vertical, &y, command, image) == 6);
	assert(!strcmp(horizontal, "xv") && x == 160);
	assert(!strcmp(vertical, "yt") && y == 8);
	assert(!strcmp(command, "picn") && !strcmp(image, "i_help"));

	poi.image = "custom_marker";
	VectorSet(poi.s.origin, 0, 100, 0);
	G_SetStats(&player);
	assert(sscanf(sent_layout, "%7s %d %7s %d %7s %63s",
			horizontal, &x, vertical, &y, command, image) == 6);
	assert(x == 256 && !strcmp(vertical, "yt") && y == 8);
	assert(!strcmp(image, "custom_marker"));

	selected_poi = NULL;
	G_SetStats(&player);
	assert(sent_count == 2);
	assert(!(client.ps_rrstats[STAT_LAYOUTS] & LAYOUTS_LAYOUT));
	return 0;
}
