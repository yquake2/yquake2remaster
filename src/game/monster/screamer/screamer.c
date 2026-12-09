/*
Copyright (C) 1997-2001 Id Software, Inc.

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

*/

#include "../../header/local.h"
#include "screamer.h"

/*
 * QUAKED monster_screamer (1 .5 0) (-14 -14 -24) (14 14 38) Ambush Trigger_Spawn Sight
*/
void
SP_monster_screamer(edict_t *self)
{
	self->health = 180 * st.health_multiplier;

	self->movetype = MOVETYPE_STEP;
	self->solid = SOLID_BBOX;

	monster_dynamic_setinfo(self);

	self->monsterinfo.scale = MODEL_SCALE * ED_SpawnScale();
	gi.linkentity(self);

	walkmonster_start(self);
}
