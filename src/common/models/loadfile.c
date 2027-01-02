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
 * The collision model. Slaps "boxes" through the world and checks if
 * they collide with the world model, entities or other boxes.
 *
 * =======================================================================
 */

#include "models.h"
#include <limits.h>

#define MAX_MOD_KNOWN MAX_MODELS

typedef struct
{
	char name[MAX_QPATH];
	int extradatasize;
	void *extradata;
	vec3_t mins, maxs;
} model_t;

static model_t mod_known[MAX_MOD_KNOWN];
/* Count elements to sort and search, should grow up to MAX_MOD_KNOWN */
static int model_used;
/* -1 element to next delete */
static int model_num;

static void
Mod_LoadSkinList_MD2(const char *mod_name, const void *buffer, int modfilelen,
	char **skins, int *numskins, char **frames, int *numframes)
{
	dmdl_t pinmodel;
	int i;

	if (modfilelen < sizeof(pinmodel))
	{
		Com_Printf("%s: %s has incorrect header size (%i should be " YQ2_COM_PRIdS ")\n",
				__func__, mod_name, modfilelen, sizeof(pinmodel));
		return;
	}

	Mod_LittleHeader((int *)buffer, sizeof(pinmodel) / sizeof(int),
		(int *)&pinmodel);

	if (pinmodel.version != ALIAS_VERSION)
	{
		Com_Printf("%s: %s has wrong version number (%i should be %i)\n",
				__func__, mod_name, pinmodel.version, ALIAS_VERSION);
	}

	if (pinmodel.ofs_end < 0 || pinmodel.ofs_end > modfilelen)
	{
		Com_Printf("%s: model %s file size(%d) too small, should be %d\n",
				__func__, mod_name, modfilelen, pinmodel.ofs_end);
	}

	if (pinmodel.num_skins < 0)
	{
		Com_Printf("%s: model %s file has incorrect skins count %d\n",
				__func__, mod_name, pinmodel.num_skins);
	}

	/* list of skins */
	*numskins = pinmodel.num_skins;
	*skins = malloc(pinmodel.num_skins * MAX_SKINNAME);
	if (!*skins)
	{
		YQ2_COM_CHECK_OOM(*skins, "malloc()", pinmodel.num_skins * MAX_SKINNAME)
		return;
	}

	memcpy(*skins, (char *)buffer + pinmodel.ofs_skins,
		pinmodel.num_skins * MAX_SKINNAME);

	/* list of frames */
	*numframes = pinmodel.num_frames;
	*frames = malloc(pinmodel.num_frames * 16);
	if (!*frames)
	{
		YQ2_COM_CHECK_OOM(*frames, "malloc()", pinmodel.num_frames * 16)
		return;
	}

	for (i = 0; i < pinmodel.num_frames; i++)
	{
		const daliasframe_t *pinframe;

		pinframe = (daliasframe_t *)((char *)buffer + pinmodel.ofs_frames + i * pinmodel.framesize);

		memcpy((*frames) + 16 * i, pinframe->name, 16);
	}
}

static void
Mod_LoadSkinList(const char *mod_name, const void *buffer, int modfilelen,
	char **skins, int *numskins, char **frames, int *numframes)
{
	switch (LittleLong(*(unsigned *)buffer))
	{
		case IDALIASHEADER:
			Mod_LoadSkinList_MD2(mod_name, buffer, modfilelen,
				skins, numskins, frames, numframes);
			break;
	}
}

/* Add md5 to full file name */
static void
Mod_LoadFileInsertMD5(char *newname, const char *oldname, int size)
{
	const char *filename;

	filename = COM_SkipPath(oldname);
	memset(newname, 0, size);
	memcpy(newname, oldname, strlen(oldname) - strlen(filename));
	Q_strlcat(newname, "md5/", size);
	Q_strlcat(newname, filename, size);
}

static int
Mod_LoadFileMD5Merge(const char *namewe, void **buffer)
{
	int fullsize, filesize_anim, filesize, filesize_skins;
	char *final_buffer = NULL, *skins_list = NULL;
	void *anim_buffer = NULL, *skins_buffer = NULL;
	qboolean md5path = false;
	char newname[256];

	/* search mesh file */
	Q_strlcpy(newname, namewe, sizeof(newname));
	Q_strlcat(newname, ".md5mesh", sizeof(newname));
	filesize = FS_LoadFile(newname, buffer);

	/* check overwrite file */
	if (filesize <= 0)
	{
		char md5modelname[256];

		Mod_LoadFileInsertMD5(md5modelname, newname, sizeof(md5modelname));

		filesize = FS_LoadFile(md5modelname, buffer);
		/* no replace file */
		if (filesize <= 0)
		{
			return filesize;
		}

		md5path = true;
		strcpy(newname, md5modelname);
	}

	/* search animation file, newname could have different path generate
	 * by Mod_LoadFileInsertMD5 */
	memcpy(newname + strlen(newname) - 4 /* mesh */, "anim", 5);
	filesize_anim = FS_LoadFile(newname, &anim_buffer);
	if (filesize_anim <= 0)
	{
		FS_FreeFile(*buffer);
		return -1;
	}

	/* search skins list */
	Q_strlcpy(newname, namewe, sizeof(newname));
	Q_strlcat(newname, ".md2", sizeof(newname));
	filesize_skins = FS_LoadFile(newname, &skins_buffer);
	if (filesize_skins > 0)
	{
		char *skins = NULL, *frames = NULL;
		int numskins = 0, numframes = 0, i;

		Mod_LoadSkinList(newname, skins_buffer, filesize_skins,
			&skins, &numskins, &frames, &numframes);
		FS_FreeFile(skins_buffer);

		/*
		 * 20 -> numSkins <num> | skin <num> "MAX_SKINNAME" + md5
		 * 25 -> numFramenames <num> | framename <num> 16 + md5
		 */
		skins_list = malloc((numskins + 1) * (MAX_SKINNAME + 20) +
			(numframes + 1) * (16 + 25));
		if (!skins_list)
		{
			YQ2_COM_CHECK_OOM(skins_list, "malloc()",
				(numskins + 1) * (MAX_SKINNAME + 20) + (numframes + 1) * (16 + 25))
			return 0;
		}

		sprintf(skins_list, "\nnumSkins %d\n", numskins);
		for(i = 0; i < numskins; i++)
		{
			const char *skinname = skins + MAX_SKINNAME * i;

			if (!md5path)
			{
				sprintf(skins_list + strlen(skins_list), "skin %d \"%s\"\n",
					i, skinname);
			}
			else
			{
				char md5skinname[256];

				Mod_LoadFileInsertMD5(md5skinname, skinname, sizeof(md5skinname));

				sprintf(skins_list + strlen(skins_list), "skin %d \"%s\"\n",
					i, md5skinname);
			}
		}

		sprintf(skins_list + strlen(skins_list), "\nnumFramenames %d\n", numframes);
		for(i = 0; i < numframes; i++)
		{
			const char *framename = frames + 16 * i;

			sprintf(skins_list + strlen(skins_list), "framename %d \"%s\"\n",
				i, framename);
		}

		/* clean up original buffer */
		if (skins)
		{
			free(skins);
		}

		if (frames)
		{
			free(frames);
		}
	}

	/* prepare final file */
	fullsize = filesize + filesize_anim + 1;
	if (skins_list)
	{
		fullsize += strlen(skins_list);
	}

	/* allocate new buffer, ERR_FATAL on alloc fail */
	final_buffer = Z_Malloc(fullsize);

	/* copy combined information */
	memcpy(final_buffer, *buffer, filesize);
	if (skins_list)
	{
		memcpy(final_buffer + filesize, skins_list, strlen(skins_list));
		filesize += strlen(skins_list);
		free(skins_list);
	}
	final_buffer[filesize] = 0;
	memcpy(final_buffer + filesize + 1, anim_buffer, filesize_anim);

	/* Remove old buffers */
	FS_FreeFile(anim_buffer);
	FS_FreeFile(*buffer);

	*buffer = final_buffer;
	return fullsize;
}
/* Models cache logic */
void
Mod_AliasesInit(void)
{
	memset(mod_known, 0, sizeof(*mod_known));
	model_num = 0;
	model_used = 0;
}

static void
Mod_AliasFree(model_t *mod)
{
	if (mod->extradata && mod->extradatasize)
	{
		Hunk_Free(mod->extradata);
	}

	memset(mod, 0, sizeof(model_t));
}

void
Mod_AliasesFreeAll(void)
{
	int i;

	for (i = 0; i < MAX_MOD_KNOWN; i++)
	{
		Mod_AliasFree(mod_known + i);
	}
	model_num = 0;
	model_used = 0;

	Com_DPrintf("%s: Model alias cache cleanuped\n", __func__);
}

static model_t *
Mod_FindModel(const char *name)
{
	int start, end;

	if (!name || !name[0])
	{
		return NULL;
	}

	start = 0;
	end = model_used - 1;

	while (start <= end)
	{
		int i, res;

		i = start + (end - start) / 2;

		res = Q_stricmp(mod_known[i].name, name);
		if (res == 0)
		{
			return &mod_known[i];
		}
		else if (res < 0)
		{
			start = i + 1;
		}
		else
		{
			end = i - 1;
		}
	}

	return NULL;
}

static int
ModelSort(const void *p1, const void *p2)
{
	const model_t *ent1, *ent2;

	ent1 = (model_t*)p1;
	ent2 = (model_t*)p2;
	return Q_stricmp(ent1->name, ent2->name);
}

static void
Mod_UpdateInternalState(model_t *mod)
{
	/* Update internal state by model data */
	if ((mod->extradatasize > 4) &&
		((*(unsigned *)mod->extradata) == IDALIASHEADER))
	{
		const dmdx_t *paliashdr = (dmdx_t *)mod->extradata;

		if (paliashdr->num_frames)
		{
			Mod_UpdateMinMaxByFrames(paliashdr, 0, paliashdr->num_frames,
				mod->mins, mod->maxs);
		}
	}
}

static const model_t *
Mod_StoreModel(const char *mod_name, int modfilelen, const void *buffer)
{
	model_t *mod;
	int i;

	mod = NULL;
	for (i = 0; i < MAX_MOD_KNOWN; i++)
	{
		if (!mod_known[i].extradatasize)
		{
			mod = &mod_known[i];
			model_used ++;
			break;
		}
	}

	if (!mod)
	{
		model_num = (model_num + 1) % MAX_MOD_KNOWN;
		mod = &mod_known[model_num];
		Com_DPrintf("%s: No free space. Clean up random for model: %s: %d Kb\n",
			__func__, mod_name, mod->extradatasize / 1024);
		/* free old stuff */
		Mod_AliasFree(mod);
	}

	mod->extradata = Mod_LoadModelFile(mod_name, buffer, modfilelen);
	if (!mod->extradata)
	{
		/* unrecognized format */
		return NULL;
	}

	mod->extradatasize = Hunk_End();

	Mod_UpdateInternalState(mod);

	Q_strlcpy(mod->name, mod_name, sizeof(mod->name));

	/* sort models */
	if (model_used > MAX_MOD_KNOWN)
	{
		model_used = MAX_MOD_KNOWN;
	}

	qsort(mod_known, model_used, sizeof(model_t), ModelSort);

	return Mod_FindModel(mod_name);
}

static int
Mod_LoadFileWithoutExtModel(const char *namewe, size_t tlen, void **buffer)
{
	char newname[256];
	int filesize;

	/* Check ReRelease / Doom 3 / Quake 4 model */
	filesize = Mod_LoadFileMD5Merge(namewe, buffer);
	if (filesize > 0)
	{
		Com_DPrintf("%s: %s loaded as md5 (Doom 3)\n",
			__func__, namewe);
		return filesize;
	}

	/* Check Star Trek: Elite Force model */
	Q_strlcpy(newname, namewe, sizeof(newname));
	Q_strlcpy(newname + tlen, ".mdr", sizeof(newname));
	filesize = FS_LoadFile(newname, buffer);
	if (filesize > 0)
	{
		Com_DPrintf("%s: %s loaded as mdr/md4 (Star Trek: Elite Force)\n",
			__func__, namewe);
		return filesize;
	}

	/* Check Anachronox model */
	Q_strlcpy(newname, namewe, sizeof(newname));
	Q_strlcpy(newname + tlen, ".ctc", sizeof(newname));
	filesize = FS_LoadFile(newname, buffer);
	if (filesize > 0)
	{
		Com_DPrintf("%s: %s loaded as ctc (Anachronox)\n",
			__func__, namewe);
		return filesize;
	}

	/* Check Quake 3 model */
	Q_strlcpy(newname, namewe, sizeof(newname));
	Q_strlcpy(newname + tlen, ".md3", sizeof(newname));
	filesize = FS_LoadFile(newname, buffer);
	if (filesize > 0)
	{
		Com_DPrintf("%s: %s loaded as md3 (Quake 3)\n",
			__func__, namewe);
		return filesize;
	}

	/* Check Heretic2 model */
	Q_strlcpy(newname, namewe, sizeof(newname));
	Q_strlcat(newname, ".fm", sizeof(newname));
	filesize = FS_LoadFile(newname, buffer);
	if (filesize > 0)
	{
		Com_DPrintf("%s: %s loaded as fm (Heretic 2)\n",
			__func__, namewe);
		return filesize;
	}

	/* Check SiN model def with include sbm/sam files */
	Q_strlcpy(newname + tlen, ".def", sizeof(newname));
	filesize = FS_LoadFile(newname, buffer);
	if (filesize > 0)
	{
		Com_DPrintf("%s: %s loaded as def/sbm/sam (SiN)\n",
			__func__, namewe);
		return filesize;
	}

	/* Check Anachronox model definition */
	Q_strlcpy(newname + tlen, ".mda", sizeof(newname));
	filesize = FS_LoadFile(newname, buffer);
	if (filesize > 0)
	{
		Com_DPrintf("%s: %s loaded as mda (Anachronox)\n",
			__func__, namewe);
		return filesize;
	}

	/* Check Quake 2 model */
	Q_strlcpy(newname + tlen, ".md2", sizeof(newname));
	filesize = FS_LoadFile(newname, buffer);
	if (filesize > 0)
	{
		Com_DPrintf("%s: %s loaded as md2 (Quake 2/Anachronox)\n",
			__func__, namewe);
		return filesize;
	}

	/* Check Kingpin model */
	Q_strlcpy(newname + tlen, ".mdx", sizeof(newname));
	filesize = FS_LoadFile(newname, buffer);
	if (filesize > 0)
	{
		Com_DPrintf("%s: %s loaded as mdx (Kingpin)\n",
			__func__, namewe);
		return filesize;
	}

	/* Check Daikatana model */
	Q_strlcpy(newname + tlen, ".dkm", sizeof(newname));
	filesize = FS_LoadFile(newname, buffer);
	if (filesize > 0)
	{
		Com_DPrintf("%s: %s loaded as dkm (Daikatana)\n",
			__func__, namewe);
		return filesize;
	}

	/* Check Quake model */
	Q_strlcpy(newname + tlen, ".mdl", sizeof(newname));
	filesize = FS_LoadFile(newname, buffer);
	if (filesize > 0)
	{
		Com_DPrintf("%s: %s loaded as mdl (Quake/Half-Life)\n",
			__func__, namewe);
		return filesize;
	}

	/* Check Wavefront model */
	Q_strlcpy(newname + tlen, ".obj", sizeof(newname));
	filesize = FS_LoadFile(newname, buffer);
	if (filesize > 0)
	{
		Com_DPrintf("%s: %s loaded as obj (Wavefront)\n",
			__func__, namewe);
		return filesize;
	}

	/* Check sprite instead model */
	Q_strlcpy(newname + tlen, ".sp2", sizeof(newname));
	filesize = FS_LoadFile(newname, buffer);
	if (filesize > 0)
	{
		Com_DPrintf("%s: %s loaded as sp2 (Quake 2)\n",
			__func__, namewe);
		return filesize;
	}

	return -1;
}

typedef struct
{
	char *old;
	char *new;
} replacement_t;

/* Replacement of ReRelease models */
static const replacement_t replacements[] = {
	{"models/monsters/soldierh/tris", "models/monsters/soldier/tris"},
	{"models/monsters/gladb/tris", "models/monsters/gladiatr/tris"},
	{"models/monsters/boss5/tris", "models/monsters/boss1/tris"},
	{"models/monsters/bitch2/tris", "models/monsters/bitch/tris"},
	{"models/vault/monsters/tank/tris", "models/monsters/tank/tris"},
	{"models/vault/monsters/mutant/tris", "models/monsters/mutant/tris"},
	{"models/vault/monsters/flyer/tris", "models/monsters/flyer/tris"},
	{"models/vault/monsters/float/tris", "models/monsters/float/tris"},
	{"models/objects/r_explode2/tris", "models/objects/r_explode/tris"},
	/* grapple -> flareg for classic */
	{"models/weapons/grapple/tris", "models/weapons/v_flareg/tris"},
	{"models/weapons/grapple/hook/tris", "models/weapons/g_flareg/tris"},
	/* flare -> flareg for classic */
	{"models/weapons/g_flare/tris", "models/weapons/g_flareg/tris"},
	{"models/weapons/v_flare/tris", "models/weapons/v_flareg/tris"},
	{"models/items/ammo/flares/tris", "models/items/ammo/grenades/medium/tris"},
	/* grenade */
	{"models/objects/grenade4/tris", "models/objects/grenade/tris"},
	{"models/objects/grenade3/tris", "models/objects/grenade2/tris"},
	/* beamer */
	{"models/weapons/v_beamer2/tris", "models/weapons/v_beamer/tris"},
	/* flashes */
	{"models/weapons/v_chain/flash/tris", "models/weapons/v_machn/flash/tris"},
	{"models/weapons/v_plaunch/flash/tris", "models/weapons/v_launch/flash/tris"},
	{"models/weapons/v_hyperb/flash/tris", "models/weapons/v_blast/flash/tris"},
	{"models/weapons/v_beamer2/flash/tris", "models/weapons/v_beamer/flash/tris"},
	{"models/weapons/v_shotx/flash/tris", "models/weapons/v_rocket/flash/tris"},
	{"models/weapons/v_disint/flash/tris", "models/weapons/v_dist/flash/tris"},
	/* DoD vs Daikatana */
	{"models/weapons/ammo/g_bolt", "models/e3/wa_bolt"},
	/* q2test */
	{"models/objects/gibs/chest/tris", "models/objects/gibs/bone2/tris"},
	{"models/objects/gibs/skull/tris", "models/objects/gibs/head/tris"},
	{"models/objects/gibs/head2/tris", "models/objects/gibs/head/tris"},
	{"models/objects/r_explode/tris", "sprites/s_explo3"},
	/* Oblivion */
	{"models/weapons/v_mine/tris", "models/weapons/v_handgr/tris"},
	{"models/objects/mine/tris", "models/items/ammo/grenades/medium/tris"},
};

static const model_t *
Mod_LoadAndStoreModel(const char *name)
{
	char namewe[256];
	const char* ext;
	int filesize;
	void *buffer;
	size_t len;

	if (!name || !name[0])
	{
		return NULL;
	}

	ext = COM_FileExtension(name);
	if (!ext[0])
	{
		/* file has no extension */
		return NULL;
	}

	/* Remove the extension */
	len = (ext - name) - 1;
	if ((len < 1) || (len > sizeof(namewe) - 1))
	{
		Com_DPrintf("%s: Bad filename %s\n", __func__, name);
		return NULL;
	}

	memcpy(namewe, name, len);
	namewe[len] = 0;

	if (!strcmp(ext, "bk") ||
		!strcmp(ext, "sp2") ||
		!strcmp(ext, "spr"))
	{
		filesize = FS_LoadFile(name, &buffer);
	}
	else if (!strcmp(ext, "png") || !strcmp(ext, "tga"))
	{
		int width, height, bitsPerPixel;
		byte *pic;

		Mod_LoadImageWithPalette(name, &pic, NULL, &width, &height, &bitsPerPixel);

		if (pic)
		{
			dsprite_t *sprout;

			free(pic);

			filesize = sizeof(dsprite_t);
			buffer = Z_Malloc(filesize);
			/* create replacement */
			sprout = (dsprite_t *)buffer;
			sprout->ident = LittleLong(IDSPRITEHEADER);
			sprout->version = LittleLong(SPRITE_VERSION);
			sprout->numframes = LittleLong(1);
			/* copy image info */
			Q_strlcpy(sprout->frames[0].name, name,
				sizeof(sprout->frames[0].name));
			sprout->frames[0].origin_x = LittleLong(width / 2);
			sprout->frames[0].origin_y = LittleLong(height / 2);
			sprout->frames[0].width = LittleLong(width);
			sprout->frames[0].height = LittleLong(height);
		}
		else
		{
			filesize = -1;
		}
	}
	else
	{
		filesize = Mod_LoadFileWithoutExtModel(namewe, len, &buffer);
		if (filesize <= 0)
		{
			int i;

			/* Replace to other one if load failed */
			for (i = 0; i < ARRLEN(replacements); i++)
			{
				if (!strcmp(namewe, replacements[i].old))
				{
					Com_DPrintf("%s: %s tring to replace %s to %s.\n",
						__func__, name, namewe, replacements[i].new);
					filesize = Mod_LoadFileWithoutExtModel(replacements[i].new,
						strlen(replacements[i].new), &buffer);
					break;
				}
			}
		}
	}

	if (filesize > 0)
	{
		const model_t *mod;

		/* save and convert */
		mod = Mod_StoreModel(name, filesize, buffer);
		if (buffer)
		{
			/* free old buffer */
			FS_FreeFile(buffer);
		}

		return mod;
	}

	return NULL;
}

void
Mod_GetModelFrameInfo(const char *name, int num, float *mins, float *maxs)
{
	const model_t *mod;

	mod = Mod_FindModel(name);
	if (!mod)
	{
		mod = Mod_LoadAndStoreModel(name);
	}

	if (mod &&
		(mod->extradatasize > 4) &&
		(((int *)mod->extradata)[0] == IDALIASHEADER))
	{
		const dmdx_t *paliashdr;

		paliashdr = (dmdx_t *)mod->extradata;

		if (mins && maxs && paliashdr->num_frames)
		{
			Mod_UpdateMinMaxByFrames(paliashdr, num, num + 1, mins, maxs);
		}
	}
}

byte *
Mod_LoadEmbededLMP(const char *mod_name, int *width, int *height, int *bitsPerPixel)
{
	char mainname[MAX_QPATH], texture_index[MAX_QPATH];
	size_t len, ext_len = 4;
	const char *mainfile;
	byte *pic;

	mainfile = strstr(mod_name, ".bsp#");

	/* Container is not BSP */
	if (!mainfile)
	{
		mainfile = strstr(mod_name, ".spr#");
	}

	/* Container is not SPR */
	if (!mainfile)
	{
		mainfile = strstr(mod_name, ".mdl#");
	}

	/* Container is not MDL */
	if (!mainfile)
	{
		mainfile = strstr(mod_name, ".md2#");
	}

	/* Container is not MD2 */
	if (!mainfile)
	{
		mainfile = strstr(mod_name, ".bk#");
		ext_len = 3;
	}

	/* Unknow container */
	if (!mainfile)
	{
		return NULL;
	}

	/* get bsp file path */
	len = Q_min(mainfile - mod_name + ext_len, sizeof(mainname) - 1);
	memcpy(mainname, mod_name, len);
	mainname[len] = 0;

	/* get texture id */
	Q_strlcpy(texture_index, mod_name + len + 1, sizeof(texture_index));
	/* remove ext */
	texture_index[strlen(texture_index) - ext_len] = 0;

	if ((!strcmp(mainname + strlen(mainname) - ext_len, ".mdl")) ||
		(!strcmp(mainname + strlen(mainname) - ext_len, ".md2")))
	{
		/* Could have some embded image in cached object */
		const model_t *mod;

		mod = Mod_FindModel(mainname);
		if (!mod)
		{
			mod = Mod_LoadAndStoreModel(mainname);
		}

		if (!mod)
		{
			return NULL;
		}

		pic = Mod_LoadEmbdedImage(mainname, strtol(texture_index, (char **)NULL, 10),
			mod->extradata, mod->extradatasize, width, height, bitsPerPixel);
	}
	else
	{
		int filelen;
		byte *raw;

		/* load the file */
		filelen = FS_LoadFile(mainname, (void **)&raw);

		if (!raw || filelen <= 0)
		{
			/* no such file */
			return NULL;
		}

		pic = Mod_LoadEmbdedImage(mainname, strtol(texture_index, (char **)NULL, 10),
			raw, filelen, width, height, bitsPerPixel);

		FS_FreeFile(raw);
	}

	return pic;
}

const dmdxframegroup_t *
Mod_GetModelInfo(const char *name, int *num, float *mins, float *maxs)
{
	const model_t *mod;

	mod = Mod_FindModel(name);
	if (!mod)
	{
		mod = Mod_LoadAndStoreModel(name);
	}

	if (mod &&
		(mod->extradatasize > 4) &&
		(((int *)mod->extradata)[0] == IDALIASHEADER))
	{
		dmdx_t *paliashdr;

		paliashdr = (dmdx_t *)mod->extradata;

		if (mins && maxs)
		{
			VectorCopy(mod->maxs, maxs);
			VectorCopy(mod->mins, mins);
		}

		if (num)
		{
			*num = paliashdr->num_animgroup;
		}

		return (dmdxframegroup_t *)((char *)paliashdr + paliashdr->ofs_animgroup);
	}

	if (num)
	{
		*num = 0;
	}

	return NULL;
}

/* Alias model is not used any more */
void
Mod_FreeFile(const char *path)
{
	model_t *mod;

	mod = Mod_FindModel(path);
	if (mod)
	{
		Mod_AliasFree(mod);

		/* Resort model list */
		qsort(mod_known, model_used, sizeof(model_t), ModelSort);
	}
}

/*
=================
Mod_LoadFile
=================
*/
int
Mod_LoadFile(const char *name, void **buffer)
{
	char newname[256];
	char namewe[256];
	const char* ext;
	size_t len;

	if (!buffer)
	{
		return -1;
	}

	*buffer = NULL;

	if (!name)
	{
		return -1;
	}

	ext = COM_FileExtension(name);
	if (!ext[0])
	{
		/* file has no extension */
		return -1;
	}

	if (!strcmp(ext, "fm") ||
		!strcmp(ext, "ctc") ||
		!strcmp(ext, "def") ||
		!strcmp(ext, "dkm") ||
		!strcmp(ext, "mda") ||
		!strcmp(ext, "md2") ||
		!strcmp(ext, "md3") ||
		!strcmp(ext, "mdr") ||
		!strcmp(ext, "md5mesh") ||
		!strcmp(ext, "mdx") ||
		!strcmp(ext, "mdl") ||
		!strcmp(ext, "obj") ||
		/* sprites */
		!strcmp(ext, "bk") ||
		!strcmp(ext, "sp2") ||
		!strcmp(ext, "spr") ||
		!strcmp(ext, "png") ||
		!strcmp(ext, "tga"))
	{
		const model_t *mod;

		mod = Mod_FindModel(name);
		if (!mod)
		{
			mod = Mod_LoadAndStoreModel(name);
		}

		if (mod)
		{
			*buffer = Z_Malloc(mod->extradatasize);
			memcpy(*buffer, mod->extradata, mod->extradatasize);
			return mod->extradatasize;
		}
	}

	/* Remove the extension */
	len = (ext - name) - 1;
	if ((len < 1) || (len > sizeof(namewe) - 1))
	{
		Com_DPrintf("%s: Bad filename %s\n", __func__, name);
		return -1;
	}

	memcpy(namewe, name, len);
	namewe[len] = 0;

	if (!strcmp(ext, "bsp"))
	{
		int filesize, version;

		Q_strlcpy(newname, namewe, sizeof(newname));
		Q_strlcat(newname, ".", sizeof(newname));
		Q_strlcat(newname, ext, sizeof(newname));

		filesize = CM_LoadFile(newname, buffer);
		if (filesize > 0)
		{
			return filesize;
		}

		filesize = FS_LoadFile(newname, buffer);
		if (filesize <= 0)
		{
			return filesize;
		}

		if (filesize < sizeof(int))
		{
			return filesize;
		}
		version = LittleLong(*(int *)*buffer);
		if ((version != BSPQ1VERSION) && (version != BSPHL1VERSION))
		{
			return filesize;
		}
		{
			maptype_t maptype = map_quake1;
			size_t converted_size;
			byte *converted;

			converted = Mod_Load2QBSP(newname, *buffer, filesize,
				&converted_size, &maptype, false);
			FS_FreeFile(*buffer);
			*buffer = NULL;
			if (!converted)
			{
				return -1;
			}
			if (converted_size > INT_MAX)
			{
				free(converted);
				Com_Error(ERR_DROP, "%s: converted map %s is too large",
					__func__, newname);
				return -1;
			}

			*buffer = Z_Malloc(converted_size);
			memcpy(*buffer, converted, converted_size);
			free(converted);
			return (int)converted_size;
		}
	}

	Q_strlcpy(newname, namewe, sizeof(newname));
	Q_strlcat(newname, ".", sizeof(newname));
	Q_strlcat(newname, ext, sizeof(newname));

	return FS_LoadFile(newname, buffer);
}
