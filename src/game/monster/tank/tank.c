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
 * Tank and Tank Commander.
 *
 * =======================================================================
 */

#include "../../header/local.h"
#include "tank.h"

mmove_t tank_move_stand = {0};
mmove_t tank_move_start_walk = {0};
mmove_t tank_move_walk = {0};
mmove_t tank_move_stop_walk = {0};
mmove_t tank_move_start_run = {0};
mmove_t tank_move_run = {0};
mmove_t tank_move_stop_run = {0};
mmove_t tank_move_pain1 = {0};
mmove_t tank_move_pain2 = {0};
mmove_t tank_move_pain3 = {0};
mmove_t tank_move_attack_blast = {0};
mmove_t tank_move_reattack_blast = {0};
mmove_t tank_move_attack_post_blast = {0};
mmove_t tank_move_attack_strike = {0};
mmove_t tank_move_attack_pre_rocket = {0};
mmove_t tank_move_attack_fire_rocket = {0};
mmove_t tank_move_attack_post_rocket = {0};
mmove_t tank_move_attack_chain = {0};
mmove_t tank_move_death = {0};

static void tank_refire_rocket(edict_t *self);
static void tank_doattack_rocket(edict_t *self);
static void tank_reattack_blaster(edict_t *self);
void tank_walk(edict_t *self);
void tank_run(edict_t *self);

static int sound_thud;
static int sound_pain;
static int sound_idle;
static int sound_die;
static int sound_step;
static int sound_sight;
static int sound_windup;
static int sound_strike;

void
tank_sight(edict_t *self, edict_t *other /* unused */)
{
	if (!self)
	{
		return;
	}

	gi.sound(self, CHAN_VOICE, sound_sight, 1, ATTN_NORM, 0);
}

static void
tank_footstep(edict_t *self)
{
	if (!self)
	{
		return;
	}

	gi.sound(self, CHAN_BODY, sound_step, 1, ATTN_NORM, 0);
}

static void
tank_thud(edict_t *self)
{
	if (!self)
	{
		return;
	}

	gi.sound(self, CHAN_BODY, sound_thud, 1, ATTN_NORM, 0);
}

static void
tank_windup(edict_t *self)
{
	if (!self)
	{
		return;
	}

	gi.sound(self, CHAN_WEAPON, sound_windup, 1, ATTN_NORM, 0);
}

void
tank_idle(edict_t *self)
{
	if (!self)
	{
		return;
	}

	gi.sound(self, CHAN_VOICE, sound_idle, 1, ATTN_IDLE, 0);
}

static mframe_t tank_frames_stand[] = {
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL},
	{ai_stand, 0, NULL}
};

static const mmove_t tank_move_stand_static = {
	FRAME_stand01,
	FRAME_stand30,
	tank_frames_stand,
	NULL
};

void
tank_stand(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->monsterinfo.currentmove = &tank_move_stand;
}

static mframe_t tank_frames_start_walk[] = {
	{ai_walk, 0, NULL},
	{ai_walk, 6, NULL},
	{ai_walk, 6, NULL},
	{ai_walk, 11, tank_footstep}
};

static const mmove_t tank_move_start_walk_static = {
	FRAME_walk01,
	FRAME_walk04,
	tank_frames_start_walk,
	tank_walk
};

static mframe_t tank_frames_walk[] = {
	{ai_walk, 4, NULL},
	{ai_walk, 5, NULL},
	{ai_walk, 3, NULL},
	{ai_walk, 2, NULL},
	{ai_walk, 5, NULL},
	{ai_walk, 5, NULL},
	{ai_walk, 4, NULL},
	{ai_walk, 4, tank_footstep},
	{ai_walk, 3, NULL},
	{ai_walk, 5, NULL},
	{ai_walk, 4, NULL},
	{ai_walk, 5, NULL},
	{ai_walk, 7, NULL},
	{ai_walk, 7, NULL},
	{ai_walk, 6, NULL},
	{ai_walk, 6, tank_footstep}
};

static const mmove_t tank_move_walk_static = {
	FRAME_walk05,
	FRAME_walk20,
	tank_frames_walk,
	NULL
};

static mframe_t tank_frames_stop_walk[] = {
	{ai_walk, 3, NULL},
	{ai_walk, 3, NULL},
	{ai_walk, 2, NULL},
	{ai_walk, 2, NULL},
	{ai_walk, 4, tank_footstep}
};

static const mmove_t tank_move_stop_walk_static = {
	FRAME_walk21,
	FRAME_walk25,
	tank_frames_stop_walk,
	tank_stand
};

void
tank_walk(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->monsterinfo.currentmove = &tank_move_walk;
}

static mframe_t tank_frames_start_run[] = {
	{ai_run, 0, NULL},
	{ai_run, 6, NULL},
	{ai_run, 6, NULL},
	{ai_run, 11, tank_footstep}
};

static const mmove_t tank_move_start_run_static = {
	FRAME_walk01,
	FRAME_walk04,
	tank_frames_start_run,
	tank_run
};

static mframe_t tank_frames_run[] = {
	{ai_run, 4, NULL},
	{ai_run, 5, NULL},
	{ai_run, 3, NULL},
	{ai_run, 2, NULL},
	{ai_run, 5, NULL},
	{ai_run, 5, NULL},
	{ai_run, 4, NULL},
	{ai_run, 4, tank_footstep},
	{ai_run, 3, NULL},
	{ai_run, 5, NULL},
	{ai_run, 4, NULL},
	{ai_run, 5, NULL},
	{ai_run, 7, NULL},
	{ai_run, 7, NULL},
	{ai_run, 6, NULL},
	{ai_run, 6, tank_footstep}
};

static const mmove_t tank_move_run_static = {
	FRAME_walk05,
	FRAME_walk20,
	tank_frames_run,
	NULL
};

static mframe_t tank_frames_stop_run[] = {
	{ai_run, 3, NULL},
	{ai_run, 3, NULL},
	{ai_run, 2, NULL},
	{ai_run, 2, NULL},
	{ai_run, 4, tank_footstep}
};

static const mmove_t tank_move_stop_run_static = {
	FRAME_walk21,
	FRAME_walk25,
	tank_frames_stop_run,
	tank_walk
};

void
tank_run(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (self->enemy && self->enemy->client)
	{
		self->monsterinfo.aiflags |= AI_BRUTAL;
	}
	else
	{
		self->monsterinfo.aiflags &= ~AI_BRUTAL;
	}

	if (self->monsterinfo.aiflags & AI_STAND_GROUND)
	{
		self->monsterinfo.currentmove = &tank_move_stand;
		return;
	}

	if ((self->monsterinfo.currentmove == &tank_move_walk) ||
		(self->monsterinfo.currentmove == &tank_move_start_run))
	{
		self->monsterinfo.currentmove = &tank_move_run;
	}
	else
	{
		self->monsterinfo.currentmove = &tank_move_start_run;
	}
}

static mframe_t tank_frames_pain1[] = {
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL}
};

static const mmove_t tank_move_pain1_static = {
	FRAME_pain101,
	FRAME_pain104,
	tank_frames_pain1,
	tank_run
};

static mframe_t tank_frames_pain2[] = {
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL}
};

static const mmove_t tank_move_pain2_static = {
	FRAME_pain201,
	FRAME_pain205,
	tank_frames_pain2,
	tank_run
};

static mframe_t tank_frames_pain3[] = {
	{ai_move, -7, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 2, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 3, NULL},
	{ai_move, 0, NULL},
	{ai_move, 2, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, tank_footstep}
};

static const mmove_t tank_move_pain3_static = {
	FRAME_pain301,
	FRAME_pain316,
	tank_frames_pain3,
	tank_run
};

void
tank_pain(edict_t *self, edict_t *other /* other */,
		float kick /* other */, int damage)
{
	if (!self)
	{
		return;
	}

	if (self->health < (self->max_health / 2))
	{
		self->s.skinnum |= 1;
	}

	if (damage <= 10)
	{
		return;
	}

	if (level.time < self->pain_debounce_time)
	{
		return;
	}

	if (damage <= 30)
	{
		if (random() > 0.2)
		{
			return;
		}
	}

	/* If hard or nightmare, don't go into pain while attacking */
	if (skill->value >= SKILL_HARD)
	{
		if ((self->s.frame >= tank_move_attack_pre_rocket.firstframe) &&
			(self->s.frame <= (tank_move_attack_pre_rocket.firstframe + 29)))
		{
			return;
		}

		if ((self->s.frame >= tank_move_attack_blast.firstframe) &&
			(self->s.frame <= (tank_move_attack_blast.firstframe + 15)))
		{
			return;
		}
	}

	self->pain_debounce_time = level.time + 3;
	gi.sound(self, CHAN_VOICE, sound_pain, 1, ATTN_NORM, 0);

	if (skill->value == SKILL_HARDPLUS)
	{
		return; /* no pain anims in nightmare */
	}

	self->monsterinfo.aiflags &= ~AI_MANUAL_STEERING;

	if (damage <= 30)
	{
		self->monsterinfo.currentmove = &tank_move_pain1;
	}
	else if (damage <= 60)
	{
		self->monsterinfo.currentmove = &tank_move_pain2;
	}
	else
	{
		self->monsterinfo.currentmove = &tank_move_pain3;
	}
}

static void
TankBlaster(edict_t *self)
{
	vec3_t forward, right;
	vec3_t start;
	vec3_t end;
	vec3_t dir;
	int flash_number;

	if (!self)
	{
		return;
	}

	if (self->s.frame == (tank_move_attack_blast.firstframe + 9))
	{
		flash_number = MZ2_TANK_BLASTER_1;
	}
	else if (self->s.frame == (tank_move_attack_blast.firstframe + 12))
	{
		flash_number = MZ2_TANK_BLASTER_2;
	}
	else
	{
		flash_number = MZ2_TANK_BLASTER_3;
	}

	AngleVectors(self->s.angles, forward, right, NULL);
	M_ProjectFlashSource(self, monster_flash_offset[flash_number],
			forward, right, start);

	VectorCopy(self->enemy->s.origin, end);
	end[2] += self->enemy->viewheight;
	VectorSubtract(end, start, dir);

	monster_fire_blaster(self, start, dir, 30, 800, flash_number, EF_BLASTER);
}

static void
TankStrike(edict_t *self)
{
	if (!self)
	{
		return;
	}

	gi.sound(self, CHAN_WEAPON, sound_strike, 1, ATTN_NORM, 0);
}

static void
TankRocket(edict_t *self)
{
	vec3_t forward, right;
	vec3_t start;
	vec3_t dir;
	vec3_t vec;
	int flash_number;
	int rocketSpeed;
	vec3_t target;
	qboolean blindfire = false;

	if (!self || !self->enemy || !self->enemy->inuse)
	{
		return;
	}

	if (self->monsterinfo.aiflags & AI_MANUAL_STEERING)
	{
		blindfire = true;
	}
	else
	{
		blindfire = false;
	}

	if (self->s.frame == (tank_move_attack_pre_rocket.firstframe + 23))
	{
		flash_number = MZ2_TANK_ROCKET_1;
	}
	else if (self->s.frame == (tank_move_attack_pre_rocket.firstframe + 26))
	{
		flash_number = MZ2_TANK_ROCKET_2;
	}
	else
	{
		flash_number = MZ2_TANK_ROCKET_3;
	}

	AngleVectors(self->s.angles, forward, right, NULL);
	M_ProjectFlashSource(self, monster_flash_offset[flash_number],
			forward, right, start);

	rocketSpeed = 500 + (100 * skill->value);

	if (blindfire)
	{
		VectorCopy(self->monsterinfo.blind_fire_target, target);
	}
	else
	{
		VectorCopy(self->enemy->s.origin, target);
	}

	if (blindfire)
	{
		VectorCopy(target, vec);
		VectorSubtract(vec, start, dir);
	}
	else if (random() < 0.66 || (start[2] < self->enemy->absmin[2]))
	{
		// Don't shoot at the feed if enemy is above.
		VectorCopy(self->enemy->s.origin, vec);
		vec[2] += self->enemy->viewheight;
		VectorSubtract(vec, start, dir);
	}
	else
	{
		// Shoot at the feed.
		VectorCopy(self->enemy->s.origin, vec);
		vec[2] = self->enemy->absmin[2];
		VectorSubtract(vec, start, dir);
	}

	// Lead target: 20, 35, 50, 65 chance of leading.
	if ((!blindfire) && ((random() < (0.2 + ((3 - skill->value) * 0.15)))))
	{
		float dist;
		float time;

		dist = VectorLength(dir);
		time = dist/rocketSpeed;
		VectorMA(vec, time, self->enemy->velocity, vec);
		VectorSubtract(vec, start, dir);
	}

	VectorNormalize(dir);

	if (blindfire)
	{
		/* blindfire has different fail criteria for the trace */
		if (!blind_rocket_ok(self, start, right, target, 20.0f, dir))
		{
			return;
		}
	}
	else
	{
		trace_t trace;

		trace = gi.trace(start, vec3_origin, vec3_origin, vec, self, MASK_SHOT);

		if (((trace.ent != self->enemy) && (trace.ent != world)) ||
			((trace.fraction <= 0.5f) && !trace.ent->client))
		{
			return;
		}
	}

	monster_fire_rocket(self, start, dir, 50, rocketSpeed, flash_number);
}

static void
TankMachineGun(edict_t *self)
{
	vec3_t dir;
	vec3_t vec;
	vec3_t start;
	vec3_t forward, right;
	int flash_number;

	if (!self || !self->enemy || !self->enemy->inuse)
	{
		return;
	}

	flash_number = MZ2_TANK_MACHINEGUN_1 + (self->s.frame - (tank_move_attack_chain.firstframe + 5));

	AngleVectors(self->s.angles, forward, right, NULL);
	M_ProjectFlashSource(self, monster_flash_offset[flash_number],
			forward, right, start);

	if (self->enemy)
	{
		VectorCopy(self->enemy->s.origin, vec);
		vec[2] += self->enemy->viewheight;
		VectorSubtract(vec, start, vec);
		vectoangles(vec, vec);
		dir[0] = vec[0];
	}
	else
	{
		dir[0] = 0;
	}

	if (self->s.frame <= (tank_move_attack_chain.firstframe + 14))
	{
		dir[1] = self->s.angles[YAW] - 8 * (self->s.frame - (tank_move_attack_chain.firstframe + 10));
	}
	else
	{
		dir[1] = self->s.angles[YAW] + 8 * (self->s.frame - (tank_move_attack_chain.firstframe + 18));
	}

	dir[2] = 0;

	AngleVectors(dir, forward, NULL, NULL);

	monster_fire_bullet(self, start, forward, 20, 4,
			DEFAULT_BULLET_HSPREAD, DEFAULT_BULLET_VSPREAD,
			flash_number);
}

static mframe_t tank_frames_attack_blast[] = {
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, -1, NULL},
	{ai_charge, -2, NULL},
	{ai_charge, -1, NULL},
	{ai_charge, -1, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, TankBlaster}, /* 10 */
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, TankBlaster},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, TankBlaster} /* 16 */
};

static const mmove_t tank_move_attack_blast_static = {
	FRAME_attak101,
	FRAME_attak116,
	tank_frames_attack_blast,
	tank_reattack_blaster
};

static mframe_t tank_frames_reattack_blast[] = {
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, TankBlaster},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, TankBlaster} /* 16 */
};

static const mmove_t tank_move_reattack_blast_static = {
	FRAME_attak111,
	FRAME_attak116,
	tank_frames_reattack_blast,
	tank_reattack_blaster
};

static mframe_t tank_frames_attack_post_blast[] = {
	{ai_move, 0, NULL}, /* 17 */
	{ai_move, 0, NULL},
	{ai_move, 2, NULL},
	{ai_move, 3, NULL},
	{ai_move, 2, NULL},
	{ai_move, -2, tank_footstep} /* 22 */
};

static const mmove_t tank_move_attack_post_blast_static = {
	FRAME_attak117,
	FRAME_attak122,
	tank_frames_attack_post_blast,
	tank_run
};

static void
tank_reattack_blaster(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (skill->value >= SKILL_HARD)
	{
		if (visible(self, self->enemy))
		{
			if (self->enemy->health > 0)
			{
				if (random() <= 0.6)
				{
					self->monsterinfo.currentmove = &tank_move_reattack_blast;
					return;
				}
			}
		}
	}

	self->monsterinfo.currentmove = &tank_move_attack_post_blast;
}

static void
tank_poststrike(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->enemy = NULL;
	tank_run(self);
}

static mframe_t tank_frames_attack_strike[] = {
	{ai_move, 3, NULL},
	{ai_move, 2, NULL},
	{ai_move, 2, NULL},
	{ai_move, 1, NULL},
	{ai_move, 6, NULL},
	{ai_move, 7, NULL},
	{ai_move, 9, tank_footstep},
	{ai_move, 2, NULL},
	{ai_move, 1, NULL},
	{ai_move, 2, NULL},
	{ai_move, 2, tank_footstep},
	{ai_move, 2, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, -2, NULL},
	{ai_move, -2, NULL},
	{ai_move, 0, tank_windup},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, TankStrike},
	{ai_move, 0, NULL},
	{ai_move, -1, NULL},
	{ai_move, -1, NULL},
	{ai_move, -1, NULL},
	{ai_move, -1, NULL},
	{ai_move, -1, NULL},
	{ai_move, -3, NULL},
	{ai_move, -10, NULL},
	{ai_move, -10, NULL},
	{ai_move, -2, NULL},
	{ai_move, -3, NULL},
	{ai_move, -2, tank_footstep}
};

static const mmove_t tank_move_attack_strike_static = {
	FRAME_attak201,
	FRAME_attak238,
	tank_frames_attack_strike,
	tank_poststrike
};

static mframe_t tank_frames_attack_pre_rocket[] = {
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL}, /* 10 */

	{ai_charge, 0, NULL},
	{ai_charge, 1, NULL},
	{ai_charge, 2, NULL},
	{ai_charge, 7, NULL},
	{ai_charge, 7, NULL},
	{ai_charge, 7, tank_footstep},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL}, /* 20 */

	{ai_charge, -3, NULL}
};

static const mmove_t tank_move_attack_pre_rocket_static = {
	FRAME_attak301,
	FRAME_attak321,
	tank_frames_attack_pre_rocket,
	tank_doattack_rocket
};

static mframe_t tank_frames_attack_fire_rocket[] = {
	{ai_charge, -3, NULL}, /* Loop Start 22 */
	{ai_charge, 0, NULL},
	{ai_charge, 0, TankRocket}, /* 24 */
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, TankRocket},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, -1, TankRocket} /* 30 Loop End */
};

static const mmove_t tank_move_attack_fire_rocket_static = {
	FRAME_attak322,
	FRAME_attak330,
	tank_frames_attack_fire_rocket,
	tank_refire_rocket
};

static mframe_t tank_frames_attack_post_rocket[] = {
	{ai_charge, 0, NULL}, /* 31 */
	{ai_charge, -1, NULL},
	{ai_charge, -1, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 2, NULL},
	{ai_charge, 3, NULL},
	{ai_charge, 4, NULL},
	{ai_charge, 2, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL}, /* 40 */

	{ai_charge, 0, NULL},
	{ai_charge, -9, NULL},
	{ai_charge, -8, NULL},
	{ai_charge, -7, NULL},
	{ai_charge, -1, NULL},
	{ai_charge, -1, tank_footstep},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL}, /* 50 */

	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL}
};

static const mmove_t tank_move_attack_post_rocket_static = {
	FRAME_attak331,
	FRAME_attak353,
	tank_frames_attack_post_rocket,
	tank_run
};

static mframe_t tank_frames_attack_chain[] = {
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{NULL, 0, TankMachineGun},
	{NULL, 0, TankMachineGun},
	{NULL, 0, TankMachineGun},
	{NULL, 0, TankMachineGun},
	{NULL, 0, TankMachineGun},
	{NULL, 0, TankMachineGun},
	{NULL, 0, TankMachineGun},
	{NULL, 0, TankMachineGun},
	{NULL, 0, TankMachineGun},
	{NULL, 0, TankMachineGun},
	{NULL, 0, TankMachineGun},
	{NULL, 0, TankMachineGun},
	{NULL, 0, TankMachineGun},
	{NULL, 0, TankMachineGun},
	{NULL, 0, TankMachineGun},
	{NULL, 0, TankMachineGun},
	{NULL, 0, TankMachineGun},
	{NULL, 0, TankMachineGun},
	{NULL, 0, TankMachineGun},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL},
	{ai_charge, 0, NULL}
};

static const mmove_t tank_move_attack_chain_static = {
	FRAME_attak401,
	FRAME_attak429,
	tank_frames_attack_chain,
	tank_run
};

static void
tank_refire_rocket(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (self->monsterinfo.aiflags & AI_MANUAL_STEERING)
	{
		self->monsterinfo.aiflags &= ~AI_MANUAL_STEERING;
		self->monsterinfo.currentmove = &tank_move_attack_post_rocket;
		return;
	}

	/* Only on hard or nightmare */
	if (skill->value >= SKILL_HARD)
	{
		if (self->enemy->health > 0)
		{
			if (visible(self, self->enemy))
			{
				if (random() <= 0.4)
				{
					self->monsterinfo.currentmove =
						&tank_move_attack_fire_rocket;
					return;
				}
			}
		}
	}

	self->monsterinfo.currentmove = &tank_move_attack_post_rocket;
}

static void
tank_doattack_rocket(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->monsterinfo.currentmove = &tank_move_attack_fire_rocket;
}

void
tank_attack(edict_t *self)
{
	vec3_t vec;
	float range;
	float r;

	if (!self || !self->enemy || !self->enemy->inuse)
	{
		return;
	}

	if (self->enemy->health < 0)
	{
		self->monsterinfo.currentmove = &tank_move_attack_strike;
		self->monsterinfo.aiflags &= ~AI_BRUTAL;
		return;
	}

	if (self->monsterinfo.attack_state == AS_BLIND)
	{
		float chance;

		if (self->monsterinfo.blind_fire_delay < 1.0)
		{
			chance = 1.0;
		}
		else if (self->monsterinfo.blind_fire_delay < 7.5)
		{
			chance = 0.4;
		}
		else
		{
			chance = 0.1;
		}

		r = random();

		self->monsterinfo.blind_fire_delay += 3.2 + 2.0 + random() * 3.0;

		// Don't shoot at the origin.
		if (VectorCompare (self->monsterinfo.blind_fire_target, vec3_origin))
		{
			return;
		}

		// Don't shoot if the dice say not to.
		if (r > chance)
		{
			return;
		}

		// turn on manual steering to signal both manual steering and blindfire
		self->monsterinfo.aiflags |= AI_MANUAL_STEERING;
		self->monsterinfo.currentmove = &tank_move_attack_fire_rocket;
		self->monsterinfo.attack_finished = level.time + 3.0 + 2*random();
		self->pain_debounce_time = level.time + 5.0; // no pain for a while
		return;
	}

	VectorSubtract(self->enemy->s.origin, self->s.origin, vec);
	range = VectorLength(vec);

	r = random();

	if (range <= 125)
	{
		if (r < 0.4)
		{
			self->monsterinfo.currentmove = &tank_move_attack_chain;
		}
		else
		{
			self->monsterinfo.currentmove = &tank_move_attack_blast;
		}
	}
	else if (range <= 250)
	{
		if (r < 0.5)
		{
			self->monsterinfo.currentmove = &tank_move_attack_chain;
		}
		else
		{
			self->monsterinfo.currentmove = &tank_move_attack_blast;
		}
	}
	else
	{
		if (r < 0.33)
		{
			self->monsterinfo.currentmove = &tank_move_attack_chain;
		}
		else if (r < 0.66)
		{
			self->monsterinfo.currentmove = &tank_move_attack_pre_rocket;
			self->pain_debounce_time = level.time + 5.0;    /* no pain for a while */
		}
		else
		{
			self->monsterinfo.currentmove = &tank_move_attack_blast;
		}
	}
}

static void
tank_dead(edict_t *self)
{
	if (!self)
	{
		return;
	}

	VectorSet(self->mins, -16, -16, -16);
	VectorSet(self->maxs, 16, 16, -0);
	monster_sync_scale_mins_maxs(self);
	monster_dynamic_dead(self);
}

static mframe_t tank_frames_death1[] = {
	{ai_move, -7, NULL},
	{ai_move, -2, NULL},
	{ai_move, -2, NULL},
	{ai_move, 1, NULL},
	{ai_move, 3, NULL},
	{ai_move, 6, NULL},
	{ai_move, 1, NULL},
	{ai_move, 1, NULL},
	{ai_move, 2, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, -2, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, -3, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, -4, NULL},
	{ai_move, -6, NULL},
	{ai_move, -4, NULL},
	{ai_move, -5, NULL},
	{ai_move, -7, NULL},
	{ai_move, -15, tank_thud},
	{ai_move, -5, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL},
	{ai_move, 0, NULL}
};

static const mmove_t tank_move_death_static = {
	FRAME_death101,
	FRAME_death132,
	tank_frames_death1,
	tank_dead
};

void
tank_die(edict_t *self, edict_t *inflictor /* unused */,
		edict_t *attacker /* unused */, int damage,
		const vec3_t point /* unused */)
{
	if (!self)
	{
		return;
	}

	/* check for gib */
	if (self->health <= self->gib_health)
	{
		int n;

		gi.sound(self, CHAN_VOICE, gi.soundindex("misc/udeath.wav"), 1, ATTN_NORM, 0);

		for (n = 0; n < 1 /*4*/; n++)
		{
			ThrowGib(self, NULL, damage, GIB_ORGANIC);
		}

		for (n = 0; n < 4; n++)
		{
			ThrowGib(self, NULL, damage, GIB_METALLIC);
		}

		ThrowGib(self, "models/objects/gibs/chest/tris.md2",
				damage, GIB_ORGANIC);
		ThrowHead(self, NULL, damage, GIB_METALLIC);
		self->deadflag = DEAD_DEAD;
		return;
	}

	if (self->deadflag == DEAD_DEAD)
	{
		return;
	}

	/* regular death */
	gi.sound(self, CHAN_VOICE, sound_die, 1, ATTN_NORM, 0);
	self->deadflag = DEAD_DEAD;
	self->takedamage = DAMAGE_YES;

	self->monsterinfo.currentmove = &tank_move_death;
}

qboolean
tank_blocked(edict_t *self, float dist)
{
	if (!self)
	{
		return false;
	}

	if (blocked_checkplat(self, dist))
	{
		return true;
	}

	return false;
}

void
tank_stand_think(edict_t * self)
{
	if (!self)
	{
		return;
	}

	if (self->s.frame == tank_move_stand.lastframe)
	{
		self->s.frame = tank_move_stand.firstframe;
	}
	else
	{
		self->s.frame++;
	}

	self->nextthink = level.time + FRAMETIME;
}

static void
monster_tank_fix(edict_t *self)
{
	M_SetAnimGroupMMove(self, &tank_move_stand, &tank_move_stand_static, "stand", 0);
	M_SetAnimGroupMMove(self, &tank_move_start_walk, &tank_move_start_walk_static, "walk", 0);
	M_SetAnimGroupMMoveOffset(self, &tank_move_walk, &tank_move_walk_static, "walk", 0, 4);
	M_SetAnimGroupMMoveOffset(self, &tank_move_stop_walk, &tank_move_stop_walk_static, "walk", 0, 20);
	M_SetAnimGroupMMove(self, &tank_move_start_run, &tank_move_start_run_static, "walk", 0);
	M_SetAnimGroupMMoveOffset(self, &tank_move_run, &tank_move_run_static, "walk", 0, 4);
	M_SetAnimGroupMMoveOffset(self, &tank_move_stop_run, &tank_move_stop_run_static, "walk", 0, 20);
	M_SetAnimGroupMMove(self, &tank_move_pain1, &tank_move_pain1_static, "pain", 0);
	M_SetAnimGroupMMove(self, &tank_move_pain2, &tank_move_pain2_static, "pain", 1);
	M_SetAnimGroupMMove(self, &tank_move_pain3, &tank_move_pain3_static, "pain", 2);
	M_SetAnimGroupMMove(self, &tank_move_attack_blast, &tank_move_attack_blast_static, "attack", 0);
	M_SetAnimGroupMMoveOffset(self, &tank_move_reattack_blast, &tank_move_reattack_blast_static, "attack", 0, 10);
	M_SetAnimGroupMMoveOffset(self, &tank_move_attack_post_blast, &tank_move_attack_post_blast_static, "attack", 0, 16);
	M_SetAnimGroupMMove(self, &tank_move_attack_strike, &tank_move_attack_strike_static, "attack", 1);
	M_SetAnimGroupMMove(self, &tank_move_attack_pre_rocket, &tank_move_attack_pre_rocket_static, "attack", 2);
	M_SetAnimGroupMMoveOffset(self, &tank_move_attack_fire_rocket, &tank_move_attack_fire_rocket_static, "attack", 2, 21);
	M_SetAnimGroupMMoveOffset(self, &tank_move_attack_post_rocket, &tank_move_attack_post_rocket_static, "attack", 2, 30);
	M_SetAnimGroupMMove(self, &tank_move_attack_chain, &tank_move_attack_chain_static, "attack", 3);
	M_SetAnimGroupMMove(self, &tank_move_death, &tank_move_death_static, "death", 0);
}

/*
 * QUAKED monster_tank (1 .5 0) (-32 -32 -16) (32 32 72) Ambush Trigger_Spawn Sight
 */

/*
 * QUAKED monster_tankv (1 .5 0) (-32 -32 -16) (32 32 72) Ambush Trigger_Spawn Sight
 *
 * Tank model from vault.
 */

/*
 * QUAKED monster_tank_commander (1 .5 0) (-32 -32 -16) (32 32 72) Ambush Trigger_Spawn Sight
 */

/*QUAKED monster_tank_stand (1 .5 0) (-32 -32 0) (32 32 90)
 *
 * Just stands and cycles in one place until targeted, then teleports away.
 * N64 edition!
 */

void
SP_monster_tank(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (deathmatch->value)
	{
		G_FreeEdict(self);
		return;
	}

	if (!strcmp(self->classname, "monster_tankv"))
	{
		self->s.modelindex = gi.modelindex("models/vault/monsters/tank/tris.md2");
	}
	else
	{
		self->s.modelindex = gi.modelindex("models/monsters/tank/tris.md2");
	}

	monster_tank_fix(self);
	VectorSet(self->mins, -32, -32, -16);
	VectorSet(self->maxs, 32, 32, 72);
	self->movetype = MOVETYPE_STEP;
	self->solid = SOLID_BBOX;

	sound_pain = gi.soundindex("tank/tnkpain2.wav");
	sound_thud = gi.soundindex("tank/tnkdeth2.wav");
	sound_idle = gi.soundindex("tank/tnkidle1.wav");
	sound_die = gi.soundindex("tank/death.wav");
	sound_step = gi.soundindex("tank/step.wav");
	sound_windup = gi.soundindex("tank/tnkatck4.wav");
	sound_strike = gi.soundindex("tank/tnkatck5.wav");
	sound_sight = gi.soundindex("tank/sight1.wav");

	gi.soundindex("tank/tnkatck1.wav");
	gi.soundindex("tank/tnkatk2a.wav");
	gi.soundindex("tank/tnkatk2b.wav");
	gi.soundindex("tank/tnkatk2c.wav");
	gi.soundindex("tank/tnkatk2d.wav");
	gi.soundindex("tank/tnkatk2e.wav");
	gi.soundindex("tank/tnkatck3.wav");

	if (strcmp(self->classname, "monster_tank_commander") == 0)
	{
		self->health = 1000 * st.health_multiplier;
		self->gib_health = -225;
	}
	else
	{
		self->health = 750 * st.health_multiplier;
		self->gib_health = -200;
	}

	self->mass = 500;

	self->pain = tank_pain;
	self->die = tank_die;
	self->monsterinfo.stand = tank_stand;
	self->monsterinfo.walk = tank_walk;
	self->monsterinfo.run = tank_run;
	self->monsterinfo.dodge = NULL;
	self->monsterinfo.attack = tank_attack;
	self->monsterinfo.melee = NULL;
	self->monsterinfo.sight = tank_sight;
	self->monsterinfo.idle = tank_idle;
	self->monsterinfo.blocked = tank_blocked;

	gi.linkentity(self);

	self->monsterinfo.currentmove = &tank_move_stand;

	if (strcmp(self->classname, "monster_tank_stand") == 0)
	{
		self->monsterinfo.scale = MODEL_SCALE * 1.5f * ED_SpawnScale();
		self->use = Use_Boss3;
		self->think = tank_stand_think;
		self->nextthink = level.time + FRAMETIME;
	}
	else
	{
		self->monsterinfo.scale = MODEL_SCALE * ED_SpawnScale();
		walkmonster_start(self);
	}

	self->monsterinfo.aiflags |= AI_IGNORE_SHOTS;
	self->monsterinfo.blindfire = true;

	if (strcmp(self->classname, "monster_tank_commander") == 0)
	{
		self->s.skinnum = 2;
	}
}
