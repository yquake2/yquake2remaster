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
 * This file implements the entity and network protocol parsing
 *
 * =======================================================================
 */

#include "header/client.h"
#include "input/header/input.h"
#include "../common/unzip/miniz/miniz.h"

static int bitcounts[64]; /* just for protocol profiling */

enum
{
	Q1_SVC_BAD,
	Q1_SVC_NOP,
	Q1_SVC_DISCONNECT,
	Q1_SVC_UPDATESTAT,
	Q1_SVC_VERSION,
	Q1_SVC_SETVIEW,
	Q1_SVC_SOUND,
	Q1_SVC_TIME,
	Q1_SVC_PRINT,
	Q1_SVC_STUFFTEXT,
	Q1_SVC_SETANGLE,
	Q1_SVC_SERVERINFO,
	Q1_SVC_LIGHTSTYLE,
	Q1_SVC_UPDATENAME,
	Q1_SVC_UPDATEFRAGS,
	Q1_SVC_CLIENTDATA,
	Q1_SVC_STOPSOUND,
	Q1_SVC_UPDATECOLORS,
	Q1_SVC_PARTICLE,
	Q1_SVC_DAMAGE,
	Q1_SVC_SPAWNSTATIC,
	Q1_SVC_SPAWNBASELINE = 22,
	Q1_SVC_TEMP_ENTITY,
	Q1_SVC_SETPAUSE,
	Q1_SVC_SIGNONNUM,
	Q1_SVC_CENTERPRINT,
	Q1_SVC_KILLEDMONSTER,
	Q1_SVC_FOUNDSECRET,
	Q1_SVC_SPAWNSTATICSOUND,
	Q1_SVC_INTERMISSION,
	Q1_SVC_FINALE,
	Q1_SVC_CDTRACK,
	Q1_SVC_SELLSCREEN,
	Q1_SVC_CUTSCENE
};

static const char *q1_svc_strings[] = {
	"svc_bad",
	"svc_nop",
	"svc_disconnect",
	"svc_updatestat",
	"svc_version",
	"svc_setview",
	"svc_sound",
	"svc_time",
	"svc_print",
	"svc_stufftext",
	"svc_setangle",
	"svc_serverinfo",
	"svc_lightstyle",
	"svc_updatename",
	"svc_updatefrags",
	"svc_clientdata",
	"svc_stopsound",
	"svc_updatecolors",
	"svc_particle",
	"svc_damage",
	"svc_spawnstatic",
	"svc_reserved21",
	"svc_spawnbaseline",
	"svc_temp_entity",
	"svc_setpause",
	"svc_signonnum",
	"svc_centerprint",
	"svc_killedmonster",
	"svc_foundsecret",
	"svc_spawnstaticsound",
	"svc_intermission",
	"svc_finale",
	"svc_cdtrack",
	"svc_sellscreen",
	"svc_cutscene"
};

enum
{
	Q1_U_MOREBITS = 1 << 0,
	Q1_U_ORIGIN1 = 1 << 1,
	Q1_U_ORIGIN2 = 1 << 2,
	Q1_U_ORIGIN3 = 1 << 3,
	Q1_U_ANGLE2 = 1 << 4,
	Q1_U_STEP = 1 << 5,
	Q1_U_FRAME = 1 << 6,
	Q1_U_SIGNAL = 1 << 7,
	Q1_U_ANGLE1 = 1 << 8,
	Q1_U_ANGLE3 = 1 << 9,
	Q1_U_MODEL = 1 << 10,
	Q1_U_COLORMAP = 1 << 11,
	Q1_U_SKIN = 1 << 12,
	Q1_U_EFFECTS = 1 << 13,
	Q1_U_LONGENTITY = 1 << 14
};

enum
{
	Q1_SU_VIEWHEIGHT = 1 << 0,
	Q1_SU_IDEALPITCH = 1 << 1,
	Q1_SU_PUNCH1 = 1 << 2,
	Q1_SU_VELOCITY1 = 1 << 5,
	Q1_SU_ITEMS = 1 << 9,
	Q1_SU_ONGROUND = 1 << 10,
	Q1_SU_INWATER = 1 << 11,
	Q1_SU_WEAPONFRAME = 1 << 12,
	Q1_SU_ARMOR = 1 << 13,
	Q1_SU_WEAPON = 1 << 14
};

#define Q1_DEFAULT_VIEWHEIGHT 22

enum
{
	Q1_SND_VOLUME = 1 << 0,
	Q1_SND_ATTENUATION = 1 << 1
};

enum
{
	Q1_TE_SPIKE,
	Q1_TE_SUPERSPIKE,
	Q1_TE_GUNSHOT,
	Q1_TE_EXPLOSION,
	Q1_TE_TAREXPLOSION,
	Q1_TE_LIGHTNING1,
	Q1_TE_LIGHTNING2,
	Q1_TE_WIZSPIKE,
	Q1_TE_KNIGHTSPIKE,
	Q1_TE_LIGHTNING3,
	Q1_TE_LAVASPLASH,
	Q1_TE_TELEPORT,
	Q1_TE_EXPLOSION2,
	Q1_TE_BEAM
};

static qboolean q1_entity_seen[MAX_CL_ENTNUM + 1];
static entity_xstate_t q1_static_entities[256];
static int q1_num_static_entities;
static int q1_viewentity = 1;
static float q1_server_time;
static player_xstate_t q1_playerstate;

static void
CL_Q1ShowNetCommand(int command)
{
	if (cl_shownet->value < 2)
	{
		return;
	}

	if (command < 0 || command >= ARRLEN(q1_svc_strings))
	{
		Com_Printf("%3i:BAD Q1 CMD %i\n", net_message.readcount - 1,
			command);
		return;
	}

	Com_Printf("%3i:%s\n", net_message.readcount - 1,
		q1_svc_strings[command]);
}

void
CL_ResetQ1Demo(void)
{
	memset(q1_entity_seen, 0, sizeof(q1_entity_seen));
	memset(q1_static_entities, 0, sizeof(q1_static_entities));
	memset(&q1_playerstate, 0, sizeof(q1_playerstate));
	q1_num_static_entities = 0;
	q1_viewentity = 1;
	q1_server_time = 0.0f;
}

static float
CL_Q1ReadCoord(void)
{
	return MSG_ReadShort(&net_message) * 0.125f;
}

static float
CL_Q1ReadAngle(void)
{
	return (MSG_ReadByte(&net_message) & 255) * (360.0f / 256.0f);
}

static void
CL_Q1ReadPosition(vec3_t position)
{
	int i;

	for (i = 0; i < 3; i++)
	{
		position[i] = CL_Q1ReadCoord();
	}
}

static void
CL_Q1ReadAngles(vec3_t angles)
{
	int i;

	for (i = 0; i < 3; i++)
	{
		angles[i] = CL_Q1ReadAngle();
	}
}

static void
CL_Q1ReadBaseline(entity_xstate_t *state, int number)
{
	memset(state, 0, sizeof(*state));
	state->number = number;
	state->modelindex = MSG_ReadByte(&net_message);
	if (state->modelindex < 0 || state->modelindex >= MAX_MODELS)
	{
		Com_Error(ERR_DROP, "Invalid Quake 1 baseline model index %d",
			state->modelindex);
		return;
	}
	state->frame = MSG_ReadByte(&net_message);
	MSG_ReadByte(&net_message); /* colormap */
	state->skinnum = MSG_ReadByte(&net_message);
	CL_Q1ReadPosition(state->origin);
	CL_Q1ReadAngles(state->angles);
	VectorCopy(state->origin, state->old_origin);
	VectorSet(state->scale, 1.0f, 1.0f, 1.0f);
	state->rr_alpha = 1.0f;
}

static void
CL_Q1ParseServerInfo(void)
{
	char levelname[MAX_CONFIGSTRING];
	const char *value;
	int protocol, maxclients, index;

	protocol = MSG_ReadLong(&net_message);
	if (protocol != PROTOCOL_QUAKE1_VERSION)
	{
		Com_Error(ERR_DROP, "Unsupported Quake 1 demo protocol %d", protocol);
		return;
	}

	maxclients = MSG_ReadByte(&net_message);
	MSG_ReadByte(&net_message);
	value = MSG_ReadString(&net_message);
	Q_strlcpy(levelname, value, sizeof(levelname));

	if (maxclients < 1 || maxclients > MAX_CLIENTS)
	{
		Com_Error(ERR_DROP, "Invalid Quake 1 maxclients value %d", maxclients);
		return;
	}

	CL_ClearState();
	CL_ResetQ1Demo();
	cls.serverProtocol = PROTOCOL_QUAKE1_VERSION;
	cls.state = ca_connected;
	cls.q1demosignon = 0;
	cl.frame_msec = 100;
	cl.playernum = 0;
	Q_strlcpy(cl.configstrings[CS_NAME], levelname,
		sizeof(cl.configstrings[CS_NAME]));
	Com_sprintf(cl.configstrings[CS_MAXCLIENTS],
		sizeof(cl.configstrings[CS_MAXCLIENTS]), "%d", maxclients);

	for (index = 1; index < MAX_MODELS; index++)
	{
		value = MSG_ReadString(&net_message);
		if (!value[0])
		{
			break;
		}
		if (index >= MAX_CONFIGSTRINGS - CS_MODELS)
		{
			Com_Error(ERR_DROP, "Too many Quake 1 model precaches");
			return;
		}
		Q_strlcpy(cl.configstrings[CS_MODELS + index], value,
			sizeof(cl.configstrings[0]));
	}
	if (index == MAX_MODELS)
	{
		Com_Error(ERR_DROP, "Too many Quake 1 model precaches");
		return;
	}

	for (index = 1; index < MAX_SOUNDS; index++)
	{
		value = MSG_ReadString(&net_message);
		if (!value[0])
		{
			break;
		}
		if (index >= MAX_CONFIGSTRINGS - CS_SOUNDS)
		{
			Com_Error(ERR_DROP, "Too many Quake 1 sound precaches");
			return;
		}
		Q_strlcpy(cl.configstrings[CS_SOUNDS + index], value,
			sizeof(cl.configstrings[0]));
	}

	if (index == MAX_SOUNDS)
	{
		Com_Error(ERR_DROP, "Too many Quake 1 sound precaches");
		return;
	}

	Com_Printf("Quake 1 demo: %s\n", levelname);
}

static void
CL_Q1ParseClientData(void)
{
	int bits, i, viewheight, health, armor, ammo, shells, nails, rockets, cells;
	int weaponframe, weapon, activeweapon;

	bits = (unsigned short)MSG_ReadShort(&net_message);
	viewheight = (bits & Q1_SU_VIEWHEIGHT) ?
		MSG_ReadChar(&net_message) : Q1_DEFAULT_VIEWHEIGHT;

	if (bits & Q1_SU_IDEALPITCH)
	{
		MSG_ReadChar(&net_message);
	}

	for (i = 0; i < 3; i++)
	{
		if (bits & (Q1_SU_PUNCH1 << i))
		{
			q1_playerstate.kick_angles[i] = MSG_ReadChar(&net_message);
		}
		else
		{
			q1_playerstate.kick_angles[i] = 0.0f;
		}

		if (bits & (Q1_SU_VELOCITY1 << i))
		{
			MSG_ReadChar(&net_message);
		}
	}

	MSG_ReadLong(&net_message);

	weaponframe = (bits & Q1_SU_WEAPONFRAME) ?
		MSG_ReadByte(&net_message) : 0;
	armor = (bits & Q1_SU_ARMOR) ? MSG_ReadByte(&net_message) : 0;
	weapon = (bits & Q1_SU_WEAPON) ? MSG_ReadByte(&net_message) : 0;
	health = MSG_ReadShort(&net_message);
	ammo = MSG_ReadByte(&net_message);
	shells = MSG_ReadByte(&net_message);
	nails = MSG_ReadByte(&net_message);
	rockets = MSG_ReadByte(&net_message);
	cells = MSG_ReadByte(&net_message);
	activeweapon = MSG_ReadByte(&net_message);

	q1_playerstate.viewoffset[0] = 0.0f;
	q1_playerstate.viewoffset[1] = 0.0f;
	q1_playerstate.viewoffset[2] = viewheight;
	q1_playerstate.gunindex = weapon;
	q1_playerstate.gunframe = weaponframe;
	q1_playerstate.fov = 90.0f;
	q1_playerstate.stats[STAT_HEALTH] = health;
	q1_playerstate.stats[STAT_AMMO] = ammo;
	q1_playerstate.stats[STAT_ARMOR] = armor;
	q1_playerstate.stats[STAT_HEALTH_ICON] = 0;
	q1_playerstate.stats[STAT_AMMO_ICON] = 0;
	q1_playerstate.stats[STAT_ARMOR_ICON] = 0;

	(void)shells;
	(void)nails;
	(void)rockets;
	(void)cells;
	(void)activeweapon;
}

static void
CL_Q1ParseUpdate(int bits)
{
	centity_t *cent;
	entity_xstate_t state;
	int number, value;

	if (bits & Q1_U_MOREBITS)
	{
		bits |= MSG_ReadByte(&net_message) << 8;
	}

	number = (bits & Q1_U_LONGENTITY) ?
		(unsigned short)MSG_ReadShort(&net_message) :
		MSG_ReadByte(&net_message);
	if (number < 0 || number > MAX_CL_ENTNUM)
	{
		Com_Error(ERR_DROP, "Invalid Quake 1 entity number %d", number);
		return;
	}

	cent = CL_AllocEntity(number);
	if (!cent)
	{
		Com_Error(ERR_DROP, "Could not allocate Quake 1 entity %d", number);
		return;
	}

	state = cent->current;
	state.number = number;
	VectorCopy(cent->current.origin, state.old_origin);

	if (bits & Q1_U_MODEL)
	{
		value = MSG_ReadByte(&net_message);
		if (value < 0 || value >= MAX_MODELS)
		{
			Com_Error(ERR_DROP, "Invalid Quake 1 model index %d", value);
			return;
		}
		state.modelindex = value;
	}
	if (bits & Q1_U_FRAME)
	{
		state.frame = MSG_ReadByte(&net_message);
	}
	if (bits & Q1_U_COLORMAP)
	{
		MSG_ReadByte(&net_message);
	}
	if (bits & Q1_U_SKIN)
	{
		state.skinnum = MSG_ReadByte(&net_message);
	}
	if (bits & Q1_U_EFFECTS)
	{
		value = MSG_ReadByte(&net_message);
		state.effects = 0;
		if (value & 64)
		{
			state.effects |= EF_ROCKET;
		}
		if (value & 128)
		{
			state.effects |= EF_GRENADE;
		}
		if (value & 16)
		{
			state.effects |= EF_FLAG1;
		}
		if (value & 32)
		{
			state.effects |= EF_FLAG2;
		}
	}

	if (bits & Q1_U_ORIGIN1)
	{
		state.origin[0] = CL_Q1ReadCoord();
	}
	if (bits & Q1_U_ANGLE1)
	{
		state.angles[0] = CL_Q1ReadAngle();
	}
	if (bits & Q1_U_ORIGIN2)
	{
		state.origin[1] = CL_Q1ReadCoord();
	}
	if (bits & Q1_U_ANGLE2)
	{
		state.angles[1] = CL_Q1ReadAngle();
	}
	if (bits & Q1_U_ORIGIN3)
	{
		state.origin[2] = CL_Q1ReadCoord();
	}
	if (bits & Q1_U_ANGLE3)
	{
		state.angles[2] = CL_Q1ReadAngle();
	}

	VectorSet(state.scale, 1.0f, 1.0f, 1.0f);
	state.rr_alpha = 1.0f;
	cent->prev = cent->current;
	cent->current = state;
	cent->serverframe = cl.frame.serverframe + 1;
	q1_entity_seen[number] = true;
}

static void
CL_Q1ParseSound(void)
{
	vec3_t position;
	int flags, volume, attenuation, channel, sound;

	flags = MSG_ReadByte(&net_message);
	volume = (flags & Q1_SND_VOLUME) ?
		MSG_ReadByte(&net_message) : DEFAULT_SOUND_PACKET_VOLUME;
	attenuation = (flags & Q1_SND_ATTENUATION) ?
		MSG_ReadByte(&net_message) : 64;
	channel = (unsigned short)MSG_ReadShort(&net_message);
	sound = MSG_ReadByte(&net_message);
	CL_Q1ReadPosition(position);

	if ((sound < 0) || (sound >= MAX_SOUNDS))
	{
		Com_Error(ERR_DROP, "Invalid Quake 1 sound index %d", sound);
		return;
	}

	if (cl.sound_precache[sound])
	{
		S_StartSound(position, channel >> 3, channel & 7,
			cl.sound_precache[sound], volume / 255.0f,
			attenuation / 64.0f, 0.0f);
	}
}

static void
CL_Q1ParseTempEntity(void)
{
	vec3_t position;
	int type;

	type = MSG_ReadByte(&net_message);
	switch (type)
	{
		case Q1_TE_SPIKE:
		case Q1_TE_SUPERSPIKE:
		case Q1_TE_GUNSHOT:
		case Q1_TE_EXPLOSION:
		case Q1_TE_TAREXPLOSION:
		case Q1_TE_WIZSPIKE:
		case Q1_TE_KNIGHTSPIKE:
		case Q1_TE_LAVASPLASH:
		case Q1_TE_TELEPORT:
			CL_Q1ReadPosition(position);
			break;

		case Q1_TE_EXPLOSION2:
			CL_Q1ReadPosition(position);
			MSG_ReadByte(&net_message);
			MSG_ReadByte(&net_message);
			break;

		case Q1_TE_LIGHTNING1:
		case Q1_TE_LIGHTNING2:
		case Q1_TE_LIGHTNING3:
		case Q1_TE_BEAM:
			MSG_ReadShort(&net_message);
			CL_Q1ReadPosition(position);
			CL_Q1ReadPosition(position);
			break;

		default:
			Com_Error(ERR_DROP, "Unknown Quake 1 temp entity %d", type);
			return;
	}

}

static void
CL_Q1FinishMessage(void)
{
	frame_t next;
	int i, count;
	centity_t *view;

	memset(&next, 0, sizeof(next));
	next.serverframe = cl.frame.serverframe + 1;
	next.servertime = (int)(q1_server_time * 1000.0f);
	next.deltaframe = -1;
	next.valid = true;
	next.playerstate = q1_playerstate;
	next.playerstate.pmove.pm_type = PM_FREEZE;
	next.playerstate.pmove.pm_flags |= PMF_NO_PREDICTION;
	next.playerstate.fov = 90.0f;
	next.parse_entities = cl.parse_entities;
	count = 0;

	for (i = 0; i < cl_numentities; i++)
	{
		if (!q1_entity_seen[i] || !cl_entities[i].current.modelindex)
		{
			continue;
		}
		if (count >= MAX_PARSE_ENTITIES - 256)
		{
			Com_Error(ERR_DROP, "Too many Quake 1 entities in demo frame");
			return;
		}
		cl_parse_entities[cl.parse_entities++ & (MAX_PARSE_ENTITIES - 1)] =
			cl_entities[i].current;
		count++;
	}

	for (i = 0; i < q1_num_static_entities; i++)
	{
		int number;
		centity_t *cent;

		if (count >= MAX_PARSE_ENTITIES)
		{
			Com_Error(ERR_DROP, "Too many Quake 1 static entities in demo frame");
			return;
		}

		number = MAX_EDICTS + 512 + i;
		cent = CL_AllocEntity(number);
		if (!cent)
		{
			Com_Error(ERR_DROP, "Could not allocate Quake 1 static entity");
			return;
		}
		cent->prev = cent->current;
		cent->current = q1_static_entities[i];
		cent->current.number = number;
		cl_parse_entities[cl.parse_entities++ & (MAX_PARSE_ENTITIES - 1)] =
			cent->current;
		count++;
	}

	next.num_entities = count;
	view = CL_AllocEntity(q1_viewentity);
	if (view)
	{
		for (i = 0; i < 3; i++)
		{
			next.origin[i] = (int)(view->current.origin[i] * 8.0f);
			next.playerstate.pmove.origin[i] = next.origin[i];
		}
	}

	next.playerstate.viewangles[0] = q1_playerstate.viewangles[0];
	next.playerstate.viewangles[1] = q1_playerstate.viewangles[1];
	next.playerstate.viewangles[2] = q1_playerstate.viewangles[2];
	cl.frames[cl.frame.serverframe & UPDATE_MASK] = cl.frame;
	cl.frame = next;
	memset(q1_entity_seen, 0, sizeof(q1_entity_seen));
}

static void
CL_ParseQuake1ServerMessage(void)
{
	int command, i, stat, value;
	char *text;

	MSG_BeginReading(&net_message);
	while (net_message.readcount < net_message.cursize)
	{
		command = MSG_ReadByte(&net_message);
		if (command < 0)
		{
			break;
		}

		if (command & Q1_U_SIGNAL)
		{
			if (cl_shownet->value >= 2)
			{
				Com_Printf("%3i:entity update bits 0x%04x\n",
					net_message.readcount - 1, command);
			}
			CL_Q1ParseUpdate(command & 127);
			if (net_message.readcount > net_message.cursize)
			{
				Com_Error(ERR_DROP, "Truncated Quake 1 entity update");
				return;
			}
			continue;
		}

		CL_Q1ShowNetCommand(command);

		switch (command)
		{
			case Q1_SVC_NOP:
				break;

			case Q1_SVC_DISCONNECT:
				CL_StopQ1Demo();
				return;

			case Q1_SVC_UPDATESTAT:
				stat = MSG_ReadByte(&net_message);
				value = MSG_ReadLong(&net_message);
				switch (stat)
				{
					case 0: q1_playerstate.stats[STAT_HEALTH] = value; break;
					case 1: q1_playerstate.stats[STAT_FRAGS] = value; break;
					case 3: q1_playerstate.stats[STAT_AMMO] = value; break;
					case 4: q1_playerstate.stats[STAT_ARMOR] = value; break;
					default: break;
				}
				break;

			case Q1_SVC_VERSION:
				value = MSG_ReadLong(&net_message);
				if (value != PROTOCOL_QUAKE1_VERSION)
				{
					Com_Error(ERR_DROP, "Unsupported Quake 1 demo protocol %d", value);
					return;
				}
				break;

			case Q1_SVC_SETVIEW:
				q1_viewentity = (unsigned short)MSG_ReadShort(&net_message);
				if (q1_viewentity < 1 || q1_viewentity > MAX_CL_ENTNUM)
				{
					Com_Error(ERR_DROP, "Invalid Quake 1 view entity %d",
						q1_viewentity);
					return;
				}
				cl.playernum = q1_viewentity - 1;
				break;

			case Q1_SVC_SOUND:
				CL_Q1ParseSound();
				break;

			case Q1_SVC_TIME:
				q1_server_time = MSG_ReadFloat(&net_message);
				if (!isfinite(q1_server_time) || q1_server_time < 0.0f ||
					q1_server_time > (float)(INT_MAX / 1000))
				{
					Com_Error(ERR_DROP, "Invalid Quake 1 demo time");
					return;
				}
				break;

			case Q1_SVC_PRINT:
				MSG_ReadByte(&net_message);
				Com_Printf("%s", MSG_ReadString(&net_message));
				break;

			case Q1_SVC_STUFFTEXT:
				MSG_ReadString(&net_message);
				break;

			case Q1_SVC_SETANGLE:
				CL_Q1ReadAngles(q1_playerstate.viewangles);
				break;

			case Q1_SVC_SERVERINFO:
				CL_Q1ParseServerInfo();
				break;

			case Q1_SVC_LIGHTSTYLE:
				i = MSG_ReadByte(&net_message);
				text = MSG_ReadString(&net_message);
				if (i < 0 || i >= MAX_LIGHTSTYLES)
				{
					Com_Error(ERR_DROP, "Invalid Quake 1 lightstyle %d", i);
					return;
				}
				Q_strlcpy(cl.configstrings[CS_LIGHTS + i], text,
					sizeof(cl.configstrings[0]));
				CL_SetLightstyle(i);
				break;

			case Q1_SVC_UPDATENAME:
				MSG_ReadByte(&net_message);
				MSG_ReadString(&net_message);
				break;

			case Q1_SVC_UPDATEFRAGS:
				MSG_ReadByte(&net_message);
				MSG_ReadShort(&net_message);
				break;

			case Q1_SVC_CLIENTDATA:
				CL_Q1ParseClientData();
				break;

			case Q1_SVC_STOPSOUND:
				MSG_ReadShort(&net_message);
				break;

			case Q1_SVC_UPDATECOLORS:
				MSG_ReadByte(&net_message);
				MSG_ReadByte(&net_message);
				break;

			case Q1_SVC_PARTICLE:
				{
					vec3_t origin, direction;
					int color, count;

					CL_Q1ReadPosition(origin);
					for (i = 0; i < 3; i++)
					{
						direction[i] = MSG_ReadChar(&net_message) * (1.0f / 16.0f);
					}
					count = MSG_ReadByte(&net_message);
					color = MSG_ReadByte(&net_message);
					CL_ParticleEffect(origin, direction, color, color, count);
				}
				break;

			case Q1_SVC_DAMAGE:
				{
					vec3_t source;

					MSG_ReadByte(&net_message);
					MSG_ReadByte(&net_message);
					CL_Q1ReadPosition(source);
				}
				break;

			case Q1_SVC_SPAWNSTATIC:
				if (q1_num_static_entities >= ARRLEN(q1_static_entities))
				{
					Com_Error(ERR_DROP, "Too many Quake 1 static entities");
					return;
				}
				CL_Q1ReadBaseline(&q1_static_entities[q1_num_static_entities],
					MAX_EDICTS + 512 + q1_num_static_entities);
				q1_num_static_entities++;
				break;

			case Q1_SVC_SPAWNBASELINE:
				value = (unsigned short)MSG_ReadShort(&net_message);
				if (value < 0 || value > MAX_CL_ENTNUM)
				{
					Com_Error(ERR_DROP, "Invalid Quake 1 baseline entity %d", value);
					return;
				}
				{
					centity_t *cent = CL_AllocEntity(value);
					if (!cent)
					{
						Com_Error(ERR_DROP, "Could not allocate Quake 1 baseline");
						return;
					}
					CL_Q1ReadBaseline(&cent->baseline, value);
					cent->current = cent->baseline;
				}
				break;

			case Q1_SVC_TEMP_ENTITY:
				CL_Q1ParseTempEntity();
				break;

			case Q1_SVC_SETPAUSE:
				MSG_ReadByte(&net_message);
				break;

			case Q1_SVC_SIGNONNUM:
				cls.q1demosignon = MSG_ReadByte(&net_message);
				if (cl_shownet->value >= 2)
				{
					Com_Printf("%3i:signon stage %d\n",
						net_message.readcount - 1, cls.q1demosignon);
				}
				if ((cls.q1demosignon >= 3) &&
					(cls.state != ca_active))
				{
					unsigned map_checksum;

					CM_LoadMap(cl.configstrings[CS_MODELS + 1], true,
						&map_checksum);
					CL_RegisterSounds();
					cls.state = ca_active;
					cl.refresh_prepped = false;
					cl.sound_prepped = true;
				}
				break;

			case Q1_SVC_CENTERPRINT:
				SCR_CenterPrint(MSG_ReadString(&net_message));
				break;

			case Q1_SVC_KILLEDMONSTER:
			case Q1_SVC_FOUNDSECRET:
				break;

			case Q1_SVC_SPAWNSTATICSOUND:
				{
					vec3_t position;
					int sound, volume, attenuation;

					CL_Q1ReadPosition(position);
					sound = MSG_ReadByte(&net_message);
					volume = MSG_ReadByte(&net_message);
					attenuation = MSG_ReadByte(&net_message);
					if (sound >= 0 && sound < MAX_SOUNDS &&
						cl.sound_precache[sound])
					{
						S_StartSound(position, 0, 0, cl.sound_precache[sound],
							volume / 255.0f, attenuation / 64.0f, 0.0f);
					}
				}
				break;

			case Q1_SVC_INTERMISSION:
				break;

			case Q1_SVC_FINALE:
			case Q1_SVC_CUTSCENE:
				SCR_CenterPrint(MSG_ReadString(&net_message));
				break;

			case Q1_SVC_CDTRACK:
				value = MSG_ReadByte(&net_message);
				Com_sprintf(cl.configstrings[CS_CDTRACK],
					sizeof(cl.configstrings[CS_CDTRACK]), "%d", value);
				MSG_ReadByte(&net_message);
				OGG_PlayTrack(cl.configstrings[CS_CDTRACK], true, true);
				break;

			case Q1_SVC_SELLSCREEN:
				break;

			default:
				Com_Error(ERR_DROP, "Unknown Quake 1 server command %d", command);
				return;
		}

		if (net_message.readcount > net_message.cursize)
		{
			Com_Error(ERR_DROP, "Truncated Quake 1 demo message");
			return;
		}
	}

	if (cl_shownet->value >= 2)
	{
		Com_Printf("%3i:END OF MESSAGE\n", net_message.readcount);
	}

	if (cls.q1demoplayback)
	{
		CL_Q1FinishMessage();
	}
}

static const char *svc_strings[] = {
	"svc_bad",

	"svc_muzzleflash",
	"svc_muzzlflash2",
	"svc_temp_entity",
	"svc_layout",
	"svc_inventory",

	"svc_nop",
	"svc_disconnect",
	"svc_reconnect",
	"svc_sound",
	"svc_print",
	"svc_stufftext",
	"svc_serverdata",
	"svc_configstring",
	"svc_spawnbaseline",
	"svc_centerprint",
	"svc_download",
	"svc_playerinfo",
	"svc_packetentities",
	"svc_deltapacketentities",
	"svc_frame",

	/* Quake 2 ReRelease */
	"svc_splitclient",
	"svc_configblast",
	"svc_spawnbaselineblast",
	"svc_level_restart",
	"svc_damage",
	"svc_locprint",
	"svc_fog",
	"svc_waitingforplayers",
	"svc_bot_chat",
	"svc_poi",
	"svc_help_path",
	"svc_muzzleflash3",
	"svc_achievement",

	/* Quake World */
	"svc_chokecount",

	/* Heretic 2 */
	"svc_levelmsg_centerprint",
	"svc_changecdtrack",
	"svc_framenum",
};

void
CL_RegisterSounds(void)
{
	int i;

	S_BeginRegistration();
	CL_RegisterTEntSounds();

	for (i = 1; i < MAX_SOUNDS; i++)
	{
		if (!cl.configstrings[CS_SOUNDS + i][0])
		{
			break;
		}

		cl.sound_precache[i] = S_RegisterSound(cl.configstrings[CS_SOUNDS + i]);
		IN_Update();
	}

	S_EndRegistration();
}

static int
CL_ParseEntityBitsH2Demo(uint64_t *bits)
{
	int i, mask, number;
	uint64_t total = 0;

	mask = MSG_ReadByte(&net_message);
	if (mask < 0)
	{
		Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
		return 0;
	}

	for (i = 0; i < 5; i++)
	{
		if (mask & (1 << i))
		{
			int b;

			b = MSG_ReadByte(&net_message);
			if (b < 0)
			{
				Com_Error(ERR_FATAL, "%s: unexpected message end", __func__);
				return 0;
			}

			total |= (uint64_t)b << (i * 8);
		}
	}

	if (total & (1LL << 30)) /* Heretic 2 U_NUMBER16 */
	{
		number = MSG_ReadShort(&net_message);
	}
	else
	{
		number = MSG_ReadByte(&net_message);
	}

	if (number < 0)
	{
		Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
		return 0;
	}

	/* Heretic 2 flags is not converted yet */
	/* count the bits for net profiling */
	for (i = 0; i < ARRLEN(bitcounts); i++)
	{
		if (total & (1ULL << i))
		{
			bitcounts[i]++;
		}
	}

	*bits = total;
	return number;
}

static unsigned
CL_ParseEntityBitsQ2Test(uint64_t *bits)
{
	int i, number, extra_bytes, packed;
	uint64_t total;

	packed = MSG_ReadShort(&net_message);
	if (packed < 0)
	{
		Com_Error(ERR_FATAL, "%s: unexpected message end", __func__);
		return 0;
	}

	total = (short)packed & 0x0f;
	extra_bytes = ((short)packed >> 4) & 0x03;
	number = ((short)packed) >> 6;

	for (i = 0; i < extra_bytes; i++)
	{
		int b;

		b = MSG_ReadByte(&net_message);
		if (b < 0)
		{
			Com_Error(ERR_FATAL, "%s: unexpected message end", __func__);
			return 0;
		}

		total |= (uint64_t)b << ((i + 1) * 8);
	}

	total = P_EntityBitsConvert(total, cls.serverProtocol);

	/* count the bits for net profiling */
	for (i = 0; i < ARRLEN(bitcounts); i++)
	{
		if (total & (1ULL << i))
		{
			bitcounts[i]++;
		}
	}

	*bits = total;
	return number;
}

static unsigned
CL_ParseEntityBitsQ2RR(uint64_t *bits)
{
	int i, b, number;
	uint64_t total;

	b = MSG_ReadByte(&net_message);
	if (b < 0)
	{
		Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
		return 0;
	}

	total = (uint64_t)b;

	if (total & U_MOREBITS1)
	{
		b = MSG_ReadByte(&net_message);
		if (b < 0)
		{
			Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
			return 0;
		}

		total |= (uint64_t)b << 8;
	}

	if (total & U_MOREBITS2)
	{
		b = MSG_ReadByte(&net_message);
		if (b < 0)
		{
			Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
			return 0;
		}

		total |= (uint64_t)b << 16;
	}

	if (total & U_MOREBITS3)
	{
		b = MSG_ReadByte(&net_message);
		if (b < 0)
		{
			Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
			return 0;
		}

		total |= (uint64_t)b << 24;
	}

	if (total & U_MOREBITS4)
	{
		b = MSG_ReadByte(&net_message);
		if (b < 0)
		{
			Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
			return 0;
		}

		total |= (uint64_t)b << 32;
	}

	/* count the bits for net profiling */
	for (i = 0; i < ARRLEN(bitcounts); i++)
	{
		if (total & (1ULL << i))
		{
			bitcounts[i]++;
		}
	}

	if (total & U_NUMBER16)
	{
		number = MSG_ReadShort(&net_message);
	}
	else
	{
		number = MSG_ReadByte(&net_message);
	}

	if (number < 0)
	{
		Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
		return 0;
	}

	*bits = total;

	return number;
}

/*
 * Returns the entity number and the header bits
 */
static unsigned
CL_ParseEntityBits(uint64_t *bits)
{
	if (cls.serverProtocol == PROTOCOL_Q2TEST_VERSION)
	{
		return CL_ParseEntityBitsQ2Test(bits);
	}
	else if (cls.serverProtocol == PROTOCOL_H2DEMO_VERSION)
	{
		return CL_ParseEntityBitsH2Demo(bits);
	}
	else
	{
		return CL_ParseEntityBitsQ2RR(bits);
	}
}

/*
 * Can go from either a baseline or a previous packet_entity
 */
static void
CL_ParseDelta(const entity_xstate_t *from, entity_xstate_t *to, int number, uint64_t bits)
{
	static const entity_xstate_t es_nullstate = {0};
	entity_xstate_t dummy;

	if (!from)
	{
		from = &es_nullstate;
	}

	if (!to)
	{
		to = &dummy;
	}

	/* set everything to the state we are delta'ing from */
	*to = *from;

	VectorCopy(from->origin, to->old_origin);
	to->number = number;

	if (cls.serverProtocol != PROTOCOL_VERSION &&
		!IS_QIIRR_PROTOCOL(cls.serverProtocol))
	{
		int i;

		/* Always set scale to 1.0f for old clients */
		for (i = 0; i < 3; i++)
		{
			to->scale[i] = 1.0f;
		}
	}

	if (IS_QII97_PROTOCOL(cls.serverProtocol) ||
		(cls.serverProtocol == PROTOCOL_Q2TEST_VERSION) ||
		(IS_QIIRR_PROTOCOL(cls.serverProtocol) && !(bits & U_MODEL16)))
	{
		if (bits & U_MODEL)
		{
			to->modelindex = MSG_ReadByte(&net_message);
			if (to->modelindex == QII97_PLAYER_MODEL)
			{
				to->modelindex = CUSTOM_PLAYER_MODEL;
			}
		}

		if (bits & U_MODEL2)
		{
			to->modelindex2 = MSG_ReadByte(&net_message);
			if (to->modelindex2 == QII97_PLAYER_MODEL)
			{
				to->modelindex2 = CUSTOM_PLAYER_MODEL;
			}
		}

		if (bits & U_MODEL3)
		{
			to->modelindex3 = MSG_ReadByte(&net_message);
		}

		if (bits & U_MODEL4)
		{
			to->modelindex4 = MSG_ReadByte(&net_message);
		}
	}
	else
	{
		if (bits & U_MODEL)
		{
			to->modelindex = MSG_ReadShort(&net_message);
		}

		if (bits & U_MODEL2)
		{
			to->modelindex2 = MSG_ReadShort(&net_message);
		}

		if (bits & U_MODEL3)
		{
			to->modelindex3 = MSG_ReadShort(&net_message);
		}

		if (bits & U_MODEL4)
		{
			to->modelindex4 = MSG_ReadShort(&net_message);
		}
	}

	/* Validate message end error in receive models indexes */
	if (bits & U_MODEL)
	{
		if (to->modelindex < 0)
		{
			Com_Error(ERR_DROP, "%s: unexpected message end, bad modelindex",
				__func__);
		}
	}

	if (bits & U_MODEL2)
	{
		if (to->modelindex2 < 0)
		{
			Com_Error(ERR_DROP, "%s: unexpected message end, bad modelindex2",
				__func__);
		}
	}

	if (bits & U_MODEL3)
	{
		if (to->modelindex3 < 0)
		{
			Com_Error(ERR_DROP, "%s: unexpected message end, bad modelindex3",
				__func__);
		}
	}

	if (bits & U_MODEL4)
	{
		if (to->modelindex4 < 0)
		{
			Com_Error(ERR_DROP, "%s: unexpected message end, bad modelindex4",
				__func__);
		}
	}

	if (bits & U_FRAME8)
	{
		to->frame = MSG_ReadByte(&net_message);
	}

	if (bits & U_FRAME16)
	{
		to->frame = MSG_ReadShort(&net_message);
	}

	/* used for laser colors */
	if ((bits & U_SKIN8) && (bits & U_SKIN16))
	{
		to->skinnum = MSG_ReadLong(&net_message);
	}
	else if (bits & U_SKIN8)
	{
		to->skinnum = MSG_ReadByte(&net_message);
	}
	else if (bits & U_SKIN16)
	{
		to->skinnum = MSG_ReadShort(&net_message);
	}

	if ((bits & (U_EFFECTS8 | U_EFFECTS16)) == (U_EFFECTS8 | U_EFFECTS16) ||
		(bits & U_EFFECTS64))
	{
		to->effects = MSG_ReadLong(&net_message);
	}
	else if (bits & U_EFFECTS8)
	{
		to->effects = MSG_ReadByte(&net_message);
	}
	else if (bits & U_EFFECTS16)
	{
		to->effects = MSG_ReadShort(&net_message);
	}

	/* ReRelease effects */
	if (cls.serverProtocol != PROTOCOL_VERSION)
	{
		if (bits & U_EFFECTS64)
		{
			/* RR22 */
			if ((bits & (U_EFFECTS8 | U_EFFECTS16)) == (U_EFFECTS8 | U_EFFECTS16))
			{
				to->rr_effects = MSG_ReadLong(&net_message);
			}
			else if (bits & U_EFFECTS8)
			{
				to->rr_effects = MSG_ReadByte(&net_message);
			}
			else if (bits & U_EFFECTS16)
			{
				to->rr_effects = MSG_ReadShort(&net_message);
			}
		}
		else
		{
			to->rr_effects = 0;
		}

		to->rr_mesh = 0;
	}
	else
	{
		if ((bits & (U_EFFECTS8 | U_EFFECTS16)) == (U_EFFECTS8 | U_EFFECTS16))
		{
			to->rr_effects = MSG_ReadLong(&net_message);
			to->rr_mesh = MSG_ReadLong(&net_message);
		}
		else if (bits & U_EFFECTS8)
		{
			to->rr_effects = MSG_ReadByte(&net_message);
			to->rr_mesh = MSG_ReadByte(&net_message);
		}
		else if (bits & U_EFFECTS16)
		{
			to->rr_effects = MSG_ReadShort(&net_message);
			to->rr_mesh = MSG_ReadShort(&net_message);
		}
	}

	if ((bits & (U_RENDERFX8 | U_RENDERFX16)) == (U_RENDERFX8 | U_RENDERFX16))
	{
		to->renderfx = MSG_ReadLong(&net_message);
	}
	else if (bits & U_RENDERFX8)
	{
		to->renderfx = MSG_ReadByte(&net_message);
	}
	else if (bits & U_RENDERFX16)
	{
		to->renderfx = MSG_ReadShort(&net_message);
	}

	if (IS_QIIRR_PROTOCOL(cls.serverProtocol) && (bits & U_SOLID))
	{
		to->solid = MSG_ReadLong(&net_message);
	}

	if (bits & U_ORIGIN1)
	{
		if ((cls.serverProtocol == PROTOCOL_RR22_VERSION) && to->solid)
		{
			/* Read to float hack */
			to->origin[0] = MSG_ReadCoord(&net_message, PROTOCOL_RR23_VERSION);
		}
		else
		{
			to->origin[0] = MSG_ReadCoord(&net_message, cls.serverProtocol);
		}
	}

	if (bits & U_ORIGIN2)
	{
		if ((cls.serverProtocol == PROTOCOL_RR22_VERSION) && to->solid)
		{
			/* Read to float hack */
			to->origin[1] = MSG_ReadCoord(&net_message, PROTOCOL_RR23_VERSION);
		}
		else
		{
			to->origin[1] = MSG_ReadCoord(&net_message, cls.serverProtocol);
		}
	}

	if (bits & U_ORIGIN3)
	{
		if ((cls.serverProtocol == PROTOCOL_RR22_VERSION) && to->solid)
		{
			/* Read to float hack */
			to->origin[2] = MSG_ReadCoord(&net_message, PROTOCOL_RR23_VERSION);
		}
		else
		{
			to->origin[2] = MSG_ReadCoord(&net_message, cls.serverProtocol);
		}
	}

	if (bits & U_ANGLE1)
	{
		to->angles[0] = MSG_ReadAngle(&net_message, cls.serverProtocol);
	}

	if (bits & U_ANGLE2)
	{
		to->angles[1] = MSG_ReadAngle(&net_message, cls.serverProtocol);
	}

	if (bits & U_ANGLE3)
	{
		to->angles[2] = MSG_ReadAngle(&net_message, cls.serverProtocol);
	}

	if (bits & U_OLDORIGIN)
	{
		if (cls.serverProtocol == PROTOCOL_RR22_VERSION && to->solid)
		{
			/* read to float */
			MSG_ReadPos(&net_message, to->old_origin, PROTOCOL_VERSION);
		}
		else
		{
			MSG_ReadPos(&net_message, to->old_origin, cls.serverProtocol);
		}
	}

	if (bits & U_SOUND)
	{
		if (IS_QIIRR_PROTOCOL(cls.serverProtocol))
		{
			int sound_word = MSG_ReadShort(&net_message);

			to->sound = sound_word & 0x3fff;

			if (sound_word & SOUND_RR22_ATTENUATION)
			{
				int attenuation;

				attenuation = MSG_ReadByte(&net_message);
				Com_DPrintf("%s: ReRelease attenuation %d",
					__func__, attenuation);
			}

			if (sound_word & SOUND_RR22_VOLUME)
			{
				int volume;

				volume = MSG_ReadByte(&net_message);
				Com_DPrintf("%s: ReRelease volume %d",
					__func__, volume);
			}
		}
		else if (IS_QII97_PROTOCOL(cls.serverProtocol) ||
			(cls.serverProtocol == PROTOCOL_Q2TEST_VERSION))
		{
			to->sound = MSG_ReadByte(&net_message);
		}
		else if (cls.serverProtocol == PROTOCOL_VERSION)
		{
			to->sound = MSG_ReadShort(&net_message);
		}
		else
		{
			Com_Error(ERR_DROP, "%s: unexpected protocol %d",
				__func__, cls.serverProtocol);
		}
	}

	if (bits & U_EVENT)
	{
		to->event = MSG_ReadByte(&net_message);
	}
	else
	{
		to->event = 0;
	}

	if (bits & U_ALPHA)
	{
		if (cls.serverProtocol == PROTOCOL_VERSION)
		{
			to->rr_alpha = MSG_ReadFloat(&net_message);
		}
		else
		{
			to->rr_alpha = MSG_ReadByte(&net_message) / 255.0f;
		}
	}

	if (bits & U_SCALE)
	{
		if (cls.serverProtocol == PROTOCOL_VERSION)
		{
			int i;

			for (i = 0; i < 3; i++)
			{
				to->scale[i] = MSG_ReadFloat(&net_message);
			}
		}
		else
		{
			float scale;

			scale = MSG_ReadByte(&net_message) / 255.0f;
			VectorSet(to->scale, scale, scale, scale);
		}
	}

	if (bits & U_INSTANCE)
	{
		int instance;

		instance = MSG_ReadByte(&net_message);
		Com_DPrintf("%s: ReRelease instance %d", __func__, instance);
	}

	if (bits & U_OWNER)
	{
		int owner;

		owner = MSG_ReadShort(&net_message);
		Com_DPrintf("%s: ReRelease owner %d", __func__, owner);
	}

	if (bits & U_OLDFRAME)
	{
		int oldframe;

		oldframe = MSG_ReadShort(&net_message);
		Com_DPrintf("%s: ReRelease oldframe %d", __func__, oldframe);
	}

	if ((bits & U_SOLID) && !IS_QIIRR_PROTOCOL(cls.serverProtocol))
	{
		to->solid = MSG_ReadShort(&net_message);
	}

	/* Revalidate model indexes limits */
	if (bits & U_MODEL)
	{
		if (to->modelindex >= MAX_MODELS)
		{
			Com_Error(ERR_DROP, "%s: bad modelindex %d", __func__, to->modelindex);
		}
	}

	if ((bits & U_MODEL2) && !(to->renderfx & RF_FLARE))
	{
		if (to->modelindex2 >= MAX_MODELS)
		{
			Com_Error(ERR_DROP, "%s: bad modelindex2 %d", __func__, to->modelindex2);
		}
	}

	if ((bits & U_MODEL3) && !(to->renderfx & RF_FLARE))
	{
		if (to->modelindex3 >= MAX_MODELS)
		{
			Com_Error(ERR_DROP, "%s: bad modelindex3 %d", __func__, to->modelindex3);
		}
	}

	if (bits & U_MODEL4)
	{
		if (to->modelindex4 >= MAX_MODELS)
		{
			Com_Error(ERR_DROP, "%s: bad modelindex4 %d", __func__, to->modelindex4);
		}
	}
}

/*
 * Parses deltas from the given base and adds the resulting entity to
 * the current frame
 */
static void
CL_DeltaEntity(frame_t *frame, int newnum, const entity_xstate_t *old, uint64_t bits)
{
	centity_t dummy, *ent;
	entity_xstate_t *state;

	ent = CL_AllocEntity(newnum);
	if (!ent)
	{
		memset(&dummy, 0, sizeof(dummy));
		ent = &dummy;
	}

	state = &cl_parse_entities[cl.parse_entities & (MAX_PARSE_ENTITIES - 1)];
	cl.parse_entities++;
	frame->num_entities++;

	CL_ParseDelta(old, state, newnum, bits);

	state->effects = P_EntityEffectsConvert(state->effects, cls.serverProtocol);
	state->renderfx = P_EntityRenderfxConvert(state->renderfx, cls.serverProtocol);

	/* some data changes will force no lerping */
	if ((state->modelindex != ent->current.modelindex) ||
		(state->modelindex2 != ent->current.modelindex2) ||
		(state->modelindex3 != ent->current.modelindex3) ||
		(state->modelindex4 != ent->current.modelindex4) ||
		(state->event == EV_PLAYER_TELEPORT) ||
		(state->event == EV_OTHER_TELEPORT) ||
		(abs((int)(state->origin[0] - ent->current.origin[0])) > 512) ||
		(abs((int)(state->origin[1] - ent->current.origin[1])) > 512) ||
		(abs((int)(state->origin[2] - ent->current.origin[2])) > 512)
		)
	{
		ent->serverframe = -99;
	}

	/* wasn't in last update, so initialize some things */
	if (ent->serverframe != cl.frame.serverframe - 1)
	{
		ent->trailcount = 1024; /* for diminishing rocket / grenade trails */

		/* duplicate the current state so
		   lerping doesn't hurt anything */
		ent->prev = *state;

		ent->serverframe_created = cl.frame.serverframe;

		if (state->event == EV_OTHER_TELEPORT)
		{
			VectorCopy(state->origin, ent->prev.origin);
			VectorCopy(state->origin, ent->lerp_origin);
		}
		else
		{
			VectorCopy(state->old_origin, ent->prev.origin);
			VectorCopy(state->old_origin, ent->lerp_origin);
		}
	}
	else
	{
		/* shuffle the last state to previous */
		ent->prev = ent->current;
	}

	ent->serverframe = cl.frame.serverframe;
	ent->current = *state;
}

/*
 * An svc_packetentities has just been
 * parsed, deal with the rest of the
 * data stream.
 */
static void
CL_ParsePacketEntities(const frame_t *oldframe, frame_t *newframe)
{
	centity_t *ent;
	const entity_xstate_t *oldstate = NULL;
	int oldindex, oldnum;

	newframe->parse_entities = cl.parse_entities;
	newframe->num_entities = 0;

	/* delta from the entities present in oldframe */
	oldindex = 0;

	if (!oldframe)
	{
		oldnum = 99999;
	}

	else
	{
		if (oldindex >= oldframe->num_entities)
		{
			oldnum = 99999;
		}

		else
		{
			oldstate = &cl_parse_entities[(oldframe->parse_entities +
									oldindex) & (MAX_PARSE_ENTITIES - 1)];
			oldnum = oldstate->number;
		}
	}

	while (1)
	{
		unsigned int newnum;
		uint64_t bits;

		newnum = CL_ParseEntityBits(&bits);

		if (newnum > MAX_CL_ENTNUM)
		{
			Com_Error(ERR_DROP, "%s: bad entity %d > %d\n",
				__func__, newnum, MAX_CL_ENTNUM);
			return;
		}

		if (net_message.readcount > net_message.cursize)
		{
			Com_Error(ERR_DROP, "%s: end of message", __func__);
			return;
		}

		if (!newnum)
		{
			break;
		}

		while (oldnum < newnum)
		{
			/* one or more entities from the old packet are unchanged */
			if (cl_shownet->value == 3)
			{
				Com_Printf("   unchanged: %i\n", oldnum);
			}

			CL_DeltaEntity(newframe, oldnum, oldstate, 0);

			oldindex++;

			if (oldindex >= oldframe->num_entities)
			{
				oldnum = 99999;
			}

			else
			{
				oldstate = &cl_parse_entities[(oldframe->parse_entities +
										oldindex) & (MAX_PARSE_ENTITIES - 1)];
				oldnum = oldstate->number;
			}
		}

		if (bits & U_REMOVE)
		{
			/* the entity present in oldframe is not in the current frame */
			if (cl_shownet->value == 3)
			{
				Com_Printf("   remove: %i\n", newnum);
			}

			if (oldnum != newnum)
			{
				Com_Printf("U_REMOVE: oldnum != newnum: %d %d\n", oldnum, newnum);
			}

			oldindex++;

			if (!oldframe)
			{
				continue;
			}

			if (oldindex >= oldframe->num_entities)
			{
				oldnum = 99999;
			}

			else
			{
				oldstate = &cl_parse_entities[(oldframe->parse_entities +
										oldindex) & (MAX_PARSE_ENTITIES - 1)];
				oldnum = oldstate->number;
			}

			continue;
		}

		if (oldnum == newnum)
		{
			/* delta from previous state */
			if (cl_shownet->value == 3)
			{
				Com_Printf("   delta: %i\n", newnum);
			}

			CL_DeltaEntity(newframe, newnum, oldstate, bits);

			oldindex++;

			if (oldindex >= oldframe->num_entities)
			{
				oldnum = 99999;
			}

			else
			{
				oldstate = &cl_parse_entities[(oldframe->parse_entities +
										oldindex) & (MAX_PARSE_ENTITIES - 1)];
				oldnum = oldstate->number;
			}

			continue;
		}

		if (oldnum > newnum)
		{
			/* delta from baseline */
			if (cl_shownet->value == 3)
			{
				Com_Printf("   baseline: %i\n", newnum);
			}

			ent = CL_AllocEntity(newnum);

			CL_DeltaEntity(newframe, newnum,
					ent ? &ent->baseline : NULL,
					bits);

			continue;
		}
	}

	/* any remaining entities in the old frame are copied over */
	while (oldnum != 99999)
	{
		/* one or more entities from the old packet are unchanged */
		if (cl_shownet->value == 3)
		{
			Com_Printf("   unchanged: %i\n", oldnum);
		}

		CL_DeltaEntity(newframe, oldnum, oldstate, 0);

		oldindex++;

		if (oldindex >= oldframe->num_entities)
		{
			oldnum = 99999;
		}

		else
		{
			oldstate = &cl_parse_entities[(oldframe->parse_entities +
									oldindex) & (MAX_PARSE_ENTITIES - 1)];
			oldnum = oldstate->number;
		}
	}
}

static unsigned
CL_ParsePlayerstateGetFlags(int protocol)
{
	unsigned flags;
	int flag_short;

	flag_short = MSG_ReadShort(&net_message);
	if (flag_short == -1)
	{
		Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
	}

	flags = (unsigned short)flag_short;
	if (cls.serverProtocol == PROTOCOL_H2DEMO_VERSION)
	{
		/* Heretic 2 Demo always has 3 mask bytes of future flags, instead direct flgs usage */
		flag_short = MSG_ReadByte(&net_message);
		if (flag_short == -1)
		{
			Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
		}

		flags |= (unsigned short)flag_short << 16;
	}
	else if (cls.serverProtocol != PROTOCOL_Q2TEST_VERSION && (flags & PS_MOREBITS))
	{
		flag_short = MSG_ReadShort(&net_message);
		if (flag_short == -1)
		{
			Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
		}

		flags |= (unsigned short)flag_short << 16;
	}

	return flags;
}

static void
CL_ParsePlayerstateGetStats(player_xstate_t *state, int protocol)
{
	unsigned group, stats_size;

	/* parse stats */
	if (IS_QII97_PROTOCOL(protocol) ||
		IS_QIIRR_PROTOCOL(protocol) ||
		(protocol == PROTOCOL_Q2TEST_VERSION))
	{
		stats_size = P_GetCountOfStats(protocol);
	}
	else
	{
		int b;

		b = MSG_ReadByte(&net_message);
		if (b < 0)
		{
			Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
		}
		stats_size = b;
	}

	/* Read stats bits */
	for (group = 0; group < (int)((stats_size + 31) / 32); group++)
	{
		int statbits, i;

		statbits = MSG_ReadLong(&net_message);

		for (i = group * 32; i < (group + 1) * 32; i++)
		{
			if (statbits & (1u << (i % 32)))
			{
				if (i < MAX_XSTATS)
				{
					state->stats[i] = MSG_ReadShort(&net_message);

					if (i == STAT_PICKUP_STRING)
					{
						state->stats[i] = P_ConvertConfigStringFrom(state->stats[i],
							protocol);
					}
				}
				else
				{
					Com_DPrintf("%s: unknown stats %d: %d\n",
						__func__, i, MSG_ReadShort(&net_message));
				}
			}
		}
	}
}

static void
CL_ParsePlayerstateQ2RR(frame_t *oldframe, frame_t *newframe, int protocol, unsigned flags)
{
	player_xstate_t *state;

	state = &newframe->playerstate;

	/* clear to old value before delta parsing */
	if (oldframe)
	{
		*state = oldframe->playerstate;
		VectorCopy(oldframe->origin, newframe->origin);
	}
	else
	{
		memset(state, 0, sizeof(*state));
		memset(newframe->origin, 0, sizeof(newframe->origin));
	}

	/* parse the pmove_state_t */
	if (flags & PS_M_TYPE)
	{
		state->pmove.pm_type = MSG_ReadByte(&net_message);
	}

	if (flags & PS_M_ORIGIN)
	{
		MSG_ReadOrigin(&net_message, newframe->origin, protocol);
	}

	if (flags & PS_M_VELOCITY)
	{
		MSG_ReadVel(&net_message, state->pmove.velocity, protocol);
	}

	if (flags & PS_M_TIME)
	{
		if (IS_QIIRR_PROTOCOL(protocol))
		{
			int pm_time;

			/* KEX sends milliseconds, pmove_state_t uses 8 ms units */
			pm_time = MSG_ReadShort(&net_message) / 8;
			state->pmove.pm_time = pm_time > 255 ? 255 : pm_time;
		}
		else
		{
			state->pmove.pm_time = MSG_ReadByte(&net_message);
		}
	}

	if (flags & PS_M_FLAGS)
	{
		if (IS_QIIRR_PROTOCOL(protocol))
		{
			/* KEX flags above PMF_NO_PREDICTION have no vanilla equivalent */
			state->pmove.pm_flags = MSG_ReadShort(&net_message) & 0x7f;
		}
		else
		{
			state->pmove.pm_flags = MSG_ReadByte(&net_message);
		}
	}

	if (flags & PS_M_GRAVITY)
	{
		state->pmove.gravity = MSG_ReadShort(&net_message);
	}

	if (flags & PS_M_DELTA_ANGLES)
	{
		MSG_ReadDeltaAngles(&net_message, state->pmove.delta_angles, protocol);
	}

	if (cl.attractloop)
	{
		state->pmove.pm_type = PM_FREEZE; /* demo playback */
	}

	/* parse the rest of the player_xstate_t */
	if (flags & PS_VIEWOFFSET)
	{
		MSG_ReadViewOffset(&net_message, state->viewoffset, protocol);
	}

	if (flags & PS_VIEWANGLES)
	{
		MSG_ReadViewAngles(&net_message, state->viewangles, protocol);
	}

	if (flags & PS_KICKANGLES)
	{
		MSG_ReadKickAngles(&net_message, state->kick_angles, protocol);
	}

	if (flags & PS_WEAPONINDEX)
	{
		if (IS_QII97_PROTOCOL(protocol))
		{
			state->gunindex = MSG_ReadByte(&net_message);
		}
		else
		{
			state->gunindex = MSG_ReadShort(&net_message);
		}

		if (IS_QIIRR_PROTOCOL(protocol))
		{
			/* The upper three bits carry the view weapon skin. */
			state->gunindex &= 0x1fff;
		}

		if (state->gunindex < 0 || state->gunindex >= MAX_MODELS)
		{
			Com_Error(ERR_DROP, "%s: bad gunindex %d", __func__, state->gunindex);
		}
	}

	if (flags & PS_WEAPONFRAME)
	{
		MSG_ReadWeaponFrameAngles(&net_message, state->gunoffset,
			state->gunangles, &state->gunframe, protocol);
	}

	if (flags & PS_BLEND)
	{
		MSG_ReadBlend(&net_message, state->blend);
	}

	if (flags & PS_FOV)
	{
		state->fov = (float)MSG_ReadByte(&net_message);
	}

	if (flags & PS_RDFLAGS)
	{
		state->rdflags = MSG_ReadByte(&net_message);
	}

	CL_ParsePlayerstateGetStats(state, protocol);

	if (flags & PS_DAMAGE_BLEND)
	{
		byte color[4];
		int i;

		/* damage blend color */
		for (i = 0; i < 4; i++)
		{
			color[i] = MSG_ReadByte(&net_message);
		}

		Com_DPrintf("%s: damage blend color 0x%2x%2x%2x%2x\n",
			__func__, color[0], color[1], color[2], color[3]);
	}

	if (flags & PS_TEAM_ID)
	{
		int team_id;

		team_id = MSG_ReadByte(&net_message);
		Com_DPrintf("%s: team id %d\n", __func__, team_id);
	}

	if ((protocol == PROTOCOL_VERSION) && (flags & PS_MINS_MAXS))
	{
		MSG_ReadPos(&net_message, state->mins, protocol);
		MSG_ReadPos(&net_message, state->maxs, protocol);
	}
}

/* Q2Test always deltas from raw baselines, same as Quake. */
static void
CL_ParsePlayerstateQ2Test(frame_t *newframe, int protocol, unsigned flags)
{
	player_xstate_t *state = &newframe->playerstate;

	memset(state, 0, sizeof(*state));

	MSG_ReadOrigin(&net_message, cl.frame.origin, cls.serverProtocol);
	VectorCopy(cl.frame.origin, state->pmove.origin);

	MSG_ReadViewAngles(&net_message, state->viewangles, protocol);
	MSG_ReadDeltaAngles(&net_message, state->pmove.delta_angles, protocol);

	if (cl.attractloop)
	{
		state->pmove.pm_type = PM_FREEZE; /* demo playback */
	}

	state->fov = 90.0f;
	state->rdflags = 0;

	if (flags & PS_WEAPONINDEX)
	{
		state->gunindex = MSG_ReadByte(&net_message);
		/* unknow field */
		MSG_ReadByte(&net_message);
	}

	if (flags & PS_WEAPONFRAME)
	{
		MSG_ReadWeaponFrameAngles(&net_message, state->gunoffset,
			state->gunangles, &state->gunframe, protocol);
	}

	if (flags & PS_BLEND)
	{
		MSG_ReadBlend(&net_message, state->blend);
	}

	if (flags & PS_FOV)
	{
		state->fov = MSG_ReadByte(&net_message);
	}

	if (flags & PS_RDFLAGS)
	{
		state->rdflags = MSG_ReadByte(&net_message);
	}

	CL_ParsePlayerstateGetStats(state, protocol);
}

static void
CL_ParsePlayerstate(frame_t *oldframe, frame_t *newframe, int protocol)
{
	unsigned flags;

	flags = CL_ParsePlayerstateGetFlags(protocol);
	flags = P_PlayerInfoFlagsConvert(flags, protocol);

	if (cls.serverProtocol == PROTOCOL_Q2TEST_VERSION)
	{
		CL_ParsePlayerstateQ2Test(newframe, protocol, flags);
	}
	else
	{
		CL_ParsePlayerstateQ2RR(oldframe, newframe, protocol, flags);
	}

	if (protocol != PROTOCOL_VERSION)
	{
		VectorSet(newframe->playerstate.mins, -16, -16, -24); /* PLAYER_MINS */
		VectorSet(newframe->playerstate.maxs, 16, 16, 32); /* PLAYER_MAXS */
	}
}

static void
CL_FireEntityEvents(const frame_t *frame)
{
	int pnum;

	for (pnum = 0; pnum < frame->num_entities; pnum++)
	{
		entity_xstate_t *s1;
		int num;

		num = (frame->parse_entities + pnum) & (MAX_PARSE_ENTITIES - 1);
		s1 = &cl_parse_entities[num];

		if (s1->event)
		{
			CL_EntityEvent(s1);
		}

		if (s1->effects & EF_TELEPORTER)
		{
			CL_TeleporterParticles(s1);
		}

		if (s1->rr_effects & EF_TELEPORTER2)
		{
			CL_TeleporterParticles2(s1);
		}
	}
}

static void
SHOWNET(const char *s)
{
	if (cl_shownet->value >= 2)
	{
		Com_Printf("%3i:%s\n", net_message.readcount - 1, s);
	}
}

static void
CL_ShowNetCmd(int cmd)
{
	if (cmd < 0)
	{
		Com_Error(ERR_DROP, "%3i: unexpected message end",
			net_message.readcount - 1);
		return;
	}

	if (cl_shownet->value >= 2)
	{
		if (cmd >= ARRLEN(svc_strings))
		{
			Com_Printf("%3i:BAD CMD %i\n", net_message.readcount - 1, cmd);
			return;
		}

		SHOWNET(svc_strings[cmd]);
	}
}

static void
CL_ParseFrame(void)
{
	int cmd;
	int len;
	frame_t *old;

	memset(&cl.frame, 0, sizeof(cl.frame));

	cl.frame.serverframe = MSG_ReadLong(&net_message);

	if (cls.serverProtocol == PROTOCOL_Q2TEST_VERSION)
	{
		/* Q2TEST send delta against baseline same as Quake */
		cl.frame.deltaframe = -1;
	}
	else
	{
		cl.frame.deltaframe = MSG_ReadLong(&net_message);
	}

	cl.frame.servertime = cl.frame.serverframe * cl.frame_msec;

	/* BIG HACK to let old demos continue to work */
	if (cls.serverProtocol != PROTOCOL_RELEASE_VERSION &&
		cls.serverProtocol != PROTOCOL_Q2TEST_VERSION &&
		cls.serverProtocol != PROTOCOL_H2DEMO_VERSION)
	{
		cl.surpressCount = MSG_ReadByte(&net_message);
	}

	if (cl_shownet->value == 3)
	{
		Com_Printf("   frame:%i  delta:%i\n", cl.frame.serverframe,
				cl.frame.deltaframe);
	}

	/* If the frame is delta compressed from data that we
	   no longer have available, we must suck up the rest of
	   the frame, but not use it, then ask for a non-compressed
	   message */
	if (cl.frame.deltaframe <= 0)
	{
		cl.frame.valid = true; /* uncompressed frame */
		old = NULL;
		cls.demowaiting = false; /* we can start recording now */
	}
	else
	{
		old = &cl.frames[cl.frame.deltaframe & UPDATE_MASK];

		if (!old->valid)
		{
			/* should never happen */
			Com_Printf("Delta from invalid frame (not supposed to happen!).\n");
		}

		if (old->serverframe != cl.frame.deltaframe)
		{
			/* The frame that the server did the delta from
			   is too old, so we can't reconstruct it properly. */
			Com_Printf("Delta frame too old.\n");
		}
		else if (cl.parse_entities - old->parse_entities > MAX_PARSE_ENTITIES -
				 128)
		{
			Com_Printf("Delta parse_entities too old.\n");
		}
		else
		{
			cl.frame.valid = true; /* valid delta parse */
		}
	}

	/* clamp time */
	if (cl.time > cl.frame.servertime)
	{
		cl.time = cl.frame.servertime;
	}

	else if (cl.time < cl.frame.servertime - 100)
	{
		cl.time = cl.frame.servertime - 100;
	}

	/* read areabits */
	len = MSG_ReadByte(&net_message);

	if (len == -1 || (byte)len > sizeof(cl.frame.areabits))
	{
		Com_Error(ERR_DROP, "%s: areabits overflow (%d > " YQ2_COM_PRIdS ")",
				__func__, len, sizeof(cl.frame.areabits));
		return;
	}

	MSG_ReadData(&net_message, &cl.frame.areabits, len);

	/* read playerinfo */
	cmd = P_CmdConvert(MSG_ReadByte(&net_message), cls.serverProtocol);
	CL_ShowNetCmd(cmd);

	if (cmd != svc_playerinfo)
	{
		Com_Error(ERR_DROP, "%s: 0x%X not playerinfo",
				__func__, cmd);
		return;
	}

	CL_ParsePlayerstate(old, &cl.frame, cls.serverProtocol);

	/* read packet entities */
	cmd = P_CmdConvert(MSG_ReadByte(&net_message), cls.serverProtocol);
	CL_ShowNetCmd(cmd);

	if (cmd != svc_packetentities)
	{
		Com_Error(ERR_DROP, "%s: 0x%X not packetentities",
			__func__, cmd);
		return;
	}

	CL_ParsePacketEntities(old, &cl.frame);

	/* save the frame off in the backup array for later delta comparisons */
	cl.frames[cl.frame.serverframe & UPDATE_MASK] = cl.frame;

	if (cl.frame.valid)
	{
		/* getting a valid frame message ends the connection process */
		if (cls.state != ca_active)
		{
			cls.state = ca_active;
			cl.force_refdef = true;
			cl.predicted_origin[0] = cl.frame.origin[0] * 0.125f;
			cl.predicted_origin[1] = cl.frame.origin[1] * 0.125f;
			cl.predicted_origin[2] = cl.frame.origin[2] * 0.125f;
			VectorCopy(cl.frame.playerstate.viewangles, cl.predicted_angles);

			if ((cls.disable_servercount != cl.servercount) && cl.refresh_prepped)
			{
				SCR_EndLoadingPlaque();  /* get rid of loading plaque */
			}

			cl.sound_prepped = true;

			if (paused_at_load)
			{
				if (cl_loadpaused->value == 1)
				{
					Cvar_Set("paused", "0");
				}

				paused_at_load = false;
			}
		}

		/* fire entity events */
		CL_FireEntityEvents(&cl.frame);

		if (!(!cl_predict->value ||
			  (cl.frame.playerstate.pmove.pm_flags &
			   PMF_NO_PREDICTION)))
		{
			CL_CheckPredictionError();
		}
	}
}

static const char *
CL_GetProtocolName(int protocol)
{
	switch (protocol)
	{
		case PROTOCOL_Q2TEST_VERSION:
			return "Quake 2 Test Demo";
		case PROTOCOL_RELEASE_VERSION:
			return "Quake 2 Demo";
		case PROTOCOL_XATRIX_VERSION:
			return "Quake 2 Xatrix Demo";
		case PROTOCOL_DEMO_VERSION:
			return "Quake 2 Release Demo";
		/* Network protocol */
		case PROTOCOL_R97_VERSION:
			return "Quake 2";
		/* Heretic 2 demo */
		case PROTOCOL_H2DEMO_VERSION:
			return "Heretic II Demo";
		/* ReRelease Demo */
		case PROTOCOL_RR22_VERSION:
			return "ReRelease Quake 2 Demo";
		/* ReRelease network protocol */
		case PROTOCOL_RR23_VERSION:
			return "ReRelease Quake 2";
		/* Our new protocol */
		case PROTOCOL_VERSION:
			return "ReRelease Quake 2 Custom version";
		default:
			return "Unknown protocol version";
	};
}

static void
CL_ParseServerData(void)
{
	extern cvar_t *fs_gamedirvar;
	char *str;
	int i;

	/* Clear all key states */
	In_FlushQueue();

	Com_DPrintf("Serverdata packet received.\n");

	/* wipe the client_state_t struct */
	CL_ClearState();
	cls.state = ca_connected;

	/* parse protocol version number */
	i = MSG_ReadLong(&net_message);
	cls.serverProtocol = i;

	/* another demo hack */
	if (Com_ServerState() && (
		IS_QII97_PROTOCOL(i) ||
		IS_QIIRR_PROTOCOL(i) ||
		(i == PROTOCOL_Q2TEST_VERSION) ||
		(i == PROTOCOL_H2DEMO_VERSION) ||
		(i == PROTOCOL_VERSION)))
	{
		Com_Printf("Network protocol: %s\n", CL_GetProtocolName(i));
	}
	else if (i != PROTOCOL_VERSION)
	{
		Com_Error(ERR_DROP, "Server returned version %i, not %i",
				i, PROTOCOL_VERSION);
		return;
	}

	cl.servercount = MSG_ReadLong(&net_message);
	cl.attractloop = MSG_ReadByte(&net_message);
	cl.frame_msec = 100;

	if (IS_QIIRR_PROTOCOL(cls.serverProtocol))
	{
		int fps;

		fps = MSG_ReadByte(&net_message);

		if (fps > 0)
		{
			cl.frame_msec = 1000 / fps;
		}
	}

	Com_DPrintf("Used %d ms frame time\n", cl.frame_msec);

	/* game directory */
	str = MSG_ReadString(&net_message);
	Q_strlcpy(cl.gamedir, str, sizeof(cl.gamedir));

	if (cls.serverProtocol == PROTOCOL_H2DEMO_VERSION)
	{
		const char *version;
		int download;

		download = MSG_ReadByte(&net_message);
		version = MSG_ReadString(&net_message);

		Com_DPrintf("%s: Download type %d, client version '%s'\n",
			__func__, download, version);
	}

	/* set gamedir */
	if ((*str && (!fs_gamedirvar->string || !*fs_gamedirvar->string ||
		  strcmp(fs_gamedirvar->string, str))) ||
		(!*str && (fs_gamedirvar->string && !*fs_gamedirvar->string)))
	{
		Cvar_Set("game", str);
	}

	/* parse player entity number */
	cl.playernum = MSG_ReadShort(&net_message);

	/* get the full level name */
	str = MSG_ReadString(&net_message);

	if (cl.playernum == -1)
	{
		/* playing a cinematic or showing a pic, not a level */
		SCR_PlayCinematic(str);
	}
	else
	{
		/* seperate the printfs so the server
		 * message can have a color */
		Com_Printf("\n\n\35\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\37\n\n");
		Com_Printf("%c%s\n", 2, str);

		/* need to prep refresh at next oportunity */
		cl.refresh_prepped = false;
	}
}

static void
CL_ParseBaseline(void)
{
	uint64_t bits;
	int newnum;
	centity_t *ent;

	newnum = CL_ParseEntityBits(&bits);
	ent = CL_AllocEntity(newnum);

	if ((cl_shownet->value == 0) &&
		((cls.serverProtocol == PROTOCOL_H2DEMO_VERSION)))
	{
		Com_Error(ERR_DROP, "Network protocol '%s' is currently unsupported\n",
			CL_GetProtocolName(cls.serverProtocol));
		return;
	}

	CL_ParseDelta(NULL, ent ? &ent->baseline : NULL, newnum, bits);
}

void
CL_LoadClientinfo(clientinfo_t *ci, char *s)
{
	char *t;
	char model_name[MAX_QPATH];
	char model_filename[MAX_QPATH];
	char skin_filename[MAX_QPATH];
	char weapon_filename[MAX_QPATH];

	Q_strlcpy(ci->cinfo, s, sizeof(ci->cinfo));
	s = ci->cinfo;

	/* isolate the player's name */
	Q_strlcpy(ci->name, s, sizeof(ci->name));
	t = strstr(s, "\\");

	if (t)
	{
		ci->name[t - s] = 0;
		s = t + 1;
	}

	if (cl_noskins->value || (*s == 0))
	{
		strcpy(model_filename, "players/male/tris.md2");
		strcpy(weapon_filename, "players/male/weapon.md2");
		strcpy(skin_filename, "players/male/grunt.pcx");
		strcpy(ci->iconname, "/players/male/grunt_i.pcx");
		ci->model = R_RegisterModel(model_filename);
		memset(ci->weaponmodel, 0, sizeof(ci->weaponmodel));
		ci->weaponmodel[0] = R_RegisterModel(weapon_filename);
		ci->skin = R_RegisterSkin(skin_filename);
		ci->icon = Draw_FindPic(ci->iconname);
	}
	else
	{
		char skin_name[MAX_QPATH];
		int i;

		/* isolate the model name */
		Q_strlcpy(model_name, s, sizeof(model_name));
		t = strstr(model_name, "/");

		if (!t)
		{
			t = strstr(model_name, "\\");
		}

		if (!t)
		{
			t = model_name;
		}

		*t = 0;

		/* isolate the skin name */
		 Q_strlcpy(skin_name, s + strlen(model_name) + 1, sizeof(skin_name));

		/* model file */
		Com_sprintf(model_filename, sizeof(model_filename),
				"players/%s/tris.md2", model_name);
		ci->model = R_RegisterModel(model_filename);

		if (!ci->model)
		{
			strcpy(model_name, "male");
			Com_sprintf(model_filename, sizeof(model_filename),
					"players/male/tris.md2");
			ci->model = R_RegisterModel(model_filename);
		}

		/* skin file */
		Com_sprintf(skin_filename, sizeof(skin_filename),
				"players/%s/%s.pcx", model_name, skin_name);
		ci->skin = R_RegisterSkin(skin_filename);

		/* if we don't have the skin and the model wasn't male,
		 * see if the male has it (this is for CTF's skins) */
		if (!ci->skin && Q_stricmp(model_name, "male"))
		{
			/* change model to male */
			strcpy(model_name, "male");
			Com_sprintf(model_filename, sizeof(model_filename),
					"players/male/tris.md2");
			ci->model = R_RegisterModel(model_filename);

			/* see if the skin exists for the male model */
			Com_sprintf(skin_filename, sizeof(skin_filename),
					"players/%s/%s.pcx", model_name, skin_name);
			ci->skin = R_RegisterSkin(skin_filename);
		}

		/* if we still don't have a skin, it means that the male model didn't have
		 * it, so default to grunt */
		if (!ci->skin)
		{
			/* see if the skin exists for the male model */
			Com_sprintf(skin_filename, sizeof(skin_filename),
					"players/%s/grunt.pcx", model_name);
			ci->skin = R_RegisterSkin(skin_filename);
		}

		/* weapon file */
		for (i = 0; i < num_cl_weaponmodels; i++)
		{
			Com_sprintf(weapon_filename, sizeof(weapon_filename),
					"players/%s/%s", model_name, cl_weaponmodels[i]);
			ci->weaponmodel[i] = R_RegisterModel(weapon_filename);

			if (!ci->weaponmodel[i] && (strcmp(model_name, "cyborg") == 0))
			{
				/* try male */
				Com_sprintf(weapon_filename, sizeof(weapon_filename),
						"players/male/%s", cl_weaponmodels[i]);
				ci->weaponmodel[i] = R_RegisterModel(weapon_filename);
			}

			if (!cl_vwep->value)
			{
				break; /* only one when vwep is off */
			}
		}

		/* icon file */
		Com_sprintf(ci->iconname, sizeof(ci->iconname),
				"/players/%s/%s_i.pcx", model_name, skin_name);
		ci->icon = Draw_FindPic(ci->iconname);
		if (!ci->icon)
		{
			char shortskin_name[MAX_QPATH];

			strcpy(shortskin_name, skin_name);

			/* Search skin without posible suffix */
			while(!ci->icon)
			{
				int len;

				len = strlen(shortskin_name);
				if (!len)
				{
					break;
				}

				shortskin_name[len - 1] = 0;
				Com_sprintf(ci->iconname, sizeof(ci->iconname),
						"/players/%s/%s_i.pcx", model_name, shortskin_name);
				ci->icon = Draw_FindPic(ci->iconname);
			}
		}
	}

	/* must have loaded all data types to be valid */
	if (!ci->skin || !ci->icon || !ci->model)
	{
		ci->skin = NULL;
		ci->icon = NULL;
		ci->model = NULL;
		ci->weaponmodel[0] = NULL;
		return;
	}
}

/*
 * Load the skin, icon, and model for a client
 */
void
CL_ParseClientinfo(int player)
{
	char *s;
	clientinfo_t *ci;

	s = cl.configstrings[player + CS_PLAYERSKINS];

	ci = &cl.clientinfo[player];

	CL_LoadClientinfo(ci, s);
}

/*
 * Parses a shadow light configstring and stores it in cl.shadowdefs
 * Format: "num;iscone;radius;resolution;intensity;fade_start;fade_end;lightstyle;coneangle;conedirx;conediry;conedirz"
 */
void
CL_LoadShadowLight(int idx, const char *s)
{
	char buf[MAX_CONFIGSTRING] = {0};
	cl_shadowdef_t *shadow;
	size_t semis = 0, i;
	qboolean is_cone;
	char *p;

	/* copy and convert semicolons to spaces so COM_Parse can be used */
	for (i = 0; i < sizeof(buf) - 1; i++, s++)
	{
		if (!*s)
		{
			buf[i] = '\0';
			break;
		}
		else if (*s == ';')
		{
			buf[i] = ' ';
			semis++;
		}
		else
		{
			buf[i] = *s;
		}
	}

	/* validate expected number of fields */
	if (semis != 11 || idx < 0 || idx >= MAX_SHADOW_LIGHTS)
	{
		Com_DPrintf("%s: wrong shadow %d light %s\n",
			__func__, idx, buf);
		return;
	}

	p = buf;
	shadow = cl.shadowdefs + idx;
	shadow->number = atoi(COM_Parse(&p));

	if (shadow->number < 0 || shadow->number > MAX_EDICTS)
	{
		Com_DPrintf("%s: wrong shadow %d number %d\n",
			__func__, idx, shadow->number);
		return;
	}

	is_cone = !!atoi(COM_Parse(&p));
	shadow->light.radius = atof(COM_Parse(&p));
	shadow->light.resolution = atoi(COM_Parse(&p));
	shadow->light.intensity = atof(COM_Parse(&p));
	shadow->light.fade_start = atof(COM_Parse(&p));
	shadow->light.fade_end = atof(COM_Parse(&p));
	shadow->light.lightstyle = atoi(COM_Parse(&p));
	shadow->light.coneangle = atof(COM_Parse(&p));
	shadow->light.dynamic_direction = shadow->light.coneangle < 0.0f;
	shadow->light.coneangle = fabsf(shadow->light.coneangle);
	shadow->light.conedirection[0] = atof(COM_Parse(&p));
	shadow->light.conedirection[1] = atof(COM_Parse(&p));
	shadow->light.conedirection[2] = atof(COM_Parse(&p));

	if (!is_cone)
	{
		shadow->light.coneangle = 0.0f;
	}
}

static void
CL_ParseConfigStringValue(int orig_i, char *s)
{
	size_t length, space;
	int i, cs_changed;
	char *cs;

	i = P_ConvertConfigStringFrom(orig_i, cls.serverProtocol);

	if ((i < 0) || (i >= MAX_CONFIGSTRINGS))
	{
		Com_Printf("%s: bad index: %i\n", __func__, i);
		return;
	}

	if (i == CS_SKIP)
	{
		Com_DPrintf("%s: unknown config string %d: %s, protocol %s\n",
			__func__, orig_i, s, CL_GetProtocolName(cls.serverProtocol));
		return;
	}

	cs = cl.configstrings[i];
	cs_changed = strcmp(s, cs) != 0;

	length = strlen(s);

	/* statusbar code covers several configstring indices */
	if ((i >= CS_STATUSBAR) && (i < CS_STATUSBAR_END))
	{
		space = CS_STATUSBAR_SPACE(i);

		if (length >= space)
		{
			Com_Printf("%s: %i: statusbar code too long: " YQ2_COM_PRIdS " > " YQ2_COM_PRIdS "\n",
				__func__, i, length, space - 1);

			return;
		}

		memcpy(cs, s, length + 1);
	}
	else
	{
		space = sizeof(cl.configstrings[i]);

		if (length >= space)
		{
			Com_Printf("%s: %i: string too long: " YQ2_COM_PRIdS " > " YQ2_COM_PRIdS "\n",
				__func__, i, length, space - 1);

			return;
		}

		strcpy(cs, s);
	}

	if ((i >= CS_LIGHTS) && (i < CS_LIGHTS + MAX_LIGHTSTYLES))
	{
		CL_SetLightstyle(i - CS_LIGHTS);
	}
	else if (i == CS_CDTRACK)
	{
		if (cl.refresh_prepped)
		{
			OGG_PlayTrack(cl.configstrings[CS_CDTRACK], true, true);
		}
	}
	else if (i == CS_SKYROTATE || i == CS_SKYAXIS || i == CS_SKY)
	{
		if (cl.refresh_prepped)
		{
			CL_SetSky();
		}
	}
	else if ((i >= CS_MODELS) && (i < CS_MODELS + MAX_MODELS))
	{
		if (cl.refresh_prepped)
		{
			if (!strncmp(cl.configstrings[i], WORLD_TEXT_MODEL_PREFIX,
				sizeof(WORLD_TEXT_MODEL_PREFIX) - 1))
			{
				cl.model_draw[i - CS_MODELS] = NULL;
				cl.model_clip[i - CS_MODELS] = NULL;
				return;
			}

			cl.model_draw[i - CS_MODELS] = R_RegisterModel(cl.configstrings[i]);

			if (cl.configstrings[i][0] == '*')
			{
				cl.model_clip[i - CS_MODELS] = CM_InlineModel(cl.configstrings[i]);
			}

			else
			{
				cl.model_clip[i - CS_MODELS] = NULL;
			}
		}
	}
	else if ((i >= CS_SOUNDS) && (i < CS_SOUNDS + MAX_SOUNDS))
	{
		if (cl.refresh_prepped)
		{
			cl.sound_precache[i - CS_SOUNDS] =
				S_RegisterSound(cl.configstrings[i]);
		}
	}
	else if ((i >= CS_IMAGES) && (i < CS_IMAGES + MAX_IMAGES))
	{
		if (cl.refresh_prepped)
		{
			cl.image_precache[i - CS_IMAGES] = Draw_FindPic(cl.configstrings[i]);
		}
	}
	else if ((i >= CS_PLAYERSKINS) && (i < CS_PLAYERSKINS + MAX_CLIENTS))
	{
		if (cl.refresh_prepped && cs_changed)
		{
			CL_ParseClientinfo(i - CS_PLAYERSKINS);
		}
	}
	else if ((i >= CS_SHADOWLIGHTS) && (i < CS_SHADOWLIGHTS + MAX_SHADOW_LIGHTS))
	{
		CL_LoadShadowLight(i - CS_SHADOWLIGHTS, s);
	}
}

static void
CL_ParseLevelRestart(void)
{
	while (1)
	{
		int index;
		char *value;

		if (net_message.readcount > net_message.cursize ||
			net_message.cursize - net_message.readcount < 2)
		{
			Com_Error(ERR_DROP, "%s: truncated configstring list", __func__);
			return;
		}

		index = MSG_ReadShort(&net_message);
		if (index == -1)
		{
			break;
		}

		value = MSG_ReadString(&net_message);
		if (net_message.readcount > net_message.cursize)
		{
			Com_Error(ERR_DROP, "%s: truncated configstring value", __func__);
			return;
		}

		CL_ParseConfigStringValue(index, value);
	}
}

static void
CL_ParseConfigString(sizebuf_t *message)
{
	int orig_i;
	char *s;

	orig_i = MSG_ReadShort(message) & 0xFFFF;
	s = MSG_ReadString(message);
	CL_ParseConfigStringValue(orig_i, s);
}

static void
CL_InflateBlast(byte **data, int *data_len)
{
	int compressed_len, uncompressed_len;
	mz_ulong actual_len;
	byte *compressed_data, *uncompressed_data;
	int result;

	if (net_message.readcount > net_message.cursize ||
		net_message.cursize - net_message.readcount < 4)
	{
		Com_Error(ERR_DROP, "%s: truncated blast header", __func__);
		return;
	}

	compressed_len = MSG_ReadShort(&net_message) & 0xFFFF;
	uncompressed_len = MSG_ReadShort(&net_message) & 0xFFFF;

	if (!compressed_len || !uncompressed_len ||
		compressed_len > net_message.cursize - net_message.readcount)
	{
		Com_Error(ERR_DROP, "%s: invalid blast sizes %d/%d",
			__func__, compressed_len, uncompressed_len);
		return;
	}

	compressed_data = malloc(compressed_len);
	uncompressed_data = malloc(uncompressed_len);

	if (!compressed_data || !uncompressed_data)
	{
		free(compressed_data);
		free(uncompressed_data);
		Com_Error(ERR_DROP, "%s: couldn't allocate blast buffers", __func__);
		return;
	}

	MSG_ReadData(&net_message, compressed_data, compressed_len);
	actual_len = uncompressed_len;
	result = mz_uncompress(uncompressed_data, &actual_len,
		compressed_data, compressed_len);
	free(compressed_data);

	if (result != MZ_OK || actual_len != (mz_ulong)uncompressed_len)
	{
		free(uncompressed_data);
		Com_Error(ERR_DROP, "%s: couldn't inflate blast (miniz %d, size %lu/%d)",
			__func__, result, (unsigned long)actual_len, uncompressed_len);
		return;
	}

	*data = uncompressed_data;
	*data_len = uncompressed_len;
}

static void
CL_ParseConfigBlast(void)
{
	byte *uncompressed_data = NULL;
	int uncompressed_len;
	sizebuf_t inflated_message;

	CL_InflateBlast(&uncompressed_data, &uncompressed_len);
	if (!uncompressed_data)
	{
		return;
	}

	SZ_Init(&inflated_message, uncompressed_data, uncompressed_len);

	while (inflated_message.readcount < inflated_message.cursize)
	{
		CL_ParseConfigString(&inflated_message);

		if (inflated_message.readcount > inflated_message.cursize)
		{
			free(uncompressed_data);
			Com_Error(ERR_DROP, "%s: malformed inflated config strings", __func__);
			return;
		}
	}

	free(uncompressed_data);
}

static void
CL_ParseBaselineBlast(void)
{
	byte *uncompressed_data = NULL;
	int uncompressed_len;
	sizebuf_t inflated_message, original_message;
	qboolean malformed = false;

	CL_InflateBlast(&uncompressed_data, &uncompressed_len);
	if (!uncompressed_data)
	{
		return;
	}

	SZ_Init(&inflated_message, uncompressed_data, uncompressed_len);
	original_message = net_message;
	net_message = inflated_message;

	while (net_message.readcount < net_message.cursize)
	{
		CL_ParseBaseline();

		if (net_message.readcount > net_message.cursize)
		{
			malformed = true;
			break;
		}
	}

	net_message = original_message;
	free(uncompressed_data);

	if (malformed)
	{
		Com_Error(ERR_DROP, "%s: malformed inflated baselines", __func__);
	}
}

static void
CL_ParseStartSoundPacket(void)
{
	vec3_t pos_v;
	float *pos;
	int channel, ent;
	int sound_num;
	float volume;
	float attenuation;
	int flags;
	float ofs;

	flags = MSG_ReadByte(&net_message);
	if (flags < 0)
	{
		Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
		return;
	}

	if (IS_QII97_PROTOCOL(cls.serverProtocol) ||
		(cls.serverProtocol == PROTOCOL_Q2TEST_VERSION))
	{
		sound_num = MSG_ReadByte(&net_message);
	}
	else
	{
		sound_num = MSG_ReadShort(&net_message);
	}

	if (sound_num < 0)
	{
		Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
		return;
	}

	if ((cls.serverProtocol == PROTOCOL_H2DEMO_VERSION) && (flags & SND_H2_EVENTID))
	{
		float leveltime;
		int event_id;

		event_id = MSG_ReadByte(&net_message);
		if (event_id < 0)
		{
			Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
			return;
		}

		leveltime = MSG_ReadFloat(&net_message);
		Com_DPrintf("%s: Heretic 2 event_id %d and leveltime %.1f\n",
			__func__, event_id, leveltime);
	}

	if (flags & SND_VOLUME)
	{
		volume = MSG_ReadByte(&net_message);
		if (volume < 0)
		{
			Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
			return;
		}

		volume /= 255.0f;
	}

	else
	{
		volume = DEFAULT_SOUND_PACKET_VOLUME;
	}

	if (flags & SND_ATTENUATION)
	{
		attenuation = MSG_ReadByte(&net_message);
		if (attenuation < 0)
		{
			Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
			return;
		}

		attenuation /= 64.0f;
	}

	else
	{
		attenuation = DEFAULT_SOUND_PACKET_ATTENUATION;
	}

	if (flags & SND_OFFSET)
	{
		ofs = MSG_ReadByte(&net_message);
		if (ofs < 0)
		{
			Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
			return;
		}

		ofs /= 1000.0f;
	}

	else
	{
		ofs = 0;
	}

	if (flags & SND_ENT)
	{
		/* entity relative */
		if (IS_QIIRR_PROTOCOL(cls.serverProtocol) && (flags & SND_LARGE_ENT))
		{
			channel = MSG_ReadLong(&net_message);
		}
		else
		{
			channel = MSG_ReadShort(&net_message);
		}
		ent = channel >> 3;

		if (ent < 0)
		{
			Com_Printf("%s: incorrect channel %d\n",
					__func__, channel);
			return;
		}

		channel &= 7;
	}
	else
	{
		ent = 0;
		channel = 0;
	}

	if (flags & SND_POS)
	{
		/* positioned in space */
		MSG_ReadPos(&net_message, pos_v, cls.serverProtocol);

		pos = pos_v;
	}
	else
	{
		/* use entity number */
		pos = NULL;
	}

	if (sound_num >= MAX_SOUNDS)
	{
		Com_Printf("%s: incorrect sound id %d > MAX_SOUNDS\n",
			__func__, sound_num);
		return;
	}

	if (!cl.sound_precache[sound_num])
	{
		return;
	}

	S_StartSound(pos, ent, channel, cl.sound_precache[sound_num],
			volume, attenuation, ofs);
}

static void
CL_ParsePOI(void)
{
	int key, time, image, color, flags;
	vec3_t pos;

	key = MSG_ReadShort(&net_message);
	time = MSG_ReadShort(&net_message);
	MSG_ReadPos(&net_message, pos, cls.serverProtocol);
	image = MSG_ReadShort(&net_message);
	color = MSG_ReadByte(&net_message);
	flags = MSG_ReadByte(&net_message);

	Com_DPrintf("%s: key %d, time %d, image %d, color %d, flags %d at %.2fx%.2fx%.2f\n",
		__func__, key, time, image, color, flags, pos[0], pos[1], pos[2]);
}

static void
CL_ParseHelpPath(void)
{
	int start;
	vec3_t pos, dir;

	start = MSG_ReadByte(&net_message);
	MSG_ReadPos(&net_message, pos, cls.serverProtocol);
	MSG_ReadDir(&net_message, dir);

	Com_DPrintf("%s: start %d at %.2fx%.2fx%.2f, direction %.2fx%.2fx%.2f\n",
		__func__, start, pos[0], pos[1], pos[2], dir[0], dir[1], dir[2]);
}

static void
CL_ParseWaitingForPlayers(void)
{
	int count;

	count = MSG_ReadByte(&net_message);
	if (count < 0)
	{
		Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
		return;
	}

	Com_DPrintf("%s: %d players waiting\n", __func__, count);
}

static void
CL_ParseBotChat(void)
{
	char bot_name[2048], message[2048];
	int client;

	Q_strlcpy(bot_name, MSG_ReadString(&net_message), sizeof(bot_name));
	client = MSG_ReadShort(&net_message);
	Q_strlcpy(message, MSG_ReadString(&net_message), sizeof(message));

	Com_DPrintf("%s: %s to client %d: %s\n",
		__func__, bot_name, client, message);
}

static void
CL_ParseDamage(void)
{
	int count, i;

	count = MSG_ReadByte(&net_message);
	if (count < 0)
	{
		Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
		return;
	}

	for (i = 0; i < count; i++)
	{
		vec3_t direction;
		int damage_type;

		damage_type = MSG_ReadByte(&net_message);
		if (damage_type < 0)
		{
			Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
			return;
		}

		MSG_ReadDir(&net_message, direction);

		Com_DPrintf("%s: %d: damage %d, health %d, armor %d, shield %d from %.2fx%.2fx%.2f\n",
			__func__, i,
			(damage_type & 0x1f) * 3,
			(damage_type & 0x20) >> 5,
			(damage_type & 0x40) >> 6,
			(damage_type & 0x80) >> 7,
			direction[0], direction[1], direction[2]);
	}
}

static void
CL_ParseLocPrint(void)
{
	int num_args, seq_arg = 0, flags, i, formatted_len;
	char **args, *dest, *message, *formatted;
	const char *format, *p, *end;

	flags = MSG_ReadByte(&net_message);	/* flags */
	message = strdup(MSG_ReadString(&net_message));
	num_args = MSG_ReadByte(&net_message);

	if (num_args < 0)
	{
		free(message);
		Com_Error(ERR_DROP, "%s: Invalid localized print argument count %d\n",
			__func__, num_args);
		return;
	}

	args = calloc(num_args, sizeof(*args));
	if (!args)
	{
		free(message);
		Com_Error(ERR_DROP, "%s: can't allocate args\n", __func__);
		return;
	}

	/* allocate little bit bigger if arg has used several times */
	formatted_len = 128;

	for (i = 0; i < num_args; i++)
	{
		args[i] = strdup(SV_LocalizationMessage(
			MSG_ReadString(&net_message), NULL));
		formatted_len += strlen(args[i]);
	}

	format = SV_LocalizationMessage(message, NULL);
	formatted_len += strlen(format);
	formatted = malloc(formatted_len + 1);
	if (!formatted)
	{
		for (i = 0; i < num_args; i++)
		{
			free(args[i]);
		}

		free(args);
		free(message);
		Com_Error(ERR_DROP, "%s: can't alloc formated message\n", __func__);
		return;
	}

	p = format;
	dest = formatted;
	end = formatted + formatted_len;

	while (*p && dest < end)
	{
		if (*p == '{')
		{
			const char *brace_start = p;
			p++;
			if (*p == '}')
			{
				p++;
				if (seq_arg < num_args)
				{
					const char *arg = args[seq_arg++];
					while (*arg && dest < end)
					{
						*dest++ = *arg++;
					}
				}
			}
			else if (*p >= '0' && *p <= '9')
			{
				int index = 0;
				while (*p >= '0' && *p <= '9')
				{
					index = index * 10 + (*p - '0');
					p++;
				}
				if (*p == '}')
				{
					p++;
					if (index >= 0 && index < num_args)
					{
						const char *arg = args[index];
						while (*arg && dest < end)
						{
							*dest++ = *arg++;
						}
					}
				}
				else
				{
					const char *src = brace_start;
					while (src < p && dest < end)
					{
						*dest++ = *src++;
					}
				}
			}
			else
			{
				const char *src = brace_start;
				while (src <= p && dest < end)
				{
					*dest++ = *src++;
				}
			}
		}
		else
		{
			*dest++ = *p++;
		}
	}
	*dest = '\0';

	if (flags == PRINT_CHAT)
	{
		S_StartLocalSound("misc/talk.wav");
		con.ormask = 128;
	}

	Com_Printf("%s", formatted);
	con.ormask = 0;

	/* clean message */
	free(formatted);
	free(message);

	/* clean arguments */
	for (i = 0; i < num_args; i++)
	{
		free(args[i]);
	}
	free(args);
}

void
CL_ParseServerMessage(void)
{
	char *s;
	int i;

	if (cls.q1demoplayback)
	{
		CL_ParseQuake1ServerMessage();
		return;
	}

	/* if recording demos, copy the message out */
	if (cl_shownet->value == 1)
	{
		Com_Printf("%i ", net_message.cursize);
	}

	else if (cl_shownet->value >= 2)
	{
		Com_Printf("------------------\n");
	}

	/* parse the message */
	while (1)
	{
		int cmd;

		if (net_message.readcount > net_message.cursize)
		{
			Com_Error(ERR_DROP, "%s: Bad server message", __func__);
			return;
		}

		cmd = MSG_ReadByte(&net_message);

		if (cmd == -1)
		{
			SHOWNET("END OF MESSAGE");
			break;
		}

		/* Detect protocol by first cmd in stream */
		if (!cls.serverProtocol)
		{
			if (cmd == 0x07)
			{
				cls.serverProtocol = PROTOCOL_Q2TEST_VERSION;
			}
			else if (cmd == 0x0b)
			{
				cls.serverProtocol = PROTOCOL_H2DEMO_VERSION;
			}
			else if (cmd == 0x0c)
			{
				cls.serverProtocol = PROTOCOL_RELEASE_VERSION;
			}
		}

		cmd = P_CmdConvert(cmd, cls.serverProtocol);

		CL_ShowNetCmd(cmd);

		/* other commands */
		switch (cmd)
		{
			default:
				Com_Error(ERR_DROP, "%s: Illegible server message 0x%02x\n",
					__func__, cmd);
				return;

			case svc_nop:
				break;

			case svc_disconnect:
				Com_Error(ERR_DISCONNECT, "Server disconnected\n");
				return;

			case svc_reconnect:
				Com_Printf("Server disconnected, reconnecting\n");

				if (cls.download)
				{
					/* close download */
					fclose(cls.download);
					cls.download = NULL;
				}

				cls.state = ca_connecting;
				cls.serverProtocol = 0;
				cls.connect_time = -99999; /* CL_CheckForResend() will fire immediately */
				break;

			case svc_print:
				i = MSG_ReadByte(&net_message);
				if (i < 0)
				{
					SHOWNET("END OF MESSAGE");
					break;
				}

				if (i == PRINT_CHAT)
				{
					S_StartLocalSound("misc/talk.wav");
					con.ormask = 128;
				}

				Com_Printf("%s", MSG_ReadString(&net_message));
				con.ormask = 0;
				break;

			case svc_centerprint:
				SCR_CenterPrint(MSG_ReadString(&net_message));
				break;

			case svc_stufftext:
				s = MSG_ReadString(&net_message);
				Com_DPrintf("stufftext: %s\n", s);
				Cbuf_AddText(s);
				break;

			case svc_serverdata:
				Cbuf_Execute();  /* make sure any stuffed commands are done */
				CL_ParseServerData();
				break;

			case svc_configstring:
				CL_ParseConfigString(&net_message);
				break;

			case svc_sound:
				CL_ParseStartSoundPacket();
				break;

			case svc_spawnbaseline:
				CL_ParseBaseline();
				break;

			case svc_temp_entity:
				CL_ParseTEnt();
				break;

			case svc_muzzleflash:
				CL_AddMuzzleFlash();
				break;

			case svc_muzzleflash2:
				CL_AddMuzzleFlash2();
				break;

			case svc_download:
				CL_ParseDownload();
				break;

			case svc_frame:
				CL_ParseFrame();
				break;

			case svc_inventory:
				CL_ParseInventory();
				break;

			case svc_layout:
				s = MSG_ReadString(&net_message);
				Q_strlcpy(cl.layout, s, sizeof(cl.layout));
				break;

			case svc_playerinfo:
			case svc_packetentities:
			case svc_deltapacketentities:
				Com_Error(ERR_DROP, "Out of place frame data");
				return;

			/* RR22/RR23 */
			case svc_splitclient:
				/* next message for such split screen*/
				Com_DPrintf("%s: package for split screen %d\n",
					__func__, MSG_ReadByte(&net_message));
				break;

			case svc_configblast:
				CL_ParseConfigBlast();
				break;

			case svc_spawnbaselineblast:
				CL_ParseBaselineBlast();
				break;

			case svc_level_restart:
				CL_ParseLevelRestart();
				break;

			case svc_damage:
				CL_ParseDamage();
				break;

			case svc_locprint:
				CL_ParseLocPrint();
				break;

			case svc_fog:
				CL_AddFog(&cl.refdef.fog);
				break;

			case svc_waitingforplayers:
				CL_ParseWaitingForPlayers();
				break;

			case svc_bot_chat:
				CL_ParseBotChat();
				break;

			case svc_poi:
				CL_ParsePOI();
				break;

			case svc_help_path:
				CL_ParseHelpPath();
				break;

			case svc_muzzleflash3:
				CL_AddMuzzleFlash3();
				break;

			case svc_achievement:
				Com_Printf("Achievement: %s\n", MSG_ReadString(&net_message));
				break;

			/* Quake World */
			case svc_chokecount:
				Com_DPrintf("%s: %d packages skipped\n",
					__func__, MSG_ReadByte(&net_message));
				break;

			/* Heretic 2 */
			case svc_levelmsg_centerprint:
				{
					const char *sound = NULL;

					i = MSG_ReadShort(&net_message);
					if (i < 0)
					{
						SHOWNET("END OF MESSAGE");
						break;
					}

					SCR_CenterPrint(SV_LocalizationMessage(va("%d", i), &sound));
					if (sound)
					{
						S_StartLocalSound(sound);
					}
				}
				break;

			case svc_changecdtrack:
				{
					i = MSG_ReadByte(&net_message);
					if (i < 0)
					{
						SHOWNET("END OF MESSAGE");
						break;
					}
					OGG_PlayTrack(va("%i", i), true, true);

					i = MSG_ReadByte(&net_message);
					if (i < 0)
					{
						SHOWNET("END OF MESSAGE");
						break;
					}

					Com_DPrintf("%s: cd track %d looping unsupported\n",
						__func__, i);
				}
				break;

			case svc_framenum:
				cl.frame.serverframe = MSG_ReadLong(&net_message);
				cl.frame.servertime = cl.frame.serverframe * cl.frame_msec;
				cl.time = cl.frame.servertime;
				break;
		}
	}

	CL_AddNetgraph();

	/* we don't know if it is ok to save a demo message
	   until after we have parsed the frame */
	if (cls.demorecording && !cls.demowaiting)
	{
		CL_WriteDemoMessage();
	}
}
