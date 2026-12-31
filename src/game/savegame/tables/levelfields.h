/*
 * Copyright (C) 1997-2001 Id Software, Inc.
 * Copyright (C) 2011 Knightmare
 * Copyright (C) 2011 Yamagi Burmeister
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
 * Fields inside a level to be saved.
 *
 * =======================================================================
 */

{"changemap", LLOFS(changemap), F_LSTRING},
{"changelevel_flags", LLOFS(changelevel_flags), F_INT},
{"poi_stage", LLOFS(poi_stage), F_INT},
{"hub_map", LLOFS(hub_map), F_INT},
{"instantitems", LLOFS(instantitems), F_INT},
{"no_grapple", LLOFS(no_grapple), F_INT},
{"loop_count", LLOFS(loop_count), F_INT},
{"disguise_violator", LLOFS(disguise_violator), F_EDICT},
{"health_bar_entities0", LLOFS(health_bar_entities[0]), F_EDICT},
{"health_bar_entities1", LLOFS(health_bar_entities[1]), F_EDICT},
{"sight_client", LLOFS(sight_client), F_EDICT},
{"sight_entity", LLOFS(sight_entity), F_EDICT},
{"sound2_entity", LLOFS(sound2_entity), F_EDICT},
{"sound_entity", LLOFS(sound_entity), F_EDICT},
{"shadow_light_count", LLOFS(shadow_light_count), F_INT},
