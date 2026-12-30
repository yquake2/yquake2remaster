/*
 * Copyright (C) 1997-2001 Id Software, Inc.
 * Copyright (C) 2001 Steve Yeager
 * Copyright (C) 2001-2004 Pat AfterMoon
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
 * --------------------------------------------------------------
 * The ACE Bot is a product of Steve Yeager, and is available from
 * the ACE Bot homepage, at http://www.axionfx.com/ace.
 *
 * This program is a modification of the ACE Bot, and is therefore
 * in NO WAY supported by Steve Yeager.
 */

//	declaration of botedict for the game
//----------------------------------------------------------
typedef struct astarpath_s
{
	int numNodes;
	int *nodes;
	int capacity;
	int originNode;
	int goalNode;
} astarpath_t;

typedef struct
{
	qboolean jumpadReached;
	qboolean TeleportReached;

	float inventoryWeights[MAX_ITEMS];
	float playersWeights[MAX_EDICTS];
} ai_status_t;

typedef struct
{
	char *netname;
	int skillLevel;         // Affects AIM and fire rate
	int moveTypesMask;      // bot can perform these moves, to check against required moves for a given path

	float inventoryWeights[MAX_ITEMS];

	//class based functions
	void (*UpdateStatus)(edict_t *ent);
	void (*RunFrame)(edict_t *ent);
	void (*bloquedTimeout)(edict_t *ent);
	void (*deadFrame)(edict_t *ent);
} ai_pers_t;

typedef struct
{
	ai_pers_t pers;          /* persistant definition (class?) */
	ai_status_t status;      /* player (bot, NPC) status for AI frame */

	qboolean is_bot;         /* used for fakeclient classname determination */
	qboolean autopilot;
	edict_t *autopilot_exit;
	edict_t *autopilot_button;   /* to be pressed next, if any */
	edict_t *autopilot_mover;    /* lift or door operated by the button */
	qboolean autopilot_ride;     /* the mover carries the player to the exit */
	qboolean autopilot_arrived;  /* goal node reached, walking off the graph */
	usercmd_t autopilot_cmd;
	short autopilot_input_angles[3];
	int autopilot_frame;
	float autopilot_yaw_speed;
	float autopilot_start_time;
	float autopilot_progress_time;
	vec3_t autopilot_progress_origin;
	char autopilot_destination[MAX_QPATH];

	/* NPC state */
	int state;              /* Bot State (WANDER, MOVE, etc) */
	float state_combat_timeout;

	/* movement */
	vec3_t move_vector;
	float next_move_time;
	float wander_timeout;
	float bloqued_timeout;
	float changeweapon_timeout;

	/* nodes */
	int current_node;
	int goal_node;
	int next_node;
	int node_timeout;

	int tries;

	struct astarpath_s path; /* jabot092 */

	int nearest_node_tries; /*for increasing radius of search with each try */

} ai_handle_t;

/* ai_main.c */
void AI_Init(void);
void AI_ShutdownNavigation(void);
void AI_NewMap(void);
void G_FreeAI( edict_t *ent );
void G_SpawnAI( edict_t *ent );
void AI_AutopilotCommand(edict_t *ent, const char *action, const char *destination);
void AI_AutopilotMove(edict_t *ent, usercmd_t *cmd);
void AI_AutopilotMapExit(void);
void AI_AutopilotMapSpawn(const char *mapname);
void AI_AutopilotClientBegin(edict_t *ent);

/* ai_items.c */
void AI_EnemyAdded(edict_t *ent);
void AI_EnemyRemoved(const edict_t *ent);

/* bot_spawn.c */
void BOT_SpawnBot(char *team, const char *name, const char *skin, char *userinfo);
void BOT_RemoveBot(const char *name);
void BOT_Respawn(edict_t *self);

/* ai_tools.c */
void AITools_Frame(void);
void AITools_DropNodes(edict_t *ent);

/* ai_dropnodes.c */
void AI_MonsterDropNodes(edict_t *self);
void AITools_SaveNodes(void);
void AITools_InitEditnodes(void);
void AITools_InitMakenodes(void);
