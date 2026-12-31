/* cc -std=gnu11 -DYQ2OSTYPE='"test"' -DYQ2ARCH='"test"'
 * -ffunction-sections -fdata-sections tests/spawn_rgba.c
 * src/game/savegame/savegame.c src/common/shared/shared.c -Wl,--gc-sections
 * -lm -o build/spawn-rgba-tests && build/spawn-rgba-tests */
#include <assert.h>

#include "../src/game/g_spawn.c"

game_import_t gi;
spawn_temp_t st;

int
main(void)
{
	edict_t ent = {0};

	ED_ParseField("rgba", "-16777216", &ent);
	assert(st.rgba == 0xff000000u);
	assert((unsigned)ent.s.skinnum == st.rgba);

	ED_ParseField("RGBA", "1 0.5 0", &ent);
	assert(st.rgba == 0xff7f00ffu);
	assert((unsigned)ent.s.skinnum == st.rgba);

	ED_ParseField("rgba", "128 64 32 16", &ent);
	assert(st.rgba == 0x80402010u);
	assert((unsigned)ent.s.skinnum == st.rgba);

	ED_ParseField("skinnum", "7", &ent);
	ED_ParseField("_color", "0 1 0", &ent);
	assert(st.rgba == 0x00ff00ffu);
	assert(ent.s.skinnum == 7);
	ED_ParseField("rgb", "65280", &ent);
	assert(st.rgba == 65280u);
	assert(ent.s.skinnum == 7);

	ED_ParseField("rgba", "0", &ent);
	assert(st.rgba == 0 && ent.s.skinnum == 0);
	return 0;
}
