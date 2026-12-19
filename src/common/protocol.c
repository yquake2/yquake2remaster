/*
 * Copyright (C) 1997-2001 Id Software, Inc.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA
 * 02111-1307, USA.
 *
 * =======================================================================
 *
 * This file implements protocol conversion functions.
 *
 * =======================================================================
 */

#include "header/shared.h"
#include "header/common.h"

/* per-level limits Quake 2 Protocol version 26 */
#define MAX_CLIENTS_Q2DEMO 256             /* absolute limit */
#define MAX_LIGHTSTYLES_Q2DEMO 256
#define MAX_MODELS_Q2DEMO 256              /* these are sent over the net as bytes */
#define MAX_SOUNDS_Q2DEMO 256              /* so they cannot be blindly increased */
#define MAX_IMAGES_Q2DEMO 256
#define MAX_ITEMS_Q2DEMO 256
#define MAX_GENERAL_Q2DEMO (MAX_CLIENTS_Q2DEMO * 2)       /* general config strings */

/* CS structure Quake 2 Protocol version 26 */
#define CS_AIRACCEL_Q2DEMO 29              /* air acceleration control */
#define CS_MAXCLIENTS_Q2DEMO 30
#define CS_MAPCHECKSUM_Q2DEMO 31           /* for catching cheater maps */
#define CS_MODELS_Q2DEMO 32
#define CS_SOUNDS_Q2DEMO (CS_MODELS_Q2DEMO + MAX_MODELS_Q2DEMO)
#define CS_IMAGES_Q2DEMO (CS_SOUNDS_Q2DEMO + MAX_SOUNDS_Q2DEMO)
#define CS_LIGHTS_Q2DEMO (CS_IMAGES_Q2DEMO + MAX_IMAGES_Q2DEMO)
#define CS_ITEMS_Q2DEMO (CS_LIGHTS_Q2DEMO + MAX_LIGHTSTYLES_Q2DEMO)
#define CS_PLAYERSKINS_Q2DEMO (CS_ITEMS_Q2DEMO + MAX_ITEMS_Q2DEMO)
#define CS_GENERAL_Q2DEMO (CS_PLAYERSKINS_Q2DEMO + MAX_CLIENTS_Q2DEMO)
#define MAX_CONFIGSTRINGS_Q2DEMO (CS_GENERAL_Q2DEMO + MAX_GENERAL_Q2DEMO)
#define MAX_STATS_Q2DEMO 32

/* per-level limits Quake 2 ReRelease Protocol version 2022 */
#define MAX_CLIENTS_RR22DEMO 256             /* absolute limit */
#define MAX_LIGHTSTYLES_RR22DEMO 256
#define MAX_MODELS_RR22DEMO 8192             /* these are sent over the net as bytes */
#define MAX_SOUNDS_RR22DEMO 2048             /* so they cannot be blindly increased */
#define MAX_IMAGES_RR22DEMO 512
#define MAX_ITEMS_RR22DEMO 256
#define MAX_GENERAL_RR22DEMO (MAX_CLIENTS_RR22DEMO * 2)       /* general config strings */
#define MAX_WHEEL_ITEMS_RR22DEMO 32
#define MAX_SHADOW_LIGHTS_RR22DEMO 256

/* CS structure Quake 2 ReRelease Protocol version 2022 */
#define CS_AIRACCEL_RR22DEMO 59    /* air acceleration control */
#define CS_MAXCLIENTS_RR22DEMO 60
#define CS_MAPCHECKSUM_RR22DEMO 61 /* for catching cheater maps */
#define CS_MODELS_RR22DEMO 62
#define CS_SOUNDS_RR22DEMO (CS_MODELS_RR22DEMO + MAX_MODELS_RR22DEMO)
#define CS_IMAGES_RR22DEMO (CS_SOUNDS_RR22DEMO + MAX_SOUNDS_RR22DEMO)
#define CS_LIGHTS_RR22DEMO (CS_IMAGES_RR22DEMO + MAX_IMAGES_RR22DEMO)
#define CS_SHADOWLIGHTS_RR22DEMO (CS_LIGHTS_RR22DEMO + MAX_LIGHTSTYLES_RR22DEMO)
#define CS_ITEMS_RR22DEMO (CS_SHADOWLIGHTS_RR22DEMO + MAX_SHADOW_LIGHTS_RR22DEMO)
#define CS_PLAYERSKINS_RR22DEMO (CS_ITEMS_RR22DEMO + MAX_ITEMS_RR22DEMO)
#define CS_GENERAL_RR22DEMO (CS_PLAYERSKINS_RR22DEMO + MAX_CLIENTS_RR22DEMO)
/* [Paril-KEX] */
#define CS_WHEEL_WEAPONS_RR22DEMO (CS_GENERAL_RR22DEMO + MAX_GENERAL_RR22DEMO)
#define CS_WHEEL_AMMO_RR22DEMO (CS_WHEEL_WEAPONS_RR22DEMO + MAX_WHEEL_ITEMS_RR22DEMO)
#define CS_WHEEL_POWERUPS_RR22DEMO (CS_WHEEL_AMMO_RR22DEMO + MAX_WHEEL_ITEMS_RR22DEMO)
/* override default loop count */
#define CS_CD_LOOP_COUNT_RR22DEMO (CS_WHEEL_POWERUPS_RR22DEMO + MAX_WHEEL_ITEMS_RR22DEMO)
#define CS_GAME_STYLE_RR22DEMO (CS_CD_LOOP_COUNT_RR22DEMO + 1) /* see game_style_t */
#define MAX_CONFIGSTRINGS_RR22DEMO (CS_GAME_STYLE_RR22DEMO + 1)
#define MAX_STATS_RR22DEMO 64

/* Heretic 2 */
#define MAX_STATS_H2DEMO 48
/* Protocol 51 ranges. */
#define	MAX_CLIENTS_H2DEMO 32
#define	MAX_LIGHTSTYLES_H2DEMO 256
#define	MAX_MODELS_H2DEMO 256
#define	MAX_SOUNDS_H2DEMO 768
#define	MAX_IMAGES_H2DEMO 256
#define	MAX_ITEMS_H2DEMO 256
#define CS_NAME_H2DEMO 0
#define CS_CDTRACK_H2DEMO 1
#define CS_SKY_H2DEMO 2
#define CS_SKYAXIS_H2DEMO 3
#define CS_SKYROTATE_H2DEMO 4
#define CS_LEVEL_NUMBER_H2DEMO 5 /* Unexisted in Quake 2 */
#define CS_STATUSBAR_H2DEMO 6
#define CS_MAXCLIENTS_H2DEMO 30
#define CS_MAPCHECKSUM_H2DEMO 31
#define CS_MODELS_H2DEMO 32
#define CS_SOUNDS_H2DEMO (CS_MODELS_H2DEMO + MAX_MODELS_H2DEMO)
#define CS_IMAGES_H2DEMO (CS_SOUNDS_H2DEMO + MAX_SOUNDS_H2DEMO)
#define CS_LIGHTS_H2DEMO (CS_IMAGES_H2DEMO + MAX_IMAGES_H2DEMO)
#define CS_ITEMS_H2DEMO (CS_LIGHTS_H2DEMO + MAX_LIGHTSTYLES_H2DEMO)
#define CS_PLAYERSKINS_H2DEMO (CS_ITEMS_H2DEMO + MAX_ITEMS_H2DEMO)
#define CS_WELCOME_H2DEMO (CS_PLAYERSKINS_H2DEMO + MAX_CLIENTS_H2DEMO) /* Unexisted in Quake 2 */
#define MAX_CONFIGSTRINGS_H2DEMO CS_WELCOME_H2DEMO + 4

/* Convert from current protocol to internal */
int
P_ConvertConfigStringFrom(int i, int protocol)
{
	if (IS_QII97_PROTOCOL(protocol) ||
		(protocol == PROTOCOL_Q2TEST_VERSION))
	{
		if (i >= CS_AIRACCEL_Q2DEMO && i < CS_MODELS_Q2DEMO)
		{
			i += CS_AIRACCEL - CS_AIRACCEL_Q2DEMO;
		}
		else if (i >= CS_MODELS_Q2DEMO && i < CS_SOUNDS_Q2DEMO)
		{
			i += CS_MODELS - CS_MODELS_Q2DEMO;
		}
		else if (i >= CS_SOUNDS_Q2DEMO && i < CS_IMAGES_Q2DEMO)
		{
			i += CS_SOUNDS - CS_SOUNDS_Q2DEMO;
		}
		else if (i >= CS_IMAGES_Q2DEMO && i < CS_LIGHTS_Q2DEMO)
		{
			i += CS_IMAGES - CS_IMAGES_Q2DEMO;
		}
		else if (i >= CS_LIGHTS_Q2DEMO && i < CS_ITEMS_Q2DEMO)
		{
			i += CS_LIGHTS - CS_LIGHTS_Q2DEMO;
		}
		else if (i >= CS_ITEMS_Q2DEMO && i < CS_PLAYERSKINS_Q2DEMO)
		{
			i += CS_ITEMS - CS_ITEMS_Q2DEMO;
		}
		else if (i >= CS_PLAYERSKINS_Q2DEMO && i < CS_GENERAL_Q2DEMO)
		{
			i += CS_PLAYERSKINS - CS_PLAYERSKINS_Q2DEMO;
		}
		else if (i >= CS_GENERAL_Q2DEMO && i < MAX_CONFIGSTRINGS_Q2DEMO)
		{
			i += CS_GENERAL - CS_GENERAL_Q2DEMO;
		}
	}
	else if (protocol == PROTOCOL_H2DEMO_VERSION)
	{
		if (i == CS_LEVEL_NUMBER_H2DEMO)
		{
			i = CS_SKIP;
		}
		else if (i == CS_STATUSBAR_H2DEMO)
		{
			i = CS_STATUSBAR;
		}
		else if (i >= CS_MAXCLIENTS_H2DEMO && i < CS_MODELS_H2DEMO)
		{
			i += CS_MAXCLIENTS - CS_MAXCLIENTS_H2DEMO;
		}
		else if (i >= CS_MODELS_H2DEMO && i < CS_SOUNDS_H2DEMO)
		{
			i += CS_MODELS - CS_MODELS_H2DEMO;
		}
		else if (i >= CS_SOUNDS_H2DEMO && i < CS_IMAGES_H2DEMO)
		{
			i += CS_SOUNDS - CS_SOUNDS_H2DEMO;
		}
		else if (i >= CS_IMAGES_H2DEMO && i < CS_LIGHTS_H2DEMO)
		{
			i += CS_IMAGES - CS_IMAGES_H2DEMO;
		}
		else if (i >= CS_LIGHTS_H2DEMO && i < CS_ITEMS_H2DEMO)
		{
			i += CS_LIGHTS - CS_LIGHTS_H2DEMO;
		}
		else if (i >= CS_ITEMS_H2DEMO && i < CS_PLAYERSKINS_H2DEMO)
		{
			i += CS_ITEMS - CS_ITEMS_H2DEMO;
		}
		else if (i >= CS_PLAYERSKINS_H2DEMO && i < CS_WELCOME_H2DEMO)
		{
			i += CS_PLAYERSKINS - CS_PLAYERSKINS_H2DEMO;
		}
		else if (i >= CS_WELCOME_H2DEMO)
		{
			i = CS_SKIP;
		}
	}
	else if (IS_QIIRR_PROTOCOL(protocol))
	{
		if (i >= CS_AIRACCEL && i < CS_AIRACCEL_RR22DEMO)
		{
			/* Skip unknown configs */
			i = CS_SKIP;
		}
		else if (i == CS_AIRACCEL_RR22DEMO)
		{
			i = CS_AIRACCEL;
		}
		else if (i == CS_MAXCLIENTS_RR22DEMO)
		{
			i = CS_MAXCLIENTS;
		}
		else if (i == CS_MAPCHECKSUM_RR22DEMO)
		{
			i = CS_MAPCHECKSUM;
		}
		else if (i >= CS_MODELS_RR22DEMO && i < CS_SOUNDS_RR22DEMO)
		{
			i += CS_MODELS - CS_MODELS_RR22DEMO;
		}
		else if (i >= CS_SOUNDS_RR22DEMO && i < CS_IMAGES_RR22DEMO)
		{
			i += CS_SOUNDS - CS_SOUNDS_RR22DEMO;
		}
		else if (i >= CS_IMAGES_RR22DEMO && i < CS_LIGHTS_RR22DEMO)
		{
			i += CS_IMAGES - CS_IMAGES_RR22DEMO;
		}
		else if (i >= CS_LIGHTS_RR22DEMO && i < CS_SHADOWLIGHTS_RR22DEMO)
		{
			i += CS_LIGHTS - CS_LIGHTS_RR22DEMO;
		}
		else if (i >= CS_SHADOWLIGHTS_RR22DEMO && i < CS_ITEMS_RR22DEMO)
		{
			i += CS_SHADOWLIGHTS - CS_SHADOWLIGHTS_RR22DEMO;
		}
		else if (i >= CS_ITEMS_RR22DEMO && i < CS_PLAYERSKINS_RR22DEMO)
		{
			i += CS_ITEMS - CS_ITEMS_RR22DEMO;
		}
		else if (i >= CS_PLAYERSKINS_RR22DEMO && i < CS_GENERAL_RR22DEMO)
		{
			i += CS_PLAYERSKINS - CS_PLAYERSKINS_RR22DEMO;
		}
		else if (i >= CS_GENERAL_RR22DEMO && i < CS_WHEEL_WEAPONS_RR22DEMO)
		{
			i += CS_GENERAL - CS_GENERAL_RR22DEMO;
		}
		else if (i >= CS_WHEEL_WEAPONS_RR22DEMO && i < MAX_CONFIGSTRINGS_RR22DEMO)
		{
			/* Skip unknown configs */
			i = CS_SKIP;
		}
	}

	return i;
}

/* Convert from current protocol from internal */
int
P_ConvertConfigStringTo(int i, int protocol)
{
	if (IS_QII97_PROTOCOL(protocol) ||
		(protocol == PROTOCOL_Q2TEST_VERSION))
	{
		if (i >= CS_MODELS && i < CS_SOUNDS)
		{
			i += CS_MODELS_Q2DEMO - CS_MODELS;

			if (i >= CS_SOUNDS_Q2DEMO)
			{
				Com_Error(ERR_DROP, "%s: CS_SOUNDS: bad index %i\n",
					__func__, i);
				return i;
			}
		}
		else if (i >= CS_SOUNDS && i < CS_IMAGES)
		{
			i += CS_SOUNDS_Q2DEMO - CS_SOUNDS;

			if (i >= CS_IMAGES_Q2DEMO)
			{
				Com_Error(ERR_DROP, "%s: CS_IMAGES: bad index %i\n",
					__func__, i);
				return i;
			}
		}
		else if (i >= CS_IMAGES && i < CS_LIGHTS)
		{
			i += CS_IMAGES_Q2DEMO - CS_IMAGES;

			if (i >= CS_LIGHTS_Q2DEMO)
			{
				Com_Error(ERR_DROP, "%s: CS_LIGHTS: bad index %i\n",
					__func__, i);
				return i;
			}
		}
		else if (i >= CS_LIGHTS && i < CS_ITEMS)
		{
			i += CS_LIGHTS_Q2DEMO - CS_LIGHTS;

			if (i >= CS_ITEMS_Q2DEMO)
			{
				Com_Error(ERR_DROP, "%s: CS_ITEMS: bad index %i\n",
					__func__, i);
				return i;
			}
		}
		else if (i >= CS_ITEMS && i < CS_PLAYERSKINS)
		{
			i += CS_ITEMS_Q2DEMO - CS_ITEMS;

			if (i >= CS_PLAYERSKINS_Q2DEMO)
			{
				Com_Error(ERR_DROP, "%s: CS_PLAYERSKINS: bad index %i\n",
					__func__, i);
				return i;
			}
		}
		else if (i >= CS_PLAYERSKINS && i < CS_GENERAL)
		{
			i += CS_PLAYERSKINS_Q2DEMO - CS_PLAYERSKINS;

			if (i >= CS_GENERAL_Q2DEMO)
			{
				Com_Error(ERR_DROP, "%s: CS_GENERAL: bad index %i\n",
					__func__, i);
				return i;
			}
		}
		else if (i >= CS_GENERAL && i < MAX_CONFIGSTRINGS)
		{
			i += CS_GENERAL_Q2DEMO - CS_GENERAL;

			if (i >= MAX_CONFIGSTRINGS_Q2DEMO)
			{
				Com_Error(ERR_DROP, "%s: MAX_CONFIGSTRINGS: bad index %i\n",
					__func__, i);
				return i;
			}
		}
	}
	else if (protocol == PROTOCOL_H2DEMO_VERSION)
	{
		if (i >= CS_MODELS && i < CS_SOUNDS)
		{
			i += CS_MODELS_H2DEMO - CS_MODELS;

			if (i >= CS_SOUNDS_H2DEMO)
			{
				Com_Error(ERR_DROP, "%s: CS_SOUNDS: bad index %i\n",
					__func__, i);
				return i;
			}
		}
		else if (i >= CS_SOUNDS && i < CS_IMAGES)
		{
			i += CS_SOUNDS_H2DEMO - CS_SOUNDS;

			if (i >= CS_IMAGES_H2DEMO)
			{
				Com_Error(ERR_DROP, "%s: CS_IMAGES: bad index %i\n",
					__func__, i);
				return i;
			}
		}
		else if (i >= CS_IMAGES && i < CS_LIGHTS)
		{
			i += CS_IMAGES_H2DEMO - CS_IMAGES;

			if (i >= CS_LIGHTS_H2DEMO)
			{
				Com_Error(ERR_DROP, "%s: CS_LIGHTS: bad index %i\n",
					__func__, i);
				return i;
			}
		}
		else if (i >= CS_LIGHTS && i < CS_ITEMS)
		{
			i += CS_LIGHTS_H2DEMO - CS_LIGHTS;

			if (i >= CS_ITEMS_H2DEMO)
			{
				Com_Error(ERR_DROP, "%s: CS_ITEMS: bad index %i\n",
					__func__, i);
				return i;
			}
		}
		else if (i >= CS_ITEMS && i < CS_PLAYERSKINS)
		{
			i += CS_ITEMS_H2DEMO - CS_ITEMS;

			if (i >= CS_PLAYERSKINS_H2DEMO)
			{
				Com_Error(ERR_DROP, "%s: CS_PLAYERSKINS: bad index %i\n",
					__func__, i);
				return i;
			}
		}
		else if (i >= CS_PLAYERSKINS && i < CS_GENERAL)
		{
			i += CS_PLAYERSKINS_H2DEMO - CS_PLAYERSKINS;

			if (i >= CS_WELCOME_H2DEMO)
			{
				Com_Error(ERR_DROP, "%s: CS_GENERAL: bad index %i\n",
					__func__, i);
				return i;
			}
		}
	}

	return i;
}

int
P_GetCountOfItems(int protocol)
{
	if (IS_QII97_PROTOCOL(protocol) ||
		(protocol == PROTOCOL_Q2TEST_VERSION))
	{
		return MAX_ITEMS_Q2DEMO;
	}
	else if (IS_QIIRR_PROTOCOL(protocol))
	{
		return MAX_ITEMS_RR22DEMO;
	}

	return MAX_ITEMS;
}

int
P_GetCountOfStats(int protocol)
{
	if (IS_QII97_PROTOCOL(protocol) ||
		(protocol == PROTOCOL_Q2TEST_VERSION))
	{
		return MAX_STATS_Q2DEMO;
	}
	else if (protocol == PROTOCOL_H2DEMO_VERSION)
	{
		return MAX_STATS_H2DEMO;
	}
	else if (IS_QIIRR_PROTOCOL(protocol))
	{
		return MAX_STATS_RR22DEMO;
	}

	return MAX_XSTATS;
}

int
P_CmdConvert(int cmd, int protocol)
{
	if (protocol == PROTOCOL_Q2TEST_VERSION)
	{
		static const int convert_cmd[] = {
			svc_bad,
			svc_nop,
			svc_disconnect,
			svc_reconnect,
			svc_sound,
			svc_print,
			svc_stufftext,
			svc_serverdata,
			svc_configstring,
			svc_spawnbaseline,
			svc_temp_entity,
			svc_centerprint,
			svc_muzzleflash,
			svc_download,
			svc_playerinfo,
			svc_chokecount,
			svc_packetentities,
			svc_deltapacketentities,
			svc_frame,
			svc_muzzleflash2,
			svc_inventory,
			svc_layout,
		};

		if (cmd < 0 || cmd >= ARRLEN(convert_cmd))
		{
			return cmd;
		}

		return convert_cmd[cmd];
	}
	else if (protocol == PROTOCOL_H2DEMO_VERSION)
	{
		static const int convert_cmd[] = {
			svc_bad,
			svc_layout,
			svc_inventory,
			-1, /* svc_client_effect */
			svc_nop,
			svc_disconnect,
			svc_reconnect,
			svc_sound,
			svc_print,
			-1, /* svc_gamemsg_print */
			svc_stufftext,
			svc_serverdata,
			svc_configstring,
			svc_spawnbaseline,
			svc_centerprint,
			-1, /* svc_gamemsg_centerprint */
			-1, /* svc_gamemsgvar_centerprint */
			svc_levelmsg_centerprint,
			svc_levelmsg_centerprint, /* subtitles */
			-1, /* svc_obituary */
			svc_download,
			svc_playerinfo,
			svc_packetentities,
			svc_deltapacketentities,
			svc_frame,
			-1, /* svc_removeentities */
			svc_changecdtrack,
			svc_framenum,
			-1, /* svc_demo_client_effect */
			-1, /* svc_special_client_effect */
			-1, /* svc_gamemsgdual_centerprint */
			-1, /* svc_nameprint */
		};

		if (cmd < 0 || cmd >= ARRLEN(convert_cmd))
		{
			return cmd;
		}

		return convert_cmd[cmd];
	}

	return cmd;
}

int
P_TempEntityConvert(int type, int protocol)
{
	if (protocol == PROTOCOL_Q2TEST_VERSION)
	{
		static const int convert[] = {
			-1,                   /* 0 */
			-1,                   /* 1 */
			TE_GUNSHOT,           /* 2 */
			-1,                   /* 3 */
			-1,                   /* 4 */
			-1,                   /* 5 */
			-1,                   /* 6 */
			-1,                   /* 7 */
			-1,                   /* 8 */
			-1,                   /* 9 */
			-1,                   /* 10 */
			-1,                   /* 11 */
			TE_BLOOD,             /* 12 */
			-1,                   /* 13 */
			TE_BLASTER,           /* 14 */
			TE_Q2TEST_RAILTRAIL,  /* 15 */
			TE_SHOTGUN,           /* 16 */
			TE_ROCKET_EXPLOSION,  /* 17 */
			TE_EXPLOSION1,        /* 18 */
			TE_GRENADE_EXPLOSION, /* 19 */
			TE_EXPLOSION2,        /* 20 */
			TE_SPARKS,            /* 21 */
			TE_SPLASH,            /* 22 */
			TE_BUBBLETRAIL,       /* 23 */
			TE_SCREEN_SPARKS,     /* 24 */
			TE_SHIELD_SPARKS,     /* 25 */
			TE_BULLET_SPARKS,     /* 26 */
			TE_LASER_SPARKS,      /* 27 */
			TE_PARASITE_ATTACK,   /* 28 */
		};

		if (type < 0 || type >= ARRLEN(convert))
		{
			return -1;
		}

		return convert[type];
	}

	return type;
}

static uint64_t
P_EntityBitsConvertFlags(uint64_t bits, const uint64_t *convert, size_t size)
{
	uint64_t sflags = 0;
	int i;

	if (!convert)
	{
		return bits;
	}

	for (i = 0; i < size; i++)
	{
		if (bits & (1ULL << i))
		{
			sflags |= convert[i];
		}
	}

	return sflags;
}

uint64_t
P_EntityBitsConvert(uint64_t bits, int protocol)
{
	if (protocol == PROTOCOL_Q2TEST_VERSION)
	{
		static const uint64_t convert[] = {
			U_ORIGIN1,           /* 0 */
			U_ORIGIN2,           /* 1 */
			U_ORIGIN3,           /* 2 */
			U_FRAME8,            /* 3 */
			0,                   /* 4 */
			0,                   /* 5 */
			0,                   /* 6 */
			0,                   /* 7 */
			U_ANGLE1,            /* 8 */
			U_ANGLE2,            /* 9 */
			U_ANGLE3,            /* 10 */
			U_MODEL,             /* 11 */
			U_RENDERFX8,         /* 12 */
			U_SKIN8,             /* 13 */
			U_EFFECTS8,          /* 14 */
			0,                   /* 15 */
			U_FRAME16,           /* 16 */
			U_RENDERFX16,        /* 17 */
			U_EFFECTS16,         /* 18 */
			U_MODEL2,            /* 19 */
			U_MODEL3,            /* 20 */
			U_MODEL4,            /* 21 */
			U_OLDORIGIN,         /* 22 */
			U_SKIN8 | U_SKIN16,  /* 23 */
			U_SOUND,             /* 24 */
		};

		return P_EntityBitsConvertFlags(bits, convert, ARRLEN(convert));
	}

	return bits;
}

unsigned
P_PlayerInfoFlagsConvert(unsigned flags, int protocol)
{
	if (protocol == PROTOCOL_Q2TEST_VERSION)
	{
		static const uint64_t convert[] = {
			PS_BLEND,       /* 0x0001 */
			PS_FOV,         /* 0x0002 */
			PS_WEAPONINDEX, /* 0x0004 */
			PS_WEAPONFRAME, /* 0x0008 */
			0,              /* 0x0010 */
			0,              /* 0x0020 */
			0,              /* 0x0040 */
			PS_RDFLAGS,     /* 0x0080 */
			0,              /* 0x0100 */
			0,              /* 0x0200 */
			0,              /* 0x0400 */
			0,              /* 0x0800 */
			0,              /* 0x1000 */
			0,              /* 0x2000 */
			0,              /* 0x4000 */
			0,              /* 0x8000 */
		};

		return P_EntityBitsConvertFlags(
			flags & 0xffffU, convert, ARRLEN(convert));
	}

	return flags;
}

unsigned
P_EntityEffectsConvert(unsigned effects, int protocol)
{
	if (protocol == PROTOCOL_Q2TEST_VERSION)
	{
		static const uint64_t convert[] = {
			EF_ROTATE,       /* 0x0001 */
			EF_GIB,          /* 0x0002 */
			0,               /* 0x0004 */
			EF_BLASTER,      /* 0x0008 */
			EF_ROCKET,       /* 0x0010 */
			EF_GRENADE,      /* 0x0020 */
			EF_FLIES,        /* 0x0040 */
			0,               /* 0x0080 */
			EF_BFG,          /* 0x0100 */
			0,               /* 0x0200 */
			0,               /* 0x0400 */
			EF_ANIM01,       /* 0x0800 */
			EF_ANIM23,       /* 0x1000 */
			EF_ANIM01,       /* 0x2000 */
			EF_ANIM_ALL,     /* 0x4000 */
			EF_ANIM_ALLFAST, /* 0x8000 */
		};

		return P_EntityBitsConvertFlags(
			effects & 0xffffU, convert, ARRLEN(convert));
	}

	return effects;
}

int
P_EntityRenderfxConvert(int renderfx, int protocol)
{
	if (protocol == PROTOCOL_Q2TEST_VERSION)
	{
		static const uint64_t convert[] = {
			RF_MINLIGHT,     /* 0x0001 */
			RF_VIEWERMODEL,  /* 0x0002 */
			RF_WEAPONMODEL,  /* 0x0004 */
			RF_FULLBRIGHT,   /* 0x0008 */
			RF_DEPTHHACK,    /* 0x0010 */
			RF_TRANSLUCENT,  /* 0x0020 */
			RF_FRAMELERP,    /* 0x0040 */
			RF_BEAM,         /* 0x0080 */
			0,               /* 0x0100 */
			0,               /* 0x0200 */
			0,               /* 0x0400 */
			RF_GLOW,         /* 0x0800 */
			0,               /* 0x1000 */
			0,               /* 0x2000 */
			0,               /* 0x4000 */
			0,               /* 0x8000 */
		};

		return P_EntityBitsConvertFlags(
			renderfx & 0xffffU, convert, ARRLEN(convert));
	}

	return renderfx;
}
