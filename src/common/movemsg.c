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
 * Movement message (forward, backward, left, right, etc) handling.
 *
 * =======================================================================
 */

#include "header/common.h"
#include <limits.h>

vec3_t bytedirs[NUMVERTEXNORMALS] = {
	{-0.525731, 0.000000, 0.850651},
	{-0.442863, 0.238856, 0.864188},
	{-0.295242, 0.000000, 0.955423},
	{-0.309017, 0.500000, 0.809017},
	{-0.162460, 0.262866, 0.951056},
	{0.000000, 0.000000, 1.000000},
	{0.000000, 0.850651, 0.525731},
	{-0.147621, 0.716567, 0.681718},
	{0.147621, 0.716567, 0.681718},
	{0.000000, 0.525731, 0.850651},
	{0.309017, 0.500000, 0.809017},
	{0.525731, 0.000000, 0.850651},
	{0.295242, 0.000000, 0.955423},
	{0.442863, 0.238856, 0.864188},
	{0.162460, 0.262866, 0.951056},
	{-0.681718, 0.147621, 0.716567},
	{-0.809017, 0.309017, 0.500000},
	{-0.587785, 0.425325, 0.688191},
	{-0.850651, 0.525731, 0.000000},
	{-0.864188, 0.442863, 0.238856},
	{-0.716567, 0.681718, 0.147621},
	{-0.688191, 0.587785, 0.425325},
	{-0.500000, 0.809017, 0.309017},
	{-0.238856, 0.864188, 0.442863},
	{-0.425325, 0.688191, 0.587785},
	{-0.716567, 0.681718, -0.147621},
	{-0.500000, 0.809017, -0.309017},
	{-0.525731, 0.850651, 0.000000},
	{0.000000, 0.850651, -0.525731},
	{-0.238856, 0.864188, -0.442863},
	{0.000000, 0.955423, -0.295242},
	{-0.262866, 0.951056, -0.162460},
	{0.000000, 1.000000, 0.000000},
	{0.000000, 0.955423, 0.295242},
	{-0.262866, 0.951056, 0.162460},
	{0.238856, 0.864188, 0.442863},
	{0.262866, 0.951056, 0.162460},
	{0.500000, 0.809017, 0.309017},
	{0.238856, 0.864188, -0.442863},
	{0.262866, 0.951056, -0.162460},
	{0.500000, 0.809017, -0.309017},
	{0.850651, 0.525731, 0.000000},
	{0.716567, 0.681718, 0.147621},
	{0.716567, 0.681718, -0.147621},
	{0.525731, 0.850651, 0.000000},
	{0.425325, 0.688191, 0.587785},
	{0.864188, 0.442863, 0.238856},
	{0.688191, 0.587785, 0.425325},
	{0.809017, 0.309017, 0.500000},
	{0.681718, 0.147621, 0.716567},
	{0.587785, 0.425325, 0.688191},
	{0.955423, 0.295242, 0.000000},
	{1.000000, 0.000000, 0.000000},
	{0.951056, 0.162460, 0.262866},
	{0.850651, -0.525731, 0.000000},
	{0.955423, -0.295242, 0.000000},
	{0.864188, -0.442863, 0.238856},
	{0.951056, -0.162460, 0.262866},
	{0.809017, -0.309017, 0.500000},
	{0.681718, -0.147621, 0.716567},
	{0.850651, 0.000000, 0.525731},
	{0.864188, 0.442863, -0.238856},
	{0.809017, 0.309017, -0.500000},
	{0.951056, 0.162460, -0.262866},
	{0.525731, 0.000000, -0.850651},
	{0.681718, 0.147621, -0.716567},
	{0.681718, -0.147621, -0.716567},
	{0.850651, 0.000000, -0.525731},
	{0.809017, -0.309017, -0.500000},
	{0.864188, -0.442863, -0.238856},
	{0.951056, -0.162460, -0.262866},
	{0.147621, 0.716567, -0.681718},
	{0.309017, 0.500000, -0.809017},
	{0.425325, 0.688191, -0.587785},
	{0.442863, 0.238856, -0.864188},
	{0.587785, 0.425325, -0.688191},
	{0.688191, 0.587785, -0.425325},
	{-0.147621, 0.716567, -0.681718},
	{-0.309017, 0.500000, -0.809017},
	{0.000000, 0.525731, -0.850651},
	{-0.525731, 0.000000, -0.850651},
	{-0.442863, 0.238856, -0.864188},
	{-0.295242, 0.000000, -0.955423},
	{-0.162460, 0.262866, -0.951056},
	{0.000000, 0.000000, -1.000000},
	{0.295242, 0.000000, -0.955423},
	{0.162460, 0.262866, -0.951056},
	{-0.442863, -0.238856, -0.864188},
	{-0.309017, -0.500000, -0.809017},
	{-0.162460, -0.262866, -0.951056},
	{0.000000, -0.850651, -0.525731},
	{-0.147621, -0.716567, -0.681718},
	{0.147621, -0.716567, -0.681718},
	{0.000000, -0.525731, -0.850651},
	{0.309017, -0.500000, -0.809017},
	{0.442863, -0.238856, -0.864188},
	{0.162460, -0.262866, -0.951056},
	{0.238856, -0.864188, -0.442863},
	{0.500000, -0.809017, -0.309017},
	{0.425325, -0.688191, -0.587785},
	{0.716567, -0.681718, -0.147621},
	{0.688191, -0.587785, -0.425325},
	{0.587785, -0.425325, -0.688191},
	{0.000000, -0.955423, -0.295242},
	{0.000000, -1.000000, 0.000000},
	{0.262866, -0.951056, -0.162460},
	{0.000000, -0.850651, 0.525731},
	{0.000000, -0.955423, 0.295242},
	{0.238856, -0.864188, 0.442863},
	{0.262866, -0.951056, 0.162460},
	{0.500000, -0.809017, 0.309017},
	{0.716567, -0.681718, 0.147621},
	{0.525731, -0.850651, 0.000000},
	{-0.238856, -0.864188, -0.442863},
	{-0.500000, -0.809017, -0.309017},
	{-0.262866, -0.951056, -0.162460},
	{-0.850651, -0.525731, 0.000000},
	{-0.716567, -0.681718, -0.147621},
	{-0.716567, -0.681718, 0.147621},
	{-0.525731, -0.850651, 0.000000},
	{-0.500000, -0.809017, 0.309017},
	{-0.238856, -0.864188, 0.442863},
	{-0.262866, -0.951056, 0.162460},
	{-0.864188, -0.442863, 0.238856},
	{-0.809017, -0.309017, 0.500000},
	{-0.688191, -0.587785, 0.425325},
	{-0.681718, -0.147621, 0.716567},
	{-0.442863, -0.238856, 0.864188},
	{-0.587785, -0.425325, 0.688191},
	{-0.309017, -0.500000, 0.809017},
	{-0.147621, -0.716567, 0.681718},
	{-0.425325, -0.688191, 0.587785},
	{-0.162460, -0.262866, 0.951056},
	{0.442863, -0.238856, 0.864188},
	{0.162460, -0.262866, 0.951056},
	{0.309017, -0.500000, 0.809017},
	{0.147621, -0.716567, 0.681718},
	{0.000000, -0.525731, 0.850651},
	{0.425325, -0.688191, 0.587785},
	{0.587785, -0.425325, 0.688191},
	{0.688191, -0.587785, 0.425325},
	{-0.955423, 0.295242, 0.000000},
	{-0.951056, 0.162460, 0.262866},
	{-1.000000, 0.000000, 0.000000},
	{-0.850651, 0.000000, 0.525731},
	{-0.955423, -0.295242, 0.000000},
	{-0.951056, -0.162460, 0.262866},
	{-0.864188, 0.442863, -0.238856},
	{-0.951056, 0.162460, -0.262866},
	{-0.809017, 0.309017, -0.500000},
	{-0.864188, -0.442863, -0.238856},
	{-0.951056, -0.162460, -0.262866},
	{-0.809017, -0.309017, -0.500000},
	{-0.681718, 0.147621, -0.716567},
	{-0.681718, -0.147621, -0.716567},
	{-0.850651, 0.000000, -0.525731},
	{-0.688191, 0.587785, -0.425325},
	{-0.587785, 0.425325, -0.688191},
	{-0.425325, 0.688191, -0.587785},
	{-0.425325, -0.688191, -0.587785},
	{-0.587785, -0.425325, -0.688191},
	{-0.688191, -0.587785, -0.425325}
};

static const entity_xstate_t es_nullstate = {0};

size_t
MSG_ConfigString_Size(const char *s)
{
	return strlen(s) + 4; /* string length + null char + message type + index */
}

static uint64_t
DeltaEntityBits(const entity_xstate_t *from,
		const entity_xstate_t *to,
		qboolean newentity,
		int protocol)
{
	uint64_t bits = 0;

	if (to->number >= 256)
	{
		bits |= U_NUMBER16; /* number8 is implicit otherwise */
	}

	if (to->origin[0] != from->origin[0])
	{
		bits |= U_ORIGIN1;
	}

	if (to->origin[1] != from->origin[1])
	{
		bits |= U_ORIGIN2;
	}

	if (to->origin[2] != from->origin[2])
	{
		bits |= U_ORIGIN3;
	}

	if (to->angles[0] != from->angles[0])
	{
		bits |= U_ANGLE1;
	}

	if (to->angles[1] != from->angles[1])
	{
		bits |= U_ANGLE2;
	}

	if (to->angles[2] != from->angles[2])
	{
		bits |= U_ANGLE3;
	}

	if (to->skinnum != from->skinnum)
	{
		if ((unsigned)to->skinnum < 256)
		{
			bits |= U_SKIN8;
		}

		else if ((unsigned)to->skinnum < 0x10000)
		{
			bits |= U_SKIN16;
		}

		else
		{
			bits |= (U_SKIN8 | U_SKIN16);
		}
	}

	/* Scale with skins if force or different */
	if ((protocol == PROTOCOL_VERSION || protocol == PROTOCOL_RR22_VERSION) &&
		((to->scale[0] != from->scale[0]) ||
		 (to->scale[1] != from->scale[1]) ||
		 (to->scale[2] != from->scale[2])))
	{
		bits |= U_SCALE;
	}

	if ((protocol == PROTOCOL_VERSION || protocol == PROTOCOL_RR22_VERSION) &&
		(to->rr_alpha != from->rr_alpha))
	{
		bits |= U_ALPHA;
	}

	if (to->frame != from->frame)
	{
		if (to->frame < 256)
		{
			bits |= U_FRAME8;
		}

		else
		{
			bits |= U_FRAME16;
		}
	}

	if (to->effects != from->effects)
	{
		if (to->effects < 256)
		{
			bits |= U_EFFECTS8;
		}

		else if (to->effects < 0x8000)
		{
			bits |= U_EFFECTS16;
		}

		else
		{
			bits |= U_EFFECTS8 | U_EFFECTS16;
		}
	}

	if (to->rr_effects != from->rr_effects || to->rr_mesh != from->rr_mesh)
	{
		bits |= U_EFFECTS8 | U_EFFECTS16;
	}

	if (to->renderfx != from->renderfx)
	{
		if (to->renderfx < 256)
		{
			bits |= U_RENDERFX8;
		}

		else if (to->renderfx < 0x8000)
		{
			bits |= U_RENDERFX16;
		}

		else
		{
			bits |= U_RENDERFX8 | U_RENDERFX16;
		}
	}

	if (to->solid != from->solid)
	{
		bits |= U_SOLID;
	}

	/* event is not delta compressed, just 0 compressed */
	if (to->event)
	{
		bits |= U_EVENT;
	}

	if (to->modelindex != from->modelindex)
	{
		bits |= U_MODEL;
	}

	if (to->modelindex2 != from->modelindex2)
	{
		bits |= U_MODEL2;
	}

	if (to->modelindex3 != from->modelindex3)
	{
		bits |= U_MODEL3;
	}

	if (to->modelindex4 != from->modelindex4)
	{
		bits |= U_MODEL4;
	}

	if (to->sound != from->sound)
	{
		bits |= U_SOUND;
	}

	if (newentity || (to->renderfx & RF_BEAM))
	{
		bits |= U_OLDORIGIN;
	}

	if (bits & 0xff00000000)
	{
		bits |= U_MOREBITS4 | U_MOREBITS3 | U_MOREBITS2 | U_MOREBITS1;
	}

	else if (bits & 0xff000000)
	{
		bits |= U_MOREBITS3 | U_MOREBITS2 | U_MOREBITS1;
	}

	else if (bits & 0x00ff0000)
	{
		bits |= U_MOREBITS2 | U_MOREBITS1;
	}

	else if (bits & 0x0000ff00)
	{
		bits |= U_MOREBITS1;
	}

	return bits;
}

size_t
MSG_DeltaEntity_Size(const entity_xstate_t *from, const entity_xstate_t *to,
	qboolean force, qboolean newentity, int protocol)
{
	size_t sz;
	uint64_t bits;

	if (!from)
	{
		from = &es_nullstate;
	}

	if (!to)
	{
		to = &es_nullstate;
	}

	bits = DeltaEntityBits(from, to, newentity, protocol);

	if (!bits && !force)
	{
		return 0;
	}

	sz = 1;

	if (bits & 0xff00000000)
	{
		sz += 4;
	}
	else if (bits & 0xff000000)
	{
		sz += 3;
	}
	else if (bits & 0x00ff0000)
	{
		sz += 2;
	}
	else if (bits & 0x0000ff00)
	{
		sz++;
	}

	if (bits & U_NUMBER16)
	{
		sz += 2;
	}
	else
	{
		sz++;
	}

	if (IS_QII97_PROTOCOL(protocol))
	{
		if (bits & U_MODEL)
		{
			sz++;
		}

		if (bits & U_MODEL2)
		{
			sz++;
		}

		if (bits & U_MODEL3)
		{
			sz++;
		}

		if (bits & U_MODEL4)
		{
			sz++;
		}
	}
	else
	{
		if (bits & U_MODEL)
		{
			sz += 2;
		}

		if (bits & U_MODEL2)
		{
			sz += 2;
		}

		if (bits & U_MODEL3)
		{
			sz += 2;
		}

		if (bits & U_MODEL4)
		{
			sz += 2;
		}
	}

	if (bits & U_FRAME8)
	{
		sz++;
	}

	if (bits & U_FRAME16)
	{
		sz += 2;
	}

	if ((bits & U_SKIN8) && (bits & U_SKIN16)) /*used for laser colors */
	{
		sz += 4;
	}
	else if (bits & U_SKIN8)
	{
		sz++;
	}
	else if (bits & U_SKIN16)
	{
		sz += 2;
	}

	if ((bits & (U_EFFECTS8 | U_EFFECTS16)) == (U_EFFECTS8 | U_EFFECTS16))
	{
		sz += 4;
	}
	else if (bits & U_EFFECTS8)
	{
		sz++;
	}
	else if (bits & U_EFFECTS16)
	{
		sz += 2;
	}

	if ((bits & (U_RENDERFX8 | U_RENDERFX16)) == (U_RENDERFX8 | U_RENDERFX16))
	{
		sz += 4;
	}
	else if (bits & U_RENDERFX8)
	{
		sz++;
	}
	else if (bits & U_RENDERFX16)
	{
		sz += 2;
	}

	/* ReRelease effects */
	if (protocol == PROTOCOL_VERSION)
	{
		if ((bits & (U_EFFECTS8 | U_EFFECTS16)) == (U_EFFECTS8 | U_EFFECTS16))
		{
			sz += 8;
		}

		else if (bits & U_EFFECTS8)
		{
			sz += 2;
		}

		else if (bits & U_EFFECTS16)
		{
			sz += 4;
		}
	}

	if (bits & U_ORIGIN1)
	{
		sz += IS_QII97_PROTOCOL(protocol) ? 2 : 4;
	}

	if (bits & U_ORIGIN2)
	{
		sz += IS_QII97_PROTOCOL(protocol) ? 2 : 4;
	}

	if (bits & U_ORIGIN3)
	{
		sz += IS_QII97_PROTOCOL(protocol) ? 2 : 4;
	}

	if (bits & U_ANGLE1)
	{
		sz += IS_QII97_PROTOCOL(protocol) ? 1 : 2;
	}

	if (bits & U_ANGLE2)
	{
		sz += IS_QII97_PROTOCOL(protocol) ? 1 : 2;
	}

	if (bits & U_ANGLE3)
	{
		sz += IS_QII97_PROTOCOL(protocol) ? 1 : 2;
	}

	if (bits & U_OLDORIGIN)
	{
		sz += IS_QII97_PROTOCOL(protocol) ? 6 : 12;
	}

	if (bits & U_SOUND)
	{
		if (protocol == PROTOCOL_RR22_VERSION)
		{
			sz += 4;
		}
		else if (protocol == PROTOCOL_VERSION)
		{
			sz += 2;
		}
		else
		{
			sz++;
		}
	}

	if (bits & U_EVENT)
	{
		sz++;
	}

	if (bits & U_ALPHA)
	{
		if (protocol == PROTOCOL_VERSION)
		{
			sz += 4;
		}
		else
		{
			sz += 1;
		}
	}

	if (bits & U_SCALE)
	{
		if (protocol == PROTOCOL_VERSION)
		{
			/* 3 float for scale */
			sz += 12;
		}
		else
		{
			sz += 1;
		}
	}

	if (bits & U_INSTANCE)
	{
		sz += 1;
	}

	if (bits & U_OWNER)
	{
		sz += 2;
	}

	if (bits & U_OLDFRAME)
	{
		sz += 2;
	}

	if (bits & U_SOLID)
	{
		sz += 2;
	}

	return sz;
}

void
MSG_WriteChar(sizebuf_t *sb, int c)
{
	byte *buf;

	buf = SZ_GetSpace(sb, 1);
	buf[0] = c;
}

void
MSG_WriteByte(sizebuf_t *sb, int c)
{
	byte *buf;

	buf = SZ_GetSpace(sb, 1);
	buf[0] = c;
}

void
MSG_WriteShort(sizebuf_t *sb, int c)
{
	byte *buf;

	buf = SZ_GetSpace(sb, 2);
	buf[0] = c & 0xff;
	buf[1] = c >> 8;
}

void
MSG_WriteLong(sizebuf_t *sb, int c)
{
	byte *buf;

	buf = SZ_GetSpace(sb, 4);
	buf[0] = c & 0xff;
	buf[1] = (c >> 8) & 0xff;
	buf[2] = (c >> 16) & 0xff;
	buf[3] = c >> 24;
}

void
MSG_WriteFloat(sizebuf_t *sb, float f)
{
	union
	{
		float f;
		int l;
	} dat;

	dat.f = f;
	dat.l = LittleLong(dat.l);

	SZ_Write(sb, &dat.l, 4);
}

void
MSG_WriteString(sizebuf_t *sb, const char *s)
{
	if (!s)
	{
		SZ_Write(sb, "", 1);
	}

	else
	{
		SZ_Write(sb, s, (int)strlen(s) + 1);
	}
}

void
MSG_WriteCoord(sizebuf_t *sb, float f, int protocol)
{
	if (IS_QII97_PROTOCOL(protocol) ||
		(protocol == PROTOCOL_H2DEMO_VERSION) ||
		(protocol == PROTOCOL_Q2TEST_VERSION) ||
		(protocol == PROTOCOL_RR22_VERSION))
	{
		MSG_WriteShort(sb, (int)(f * 8));
	}
	else if ((protocol == PROTOCOL_VERSION) ||
			 (protocol == PROTOCOL_RR23_VERSION))
	{
		MSG_WriteFloat(sb, f);
	}
	else
	{
		Com_Error(ERR_DROP, "%s: unexpected protocol %d",
			__func__, protocol);
	}
}

void
MSG_WriteOrigin(sizebuf_t *sb, const int origin[3], int protocol)
{
	if (IS_QII97_PROTOCOL(protocol))
	{
		MSG_WriteShort(sb, origin[0]);
		MSG_WriteShort(sb, origin[1]);
		MSG_WriteShort(sb, origin[2]);
	}
	else if (IS_QIIRR_PROTOCOL(protocol))
	{
		MSG_WriteFloat(sb, origin[0] / 8.0f);
		MSG_WriteFloat(sb, origin[1] / 8.0f);
		MSG_WriteFloat(sb, origin[2] / 8.0f);
	}
	else if (protocol == PROTOCOL_VERSION)
	{
		MSG_WriteLong(sb, origin[0]);
		MSG_WriteLong(sb, origin[1]);
		MSG_WriteLong(sb, origin[2]);
	}
	else
	{
		Com_Error(ERR_DROP, "%s: unexpected protocol %d",
			__func__, protocol);
	}
}

void
MSG_WritePos(sizebuf_t *sb, const vec3_t pos, int protocol)
{
	MSG_WriteCoord(sb, pos[0], protocol);
	MSG_WriteCoord(sb, pos[1], protocol);
	MSG_WriteCoord(sb, pos[2], protocol);
}

void
MSG_WriteVel(sizebuf_t *sb, const short *vel, int protocol)
{
	if (IS_QIIRR_PROTOCOL(protocol))
	{
		MSG_WriteFloat(sb, vel[0] * 0.125f);
		MSG_WriteFloat(sb, vel[1] * 0.125f);
		MSG_WriteFloat(sb, vel[2] * 0.125f);
	}
	else if (IS_QII97_PROTOCOL(protocol) ||
			(protocol == PROTOCOL_VERSION))
	{
		MSG_WriteShort(sb, vel[0]);
		MSG_WriteShort(sb, vel[1]);
		MSG_WriteShort(sb, vel[2]);
	}
	else
	{
		Com_Error(ERR_DROP, "%s: unexpected protocol %d",
			__func__, protocol);
	}
}

void
MSG_WriteAngle(sizebuf_t *sb, float f, int protocol)
{
	if (IS_QII97_PROTOCOL(protocol))
	{
		MSG_WriteByte(sb, (int)(f * 256 / 360) & 255);
	}
	else if (protocol == PROTOCOL_RR22_VERSION)
	{
		MSG_WriteFloat(sb, f);
	}
	else if (protocol == PROTOCOL_VERSION)
	{
		MSG_WriteAngle16(sb, f);
	}
	else
	{
		Com_Error(ERR_DROP, "%s: unexpected protocol %d",
			__func__, protocol);
	}
}

void
MSG_WriteAngle16(sizebuf_t *sb, float f)
{
	MSG_WriteShort(sb, ANGLE2SHORT(f));
}

void
MSG_WriteDeltaAngles(sizebuf_t *sb, const short delta_angles[3], int protocol)
{
	if (IS_QIIRR_PROTOCOL(protocol))
	{
		MSG_WriteFloat(sb, SHORT2ANGLE(delta_angles[0]));
		MSG_WriteFloat(sb, SHORT2ANGLE(delta_angles[1]));
		MSG_WriteFloat(sb, SHORT2ANGLE(delta_angles[2]));
	}
	else if (IS_QII97_PROTOCOL(protocol) ||
			(protocol == PROTOCOL_VERSION))
	{
		MSG_WriteShort(sb, delta_angles[0]);
		MSG_WriteShort(sb, delta_angles[1]);
		MSG_WriteShort(sb, delta_angles[2]);
	}
	else
	{
		Com_Error(ERR_DROP, "%s: unexpected protocol %d",
			__func__, protocol);
	}
}

void
MSG_WriteViewAngles(sizebuf_t *sb, const vec3_t viewangles, int protocol)
{
	if (IS_QIIRR_PROTOCOL(protocol) ||
		(protocol == PROTOCOL_VERSION))
	{
		MSG_WriteFloat(sb, viewangles[0]);
		MSG_WriteFloat(sb, viewangles[1]);
		MSG_WriteFloat(sb, viewangles[2]);
	}
	else if (IS_QII97_PROTOCOL(protocol))
	{
		MSG_WriteAngle16(sb, viewangles[0]);
		MSG_WriteAngle16(sb, viewangles[1]);
		MSG_WriteAngle16(sb, viewangles[2]);
	}
	else
	{
		Com_Error(ERR_DROP, "%s: unexpected protocol %d",
			__func__, protocol);
	}
}

void
MSG_WriteViewOffset(sizebuf_t *sb, const vec3_t viewoffset, int protocol)
{
	if (IS_QIIRR_PROTOCOL(protocol))
	{
		MSG_WriteShort(sb, viewoffset[0] * 16);
		MSG_WriteShort(sb, viewoffset[1] * 16);
		MSG_WriteShort(sb, viewoffset[2] * 16);
		/* viewheight */
		MSG_WriteChar(sb, 0);
	}
	else if (IS_QII97_PROTOCOL(protocol))
	{
		MSG_WriteChar(sb, viewoffset[0] * 4);
		MSG_WriteChar(sb, viewoffset[1] * 4);
		MSG_WriteChar(sb, viewoffset[2] * 4);
	}
	else if (protocol == PROTOCOL_VERSION)
	{
		MSG_WriteShort(sb, viewoffset[0] * 16);
		MSG_WriteShort(sb, viewoffset[1] * 16);
		MSG_WriteShort(sb, viewoffset[2] * 16);
	}
	else
	{
		Com_Error(ERR_DROP, "%s: unexpected protocol %d",
			__func__, protocol);
	}
}

void
MSG_WriteKickAngles(sizebuf_t *sb, const vec3_t kick_angles, int protocol)
{
	if (IS_QIIRR_PROTOCOL(protocol) ||
		(protocol == PROTOCOL_VERSION))
	{
		MSG_WriteShort(sb, kick_angles[0] * 1024);
		MSG_WriteShort(sb, kick_angles[1] * 1024);
		MSG_WriteShort(sb, kick_angles[2] * 1024);
	}
	else if (IS_QII97_PROTOCOL(protocol))
	{
		MSG_WriteChar(sb, kick_angles[0] * 4);
		MSG_WriteChar(sb, kick_angles[1] * 4);
		MSG_WriteChar(sb, kick_angles[2] * 4);
	}
	else
	{
		Com_Error(ERR_DROP, "%s: unexpected protocol %d",
			__func__, protocol);
	}
}

void
MSG_WriteWeaponFrameAngles(sizebuf_t *sb, const vec3_t gunoffset, const vec3_t gunangles,
	int gunframe, int protocol)
{
	if (protocol == PROTOCOL_RR22_VERSION)
	{
		unsigned gunbits, i;

		gunbits = (0x7f << 9) + gunframe;

		MSG_WriteShort(sb, gunbits);

		gunbits >>= 9;

		for (i = 0; i < 3; i++)
		{
			if (gunbits & (1 << i))
			{
				MSG_WriteFloat(sb, gunoffset[i]);
			}
		}

		for (i = 0; i < 3; i++)
		{
			if (gunbits & (1 << (i + 3)))
			{
				MSG_WriteFloat(sb, gunangles[i]);
			}
		}

		if (gunbits & (1 << 6))
		{
			/* write gunrate, unsupported in classic protocol */
			MSG_WriteByte(sb, 0);
		}
	}
	else if (IS_QII97_PROTOCOL(protocol) ||
			(protocol == PROTOCOL_VERSION))
	{
		if (IS_QII97_PROTOCOL(protocol))
		{
			MSG_WriteByte(sb, gunframe);
		}
		else
		{
			MSG_WriteShort(sb, gunframe);
		}

		MSG_WriteChar(sb, gunoffset[0] * 4);
		MSG_WriteChar(sb, gunoffset[1] * 4);
		MSG_WriteChar(sb, gunoffset[2] * 4);
		MSG_WriteChar(sb, gunangles[0] * 4);
		MSG_WriteChar(sb, gunangles[1] * 4);
		MSG_WriteChar(sb, gunangles[2] * 4);
	}
	else
	{
		Com_Error(ERR_DROP, "%s: unexpected protocol %d",
			__func__, protocol);
	}
}

void
MSG_WriteConfigString(sizebuf_t *buf, short index, const char *s)
{
	MSG_WriteShort(buf, index);
	MSG_WriteString(buf, s);
}

void
MSG_WriteDeltaUsercmd(sizebuf_t *buf, const usercmd_t *from, const usercmd_t *cmd)
{
	int bits;

	/* Movement messages */
	bits = 0;

	if (cmd->angles[0] != from->angles[0])
	{
		bits |= CM_ANGLE1;
	}

	if (cmd->angles[1] != from->angles[1])
	{
		bits |= CM_ANGLE2;
	}

	if (cmd->angles[2] != from->angles[2])
	{
		bits |= CM_ANGLE3;
	}

	if (cmd->forwardmove != from->forwardmove)
	{
		bits |= CM_FORWARD;
	}

	if (cmd->sidemove != from->sidemove)
	{
		bits |= CM_SIDE;
	}

	if (cmd->upmove != from->upmove)
	{
		bits |= CM_UP;
	}

	if (cmd->buttons != from->buttons)
	{
		bits |= CM_BUTTONS;
	}

	if (cmd->impulse != from->impulse)
	{
		bits |= CM_IMPULSE;
	}

	MSG_WriteByte(buf, bits);

	if (bits & CM_ANGLE1)
	{
		MSG_WriteShort(buf, cmd->angles[0]);
	}

	if (bits & CM_ANGLE2)
	{
		MSG_WriteShort(buf, cmd->angles[1]);
	}

	if (bits & CM_ANGLE3)
	{
		MSG_WriteShort(buf, cmd->angles[2]);
	}

	if (bits & CM_FORWARD)
	{
		MSG_WriteShort(buf, cmd->forwardmove);
	}

	if (bits & CM_SIDE)
	{
		MSG_WriteShort(buf, cmd->sidemove);
	}

	if (bits & CM_UP)
	{
		MSG_WriteShort(buf, cmd->upmove);
	}

	if (bits & CM_BUTTONS)
	{
		MSG_WriteByte(buf, cmd->buttons);
	}

	if (bits & CM_IMPULSE)
	{
		MSG_WriteByte(buf, cmd->impulse);
	}

	MSG_WriteByte(buf, cmd->msec);
	MSG_WriteByte(buf, cmd->lightlevel);
}

void
MSG_WriteDir(sizebuf_t *sb, const vec3_t dir)
{
	int i, best;
	float bestd;

	if (!dir)
	{
		MSG_WriteByte(sb, 0);
		return;
	}

	bestd = 0;
	best = 0;

	for (i = 0; i < NUMVERTEXNORMALS; i++)
	{
		float d;

		d = DotProduct(dir, bytedirs[i]);

		if (d > bestd)
		{
			bestd = d;
			best = i;
		}
	}

	MSG_WriteByte(sb, best);
}

void
MSG_ReadDir(sizebuf_t *sb, vec3_t dir)
{
	int b;

	b = MSG_ReadByte(sb);
	if (b < 0)
	{
		Com_Error(ERR_DROP, "%s: unexpected message end", __func__);
		return;
	}

	if (b >= NUMVERTEXNORMALS)
	{
		Com_Error(ERR_DROP, "%s: out of range", __func__);
		return;
	}

	VectorCopy(bytedirs[b], dir);
}

/*
 * Writes part of a packetentities message.
 * Can delta from either a baseline or a previous packet_entity
 */
void
MSG_WriteDeltaEntity(const entity_xstate_t *from,
		const entity_xstate_t *to,
		sizebuf_t *msg,
		qboolean force,
		qboolean newentity,
		int protocol)
{
	uint64_t bits;

	if (!from)
	{
		from = &es_nullstate;
	}

	if (!to)
	{
		to = &es_nullstate;
	}

	/* entnums are sent in 16-bit form */
	if (to->number > SHRT_MAX)
	{
		return;
	}

	/* send an update */
	bits = DeltaEntityBits(from, to, newentity, protocol);

	if (!bits && !force)
	{
		return; /* nothing to send! */
	}

	MSG_WriteByte(msg, bits & 255);

	if (bits & 0xff00000000) /* U_MOREBITS4 */
	{
		MSG_WriteByte(msg, (bits >> 8) & 255);
		MSG_WriteByte(msg, (bits >> 16) & 255);
		MSG_WriteByte(msg, (bits >> 24) & 255);
		MSG_WriteByte(msg, (bits >> 32) & 255);
	}

	else if (bits & 0xff000000) /* U_MOREBITS3 */
	{
		MSG_WriteByte(msg, (bits >> 8) & 255);
		MSG_WriteByte(msg, (bits >> 16) & 255);
		MSG_WriteByte(msg, (bits >> 24) & 255);
	}

	else if (bits & 0x00ff0000) /* U_MOREBITS2 */
	{
		MSG_WriteByte(msg, (bits >> 8) & 255);
		MSG_WriteByte(msg, (bits >> 16) & 255);
	}

	else if (bits & 0x0000ff00) /* U_MOREBITS1 */
	{
		MSG_WriteByte(msg, (bits >> 8) & 255);
	}

	if (bits & U_NUMBER16)
	{
		MSG_WriteShort(msg, to->number);
	}

	else
	{
		MSG_WriteByte(msg, to->number);
	}

	if (IS_QII97_PROTOCOL(protocol))
	{
		if (bits & U_MODEL)
		{
			int modelindex = to->modelindex;

			/* New protocol use 16 bit for model id, and custom player model
			 * id is different to old one, converty back */
			if (modelindex == CUSTOM_PLAYER_MODEL)
			{
				modelindex = QII97_PLAYER_MODEL;
			}
			MSG_WriteByte(msg, modelindex);
		}

		if (bits & U_MODEL2)
		{
			int modelindex = to->modelindex2;

			/* New protocol use 16 bit for model id, and custom player model
			 * id is different to old one, converty back */
			if (modelindex == CUSTOM_PLAYER_MODEL)
			{
				modelindex = QII97_PLAYER_MODEL;
			}
			MSG_WriteByte(msg, modelindex);
		}

		if (bits & U_MODEL3)
		{
			MSG_WriteByte(msg, to->modelindex3);
		}

		if (bits & U_MODEL4)
		{
			MSG_WriteByte(msg, to->modelindex4);
		}
	}
	else
	{
		if (bits & U_MODEL)
		{
			MSG_WriteShort(msg, to->modelindex);
		}

		if (bits & U_MODEL2)
		{
			MSG_WriteShort(msg, to->modelindex2);
		}

		if (bits & U_MODEL3)
		{
			MSG_WriteShort(msg, to->modelindex3);
		}

		if (bits & U_MODEL4)
		{
			MSG_WriteShort(msg, to->modelindex4);
		}
	}

	if (bits & U_FRAME8)
	{
		MSG_WriteByte(msg, to->frame);
	}

	if (bits & U_FRAME16)
	{
		MSG_WriteShort(msg, to->frame);
	}

	if ((bits & U_SKIN8) && (bits & U_SKIN16)) /* used for laser colors */
	{
		MSG_WriteLong(msg, to->skinnum);
	}

	else if (bits & U_SKIN8)
	{
		MSG_WriteByte(msg, to->skinnum);
	}

	else if (bits & U_SKIN16)
	{
		MSG_WriteShort(msg, to->skinnum);
	}

	if ((bits & (U_EFFECTS8 | U_EFFECTS16)) == (U_EFFECTS8 | U_EFFECTS16))
	{
		MSG_WriteLong(msg, to->effects);
	}

	else if (bits & U_EFFECTS8)
	{
		MSG_WriteByte(msg, to->effects);
	}

	else if (bits & U_EFFECTS16)
	{
		MSG_WriteShort(msg, to->effects);
	}

	/* ReRelease effects */
	if (protocol == PROTOCOL_VERSION)
	{
		if ((bits & (U_EFFECTS8 | U_EFFECTS16)) == (U_EFFECTS8 | U_EFFECTS16))
		{
			MSG_WriteLong(msg, to->rr_effects);
			MSG_WriteLong(msg, to->rr_mesh);
		}

		else if (bits & U_EFFECTS8)
		{
			MSG_WriteByte(msg, to->rr_effects);
			MSG_WriteByte(msg, to->rr_mesh);
		}

		else if (bits & U_EFFECTS16)
		{
			MSG_WriteShort(msg, to->rr_effects);
			MSG_WriteShort(msg, to->rr_mesh);
		}
	}

	if ((bits & (U_RENDERFX8 | U_RENDERFX16)) == (U_RENDERFX8 | U_RENDERFX16))
	{
		MSG_WriteLong(msg, to->renderfx);
	}

	else if (bits & U_RENDERFX8)
	{
		MSG_WriteByte(msg, to->renderfx);
	}

	else if (bits & U_RENDERFX16)
	{
		MSG_WriteShort(msg, to->renderfx);
	}

	if (protocol == PROTOCOL_RR22_VERSION)
	{
		MSG_WriteShort(msg, to->solid);
	}

	if (bits & U_ORIGIN1)
	{
		if (protocol == PROTOCOL_RR22_VERSION && to->solid)
		{
			/* Write to float hack */
			MSG_WriteCoord(msg, to->origin[0], PROTOCOL_VERSION);
		}
		else
		{
			MSG_WriteCoord(msg, to->origin[0], protocol);
		}
	}

	if (bits & U_ORIGIN2)
	{
		if (protocol == PROTOCOL_RR22_VERSION && to->solid)
		{
			/* Write to float hack */
			MSG_WriteCoord(msg, to->origin[1], PROTOCOL_VERSION);
		}
		else
		{
			MSG_WriteCoord(msg, to->origin[1], protocol);
		}
	}

	if (bits & U_ORIGIN3)
	{
		if (protocol == PROTOCOL_RR22_VERSION && to->solid)
		{
			/* Write to float hack */
			MSG_WriteCoord(msg, to->origin[2], PROTOCOL_VERSION);
		}
		else
		{
			MSG_WriteCoord(msg, to->origin[2], protocol);
		}
	}

	if (bits & U_ANGLE1)
	{
		MSG_WriteAngle(msg, to->angles[0], protocol);
	}

	if (bits & U_ANGLE2)
	{
		MSG_WriteAngle(msg, to->angles[1], protocol);
	}

	if (bits & U_ANGLE3)
	{
		MSG_WriteAngle(msg, to->angles[2], protocol);
	}

	if (bits & U_OLDORIGIN)
	{
		MSG_WritePos(msg, to->old_origin, protocol);
	}

	if (bits & U_SOUND)
	{
		if (protocol == PROTOCOL_VERSION || protocol == PROTOCOL_RR22_VERSION)
		{
			MSG_WriteShort(msg, to->sound);
		}
		else
		{
			MSG_WriteByte(msg, to->sound);
		}
	}

	if (bits & U_EVENT)
	{
		MSG_WriteByte(msg, to->event);
	}

	if (bits & U_ALPHA)
	{
		if (protocol == PROTOCOL_VERSION)
		{
			MSG_WriteFloat(msg, to->rr_alpha);
		}
		else
		{
			MSG_WriteByte(msg, to->rr_alpha * 255.0f);
		}
	}

	if (bits & U_SCALE)
	{
		/* Send scale */
		if (protocol == PROTOCOL_VERSION)
		{
			int i;

			for (i = 0; i < 3; i++)
			{
				MSG_WriteFloat(msg, to->scale[i]);
			}
		}
		else
		{
			MSG_WriteByte(msg, (
				to->scale[0] +
				to->scale[1] +
				to->scale[2]
			) / 3 * 255.0f);
		}
	}

	if ((bits & U_SOLID) && (protocol != PROTOCOL_RR22_VERSION))
	{
		MSG_WriteShort(msg, to->solid);
	}
}

void
MSG_BeginReading(sizebuf_t *msg)
{
	msg->readcount = 0;
}

int
MSG_ReadChar(sizebuf_t *msg_read)
{
	int c;

	if (msg_read->readcount + 1 > msg_read->cursize)
	{
		c = -1;
	}

	else
	{
		c = (signed char)msg_read->data[msg_read->readcount];
	}

	msg_read->readcount++;

	return c;
}

int
MSG_ReadByte(sizebuf_t *msg_read)
{
	int c;

	if (msg_read->readcount + 1 > msg_read->cursize)
	{
		c = -1;
	}

	else
	{
		c = (unsigned char)msg_read->data[msg_read->readcount];
	}

	msg_read->readcount++;

	return c;
}

int
MSG_ReadShort(sizebuf_t *msg_read)
{
	int c;

	if (msg_read->readcount + 2 > msg_read->cursize)
	{
		c = -1;
	}

	else
	{
		c = (short)(msg_read->data[msg_read->readcount]
					+ (msg_read->data[msg_read->readcount + 1] << 8));
	}

	msg_read->readcount += 2;

	return c;
}

int
MSG_ReadLong(sizebuf_t *msg_read)
{
	int c;

	if (msg_read->readcount + 4 > msg_read->cursize)
	{
		c = -1;
	}

	else
	{
		c = (unsigned int)msg_read->data[msg_read->readcount]
			+ ((unsigned int)msg_read->data[msg_read->readcount + 1] << 8)
			+ ((unsigned int)msg_read->data[msg_read->readcount + 2] << 16)
			+ ((unsigned int)msg_read->data[msg_read->readcount + 3] << 24);
	}

	msg_read->readcount += 4;

	return c;
}

float
MSG_ReadFloat(sizebuf_t *msg_read)
{
	union
	{
		byte b[4];
		float f;
		int l;
	} dat;

	if (msg_read->readcount + 4 > msg_read->cursize)
	{
		dat.f = -1;
	}

	else
	{
		dat.b[0] = msg_read->data[msg_read->readcount];
		dat.b[1] = msg_read->data[msg_read->readcount + 1];
		dat.b[2] = msg_read->data[msg_read->readcount + 2];
		dat.b[3] = msg_read->data[msg_read->readcount + 3];
	}

	msg_read->readcount += 4;

	dat.l = LittleLong(dat.l);

	return dat.f;
}

char *
MSG_ReadString(sizebuf_t *msg_read)
{
	static char string[2048];
	int l;

	l = 0;

	do
	{
		int c;

		c = MSG_ReadByte(msg_read);

		if ((c == -1) || (c == 0))
		{
			break;
		}

		string[l] = c;
		l++;
	}
	while (l < sizeof(string) - 1);

	string[l] = 0;

	return string;
}

char *
MSG_ReadStringLine(sizebuf_t *msg_read)
{
	static char string[2048];
	int l;

	l = 0;

	do
	{
		int c;

		c = MSG_ReadByte(msg_read);

		if ((c == -1) || (c == 0) || (c == '\n'))
		{
			break;
		}

		string[l] = c;
		l++;
	}
	while (l < sizeof(string) - 1);

	string[l] = 0;

	return string;
}

float
MSG_ReadCoord(sizebuf_t *msg_read, int protocol)
{
	if (IS_QII97_PROTOCOL(protocol) ||
		(protocol == PROTOCOL_H2DEMO_VERSION) ||
		(protocol == PROTOCOL_Q2TEST_VERSION) ||
		(protocol == PROTOCOL_RR22_VERSION))
	{
		return MSG_ReadShort(msg_read) * (0.125f);
	}
	else if ((protocol == PROTOCOL_VERSION) ||
		(protocol == PROTOCOL_RR23_VERSION))
	{
		return MSG_ReadFloat(msg_read);
	}
	else
	{
		Com_Error(ERR_DROP, "%s: unexpected protocol %d",
			__func__, protocol);
		return 0;
	}
}

void
MSG_ReadOrigin(sizebuf_t *msg_read, int origin[3], int protocol)
{
	if (IS_QII97_PROTOCOL(protocol) ||
		(protocol == PROTOCOL_Q2TEST_VERSION) ||
		(protocol == PROTOCOL_H2DEMO_VERSION))
	{
		origin[0] = MSG_ReadShort(msg_read);
		origin[1] = MSG_ReadShort(msg_read);
		origin[2] = MSG_ReadShort(msg_read);
	}
	else if (IS_QIIRR_PROTOCOL(protocol))
	{
		origin[0] = MSG_ReadFloat(&net_message) * 8.0f + 0.5f;
		origin[1] = MSG_ReadFloat(&net_message) * 8.0f + 0.5f;
		origin[2] = MSG_ReadFloat(&net_message) * 8.0f + 0.5f;
	}
	else if (protocol == PROTOCOL_VERSION)
	{
		origin[0] = MSG_ReadLong(msg_read);
		origin[1] = MSG_ReadLong(msg_read);
		origin[2] = MSG_ReadLong(msg_read);
	}
	else
	{
		Com_Error(ERR_DROP, "%s: unexpected protocol %d",
			__func__, protocol);
	}
}

void
MSG_ReadPos(sizebuf_t *msg_read, vec3_t pos, int protocol)
{
	pos[0] = MSG_ReadCoord(msg_read, protocol);
	pos[1] = MSG_ReadCoord(msg_read, protocol);
	pos[2] = MSG_ReadCoord(msg_read, protocol);
}

void
MSG_ReadVel(sizebuf_t *msg_read, short *vel, int protocol)
{
	if (IS_QIIRR_PROTOCOL(protocol))
	{
		vel[0] = MSG_ReadFloat(msg_read) * 8.0f + 0.5f;
		vel[1] = MSG_ReadFloat(msg_read) * 8.0f + 0.5f;
		vel[2] = MSG_ReadFloat(msg_read) * 8.0f + 0.5f;
	}
	else if (IS_QII97_PROTOCOL(protocol) ||
			(protocol == PROTOCOL_Q2TEST_VERSION) ||
			(protocol == PROTOCOL_H2DEMO_VERSION) ||
			(protocol == PROTOCOL_VERSION))
	{
		vel[0] = MSG_ReadShort(msg_read);
		vel[1] = MSG_ReadShort(msg_read);
		vel[2] = MSG_ReadShort(msg_read);
	}
	else
	{
		Com_Error(ERR_DROP, "%s: unexpected protocol %d",
			__func__, protocol);
	}
}

float
MSG_ReadAngle(sizebuf_t *msg_read, int protocol)
{
	if (IS_QII97_PROTOCOL(protocol) ||
		(protocol == PROTOCOL_Q2TEST_VERSION) ||
		(protocol == PROTOCOL_H2DEMO_VERSION))
	{
		return MSG_ReadChar(msg_read) * 1.40625f;
	}
	else if (IS_QIIRR_PROTOCOL(protocol))
	{
		return MSG_ReadFloat(&net_message);
	}
	else if (protocol == PROTOCOL_VERSION)
	{
		return MSG_ReadAngle16(msg_read);
	}
	else
	{
		Com_Error(ERR_DROP, "%s: unexpected protocol %d",
			__func__, protocol);
		return 0;
	}
}

float
MSG_ReadAngle16(sizebuf_t *msg_read)
{
	return SHORT2ANGLE(MSG_ReadShort(msg_read));
}

void
MSG_ReadDeltaAngles(sizebuf_t *msg_read, short delta_angles[3], int protocol)
{
	if (IS_QIIRR_PROTOCOL(protocol))
	{
		delta_angles[0] = ANGLE2SHORT(MSG_ReadFloat(msg_read));
		delta_angles[1] = ANGLE2SHORT(MSG_ReadFloat(msg_read));
		delta_angles[2] = ANGLE2SHORT(MSG_ReadFloat(msg_read));
	}
	else if (IS_QII97_PROTOCOL(protocol) ||
			(protocol == PROTOCOL_H2DEMO_VERSION) ||
			(protocol == PROTOCOL_Q2TEST_VERSION) ||
			(protocol == PROTOCOL_VERSION))
	{
		delta_angles[0] = MSG_ReadShort(msg_read);
		delta_angles[1] = MSG_ReadShort(msg_read);
		delta_angles[2] = MSG_ReadShort(msg_read);
	}
	else
	{
		Com_Error(ERR_DROP, "%s: unexpected protocol %d",
			__func__, protocol);
	}
}

void
MSG_ReadViewAngles(sizebuf_t *msg_read, vec3_t viewangles, int protocol)
{
	if (IS_QIIRR_PROTOCOL(protocol) ||
		(protocol == PROTOCOL_VERSION))
	{
		viewangles[0] = MSG_ReadFloat(msg_read);
		viewangles[1] = MSG_ReadFloat(msg_read);
		viewangles[2] = MSG_ReadFloat(msg_read);
	}
	else if (IS_QII97_PROTOCOL(protocol) ||
		(protocol == PROTOCOL_Q2TEST_VERSION) ||
		(protocol == PROTOCOL_H2DEMO_VERSION))
	{
		viewangles[0] = MSG_ReadAngle16(msg_read);
		viewangles[1] = MSG_ReadAngle16(msg_read);
		viewangles[2] = MSG_ReadAngle16(msg_read);
	}
	else
	{
		Com_Error(ERR_DROP, "%s: unexpected protocol %d",
			__func__, protocol);
	}
}

void
MSG_ReadViewOffset(sizebuf_t *msg_read, vec3_t viewoffset, int protocol)
{
	if (IS_QIIRR_PROTOCOL(protocol))
	{
		viewoffset[0] = MSG_ReadShort(msg_read) / 16.0f;
		viewoffset[1] = MSG_ReadShort(msg_read) / 16.0f;
		viewoffset[2] = MSG_ReadShort(msg_read) / 16.0f;
		/* viewheight */
		viewoffset[2] += MSG_ReadChar(msg_read);
	}
	else if (IS_QII97_PROTOCOL(protocol))
	{
		viewoffset[0] = MSG_ReadChar(msg_read) * 0.25f;
		viewoffset[1] = MSG_ReadChar(msg_read) * 0.25f;
		viewoffset[2] = MSG_ReadChar(msg_read) * 0.25f;
	}
	else if (protocol == PROTOCOL_VERSION)
	{
		viewoffset[0] = MSG_ReadShort(msg_read) / 16.0f;
		viewoffset[1] = MSG_ReadShort(msg_read) / 16.0f;
		viewoffset[2] = MSG_ReadShort(msg_read) / 16.0f;
	}
	else
	{
		Com_Error(ERR_DROP, "%s: unexpected protocol %d",
			__func__, protocol);
	}
}

void
MSG_ReadKickAngles(sizebuf_t *msg_read, vec3_t kick_angles, int protocol)
{
	if (IS_QIIRR_PROTOCOL(protocol) ||
		(protocol == PROTOCOL_VERSION))
	{
		kick_angles[0] = MSG_ReadShort(msg_read) / 1024.0f;
		kick_angles[1] = MSG_ReadShort(msg_read) / 1024.0f;
		kick_angles[2] = MSG_ReadShort(msg_read) / 1024.0f;
	}
	else if (IS_QII97_PROTOCOL(protocol))
	{
		kick_angles[0] = MSG_ReadChar(msg_read) * 0.25f;
		kick_angles[1] = MSG_ReadChar(msg_read) * 0.25f;
		kick_angles[2] = MSG_ReadChar(msg_read) * 0.25f;
	}
	else
	{
		Com_Error(ERR_DROP, "%s: unexpected protocol %d",
			__func__, protocol);
	}
}

void
MSG_ReadBlend(sizebuf_t *msg_read, vec4_t blend)
{
	unsigned i;

	for (i = 0; i < 4; i++)
	{
		blend[i] = MSG_ReadByte(msg_read) / 255.0f;
	}
}

void
MSG_ReadWeaponFrameAngles(sizebuf_t *msg_read, vec3_t gunoffset, vec3_t gunangles,
	int *gunframe, int protocol)
{
	if (IS_QIIRR_PROTOCOL(protocol))
	{
		unsigned gunbits, i;

		gunbits = MSG_ReadShort(msg_read);

		*gunframe = gunbits & 0x1ff;
		gunbits >>= 9;

		for (i = 0; i < 3; i++)
		{
			if (gunbits & (1 << i))
			{
				gunoffset[i] = MSG_ReadFloat(msg_read);
			}
		}

		for (i = 0; i < 3; i++)
		{
			if (gunbits & (1 << (i + 3)))
			{
				gunangles[i] = MSG_ReadFloat(msg_read);
			}
		}

		if (gunbits & (1 << 6))
		{
			/* read gunrate, unsupported in classic protocol */
			MSG_ReadByte(msg_read);
		}
	}
	else if (IS_QII97_PROTOCOL(protocol) ||
			(protocol == PROTOCOL_VERSION))
	{
		unsigned i;

		if (IS_QII97_PROTOCOL(protocol))
		{
			*gunframe = MSG_ReadByte(msg_read);
		}
		else
		{
			*gunframe = MSG_ReadShort(msg_read);
		}

		for (i = 0; i < 3; i++)
		{
			gunoffset[i] = MSG_ReadChar(msg_read) * 0.25f;
		}

		for (i = 0; i < 3; i++)
		{
			gunangles[i] = MSG_ReadChar(msg_read) * 0.25f;
		}
	}
	else if (protocol == PROTOCOL_Q2TEST_VERSION)
	{
		unsigned i;

		*gunframe = MSG_ReadByte(msg_read);

		/* unknow field */
		MSG_ReadByte(msg_read);

		for (i = 0; i < 3; i++)
		{
			gunoffset[i] = MSG_ReadChar(msg_read) * 0.25f;
		}

		for (i = 0; i < 3; i++)
		{
			gunangles[i] = MSG_ReadChar(msg_read) * 0.25f;
		}
	}
	else
	{
		Com_Error(ERR_DROP, "%s: unexpected protocol %d",
			__func__, protocol);
	}
}

void
MSG_ReadDeltaUsercmd(sizebuf_t *msg_read, const usercmd_t *from, usercmd_t *move)
{
	int bits;

	memcpy(move, from, sizeof(*move));

	bits = MSG_ReadByte(msg_read);

	/* read current angles */
	if (bits & CM_ANGLE1)
	{
		move->angles[0] = MSG_ReadShort(msg_read);
	}

	if (bits & CM_ANGLE2)
	{
		move->angles[1] = MSG_ReadShort(msg_read);
	}

	if (bits & CM_ANGLE3)
	{
		move->angles[2] = MSG_ReadShort(msg_read);
	}

	/* read movement */
	if (bits & CM_FORWARD)
	{
		move->forwardmove = MSG_ReadShort(msg_read);
	}

	if (bits & CM_SIDE)
	{
		move->sidemove = MSG_ReadShort(msg_read);
	}

	if (bits & CM_UP)
	{
		move->upmove = MSG_ReadShort(msg_read);
	}

	/* read buttons */
	if (bits & CM_BUTTONS)
	{
		move->buttons = MSG_ReadByte(msg_read);
	}

	if (bits & CM_IMPULSE)
	{
		move->impulse = MSG_ReadByte(msg_read);
	}

	/* read time to run command */
	move->msec = MSG_ReadByte(msg_read);

	/* read the light level */
	move->lightlevel = MSG_ReadByte(msg_read);
}

void
MSG_ReadData(sizebuf_t *msg_read, void *data, int len)
{
	int i;

	for (i = 0; i < len; i++)
	{
		((byte *)data)[i] = MSG_ReadByte(msg_read);
	}
}
