/*
 * Copyright (C) 1997-2001 Id Software, Inc.
 * Copyright (c) ZeniMax Media Inc.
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
 * The "camera" through which the player looks into the game.
 *
 * =======================================================================
 */

#include "../header/local.h"
#include "../monster/misc/player.h"

static edict_t *current_player;
static gclient_t *current_client;

static vec3_t forward, right, up;
static float xyspeed;

static float bobmove;
static int bobcycle; /* odd cycles are right foot going forward */
static float bobfracsin; /* sin(bobfrac*M_PI) */

static void G_ScreenFader_AddBlend(edict_t *client);

static float
SV_CalcRoll(vec3_t angles, vec3_t velocity)
{
	float sign;
	float side;
	float value;

	side = DotProduct(velocity, right);
	sign = side < 0 ? -1 : 1;
	side = fabs(side);

	value = sv_rollangle->value;

	if (side < sv_rollspeed->value)
	{
		side = side * value / sv_rollspeed->value;
	}
	else
	{
		side = value;
	}

	return side * sign;
}

void
P_SetAnimGroup(edict_t *ent, const char *animname, int firstframe, int lastframe,
	int select)
{
	lastframe -= firstframe - 1;
	M_SetAnimGroupFrameValues(ent, animname, &firstframe, &lastframe, select);
	lastframe += firstframe - 1;

	ent->s.frame = firstframe;
	ent->client->anim_end = lastframe;
}

/*
 * Handles color blends and view kicks
 */
static void
P_DamageFeedback(edict_t *player)
{
	gclient_t *client;
	float realcount, count, kick;
	vec3_t v;

	if (!player)
	{
		return;
	}

	/* death/gib sound is now aggregated and played here */
	if (player->sounds)
	{
		gi.sound(player, CHAN_VOICE, player->sounds, 1, ATTN_NORM, 0);
		player->sounds = 0;
	}

	client = player->client;

	/* flash the backgrounds behind the status numbers */
	client->ps_rrstats[STAT_FLASHES] = 0;

	if (client->damage_blood)
	{
		client->ps_rrstats[STAT_FLASHES] |= 1;
	}

	if (client->damage_armor && !(player->flags & FL_GODMODE) &&
		(client->invincible_framenum <= level.framenum))
	{
		client->ps_rrstats[STAT_FLASHES] |= 2;
	}

	/* total points of damage shot at the player this frame */
	count =
		(client->damage_blood + client->damage_armor + client->damage_parmor);

	if (count == 0)
	{
		return; /* didn't take any damage */
	}

	/* start a pain animation if still in the player model */
	if ((client->anim_priority < ANIM_PAIN) && (player->s.modelindex == CUSTOM_PLAYER_MODEL))
	{
		int firstframe, lastframe, group = 0;
		const char *action;

		firstframe = FRAME_crpain1;
		lastframe = FRAME_crpain4;
		client->anim_priority = ANIM_PAIN;

		if (client->ps.pmove.pm_flags & PMF_DUCKED)
		{
			action = "crpain";
		}
		else
		{
			group = randk() % 3;
			switch (group)
			{
				case 0:
					firstframe = FRAME_pain101;
					lastframe = FRAME_pain104;
					break;
				case 1:
					firstframe = FRAME_pain201;
					lastframe = FRAME_pain204;
					break;
				case 2:
					firstframe = FRAME_pain301;
					lastframe = FRAME_pain304;
					break;
			}

			action = "pain";
		}

		P_SetAnimGroup(player, action, firstframe, lastframe, group);
		player->s.frame --;
	}

	realcount = count;

	if (count < 10)
	{
		count = 10; /* always make a visible effect */
	}

	/* play an apropriate pain sound */
	if ((level.time > player->pain_debounce_time) &&
		!(player->flags & FL_GODMODE) &&
		(client->invincible_framenum <= level.framenum) &&
		player->health > 0)
	{
		int r, l;

		r = 1 + (randk() & 1);
		player->pain_debounce_time = level.time + 0.7;

		if (player->health < 25)
		{
			l = 25;
		}
		else if (player->health < 50)
		{
			l = 50;
		}
		else if (player->health < 75)
		{
			l = 75;
		}
		else
		{
			l = 100;
		}

		gi.sound(player, CHAN_VOICE, gi.soundindex(va("*pain%i_%i.wav",
								l, r)), 1, ATTN_NORM, 0);
	}

	/* the total alpha of the blend is always proportional to count */
	if (client->damage_alpha < 0)
	{
		client->damage_alpha = 0;
	}

	client->damage_alpha += count * 0.01;

	if (client->damage_alpha < 0.2)
	{
		client->damage_alpha = 0.2;
	}

	if (client->damage_alpha > 0.6)
	{
		client->damage_alpha = 0.6; /* don't go too saturated */
	}

	/* the color of the blend will vary based
	   on how much was absorbed by different armors */
	VectorClear(v);

	if (client->damage_parmor)
	{
		static vec3_t power_color = {0.0, 1.0, 0.0};

		VectorMA(v, (float)client->damage_parmor / realcount, power_color, v);
	}

	if (client->damage_armor)
	{
		static vec3_t acolor = {1.0, 1.0, 1.0};

		VectorMA(v, (float)client->damage_armor / realcount, acolor, v);
	}

	if (client->damage_blood)
	{
		static vec3_t bcolor = {1.0, 0.0, 0.0};

		VectorMA(v, (float)client->damage_blood / realcount, bcolor, v);
	}

	VectorCopy(v, client->damage_blend);

	/* calculate view angle kicks */
	kick = abs(client->damage_knockback);

	if (kick && (player->health > 0)) /* kick of 0 means no view adjust at all */
	{
		float side;

		kick = kick * 100 / player->health;

		if (kick < count * 0.5)
		{
			kick = count * 0.5;
		}

		if (kick > 50)
		{
			kick = 50;
		}

		VectorSubtract(client->damage_from, player->s.origin, v);
		VectorNormalize(v);

		side = DotProduct(v, right);
		client->v_dmg_roll = kick * side * 0.3;

		side = -DotProduct(v, forward);
		client->v_dmg_pitch = kick * side * 0.3;

		client->v_dmg_time = level.time + DAMAGE_TIME;
	}

	/* clear totals */
	client->damage_blood = 0;
	client->damage_armor = 0;
	client->damage_parmor = 0;
	client->damage_knockback = 0;
}

/*
 * Auto pitching on slopes?
 *
 * fall from 128: 400 = 160000
 * fall from 256: 580 = 336400
 * fall from 384: 720 = 518400
 * fall from 512: 800 = 640000
 * fall from 640: 960 =
 *
 * damage = deltavelocity*deltavelocity  * 0.0001
 */
static void
SV_CalcViewOffset(edict_t *ent)
{
	float *angles;
	float bob;
	float ratio;
	vec3_t v;

	if (!ent)
	{
		return;
	}

	/* base angles */
	angles = ent->client->ps.kick_angles;

	/* if dead, fix the angle and don't add any kick */
	if (ent->deadflag)
	{
		VectorClear(angles);

		if (ent->flags & FL_SAM_RAIMI)
		{
			ent->client->ps.viewangles[ROLL] = 0;
			ent->client->ps.viewangles[PITCH] = 0;
		}
		else
		{
			ent->client->ps.viewangles[ROLL] = 40;
			ent->client->ps.viewangles[PITCH] = -15;
		}

		ent->client->ps.viewangles[YAW] = ent->client->killer_yaw;
	}
	else
	{
		float delta;

		/* add angles based on weapon kick */
		VectorCopy(ent->client->kick_angles, angles);

		/* add angles based on damage kick */
		ratio = (ent->client->v_dmg_time - level.time) / DAMAGE_TIME;

		if (ratio < 0)
		{
			ratio = 0;
			ent->client->v_dmg_pitch = 0;
			ent->client->v_dmg_roll = 0;
		}

		angles[PITCH] += ratio * ent->client->v_dmg_pitch;
		angles[ROLL] += ratio * ent->client->v_dmg_roll;

		/* add pitch based on fall kick */
		ratio = (ent->client->fall_time - level.time) / FALL_TIME;

		if (ratio < 0)
		{
			ratio = 0;
		}

		angles[PITCH] += ratio * ent->client->fall_value;

		/* add angles based on velocity */
		delta = DotProduct(ent->velocity, forward);
		angles[PITCH] += delta * run_pitch->value;

		delta = DotProduct(ent->velocity, right);
		angles[ROLL] += delta * run_roll->value;

		/* add angles based on bob */
		delta = bobfracsin * bob_pitch->value * xyspeed;

		if (ent->client->ps.pmove.pm_flags & PMF_DUCKED)
		{
			delta *= 6; /* crouching */
		}

		angles[PITCH] += delta;
		delta = bobfracsin * bob_roll->value * xyspeed;

		if (ent->client->ps.pmove.pm_flags & PMF_DUCKED)
		{
			delta *= 6; /* crouching */
		}

		if (bobcycle & 1)
		{
			delta = -delta;
		}

		angles[ROLL] += delta;
	}

	/* =================================== */

	/* base origin */
	VectorClear(v);

	/* add view height */
	v[2] += ent->viewheight;

	/* add fall height */
	ratio = (ent->client->fall_time - level.time) / FALL_TIME;

	if (ratio < 0)
	{
		ratio = 0;
	}

	v[2] -= ratio * ent->client->fall_value * 0.4;

	/* add bob height */
	bob = bobfracsin * xyspeed * bob_up->value;

	if (bob > 6)
	{
		bob = 6;
	}

	v[2] += bob;

	/* add kick offset */
	VectorAdd(v, ent->client->kick_origin, v);

	/* absolutely bound offsets
	   so the view can never be
	   outside the player box */
	if (!ent->client->chasetoggle)
	{
		if (v[0] < -14)
		{
			v[0] = -14;
		}
		else if (v[0] > 14)
		{
			v[0] = 14;
		}

		if (v[1] < -14)
		{
			v[1] = -14;
		}
		else if (v[1] > 14)
		{
			v[1] = 14;
		}

		if (v[2] < -22)
		{
			v[2] = -22;
		}
		else if (v[2] > 30)
		{
			v[2] = 30;
		}
	}
	else
	{
		VectorSet(v, 0, 0, 0);
		if (ent->client->chasecam)
		{
			int i;

			/*
			 * code had used ent->client->ps.pmove.origin,
			 * that can't be unused with 4k+ coordinates,
			 * so use viewoffset with clamp
			 */
			VectorSubtract(ent->client->chasecam->s.origin, ent->s.origin, v);

			/* Clamp coordinates to -30..30 */
			for (i = 0; i < 3; i++)
			{
				if (v[i] > 30)
				{
					v[i] = 30;
				}
				else if (v[i] < -30)
				{
					v[i] = -30;
				}
			}
		}
	}

	VectorCopy(v, ent->client->ps.viewoffset);
}

static void
SV_CalcGunOffset(edict_t *ent)
{
	int i;
	const gitem_t *heatbeam;

	if (!ent)
	{
		return;
	}

	heatbeam = FindItemByClassname("weapon_plasmabeam");

	/* heatbeam shouldn't bob so the beam looks right */
	if (ent->client->pers.weapon != heatbeam)
	{
		/* gun angles from bobbing */
		ent->client->ps.gunangles[ROLL] = xyspeed * bobfracsin * 0.005;
		ent->client->ps.gunangles[YAW] = xyspeed * bobfracsin * 0.01;

		if (bobcycle & 1)
		{
			ent->client->ps.gunangles[ROLL] = -ent->client->ps.gunangles[ROLL];
			ent->client->ps.gunangles[YAW] = -ent->client->ps.gunangles[YAW];
		}

		ent->client->ps.gunangles[PITCH] = xyspeed * bobfracsin * 0.005;

		/* gun angles from delta movement */
		for (i = 0; i < 3; i++)
		{
			float delta;

			delta = ent->client->oldviewangles[i] -
					ent->client->ps.viewangles[i];

			if (delta > 180)
			{
				delta -= 360;
			}

			if (delta < -180)
			{
				delta += 360;
			}

			if (delta > 45)
			{
				delta = 45;
			}

			if (delta < -45)
			{
				delta = -45;
			}

			if (i == YAW)
			{
				ent->client->ps.gunangles[ROLL] += 0.1 * delta;
			}

			ent->client->ps.gunangles[i] += 0.2 * delta;
		}
	}
	else
	{
		for (i = 0; i < 3; i++)
		{
			ent->client->ps.gunangles[i] = 0;
		}
	}

	/* gun height */
	VectorClear(ent->client->ps.gunoffset);

	/* gun_x / gun_y / gun_z are development tools */
	for (i = 0; i < 3; i++)
	{
		ent->client->ps.gunoffset[i] += forward[i] * (gun_y->value);
		ent->client->ps.gunoffset[i] += right[i] * gun_x->value;
		ent->client->ps.gunoffset[i] += up[i] * (-gun_z->value);
	}
}

static void
SV_AddBlend(float r, float g, float b, float a, float *v_blend)
{
	float a2, a3;

	if (!v_blend)
	{
		return;
	}

	if (a <= 0)
	{
		return;
	}

	a2 = v_blend[3] + (1 - v_blend[3]) * a; /* new total alpha */
	a3 = v_blend[3] / a2; /* fraction of color from old */

	v_blend[0] = v_blend[0] * a3 + r * (1 - a3);
	v_blend[1] = v_blend[1] * a3 + g * (1 - a3);
	v_blend[2] = v_blend[2] * a3 + b * (1 - a3);
	v_blend[3] = a2;
}

static void
SV_CalcBlend(edict_t *ent)
{
	int contents;
	vec3_t vieworg;
	int remaining;

	if (!ent)
	{
		return;
	}

	ent->client->ps.blend[0] = ent->client->ps.blend[1] =
		ent->client->ps.blend[2] = ent->client->ps.blend[3] = 0;

	if (level.intermissiontime &&
		(level.changelevel_flags & SPAWNFLAG_CHANGELEVEL_FADE_OUT))
	{
		float alpha;

		alpha = Q_min(1.0f,
				(level.time - level.intermissiontime));
		SV_AddBlend(0, 0, 0, alpha, ent->client->ps.blend);
	}

	/* add for contents */
	if (ent->client->chasetoggle)
	{
		/* if always on then do shading to camera not player */
		VectorCopy(ent->client->chasecam->s.origin, vieworg);
	}
	else
	{
		VectorAdd(ent->s.origin, ent->client->ps.viewoffset, vieworg);
	}

	contents = gi.pointcontents(vieworg);

	if (contents & (CONTENTS_LAVA | CONTENTS_SLIME | CONTENTS_WATER))
	{
		ent->client->ps.rdflags |= RDF_UNDERWATER;
	}
	else
	{
		ent->client->ps.rdflags &= ~RDF_UNDERWATER;
	}

	if (contents & (CONTENTS_SOLID | CONTENTS_LAVA))
	{
		SV_AddBlend(1.0, 0.3, 0.0, 0.6, ent->client->ps.blend);
	}
	else if (contents & CONTENTS_SLIME)
	{
		SV_AddBlend(0.0, 0.1, 0.05, 0.6, ent->client->ps.blend);
	}
	else if (contents & CONTENTS_WATER)
	{
		SV_AddBlend(0.5, 0.3, 0.2, 0.4, ent->client->ps.blend);
	}

	/* add for powerups */
	if (ent->client->quad_framenum > level.framenum)
	{
		remaining = ent->client->quad_framenum - level.framenum;

		if (remaining == 30) /* beginning to fade */
		{
			gi.sound(ent, CHAN_ITEM, gi.soundindex(
							"items/damage2.wav"), 1, ATTN_NORM, 0);
		}

		if ((remaining > 30) || (remaining & 4))
		{
			SV_AddBlend(0, 0, 1, 0.08, ent->client->ps.blend);
		}
	}
	else if (ent->client->double_framenum > level.framenum)
	{
		remaining = ent->client->double_framenum - level.framenum;

		if (remaining == 30) /* beginning to fade */
		{
			gi.sound(ent, CHAN_ITEM, gi.soundindex("misc/ddamage2.wav"),
					1, ATTN_NORM, 0);
		}

		if ((remaining > 30) || (remaining & 4))
		{
			SV_AddBlend(0.9, 0.7, 0, 0.08, ent->client->ps.blend);
		}
	}
	else if (ent->client->quadfire_framenum > level.framenum)
	{
		remaining = ent->client->quadfire_framenum - level.framenum;

		if (remaining == 30) /* beginning to fade */
		{
			gi.sound(ent, CHAN_ITEM, gi.soundindex("items/quadfire2.wav"),
					1, ATTN_NORM, 0);
		}

		if ((remaining > 30) || (remaining & 4))
		{
			SV_AddBlend(1, 0.2, 0.5, 0.08, ent->client->ps.blend);
		}
	}
	else if (ent->client->invincible_framenum > level.framenum)
	{
		remaining = ent->client->invincible_framenum - level.framenum;

		if (remaining == 30) /* beginning to fade */
		{
			gi.sound(ent, CHAN_ITEM, gi.soundindex(
							"items/protect2.wav"), 1, ATTN_NORM, 0);
		}

		if ((remaining > 30) || (remaining & 4))
		{
			SV_AddBlend(1, 1, 0, 0.08, ent->client->ps.blend);
		}
	}
	else if (ent->client->invisible_framenum > level.framenum)
	{
		remaining = ent->client->invisible_framenum - level.framenum;

		if (remaining == 30) /* beginning to fade */
		{
			gi.sound(ent, CHAN_ITEM, gi.soundindex(
							"items/protect2.wav"), 1, ATTN_NORM, 0);
		}

		if ((remaining > 30) || (remaining & 4))
		{
			SV_AddBlend(0.8f, 0.8f, 0.8f, 0.08f, ent->client->ps.blend);
		}
	}
	else if (ent->client->enviro_framenum > level.framenum)
	{
		remaining = ent->client->enviro_framenum - level.framenum;

		if (remaining == 30) /* beginning to fade */
		{
			gi.sound(ent, CHAN_ITEM, gi.soundindex(
							"items/airout.wav"), 1, ATTN_NORM, 0);
		}

		if ((remaining > 30) || (remaining & 4))
		{
			SV_AddBlend(0, 1, 0, 0.08, ent->client->ps.blend);
		}
	}
	else if (ent->client->breather_framenum > level.framenum)
	{
		remaining = ent->client->breather_framenum - level.framenum;

		if (remaining == 30) /* beginning to fade */
		{
			gi.sound(ent, CHAN_ITEM, gi.soundindex(
							"items/airout.wav"), 1, ATTN_NORM, 0);
		}

		if ((remaining > 30) || (remaining & 4))
		{
			SV_AddBlend(0.4, 1, 0.4, 0.04, ent->client->ps.blend);
		}
	}

	if (ent->client->nuke_framenum > level.framenum)
	{
		float brightness;
		brightness = (ent->client->nuke_framenum - level.framenum) / 20.0;
		SV_AddBlend(1, 1, 1, brightness, ent->client->ps.blend);
	}

	if (ent->client->ir_framenum > level.framenum)
	{
		remaining = ent->client->ir_framenum - level.framenum;

		if ((remaining > 30) || (remaining & 4))
		{
			ent->client->ps.rdflags |= RDF_IRGOGGLES;
			SV_AddBlend(1, 0, 0, 0.2, ent->client->ps.blend);
		}
		else
		{
			ent->client->ps.rdflags &= ~RDF_IRGOGGLES;
		}
	}
	else
	{
		ent->client->ps.rdflags &= ~RDF_IRGOGGLES;
	}

	/* add for damage */
	if (ent->client->damage_alpha > 0)
	{
		SV_AddBlend(ent->client->damage_blend[0],
				ent->client->damage_blend[1],
				ent->client->damage_blend[2],
				ent->client->damage_alpha,
				ent->client->ps.blend);
	}

	if (ent->client->bonus_alpha > 0)
	{
		SV_AddBlend(0.85, 0.7, 0.3, ent->client->bonus_alpha,
				ent->client->ps.blend);
	}

	G_ScreenFader_AddBlend(ent);

	/* drop the damage value */
	ent->client->damage_alpha -= 0.06;

	if (ent->client->damage_alpha < 0)
	{
		ent->client->damage_alpha = 0;
	}

	/* drop the bonus value */
	ent->client->bonus_alpha -= 0.1;

	if (ent->client->bonus_alpha < 0)
	{
		ent->client->bonus_alpha = 0;
	}
}

static void
P_FallingDamage(edict_t *ent)
{
	float delta;

	if (!ent)
	{
		return;
	}

	if (ent->s.modelindex != CUSTOM_PLAYER_MODEL)
	{
		return; /* not in the player model */
	}

	if (ent->movetype == MOVETYPE_NOCLIP)
	{
		return;
	}

	if ((ent->client->oldvelocity[2] < 0) &&
		(ent->velocity[2] > ent->client->oldvelocity[2]) && (!ent->groundentity))
	{
		delta = ent->client->oldvelocity[2];
	}
	else
	{
		if (!ent->groundentity)
		{
			return;
		}

		delta = ent->velocity[2] - ent->client->oldvelocity[2];
	}

	delta = delta * delta * 0.0001;

	/* never take damage if just release grapple or on grapple */
	if (ctf->value && (
		(level.time - ent->client->ctf_grapplereleasetime <= FRAMETIME * 2) ||
		(ent->client->ctf_grapple &&
		 (ent->client->ctf_grapplestate > CTF_GRAPPLE_STATE_FLY))
	))
	{
		return;
	}

	/* never take falling damage if completely underwater */
	if (ent->waterlevel == WATER_UNDER)
	{
		return;
	}

	if (ent->waterlevel == WATER_WAIST)
	{
		delta *= 0.25;
	}

	if (ent->waterlevel == WATER_FEET)
	{
		delta *= 0.5;
	}

	if (delta < 1)
	{
		return;
	}

	if (delta < 15)
	{
		ent->s.event = EV_FOOTSTEP;
		return;
	}

	ent->client->fall_value = delta * 0.5;

	if (ent->client->fall_value > 40)
	{
		ent->client->fall_value = 40;
	}

	ent->client->fall_time = level.time + FALL_TIME;

	if (delta > 30)
	{
		int damage;
		vec3_t dir;

		if (ent->health > 0)
		{
			if (delta >= 55)
			{
				ent->s.event = EV_FALLFAR;
			}
			else
			{
				ent->s.event = EV_FALL;
			}
		}

		ent->pain_debounce_time = level.time; /* no normal pain sound */
		damage = (delta - 30) / 2;

		if (damage < 1)
		{
			damage = 1;
		}

		VectorSet(dir, 0, 0, 1);

		if (!deathmatch->value || !((int)dmflags->value & DF_NO_FALLING))
		{
			T_Damage(ent, world, world, dir, ent->s.origin,
					vec3_origin, damage, 0, 0, MOD_FALLING);
		}
	}
	else
	{
		ent->s.event = EV_FALLSHORT;
		return;
	}
}

static void
P_WorldEffects(void)
{
	qboolean breather;
	qboolean envirosuit;
	int waterlevel, old_waterlevel;

	if (current_player->movetype == MOVETYPE_NOCLIP)
	{
		current_player->air_finished = level.time + 12; /* don't need air */
		return;
	}

	waterlevel = current_player->waterlevel;
	old_waterlevel = current_client->old_waterlevel;
	current_client->old_waterlevel = waterlevel;

	breather = current_client->breather_framenum > level.framenum;
	envirosuit = current_client->enviro_framenum > level.framenum;

	/* if just entered a water volume, play a sound */
	if (!old_waterlevel && waterlevel)
	{
		PlayerNoise(current_player, current_player->s.origin, PNOISE_SELF);

		if (current_player->watertype & CONTENTS_LAVA)
		{
			gi.sound(current_player, CHAN_BODY,
					gi.soundindex("player/lava_in.wav"), 1, ATTN_NORM, 0);
		}
		else if (current_player->watertype & CONTENTS_SLIME)
		{
			gi.sound(current_player, CHAN_BODY,
					gi.soundindex("player/watr_in.wav"), 1, ATTN_NORM, 0);
		}
		else if (current_player->watertype & CONTENTS_WATER)
		{
			gi.sound(current_player, CHAN_BODY,
					gi.soundindex("player/watr_in.wav"), 1, ATTN_NORM, 0);
		}

		current_player->flags |= FL_INWATER;

		/* clear damage_debounce, so the pain sound will play immediately */
		current_player->damage_debounce_time = level.time - 1;
	}

	/* if just completely exited a water volume, play a sound */
	if (old_waterlevel && !waterlevel)
	{
		PlayerNoise(current_player, current_player->s.origin, PNOISE_SELF);
		gi.sound(current_player, CHAN_BODY, gi.soundindex(
						"player/watr_out.wav"), 1, ATTN_NORM, 0);
		current_player->flags &= ~FL_INWATER;
	}

	/* check for head just going under water */
	if ((old_waterlevel != WATER_UNDER) && (waterlevel == WATER_UNDER))
	{
		gi.sound(current_player, CHAN_BODY, gi.soundindex(
						"player/watr_un.wav"), 1, ATTN_NORM, 0);
	}

	/* check for head just coming out of water */
	if ((old_waterlevel == WATER_UNDER) && (waterlevel != WATER_UNDER) &&
		(current_player->health > 0))
	{
		if (current_player->air_finished < level.time)
		{
			/* gasp for air */
			gi.sound(current_player, CHAN_VOICE,
					gi.soundindex("player/gasp1.wav"), 1, ATTN_NORM, 0);
			PlayerNoise(current_player, current_player->s.origin, PNOISE_SELF);
		}
		else if (current_player->air_finished < level.time + 11)
		{
			/* just break surface */
			gi.sound(current_player, CHAN_VOICE,
					gi.soundindex("player/gasp2.wav"), 1, ATTN_NORM, 0);
		}
	}

	/* check for drowning */
	if (waterlevel == WATER_UNDER)
	{
		/* breather or envirosuit give air */
		if (breather || envirosuit)
		{
			current_player->air_finished = level.time + 10;

			if (((int)(current_client->breather_framenum -
					   level.framenum) % 25) == 0)
			{
				if (!current_client->breather_sound)
				{
					gi.sound(current_player, CHAN_AUTO,
							gi.soundindex("player/u_breath1.wav"), 1, ATTN_NORM, 0);
				}
				else
				{
					gi.sound(current_player, CHAN_AUTO,
							gi.soundindex("player/u_breath2.wav"), 1, ATTN_NORM, 0);
				}

				current_client->breather_sound ^= 1;
				PlayerNoise(current_player, current_player->s.origin,
						PNOISE_SELF);
			}
		}

		/* if out of air, start drowning */
		if (current_player->air_finished < level.time)
		{
			/* drown! */
			if ((current_player->client->next_drown_time < level.time) &&
				(current_player->health > 0))
			{
				current_player->client->next_drown_time = level.time + 1;

				/* take more damage the longer underwater */
				current_player->dmg += 2;

				if (current_player->dmg > 15)
				{
					current_player->dmg = 15;
				}

				/* play a gurp sound instead of a normal pain sound */
				if (current_player->health <= current_player->dmg)
				{
					gi.sound(current_player, CHAN_VOICE,
							gi.soundindex("player/drown1.wav"), 1, ATTN_NORM, 0);
				}
				else if (randk() & 1)
				{
					gi.sound(current_player, CHAN_VOICE,
							gi.soundindex("*gurp1.wav"), 1, ATTN_NORM, 0);
				}
				else
				{
					gi.sound(current_player, CHAN_VOICE,
							gi.soundindex("*gurp2.wav"), 1, ATTN_NORM, 0);
				}

				current_player->pain_debounce_time = level.time;

				T_Damage(current_player, world, world, vec3_origin,
						current_player->s.origin, vec3_origin,
						current_player->dmg, 0, DAMAGE_NO_ARMOR,
						MOD_WATER);
			}
		}
	}
	else
	{
		current_player->air_finished = level.time + 12;
		current_player->dmg = 2;
	}

	/* check for sizzle damage */
	if (waterlevel &&
		(current_player->watertype & (CONTENTS_LAVA | CONTENTS_SLIME)))
	{
		if (current_player->watertype & CONTENTS_LAVA)
		{
			if ((current_player->health > 0) &&
				(current_player->pain_debounce_time <= level.time) &&
				(current_client->invincible_framenum < level.framenum) &&
				!(current_player->flags & FL_GODMODE))
			{
				if (randk() & 1)
				{
					gi.sound(current_player, CHAN_VOICE,
							gi.soundindex("player/burn1.wav"), 1, ATTN_NORM, 0);
				}
				else
				{
					gi.sound(current_player, CHAN_VOICE,
							gi.soundindex("player/burn2.wav"), 1, ATTN_NORM, 0);
				}

				current_player->pain_debounce_time = level.time + 1;
			}

			if (envirosuit) /* take 1/3 damage with envirosuit */
			{
				T_Damage(current_player, world, world, vec3_origin,
						current_player->s.origin, vec3_origin,
						1 * waterlevel, 0, 0, MOD_LAVA);
			}
			else
			{
				T_Damage(current_player, world, world, vec3_origin,
						current_player->s.origin, vec3_origin,
						3 * waterlevel, 0, 0, MOD_LAVA);
			}
		}

		if (current_player->watertype & CONTENTS_SLIME)
		{
			if (!envirosuit)
			{
				/* no damage from slime with envirosuit */
				T_Damage(current_player, world, world, vec3_origin,
						current_player->s.origin, vec3_origin,
						1 * waterlevel, 0, 0, MOD_SLIME);
			}
		}
	}
}

static void
G_SetClientEffects(edict_t *ent)
{
	int remaining;

	if (!ent)
	{
		return;
	}

	ent->s.effects = 0;
	ent->rrs.effects = 0;

	/* player is always ir visible, even dead. */
	ent->s.renderfx = RF_IR_VISIBLE;

	if ((ent->health <= 0) || level.intermissiontime)
	{
		return;
	}

	if (ent->flags & FL_FLASHLIGHT)
	{
		ent->rrs.effects |= EF_FLASHLIGHT;
	}

	if (ent->flags & FL_DISGUISED)
	{
		ent->s.renderfx |= RF_USE_DISGUISE;
	}

	if (gamerules && gamerules->value)
	{
		if (DMGame.PlayerEffects)
		{
			DMGame.PlayerEffects(ent);
		}
	}

	if (ent->powerarmor_time > level.time)
	{
		int pa_type;

		pa_type = PowerArmorType(ent);

		if (pa_type == POWER_ARMOR_SCREEN)
		{
			ent->s.effects |= EF_POWERSCREEN;
		}
		else if (pa_type == POWER_ARMOR_SHIELD)
		{
			ent->s.effects |= EF_COLOR_SHELL;
			ent->s.renderfx |= RF_SHELL_GREEN;
		}
	}

	if (ctf->value)
	{
		CTFEffects(ent);
	}

	if (ent->client->quad_framenum > level.framenum)
	{
		remaining = ent->client->quad_framenum - level.framenum;

		if ((remaining > 30) || (remaining & 4))
		{
			CTFSetPowerUpEffect(ent, EF_QUAD);
		}
	}

	if (ent->client->double_framenum > level.framenum)
	{
		remaining = ent->client->double_framenum - level.framenum;

		if ((remaining > 30) || (remaining & 4))
		{
			ent->s.effects |= EF_DOUBLE;
		}
	}

	if (ent->client->quadfire_framenum > level.framenum)
	{
		remaining = ent->client->quadfire_framenum - level.framenum;

		if ((remaining > 30) || (remaining & 4))
		{
			ent->s.effects |= EF_QUAD;
		}
	}

	if ((ent->client->owned_sphere) &&
		(ent->client->owned_sphere->spawnflags == 1))
	{
		ent->s.effects |= EF_HALF_DAMAGE;
	}

	if (ent->client->tracker_pain_framenum > level.framenum)
	{
		ent->s.effects |= EF_TRACKERTRAIL;
	}

	if (ent->client->invincible_framenum > level.framenum)
	{
		remaining = ent->client->invincible_framenum - level.framenum;

		if ((remaining > 30) || (remaining & 4))
		{
			CTFSetPowerUpEffect(ent, EF_PENT);
		}
	}

	/* show cheaters */
	if (ent->flags & FL_GODMODE)
	{
		ent->s.effects |= EF_COLOR_SHELL;
		ent->s.renderfx |= (RF_SHELL_RED | RF_SHELL_GREEN | RF_SHELL_BLUE);
	}
}

static void
G_SetClientEvent(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (ent->s.event)
	{
		return;
	}

	if (ent->health <= 0)
	{
		return;
	}

	if (g_footsteps->value == 1)
	{
		if (ent->groundentity && (xyspeed > 225))
		{
			if ((int)(current_client->bobtime + bobmove) != bobcycle)
			{
				ent->s.event = EV_FOOTSTEP;
			}
		}
	}
	else if (g_footsteps->value == 2)
	{
		if (ent->groundentity)
		{
			if ((int)(current_client->bobtime + bobmove) != bobcycle)
			{
				ent->s.event = EV_FOOTSTEP;
			}
		}
	}
	else if (g_footsteps->value >= 3)
	{
		if ((int)(current_client->bobtime + bobmove) != bobcycle)
		{
			ent->s.event = EV_FOOTSTEP;
		}
	}
}

static void
G_SetClientSound(edict_t *ent)
{
	const char *weap;

	if (!ent)
	{
		return;
	}

	if (ent->client->pers.game_helpchanged != game.helpchanged)
	{
		ent->client->pers.game_helpchanged = game.helpchanged;
		ent->client->pers.helpchanged = 1;
	}

	/* help beep (no more than three times) */
	if (ent->client->pers.helpchanged &&
		(ent->client->pers.helpchanged <= 3) && !(level.framenum & 63))
	{
		ent->client->pers.helpchanged++;
		gi.sound(ent, CHAN_VOICE, gi.soundindex(
						"misc/pc_up.wav"), 1, ATTN_STATIC, 0);
	}

	if (ent->client->pers.weapon)
	{
		weap = ent->client->pers.weapon->classname;
	}
	else
	{
		weap = "";
	}

	if (ent->waterlevel && (ent->watertype & (CONTENTS_LAVA | CONTENTS_SLIME)))
	{
		ent->s.sound = snd_fry;
	}
	else if (strcmp(weap, "weapon_railgun") == 0)
	{
		ent->s.sound = gi.soundindex("weapons/rg_hum.wav");
	}
	else if (strcmp(weap, "weapon_bfg") == 0)
	{
		ent->s.sound = gi.soundindex("weapons/bfg_hum.wav");
	}
	else if (strcmp(weap, "weapon_phalanx") == 0)
	{
		ent->s.sound = gi.soundindex("weapons/phaloop.wav");
	}
	else if (ent->client->weapon_sound)
	{
		ent->s.sound = ent->client->weapon_sound;
	}
	else
	{
		ent->s.sound = 0;
	}
}

void
G_SetClientFrame(edict_t *ent, float speed)
{
	const char *animname = NULL;
	int firstframe, lastframe;
	gclient_t *client;
	qboolean duck, run;

	if (!ent)
	{
		return;
	}

	if (ent->s.modelindex != CUSTOM_PLAYER_MODEL)
	{
		return; /* not in the player model */
	}

	if (speed)
	{
		xyspeed = speed;
	}

	client = ent->client;

	if (client->ps.pmove.pm_flags & PMF_DUCKED)
	{
		duck = true;
	}
	else
	{
		duck = false;
	}

	if (xyspeed)
	{
		run = true;
	}
	else
	{
		run = false;
	}

	/* check for stand/duck and stop/go transitions */
	if ((duck != client->anim_duck) && (client->anim_priority < ANIM_DEATH))
	{
		goto newanim;
	}

	if ((run != client->anim_run) && (client->anim_priority == ANIM_BASIC))
	{
		goto newanim;
	}

	if (!ent->groundentity && (client->anim_priority <= ANIM_WAVE))
	{
		goto newanim;
	}

	if (client->anim_priority == ANIM_REVERSE)
	{
		if (ent->s.frame > client->anim_end)
		{
			ent->s.frame--;
			return;
		}
	}
	else if (ent->s.frame < client->anim_end)
	{
		/* continue an animation */
		ent->s.frame++;
		return;
	}

	if (client->anim_priority == ANIM_DEATH)
	{
		return; /* stay there */
	}

	if (client->anim_priority == ANIM_JUMP)
	{
		if (!ent->groundentity)
		{
			return; /* stay there */
		}

		ent->client->anim_priority = ANIM_WAVE;

		firstframe = FRAME_jump1;
		lastframe = FRAME_jump6;

		lastframe -= firstframe;
		M_SetAnimGroupFrameValues(ent, "jump", &firstframe, &lastframe, 0);
		lastframe += firstframe;

		ent->s.frame = firstframe + 2;
		ent->client->anim_end = lastframe;
		return;
	}

newanim:

	/* return to either a running or standing frame */
	client->anim_priority = ANIM_BASIC;
	client->anim_duck = duck;
	client->anim_run = run;

	if (!ent->groundentity)
	{
		/* if on grapple, don't go into jump
		   frame, go into standing frame */
		if (client->ctf_grapple)
		{
			firstframe = FRAME_stand01;
			lastframe = FRAME_stand40;
			animname = "stand";
		}
		else
		{
			client->anim_priority = ANIM_JUMP;

			firstframe = FRAME_jump1;
			lastframe = FRAME_jump6;

			lastframe -= firstframe;
			M_SetAnimGroupFrameValues(ent, "jump", &firstframe, &lastframe, 0);
			lastframe += firstframe;

			if (ent->s.frame != (firstframe + 1))
			{
				ent->s.frame = firstframe;
			}

			client->anim_end = Q_min(firstframe + 1, lastframe);
			return;
		}
	}
	else if (run)
	{
		/* running */
		if (duck)
		{
			firstframe = FRAME_crwalk1;
			lastframe = FRAME_crwalk6;
			animname = "crwalk";
		}
		else
		{
			firstframe = FRAME_run1;
			lastframe = FRAME_run6;

			if (ent->waterlevel >= WATER_WAIST)
			{
				animname = "swim";
			}
			else
			{
				animname = "run";
			}
		}
	}
	else
	{
		/* standing */
		if (duck)
		{
			firstframe = FRAME_crstnd01;
			lastframe = FRAME_crstnd19;
			animname = "crstnd";
		}
		else
		{
			firstframe = FRAME_stand01;
			lastframe = FRAME_stand40;
			animname = "stand";
		}
	}

	P_SetAnimGroup(ent, animname, firstframe, lastframe, 0);
}

/*
 * Called for each player at the end of
 * the server frame and right after spawning
 */
void
ClientEndServerFrame(edict_t *ent)
{
	float bobtime;
	int i;

	if (!ent)
	{
		return;
	}

	current_player = ent;
	current_client = ent->client;

	/* check fog changes */
	ForceFogTransition(ent, false);

	/* If the origin or velocity have changed since ClientThink(),
	   update the pmove values. This will happen when the client
	   is pushed by a bmodel or kicked by an explosion.
	   If it wasn't updated here, the view position would lag a frame
	   behind the body position when pushed -- "sinking into plats" */
	for (i = 0; i < 3; i++)
	{
		/*
		 * set ps.pmove.origin is not required as server uses ent.origin instead
		 */
		current_client->ps.pmove.velocity[i] = ent->velocity[i] * 8.0;
	}

	/* If the end of unit layout is displayed, don't give
	   the player any normal movement attributes */
	if (level.intermissiontime)
	{
		current_client->ps.blend[3] = 0;
		current_client->ps.fov = 90;
		G_SetStats(ent);
		return;
	}

	AngleVectors(ent->client->v_angle, forward, right, up);

	/* burn from lava, etc */
	P_WorldEffects();

	/* set model angles from view angles so other things in
	   the world can tell which direction you are looking */
	if (ent->client->v_angle[PITCH] > 180)
	{
		ent->s.angles[PITCH] = (-360 + ent->client->v_angle[PITCH]) / 3;
	}
	else
	{
		ent->s.angles[PITCH] = ent->client->v_angle[PITCH] / 3;
	}

	ent->s.angles[YAW] = ent->client->v_angle[YAW];
	ent->s.angles[ROLL] = 0;
	ent->s.angles[ROLL] = SV_CalcRoll(ent->s.angles, ent->velocity) * 4;

	/* calculate speed and cycle to be used for
	   all cyclic walking effects */
	xyspeed = sqrt(
			ent->velocity[0] * ent->velocity[0] + ent->velocity[1] *
			ent->velocity[1]);

	if (xyspeed < 5)
	{
		bobmove = 0;
		current_client->bobtime = 0; /* start at beginning of cycle again */
	}
	else if (ent->groundentity)
	{
		/* so bobbing only cycles when on ground */
		if (xyspeed > 210)
		{
			bobmove = 0.25;
		}
		else if (xyspeed > 100)
		{
			bobmove = 0.125;
		}
		else
		{
			bobmove = 0.0625;
		}
	}

	bobtime = (current_client->bobtime += bobmove);

	if (current_client->ps.pmove.pm_flags & PMF_DUCKED)
	{
		bobtime *= 4;
	}

	bobcycle = (int)bobtime;
	bobfracsin = fabs(sin(bobtime * M_PI));

	/* detect hitting the floor */
	P_FallingDamage(ent);

	/* apply all the damage taken this frame */
	P_DamageFeedback(ent);

	/* determine the view offsets */
	SV_CalcViewOffset(ent);

	/* determine the gun offsets */
	SV_CalcGunOffset(ent);

	/* determine the full screen color blend
	   must be after viewoffset, so eye contents
	   can be accurately determined */
	SV_CalcBlend(ent);

	/* chase cam stuff */
	if (ent->client->resp.spectator)
	{
		G_SetSpectatorStats(ent);
	}
	else if (!ent->client->chase_target)
	{
		G_SetStats(ent);
	}

	/* update chasecam follower stats */
	for (i = 1; i <= maxclients->value; i++)
	{
		edict_t *e = g_edicts + i;

		if (!e->inuse || (e->client->chase_target != ent))
		{
			continue;
		}

		memcpy(e->client->ps_rrstats, ent->client->ps_rrstats,
				sizeof(ent->client->ps_rrstats));
		e->client->ps_rrstats[STAT_LAYOUTS] = LAYOUTS_LAYOUT;
		break;
	}

	G_CheckChaseStats(ent);
	G_SetClientEvent(ent);
	G_SetClientEffects(ent);
	G_SetClientSound(ent);
	G_SetClientFrame(ent, 0);

	VectorCopy(ent->velocity, ent->client->oldvelocity);
	VectorCopy(ent->client->ps.viewangles, ent->client->oldviewangles);

	/* clear weapon kicks */
	VectorClear(ent->client->kick_origin);
	VectorClear(ent->client->kick_angles);

	if (!(level.framenum & 31))
	{
		/* if the scoreboard is up, update it */
		if (ent->client->showscores)
		{

			if (ent->client->menu)
			{
				PMenu_Do_Update(ent);
				ent->client->menudirty = false;
				ent->client->menutime = level.time;
			}
			else
			{
				DeathmatchScoreboardMessage(ent, ent->enemy);
			}

			gi.unicast(ent, false);
		}

		/* if the help computer is up, update it */
		if (ent->client->showhelp)
		{
			ent->client->pers.helpchanged = 0;
			HelpComputerMessage(ent);
			gi.unicast(ent, false);
		}
	}

	/* if the inventory is up, update it */
	if (ent->client->showinventory)
	{
		InventoryMessage(ent);
		gi.unicast(ent, false);
	}

	if (ent->client->chasetoggle == 1)
	{
		CheckChasecam_Viewent(ent);
	}
}

/* ======================================================================= */

#define SCREENFADER_STATE_IDLE          0
#define SCREENFADER_STATE_PENDING       1
#define SCREENFADER_STATE_ACTIVE        2
#define SCREENFADER_STATE_HOLD          3

#define SCREENFADER_START_ON            1

static edict_t *screenfader_active_list;

static void
G_ScreenFader_EnablePolyblend(void)
{
	int i;

	if (!maxclients)
	{
		return;
	}

	for (i = 1; i <= maxclients->value; i++)
	{
		edict_t *cl = &g_edicts[i];

		if (!cl->inuse || !cl->client)
		{
			continue;
		}

		gi.WriteByte(svc_stufftext);
		gi.WriteString("r_polyblend 1\n");
		gi.unicast(cl, true);
	}
}

static void
G_ScreenFader_AddActive(edict_t *ent)
{
	edict_t **link;

	for (link = &screenfader_active_list; *link; link = &(*link)->chain)
	{
		if (*link == ent)
		{
			return;
		}
	}

	ent->chain = screenfader_active_list;
	screenfader_active_list = ent;
}

void
G_ScreenFader_Remove(edict_t *ent)
{
	edict_t **link;

	for (link = &screenfader_active_list; *link; link = &(*link)->chain)
	{
		if (*link == ent)
		{
			*link = ent->chain;
			ent->chain = NULL;
			return;
		}
	}
}

static float
ValueClamp(float value)
{
	if (value < 0.0f)
	{
		return 0.0f;
	}
	if (value > 1.0f)
	{
		return 1.0f;
	}
	return value;
}

static qboolean
G_ScreenFader_ParseColor(const char *string, vec3_t rgb, float *alpha)
{
	float r, g, b, a;

	if (!string || !string[0])
	{
		return false;
	}

	if (sscanf(string, "%f %f %f %f", &r, &g, &b, &a) != 4)
	{
		return false;
	}

	rgb[0] = ValueClamp(r);
	rgb[1] = ValueClamp(g);
	rgb[2] = ValueClamp(b);
	*alpha = ValueClamp(a);
	return true;
}

void
misc_screenfader_clearhold(edict_t *self)
{
	G_ScreenFader_Remove(self);
	self->think = NULL;
	self->nextthink = 0;
	self->count = SCREENFADER_STATE_IDLE;
}

static void
G_ScreenFader_Finish(edict_t *self)
{
	float hold = self->random > 0.0f ? self->random : 0.0f;

	self->count = hold > 0.0f ? SCREENFADER_STATE_HOLD : SCREENFADER_STATE_IDLE;

	if (hold > 0.0f)
	{
		self->think = misc_screenfader_clearhold;
		self->nextthink = level.time + hold;
	}
	else
	{
		G_ScreenFader_Remove(self);
		self->think = NULL;
		self->nextthink = 0;
	}

	if (self->activator)
	{
		G_UseTargets(self, self->activator);
	}
	self->activator = NULL;
}

void
misc_screenfader_update(edict_t *self)
{
	float elapsed;

	if (self->count != SCREENFADER_STATE_ACTIVE)
	{
		return;
	}

	elapsed = level.time - self->timestamp;

	if (elapsed >= self->wait)
	{
		G_ScreenFader_Finish(self);
		return;
	}

	self->nextthink = level.time + FRAMETIME;
}

void
misc_screenfader_begin(edict_t *self)
{
	G_ScreenFader_Remove(self);
	G_ScreenFader_EnablePolyblend();

	if (self->wait <= 0.0f)
	{
		self->wait = FRAMETIME;
	}

	self->timestamp = level.time;
	self->count = SCREENFADER_STATE_ACTIVE;
	self->think = misc_screenfader_update;
	self->nextthink = level.time + FRAMETIME;

	G_ScreenFader_AddActive(self);
}

void
misc_screenfader_use(edict_t *self, edict_t *other, edict_t *activator)
{
	if (!self->inuse)
	{
		return;
	}

	self->activator = activator ? activator : self;

	if (self->delay > 0.0f)
	{
		self->think = misc_screenfader_begin;
		self->nextthink = level.time + self->delay;
		self->count = SCREENFADER_STATE_PENDING;
	}
	else
	{
		misc_screenfader_begin(self);
	}
}

void
G_ScreenFader_Reset(void)
{
	screenfader_active_list = NULL;
}

void
G_ScreenFader_Relink(void)
{
	int i;

	G_ScreenFader_Reset();

	for (i = 0; i < globals.num_edicts; i++)
	{
		edict_t *ent = &g_edicts[i];

		if (!ent->inuse || (ent->use != misc_screenfader_use))
		{
			continue;
		}

		ent->chain = NULL;

		if ((ent->count == SCREENFADER_STATE_ACTIVE) ||
			(ent->count == SCREENFADER_STATE_HOLD))
		{
			ent->chain = screenfader_active_list;
			screenfader_active_list = ent;
		}
	}
}

static void
G_ScreenFader_AddBlend(edict_t *client)
{
	edict_t *fader;

	if (!client->client)
	{
		return;
	}

	for (fader = screenfader_active_list; fader; fader = fader->chain)
	{
		float frac, alpha;
		vec3_t color;

		if (!fader->inuse)
		{
			continue;
		}

		if (fader->count == SCREENFADER_STATE_ACTIVE)
		{
			float duration;

			duration = fader->wait > 0.0f ? fader->wait : FRAMETIME;
			frac = ValueClamp((level.time - fader->timestamp) / duration);
		}
		else if (fader->count == SCREENFADER_STATE_HOLD)
		{
			frac = 1.0f;
		}
		else
		{
			continue;
		}

		VectorLerp(fader->move_origin, fader->move_angles, frac, color);
		alpha = Q_lerp(fader->speed, fader->accel, frac);

		if (alpha <= 0.0f)
		{
			continue;
		}

		SV_AddBlend(color[0], color[1], color[2], alpha, client->client->ps.blend);
	}
}

/*
 * QUAKED misc_screenfader (0 0 1) (-8 -8 -8) (8 8 8) START_ON
 *
 * Oblivion: Fades the player's screen from the first color to the second over time.
 *
 * pathtarget      "r g b a" string for the starting color. "message" can be used as a fallback.
 * deathtarget     "r g b a" string for the ending color.
 * count           Fade duration in seconds.
 * delay           Optional delay before the fade begins after being triggered.
 * random          Optional hold time to keep the final color before clearing.
 * target          Entity to trigger when the fade completes.
 */
void
SP_misc_screenfader(edict_t *self)
{
	vec3_t start_rgb, end_rgb;
	float start_alpha = 0.0f, end_alpha = 0.0f;
	const char *start_string;
	const char *end_string;

	start_string = self->pathtarget ? self->pathtarget : self->message;
	end_string = self->deathtarget;

	if (!G_ScreenFader_ParseColor(start_string, start_rgb, &start_alpha))
	{
		gi.dprintf("misc_screenfader missing valid start color\n");
		G_FreeEdict(self);
		return;
	}

	if (!G_ScreenFader_ParseColor(end_string, end_rgb, &end_alpha))
	{
		gi.dprintf("misc_screenfader missing valid end color\n");
		G_FreeEdict(self);
		return;
	}

	VectorCopy(start_rgb, self->move_origin);
	VectorCopy(end_rgb, self->move_angles);
	self->speed = start_alpha;
	self->accel = end_alpha;

	if (self->count > 0)
	{
		self->wait = (float)self->count;
	}

	if (self->wait <= 0.0f)
	{
		self->wait = 1.0f;
	}

	if (self->random < 0.0f)
	{
		self->random = 0.0f;
	}

	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_NOT;
	self->svflags |= SVF_NOCLIENT;
	self->chain = NULL;
	self->count = SCREENFADER_STATE_IDLE;
	self->use = misc_screenfader_use;

	gi.linkentity(self);

	if (self->spawnflags & SCREENFADER_START_ON)
	{
		misc_screenfader_use(self, self, self);
	}
}
