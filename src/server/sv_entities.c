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
 * Server entity handling. Just encodes the entties of a client side
 * frame into network / local communication packages and sends them to
 * the appropriate clients.
 *
 * =======================================================================
 */

#include <stdint.h>

#include "header/server.h"

/*
 * Writes a delta update of an entity_state_t list to the message.
 */
static void
SV_EmitPacketEntities(const client_frame_t *from, const client_frame_t *to, sizebuf_t *msg,
	int protocol)
{
	const entity_xstate_t *oldent, *newent;
	int oldindex, newindex;
	int from_num_entities;

	MSG_WriteByte(msg, svc_packetentities);

	if (!from)
	{
		from_num_entities = 0;
	}
	else
	{
		from_num_entities = from->num_entities;
	}

	newindex = 0;
	oldindex = 0;
	newent = NULL;
	oldent = NULL;

	while (newindex < to->num_entities || oldindex < from_num_entities)
	{
		int oldnum, newnum;

		if (msg->cursize > MAX_MSGLEN - 150)
		{
			break;
		}

		if (newindex >= to->num_entities)
		{
			newnum = 99999;
		}
		else
		{
			newent = &svs.client_entities[(to->first_entity +
					 newindex) % svs.num_client_entities];
			newnum = newent->number;
		}

		if (oldindex >= from_num_entities)
		{
			oldnum = 99999;
		}
		else
		{
			oldent = &svs.client_entities[(from->first_entity +
					 oldindex) % svs.num_client_entities];
			oldnum = oldent->number;
		}

		if (newent && newnum == oldnum)
		{
			/* delta update from old position. because the force
			   parm is false, this will not result in any bytes
			   being emited if the entity has not changed at all
			   note that players are always 'newentities', this
			   updates their oldorigin always and prevents warping */
			MSG_WriteDeltaEntity(oldent, newent, msg,
					false, newent->number <= maxclients->value, protocol);
			oldindex++;
			newindex++;
			continue;
		}

		if (newnum < oldnum)
		{
			/* this is a new entity, send it from the baseline */
			MSG_WriteDeltaEntity(
				(newnum < sv.numbaselines) ? &sv.baselines[newnum] : NULL,
				newent, msg, true, true, protocol);

			newindex++;
			continue;
		}

		if (newnum > oldnum)
		{
			int bits;

			/* the old entity isn't present in the new message */
			bits = U_REMOVE;

			if (oldnum >= 256)
			{
				bits |= U_NUMBER16 | U_MOREBITS1;
			}

			MSG_WriteByte(msg, bits & 255);

			if (bits & 0x0000ff00)
			{
				MSG_WriteByte(msg, (bits >> 8) & 255);
			}

			if (bits & U_NUMBER16)
			{
				MSG_WriteShort(msg, oldnum);
			}
			else
			{
				MSG_WriteByte(msg, oldnum);
			}

			oldindex++;
			continue;
		}
	}

	MSG_WriteShort(msg, 0);
}

static void
SV_WritePlayerstateToClient(client_frame_t *from, client_frame_t *to,
		sizebuf_t *msg, int protocol)
{
	int statbits[8], stats_size, pflags, group, idummy[3];
	const player_xstate_t *ps, *ops;
	const int *origin, *oorig;
	player_xstate_t dummy;

	ps = &to->ps;
	origin = to->origin;

	if (!from)
	{
		memset(&idummy, 0, sizeof(idummy));
		oorig = idummy;

		memset(&dummy, 0, sizeof(dummy));
		ops = &dummy;
	}
	else
	{
		ops = &from->ps;
		oorig = from->origin;
	}

	/* determine what needs to be sent */
	pflags = 0;

	if (ps->pmove.pm_type != ops->pmove.pm_type)
	{
		pflags |= PS_M_TYPE;
	}

	if (IS_QII97_PROTOCOL(protocol))
	{
		if ((ps->pmove.origin[0] != ops->pmove.origin[0]) ||
			(ps->pmove.origin[1] != ops->pmove.origin[1]) ||
			(ps->pmove.origin[2] != ops->pmove.origin[2]))
		{
			pflags |= PS_M_ORIGIN;
		}
	}
	else
	{
		if ((origin[0] != oorig[0]) ||
			(origin[1] != oorig[1]) ||
			(origin[2] != oorig[2]))
		{
			pflags |= PS_M_ORIGIN;
		}
	}

	if ((ps->pmove.velocity[0] != ops->pmove.velocity[0]) ||
		(ps->pmove.velocity[1] != ops->pmove.velocity[1]) ||
		(ps->pmove.velocity[2] != ops->pmove.velocity[2]))
	{
		pflags |= PS_M_VELOCITY;
	}

	if (ps->pmove.pm_time != ops->pmove.pm_time)
	{
		pflags |= PS_M_TIME;
	}

	if (ps->pmove.pm_flags != ops->pmove.pm_flags)
	{
		pflags |= PS_M_FLAGS;
	}

	if (ps->pmove.gravity != ops->pmove.gravity)
	{
		pflags |= PS_M_GRAVITY;
	}

	if ((ps->pmove.delta_angles[0] != ops->pmove.delta_angles[0]) ||
		(ps->pmove.delta_angles[1] != ops->pmove.delta_angles[1]) ||
		(ps->pmove.delta_angles[2] != ops->pmove.delta_angles[2]))
	{
		pflags |= PS_M_DELTA_ANGLES;
	}

	if ((ps->viewoffset[0] != ops->viewoffset[0]) ||
		(ps->viewoffset[1] != ops->viewoffset[1]) ||
		(ps->viewoffset[2] != ops->viewoffset[2]))
	{
		pflags |= PS_VIEWOFFSET;
	}

	if ((ps->viewangles[0] != ops->viewangles[0]) ||
		(ps->viewangles[1] != ops->viewangles[1]) ||
		(ps->viewangles[2] != ops->viewangles[2]))
	{
		pflags |= PS_VIEWANGLES;
	}

	if ((ps->kick_angles[0] != ops->kick_angles[0]) ||
		(ps->kick_angles[1] != ops->kick_angles[1]) ||
		(ps->kick_angles[2] != ops->kick_angles[2]))
	{
		pflags |= PS_KICKANGLES;
	}

	if ((ps->blend[0] != ops->blend[0]) ||
		(ps->blend[1] != ops->blend[1]) ||
		(ps->blend[2] != ops->blend[2]) ||
		(ps->blend[3] != ops->blend[3]))
	{
		pflags |= PS_BLEND;
	}

	if (ps->fov != ops->fov)
	{
		pflags |= PS_FOV;
	}

	if (ps->rdflags != ops->rdflags)
	{
		pflags |= PS_RDFLAGS;
	}

	if ((ps->gunframe != ops->gunframe) ||
		/* added so weapon angle/offset update during pauseframes */
		(ps->gunoffset[0] != ops->gunoffset[0]) ||
		(ps->gunoffset[1] != ops->gunoffset[1]) ||
		(ps->gunoffset[2] != ops->gunoffset[2]) ||

		(ps->gunangles[0] != ops->gunangles[0]) ||
		(ps->gunangles[1] != ops->gunangles[1]) ||
		(ps->gunangles[2] != ops->gunangles[2]))
	{
		pflags |= PS_WEAPONFRAME;
	}

	if ((protocol == PROTOCOL_VERSION) && (
		(ps->mins[0] != ops->mins[0]) ||
		(ps->mins[1] != ops->mins[1]) ||
		(ps->mins[2] != ops->mins[2]) ||
		(ps->maxs[0] != ops->maxs[0]) ||
		(ps->maxs[1] != ops->maxs[1]) ||
		(ps->maxs[2] != ops->maxs[2])
	))
	{
		pflags |= PS_MINS_MAXS;
	}

	pflags |= PS_WEAPONINDEX;
	if (pflags & 0xffff0000)
	{
		pflags |= PS_MOREBITS;
	}

	/* write it */
	MSG_WriteByte(msg, svc_playerinfo);
	MSG_WriteShort(msg, pflags & 0xffff);
	if (pflags & PS_MOREBITS)
	{
		MSG_WriteShort(msg, (unsigned)pflags >> 16);
	}

	/* write the pmove_state_t */
	if (pflags & PS_M_TYPE)
	{
		MSG_WriteByte(msg, ps->pmove.pm_type);
	}

	if (pflags & PS_M_ORIGIN)
	{
		if (IS_QII97_PROTOCOL(protocol))
		{
			int pm_origin[3];

			pm_origin[0] = ps->pmove.origin[0];
			pm_origin[1] = ps->pmove.origin[1];
			pm_origin[2] = ps->pmove.origin[2];
			MSG_WriteOrigin(msg, pm_origin, protocol);
		}
		else
		{
			MSG_WriteOrigin(msg, origin, protocol);
		}
	}

	if (pflags & PS_M_VELOCITY)
	{
		MSG_WriteVel(msg, ps->pmove.velocity, protocol);
	}

	if (pflags & PS_M_TIME)
	{
		MSG_WriteByte(msg, ps->pmove.pm_time);
	}

	if (pflags & PS_M_FLAGS)
	{
		MSG_WriteByte(msg, ps->pmove.pm_flags);
	}

	if (pflags & PS_M_GRAVITY)
	{
		MSG_WriteShort(msg, ps->pmove.gravity);
	}

	if (pflags & PS_M_DELTA_ANGLES)
	{
		MSG_WriteDeltaAngles(msg, ps->pmove.delta_angles, protocol);
	}

	/* write the rest of the player_state_t */
	if (pflags & PS_VIEWOFFSET)
	{
		MSG_WriteViewOffset(msg, ps->viewoffset, protocol);
	}

	if (pflags & PS_VIEWANGLES)
	{
		MSG_WriteViewAngles(msg, ps->viewangles, protocol);
	}

	if (pflags & PS_KICKANGLES)
	{
		MSG_WriteKickAngles(msg, ps->kick_angles, protocol);
	}

	if (pflags & PS_WEAPONINDEX)
	{
		if (IS_QII97_PROTOCOL(protocol))
		{
			MSG_WriteByte(msg, ps->gunindex);
		}
		else
		{
			MSG_WriteShort(msg, ps->gunindex);
		}
	}

	if (pflags & PS_WEAPONFRAME)
	{
		MSG_WriteWeaponFrameAngles(msg, ps->gunoffset, ps->gunangles,
			ps->gunframe, protocol);
	}

	if (pflags & PS_BLEND)
	{
		MSG_WriteByte(msg, ps->blend[0] * 255);
		MSG_WriteByte(msg, ps->blend[1] * 255);
		MSG_WriteByte(msg, ps->blend[2] * 255);
		MSG_WriteByte(msg, ps->blend[3] * 255);
	}

	if (pflags & PS_FOV)
	{
		MSG_WriteByte(msg, ps->fov);
	}

	if (pflags & PS_RDFLAGS)
	{
		MSG_WriteByte(msg, ps->rdflags);
	}

	/* send stats */
	stats_size = 0;
	memset(statbits, 0, sizeof(statbits));

	for (group = 0; group < MAX_XSTATS; group++)
	{
		if (ps->stats[group] != ops->stats[group])
		{
			statbits[(int)(group / 32)] |= 1 << (group % 32);
			stats_size = group + 1;
		}
	}

	if (IS_QII97_PROTOCOL(protocol) ||
		IS_QIIRR_PROTOCOL(protocol))
	{
		stats_size = Q_min(P_GetCountOfStats(protocol), MAX_XSTATS);
	}
	else
	{
		MSG_WriteByte(msg, stats_size);
	}

	for (group = 0; group < (int)((stats_size + 31) / 32); group++)
	{
		int i;

		MSG_WriteLong(msg, statbits[group]);

		for (i = group * 32; i < (group + 1) * 32; i++)
		{
			if (statbits[(int)(i / 32)] & (1u << (i % 32)))
			{
				MSG_WriteShort(msg, ps->stats[i]);
			}
		}
	}

	if ((protocol == PROTOCOL_VERSION) && (pflags & PS_MINS_MAXS))
	{
		MSG_WritePos(msg, ps->mins, protocol);
		MSG_WritePos(msg, ps->maxs, protocol);
	}
}

void
SV_WriteFrameToClient(client_t *client, sizebuf_t *msg)
{
	client_frame_t *frame, *oldframe;
	int lastframe;

	/* this is the frame we are creating */
	frame = &client->frames[sv.framenum & UPDATE_MASK];

	if (client->lastframe <= 0)
	{
		/* client is asking for a retransmit */
		oldframe = NULL;
		lastframe = -1;
	}
	else if (sv.framenum - client->lastframe >= (UPDATE_BACKUP - 3))
	{
		/* client hasn't gotten a good message through in a long time */
		oldframe = NULL;
		lastframe = -1;
	}
	else
	{
		/* we have a valid message to delta from */
		oldframe = &client->frames[client->lastframe & UPDATE_MASK];
		lastframe = client->lastframe;
	}

	MSG_WriteByte(msg, svc_frame);
	MSG_WriteLong(msg, sv.framenum);
	MSG_WriteLong(msg, lastframe); /* what we are delta'ing from */
	MSG_WriteByte(msg, client->surpressCount); /* rate dropped packets */
	client->surpressCount = 0;

	/* send over the areabits */
	MSG_WriteByte(msg, frame->areabytes);
	SZ_Write(msg, frame->areabits, frame->areabytes);

	/* delta encode the playerstate */
	SV_WritePlayerstateToClient(oldframe, frame, msg, client->protocol);

	/* delta encode the entities */
	SV_EmitPacketEntities(oldframe, frame, msg, client->protocol);
}

/*
 * The client will interpolate the view position,
 * so we can't use a single PVS point
 */
static byte *
SV_FatPVS(vec3_t org, size_t *fatpvs_size)
{
	size_t pvs_size;
	const byte *src, *pvs_buf;
	// DG: used to be called "longs" and long was used which isn't really correct on 64bit
	int32_t numInt32s;
	vec3_t mins, maxs;
	int i, j, count;
	int leafs[64];
	byte *fatpvs;

	for (i = 0; i < 3; i++)
	{
		mins[i] = org[i] - 8;
		maxs[i] = org[i] + 8;
	}

	count = CM_BoxLeafnums(mins, maxs, leafs, 64, NULL);

	fatpvs = CM_ClusterPTS(fatpvs_size);

	if (count < 1)
	{
		Com_Error(ERR_FATAL, "%s: count < 1", __func__);
		return fatpvs;
	}

	numInt32s = (CM_NumClusters() + 31) >> 5;

	/* convert leafs to clusters */
	for (i = 0; i < count; i++)
	{
		leafs[i] = CM_LeafCluster(leafs[i]);
	}

	*fatpvs_size = Q_min(numInt32s << 2, *fatpvs_size);
	pvs_buf = CM_ClusterPVS(leafs[0], &pvs_size);
	pvs_size = Q_min(pvs_size, *fatpvs_size);
	memcpy(fatpvs, pvs_buf, pvs_size);

	/* or in all the other leaf bits */
	for (i = 1; i < count; i++)
	{
		size_t src_size;

		for (j = 0; j < i; j++)
		{
			if (leafs[i] == leafs[j])
			{
				break;
			}
		}

		if (j != i)
		{
			continue; /* already have the cluster we want */
		}

		src = CM_ClusterPVS(leafs[i], &src_size);

		src_size = Q_min(src_size, pvs_size);

		for (j = 0; j < Q_min(numInt32s, src_size / 4); j++)
		{
			((int32_t *)fatpvs)[j] |= ((int32_t *)src)[j];
		}
	}

	return fatpvs;
}

/*
 * Decides which entities are going to be visible to the client, and
 * copies off the playerstat and areabits.
 */
void
SV_BuildClientFrame(client_t *client)
{
	int e, i;
	vec3_t org;
	edict_t *ent;
	edict_t *clent;
	client_frame_t *frame;
	int l;
	int clientarea, clientcluster;
	int leafnum;
	const byte *clientphs;
	const byte *bitvector, *fatpvs;
	size_t phs_size;
	size_t fatpvs_size;

	clent = CL_EDICT(client);

	if (!clent->client)
	{
		return; /* not in game yet */
	}

	/* this is the frame we are creating */
	frame = &client->frames[sv.framenum & UPDATE_MASK];

	frame->senttime = svs.realtime; /* save it for ping calc later */

	if (IS_QII97_PROTOCOL(client->protocol))
	{
		/* find the client's PVS */
		for (i = 0; i < 3; i++)
		{
			org[i] = clent->client->ps.pmove.origin[i] * 0.125 +
					 clent->client->ps.viewoffset[i];
		}
		/* store origin in 28.3 format */
		VectorCopy(clent->s.origin, frame->origin);
	}
	else
	{
		/* find the client's PVS */
		for (i = 0; i < 3; i++)
		{
			org[i] = clent->s.origin[i] +
					 clent->client->ps.viewoffset[i];
			/* store origin in 28.3 format */
			frame->origin[i] = clent->s.origin[i] * 8;
		}
	}

	leafnum = CM_PointLeafnum(org);
	clientarea = CM_LeafArea(leafnum);
	clientcluster = CM_LeafCluster(leafnum);

	/* calculate the visible areas */
	frame->areabytes = CM_WriteAreaBits(frame->areabits, clientarea);

	/* grab the current player_state_t */
	/* copy quake original quake 2 state */
	memcpy(&frame->ps, &clent->client->ps,
		sizeof(clent->client->ps) - sizeof(clent->client->ps.stats));
	if (SV_GetRecomendedProtocol() == PROTOCOL_R97_VERSION)
	{
		/* backcomparibility to original game libraries */
		memcpy(&frame->ps.stats, &clent->client->ps.stats,
			sizeof(clent->client->ps.stats));
	}
	else
	{
		memcpy(&frame->ps.stats, &clent->client->ps_rrstats,
			sizeof(clent->client->ps_rrstats));
	}

	VectorCopy(clent->mins, frame->ps.mins);
	VectorCopy(clent->maxs, frame->ps.maxs);

	fatpvs = SV_FatPVS(org, &fatpvs_size);
	clientphs = CM_ClusterPHS(clientcluster, &phs_size);

	/* build up the list of visible entities */
	frame->num_entities = 0;
	frame->first_entity = svs.next_client_entities;

	for (e = 1; e < ge->num_edicts; e++)
	{
		entity_xstate_t *state;

		ent = EDICT_NUM(e);

		/* ignore ents without visible models */
		if (ent->svflags & SVF_NOCLIENT)
		{
			continue;
		}

		/* ignore ents without visible models unless they have an effect */
		if (!ent->s.modelindex && !ent->s.effects &&
			!ent->s.sound && !ent->s.event &&
			!(ent->s.renderfx & RF_CASTSHADOW))
		{
			continue;
		}

		/* ignore if not touching a PV leaf */
		if (ent != clent)
		{
			/* check area */
			if (!CM_AreasConnected(clientarea, ent->areanum))
			{
				/* doors can legally straddle two areas,
				   so we may need to check another one */
				if (!ent->areanum2 ||
					!CM_AreasConnected(clientarea, ent->areanum2))
				{
					continue; /* blocked by a door */
				}
			}

			/* beams just check one point for PHS */
			if (ent->s.renderfx & RF_BEAM || (ent->s.renderfx & RF_CASTSHADOW))
			{
				l = ent->clusternums[0];

				if (((l >> 3) >= phs_size) || !(clientphs[l >> 3] & (1 << (l & 7))))
				{
					continue;
				}
			}
			else
			{
				bitvector = fatpvs;

				if (ent->num_clusters == -1)
				{
					/* too many leafs for individual check, go by headnode */
					if (!CM_HeadnodeVisible(ent->headnode, bitvector))
					{
						continue;
					}
				}
				else
				{
					/* check individual leafs */
					for (i = 0; i < ent->num_clusters; i++)
					{
						l = ent->clusternums[i];

						if (((l >> 3) < fatpvs_size) && bitvector[l >> 3] & (1 << (l & 7)))
						{
							break;
						}
					}

					if (i == ent->num_clusters)
					{
						continue; /* not visible */
					}
				}

				if (!ent->s.modelindex && !(ent->s.renderfx & RF_CASTSHADOW))
				{
					/* don't send sounds if they
					   will be attenuated away */
					vec3_t delta;

					VectorSubtract(org, ent->s.origin, delta);

					if (VectorLengthSquared(delta) > 400.0f * 400.0f)
					{
						continue;
					}
				}
			}
		}

		/* add it to the circular client_entities array */
		state = &svs.client_entities[svs.next_client_entities %
				svs.num_client_entities];

		if (ent->s.number != e)
		{
			Com_DPrintf("FIXING ENT->S.NUMBER!!!\n");
			ent->s.number = e;
		}

		SV_GetEntityState(ent, state);

		/* don't mark players missiles as solid */
		if (ent->owner == clent)
		{
			state->solid = 0;
		}

		svs.next_client_entities++;
		frame->num_entities++;
	}
}

/*
 * Save everything in the world out without deltas.
 * Used for recording footage for merged or assembled demos
 */
void
SV_RecordDemoMessage(void)
{
	int e;
	const edict_t *ent;
	entity_xstate_t nostate;
	sizebuf_t buf;
	byte buf_data[32768];
	int len;

	if (!svs.demofile)
	{
		return;
	}

	memset(&nostate, 0, sizeof(nostate));
	SZ_Init(&buf, buf_data, sizeof(buf_data));

	/* write a frame message that doesn't
	   contain a player_state_t */
	MSG_WriteByte(&buf, svc_frame);
	MSG_WriteLong(&buf, sv.framenum);

	MSG_WriteByte(&buf, svc_packetentities);

	e = 1;
	ent = EDICT_NUM(e);

	while (e < ge->num_edicts)
	{
		/* ignore ents without visible models unless they have an effect */
		if (ent->inuse && ent->s.number &&
			(ent->s.modelindex || ent->s.effects || ent->s.sound ||
			 ent->s.event) && !(ent->svflags & SVF_NOCLIENT))
		{
			entity_xstate_t state;

			SV_GetEntityState(ent, &state);
			MSG_WriteDeltaEntity(&nostate, &state, &buf,
				false, true, SV_GetRecomendedProtocol());
		}

		e++;
		ent = EDICT_NUM(e);
	}

	MSG_WriteShort(&buf, 0); /* end of packetentities */

	/* now add the accumulated multicast information */
	SZ_Write(&buf, svs.demo_multicast.data, svs.demo_multicast.cursize);
	SZ_Clear(&svs.demo_multicast);

	/* now write the entire message to the file, prefixed by the length */
	len = LittleLong(buf.cursize);
	fwrite(&len, 4, 1, svs.demofile);
	fwrite(buf.data, buf.cursize, 1, svs.demofile);
}

