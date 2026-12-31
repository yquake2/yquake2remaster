/*
 * Copyright (C) 1997-2001 Id Software, Inc.
 * Copyright (C) 2018-2019 Krzysztof Kondrak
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
 * Model loading and caching. Includes the .bsp file format
 *
 * =======================================================================
 */

#include <limits.h>

#include "header/local.h"

static model_t *models_known;
static int mod_numknown = 0;
static int mod_max = 0;
static int mod_loaded = 0;
static int models_known_max = 0;
int registration_sequence;

//===============================================================================

static void
Mod_Reallocate (void)
{
	if ((models_known_max >= (mod_max * 4)) && (models_known != NULL))
	{
		return;
	}

	if (models_known)
	{
		// Always up if already allocated
		models_known_max *= 2;
		// free up
		Mod_FreeAll();
		Mod_FreeModelsKnown();
	}

	if (models_known_max < (mod_max * 4))
	{
		// double is not enough?
		models_known_max = ROUNDUP(mod_max * 4, 16);
	}

	Com_Printf("Reallocate space for %d models.\n", models_known_max);

	models_known = calloc(models_known_max, sizeof(model_t));
}

void
Mod_Init(void)
{
	mod_max = 0;
	Mod_VisInit();

	mod_numknown = 0;
	mod_loaded = 0;

	models_known_max = MAX_MOD_KNOWN;
	models_known = NULL;

	Mod_Reallocate ();
}

static void
Mod_LoadQFaces(model_t *loadmodel, const byte *mod_base, const lump_t *l,
	const bspx_header_t *bspx_header)
{
	int i, count, surfnum, lminfosize;
	const dlminfo_t *lminfos;
	msurface_t *out;
	dqface_t *in;

	in = (void *)(mod_base + l->fileofs);

	if (l->filelen % sizeof(*in))
	{
		Com_Error(ERR_DROP, "%s: funny lump size in %s",
				__func__, loadmodel->name);
		return;
	}

	count = l->filelen / sizeof(*in);
	out = Hunk_Alloc((count + EXTRA_LUMP_FACES) * sizeof(*out));

	loadmodel->surfaces = out;
	loadmodel->numsurfaces = count;

	lminfos = Mod_LoadBSPXFindLump(bspx_header, "DECOUPLED_LM", &lminfosize, mod_base);
	if ((lminfos != NULL) &&
		(lminfosize / sizeof(dlminfo_t) != loadmodel->numsurfaces))
	{
		Com_Printf("%s: [%s] decoupled_lm size " YQ2_COM_PRIdS " does not match surface count %d\n",
			__func__, loadmodel->name, lminfosize / sizeof(dlminfo_t), loadmodel->numsurfaces);
		lminfos = NULL;
	}

	for (surfnum = 0; surfnum < count; surfnum++, in++, out++)
	{
		unsigned int planenum;
		int	ti, side, lightofs;

		out->firstedge = in->firstedge;
		out->numedges = in->numedges;

		if (out->numedges < 3)
		{
			Com_Error(ERR_DROP, "%s: Surface with %d edges",
					__func__, out->numedges);
			return;
		}

		out->flags = 0;
		out->polys = NULL;

		planenum = in->planenum;
		side = in->side;

		if (side)
		{
			out->flags |= SURF_PLANEBACK;
		}

		if (planenum >= loadmodel->numplanes)
		{
			Com_Error(ERR_DROP, "%s: Incorrect %d planenum.",
					__func__, planenum);
			return;
		}

		out->plane = loadmodel->planes + planenum;

		ti = in->texinfo;

		if ((ti < 0) || (ti >= loadmodel->numtexinfo))
		{
			Com_Error(ERR_DROP, "%s: bad texinfo number",
					__func__);
			return;
		}

		out->texinfo = loadmodel->texinfo + ti;

		lightofs = Mod_LoadBSPXDecoupledLM(lminfos, surfnum, out);
		if (lightofs < 0) {
			memcpy(out->lmvecs, out->texinfo->vecs, sizeof(out->lmvecs));
			out->lmshift = DEFAULT_LMSHIFT;
			out->lmvlen[0] = 1.0f;
			out->lmvlen[1] = 1.0f;

			Mod_CalcSurfaceExtents(loadmodel->surfedges, loadmodel->numsurfedges,
				loadmodel->vertexes, loadmodel->edges, out);

			lightofs = in->lightofs;
		}

		Mod_LoadSetSurfaceLighting(loadmodel->lightdata, loadmodel->numlightdata,
			out, in->styles, lightofs);

		/* set the drawing flags */
		if (out->texinfo->flags & SURF_WARP)
		{
			out->flags |= SURF_DRAWTURB;

			for (i = 0; i < 2; i++)
			{
				out->extents[i] = 16384;
				out->texturemins[i] = -8192;
			}

			R_SubdivideSurface(loadmodel->surfedges, loadmodel->vertexes,
				loadmodel->edges, out); /* cut up polygon for warps */
		}

		if (r_fixsurfsky->value)
		{
			if (out->texinfo->flags & SURF_SKY)
			{
				out->flags |= SURF_DRAWSKY;
			}
		}

		LM_CreateLightmapsPoligon(loadmodel, out);
	}
}

static qboolean
Vk_CanUseDeferredQ3(const byte *buffer, int length)
{
	const dheader_t *header = (const dheader_t *)buffer;
	const bspx_header_t *bspx;
	const byte *data;
	bspx_q3patch_header_t patches;
	size_t cells;
	int size, i, facecount, texcount;

	if (length < sizeof(*header) || LittleLong(header->ident) != QBSPHEADER)
	{
		Com_Error(ERR_DROP, "%s: invalid converted Q3 map", __func__);
		return false;
	}
	bspx = Mod_LoadBSPX(length, buffer);
	data = Mod_LoadBSPXFindLump(bspx, BSPX_Q3PATCH_NAME, &size, buffer);
	if (!data)
	{
		return true;
	}
	facecount = header->lumps[LUMP_FACES].filelen / sizeof(dqface_t);
	texcount = header->lumps[LUMP_TEXINFO].filelen / sizeof(xtexinfo_t);
	if (!Mod_ValidateBSPXQ3Patches(data, size, facecount, &cells))
	{
		Com_Error(ERR_DROP, "%s: invalid deferred Q3 patch data", __func__);
		return false;
	}
	memcpy(&patches, data, sizeof(patches));
	for (i = 0; i < LittleLong(patches.numpatches); i++)
	{
		bspx_q3patch_t record;
		dqface_t face;
		xtexinfo_t texinfo;
		int tex;

		memcpy(&record, data + sizeof(patches) + i * sizeof(record), sizeof(record));
		memcpy(&face, buffer + header->lumps[LUMP_FACES].fileofs +
			(size_t)LittleLong(record.firstface) * sizeof(face), sizeof(face));
		tex = LittleLong(face.texinfo);
		if (tex < 0 || tex >= texcount)
		{
			Com_Error(ERR_DROP, "%s: invalid Q3 patch texture", __func__);
			return false;
		}
		memcpy(&texinfo, buffer + header->lumps[LUMP_TEXINFO].fileofs +
			(size_t)tex * sizeof(texinfo), sizeof(texinfo));
		if (LittleLong(texinfo.flags) & (SURF_SKY | SURF_TRANSPARENT | SURF_WARP))
		{
			return false;
		}
	}
	return true;
}

typedef struct
{
	int x, y, texture;
	qboolean allocated;
} q3lightmap_t;

static void
Vk_LoadQ3Patches(model_t *mod, const byte *data, size_t numcells, size_t numlightmaps)
{
	bspx_q3patch_header_t header;
	mq3patch_t *patches = Hunk_Alloc(numcells * sizeof(*patches));
	q3lightmap_t *lightmaps = Hunk_Alloc(numlightmaps * sizeof(*lightmaps));
	size_t next = 0;
	int i;

	memset(lightmaps, 0, numlightmaps * sizeof(*lightmaps));
	memcpy(&header, data, sizeof(header));
	for (i = 0; i < LittleLong(header.numpatches); i++)
	{
		bspx_q3patch_t record;
		int width, height, firstface, faces_per_cell, x, y;
		int lm_x, lm_y, lm_texture, lightmap;
		size_t lm_index;
		const byte *controls;
		msurface_t *first;

		memcpy(&record, data + sizeof(header) + i * sizeof(record), sizeof(record));
		width = LittleLong(record.surface.patch_width);
		height = LittleLong(record.surface.patch_height);
		firstface = LittleLong(record.firstface);
		faces_per_cell = LittleLong(header.flags) == BSPX_Q3PATCH_DEFERRED ? 1 : 32;
		first = &mod->surfaces[firstface];
		controls = data + LittleLong(record.control_offset);
		lightmap = LittleLong(record.surface.lightmapnum);

		if (first->texinfo->flags & (SURF_SKY | SURF_TRANSPARENT | SURF_WARP))
		{
			continue;
		}
		lm_index = lightmap < 0 ? 0 : (size_t)lightmap + 1;
		if (lm_index >= numlightmaps)
		{
			Com_Error(ERR_DROP, "%s: invalid Q3 lightmap %d", __func__, lightmap);
			return;
		}
		if (!lightmaps[lm_index].allocated)
		{
			LM_CreateQ3PatchLightmap(mod, first, lightmap, &lightmaps[lm_index].x,
				&lightmaps[lm_index].y, &lightmaps[lm_index].texture);
			lightmaps[lm_index].allocated = true;
		}
		lm_x = lightmaps[lm_index].x;
		lm_y = lightmaps[lm_index].y;
		lm_texture = lightmaps[lm_index].texture;

		for (y = 0; y < (height - 1) / 2; y++)
		{
			for (x = 0; x < (width - 1) / 2; x++)
			{
				int cell = y * ((width - 1) / 2) + x;
				msurface_t *surface = &mod->surfaces[firstface + cell * faces_per_cell];
				mq3patch_t *patch = &patches[next++];
				int cx, cy, k;

				for (cy = 0; cy < 3; cy++)
				{
					for (cx = 0; cx < 3; cx++)
					{
						q3drawvert_t source;
						mvtx_t *dest = &patch->control[cy * 3 + cx];
						size_t index = (size_t)(y * 2 + cy) * width + x * 2 + cx;

						memcpy(&source, controls + index * sizeof(source), sizeof(source));
						for (k = 0; k < 3; k++)
						{
							dest->pos[k] = LittleFloat(source.xyz[k]);
							dest->normal[k] = LittleFloat(source.normal[k]);
						}
						for (k = 0; k < 2; k++)
						{
							dest->texCoord[k] = LittleFloat(source.st[k]);
							dest->lmTexCoord[k] = lightmap < 0 ?
								((k ? lm_y : lm_x) + 0.5f) / BLOCK_WIDTH :
								((k ? lm_y : lm_x) + LittleFloat(source.lightmap[k]) * 128.0f) / BLOCK_WIDTH;
						}
						dest->lightFlags = 0;
					}
				}
				surface->q3patch = patch;
				vk_has_q3_patches = true;
				surface->lightmaptexturenum = lm_texture;
				for (k = 1; k < faces_per_cell; k++)
				{
					mod->surfaces[firstface + cell * faces_per_cell + k].q3patch_skip = true;
				}
			}
		}
	}
}

static void
Mod_LoadBrushModel(model_t *mod, const void *buffer, int modfilelen)
{
	const bspx_header_t *bspx_header;
	dheader_t *header;
	byte *mod_base;
	const byte *q3patch_data = NULL;
	size_t q3cells = 0, q3lightmaps = 0, extra_hunk = 0;
	int q3patch_size = 0;

	if (mod != models_known)
	{
		Com_Error(ERR_DROP, "%s: Loaded a brush model after the world", __func__);
		return;
	}

	mod_base = (byte *)buffer;
	header = (dheader_t *)mod_base;
	vk_has_q3_patches = false;

	if (vk_q3_patches->value && vk_device.features.tessellationShader &&
		LittleLong(1) == 1)
	{
		const bspx_header_t *bspx = Mod_LoadBSPX(modfilelen, mod_base);
		q3patch_data = Mod_LoadBSPXFindLump(bspx, BSPX_Q3PATCH_NAME,
			&q3patch_size, mod_base);
		if (q3patch_data &&
			!Mod_ValidateBSPXQ3Patches(q3patch_data, q3patch_size,
				LittleLong(header->lumps[LUMP_FACES].filelen) / sizeof(dqface_t), &q3cells))
		{
			Com_Error(ERR_DROP, "%s: invalid Q3 patch data in %s", __func__, mod->name);
			return;
		}
		if (q3cells > (size_t)INT_MAX / sizeof(mq3patch_t))
		{
			Com_Error(ERR_DROP, "%s: Q3 patch data is too large in %s", __func__, mod->name);
			return;
		}
		if (q3cells)
		{
			int lightbytes = LittleLong(header->lumps[LUMP_LIGHTING].filelen);
			if (lightbytes < 0)
			{
				Com_Error(ERR_DROP, "%s: invalid Q3 lightmap data in %s", __func__, mod->name);
				return;
			}
			q3lightmaps = (size_t)lightbytes / (128 * 128 * 3) + 1;
			extra_hunk = q3cells * sizeof(mq3patch_t);
			if (q3lightmaps > ((size_t)INT_MAX - extra_hunk) / sizeof(q3lightmap_t))
			{
				Com_Error(ERR_DROP, "%s: Q3 lightmap data is too large in %s", __func__, mod->name);
				return;
			}
			extra_hunk += q3lightmaps * sizeof(q3lightmap_t);
		}
	}

	/* load into heap */
	bspx_header = Mod_LoadSectionsBeforeFacesExtra(mod_base, modfilelen, mod,
		(findimage_t)Vk_FindImage, r_notexture, extra_hunk);

	LM_BeginBuildingLightmaps(mod);
	Mod_LoadQFaces(mod, mod_base, &header->lumps[LUMP_FACES], bspx_header);
	Mod_LoadBSPXFaceNormals(mod, bspx_header, mod_base);
	if (q3patch_data && q3cells)
	{
		Vk_LoadQ3Patches(mod, q3patch_data, q3cells, q3lightmaps);
	}
	LM_EndBuildingLightmaps();

	Mod_LoadSectionsAfterFaces(mod_base, mod);
	if (vk_has_q3_patches && mod->numsubmodels == 0)
	{
		Com_Error(ERR_DROP, "%s: Q3 patch map has no world model", __func__);
	}
}

/*
 * Loads in a model for the given name
 */
static model_t *
Mod_ForName(const char *name, model_t *parent_model, qboolean crash)
{
	char filename[256] = {0}, *tag;
	int i, modfilelen;
	model_t *mod;
	void *buf;

	if (!name[0])
	{
		Com_Error(ERR_DROP, "%s: NULL name", __func__);
		return NULL;
	}

	/* inline models are grabbed only from worldmodel */
	if (name[0] == '*' && parent_model)
	{
		i = (int)strtol(name + 1, (char **)NULL, 10);

		if (i < 1 || i >= parent_model->numsubmodels)
		{
			Com_Error(ERR_DROP, "%s: bad inline model number",
					__func__);
			return NULL;
		}

		return &parent_model->submodels[i];
	}

	/* search the currently loaded models */
	for (i = 0, mod = models_known; i < mod_numknown; i++, mod++)
	{
		if (!mod->name[0])
		{
			continue;
		}

		if (!strcmp(mod->name, name))
		{
			return mod;
		}
	}

	/* find a free model slot spot */
	for (i = 0, mod = models_known; i < mod_numknown; i++, mod++)
	{
		if (!mod->name[0])
		{
			break; /* free spot */
		}
	}

	if (i == mod_numknown)
	{
		if (mod_numknown == models_known_max)
		{
			Com_Error(ERR_DROP, "%s: mod_numknown == models_known_max",
				__func__);
			return NULL;
		}

		mod_numknown++;
	}

	Q_strlcpy(mod->name, name, sizeof(mod->name));

	/* Anachronox has tags in model path*/
	Q_strlcpy(filename, name, sizeof(filename));
	tag = strstr(filename, ".mda!");
	if (tag)
	{
		tag += 4; /* strlen(.mda) */
		*tag = 0;
		tag ++;
	}

	/* load the file */
	modfilelen = -1;
	buf = NULL;
	if (mod == models_known && vk_q3_patches->value && vk_device.features.tessellationShader &&
		LittleLong(1) == 1 && strlen(filename) > 4 &&
		!Q_stricmp(filename + strlen(filename) - 4, ".bsp"))
	{
		modfilelen = ri.CM_LoadFileDeferred(filename, &buf);
		if (modfilelen > 0 && !Vk_CanUseDeferredQ3(buf, modfilelen))
		{
			ri.FS_FreeFile(buf);
			buf = NULL;
			modfilelen = -1;
		}
	}
	if (modfilelen < 0)
	{
		modfilelen = ri.Mod_LoadFile(filename, &buf);
	}

	if (!buf)
	{
		if (crash)
		{
			Com_Error(ERR_DROP, "%s: %s not found",
					__func__, mod->name);
			return NULL;
		}

		if (r_validation->value > 0)
		{
			Com_Printf("%s: Can't load %s\n", __func__, mod->name);
		}

		memset(mod->name, 0, sizeof(mod->name));
		return NULL;
	}

	/* update count of loaded models */
	mod_loaded ++;
	if (r_validation->value > 0)
	{
		Com_Printf("%s: Load %s[%d]\n", __func__, mod->name, mod_loaded);
	}

	/* call the apropriate loader */
	switch (LittleLong(*(unsigned *)buf))
	{
		case IDALIASHEADER:
			/* fall through */
		case IDSPRITEHEADER:
			{
				mod->extradata = Mod_LoadModel(mod->name, buf, modfilelen,
					mod->mins, mod->maxs,
					(struct image_s ***)&mod->skins, &mod->numskins,
					(findimage_t)Vk_FindImage, &(mod->type));
				if (!mod->extradata)
				{
					Com_Error(ERR_DROP, "%s: Failed to load %s",
						__func__, mod->name);
					return NULL;
				}
			};
			break;

		/* should have only preloaded formats for maps */
		case QBSPHEADER:
			Mod_LoadBrushModel(mod, buf, modfilelen);
			break;

		default:
			Com_Error(ERR_DROP, "%s: unknown fileid for %s",
					__func__, mod->name);
			return NULL;
	}

	mod->radius = Mod_RadiusFromBounds(mod->mins, mod->maxs);
	if (mod->extradata)
	{
		mod->extradatasize = Hunk_End();
	}
	else
	{
		mod->extradatasize = 0;
	}

	ri.FS_FreeFile(buf);

	return mod;
}

static void
Mod_Free(model_t *mod)
{
	if (!mod->extradata)
	{
		/* looks as empty model */
		memset (mod, 0, sizeof(*mod));
		return;
	}

	if (r_validation->value > 0)
	{
		Com_Printf("%s: Unload %s[%d]\n", __func__, mod->name, mod_loaded);
	}

	Hunk_Free(mod->extradata);

	if (mod->type == mod_alias || mod->type == mod_sprite)
	{
		/* skins are allocated separately */
		free(mod->skins);
	}

	memset(mod, 0, sizeof(*mod));
	mod_loaded --;
	if (mod_loaded < 0)
	{
		Com_Error(ERR_DROP, "%s: Broken unload", __func__);
	}
}

void
Mod_FreeAll(void)
{
	int i;

	for (i = 0; i < mod_numknown; i++)
	{
		if (models_known[i].extradatasize)
		{
			Mod_Free(&models_known[i]);
		}
	}

	Mod_VisFree();
}

void
Mod_FreeModelsKnown(void)
{
	free(models_known);
	models_known = NULL;
}

/*
 * Specifies the model that will be used as the world
 */
void
RE_BeginRegistration(const char *model)
{
	char fullname[MAX_QPATH];
	const cvar_t *flushmap;

	Mod_Reallocate();

	registration_sequence++;
	r_oldviewcluster = -1; /* force markleafs */

	R_PicPathCacheClean();

	Com_sprintf(fullname, sizeof(fullname), "maps/%s.bsp", model);

	/* explicitly free the old map if different
	   this guarantees that mod_known[0] is the
	   world map */
	flushmap = ri.Cvar_Get("flushmap", "0", 0);

	if (strcmp(models_known[0].name, fullname) || flushmap->value)
	{
		Mod_Free(&models_known[0]);
	}

	r_worldmodel = Mod_ForName(fullname, NULL, true);

	r_viewcluster = -1;
}

struct model_s *
RE_RegisterModel(const char *name)
{
	model_t *mod;

	mod = Mod_ForName(name, r_worldmodel, false);

	if (mod)
	{
		mod->registration_sequence = registration_sequence;

		/* register any images used by the models */
		if (mod->type == mod_brush)
		{
			int i;

			for (i = 0; i < mod->numtexinfo; i++)
			{
				mod->texinfo[i].image->registration_sequence =
					registration_sequence;
			}
		}
		else
		{
			/* numframes is unused for SP2 but lets set it also  */
			mod->numframes = Mod_ReLoadSkins(name, (struct image_s **)mod->skins,
				(findimage_t)Vk_FindImage, mod->extradata, mod->type);
		}
	}

	return mod;
}

static qboolean
Mod_HasFreeSpace(void)
{
	int i, used;
	model_t *mod;

	used = 0;

	for (i=0, mod=models_known ; i<mod_numknown ; i++, mod++)
	{
		if (!mod->name[0])
			continue;
		if (mod->registration_sequence == registration_sequence)
		{
			used ++;
		}
	}

	if (mod_max < used)
	{
		mod_max = used;
	}

	// should same size of free slots as currently used
	return (mod_loaded + mod_max) < models_known_max;
}

void
Mod_Modellist_f(void)
{
	int		i, total, used;
	model_t	*mod;
	qboolean	freeup;

	total = 0;
	used = 0;

	Com_Printf("Loaded models:\n");
	for (i=0, mod=models_known ; i < mod_numknown ; i++, mod++)
	{
		char *in_use = "";

		if (mod->registration_sequence == registration_sequence)
		{
			in_use = "*";
			used ++;
		}

		if (!mod->name[0])
			continue;
		Com_Printf("%8i : %s %s r: %.2f #%d\n",
			 mod->extradatasize, mod->name, in_use, mod->radius, mod->numsubmodels);
		total += mod->extradatasize;
	}
	Com_Printf("Total resident: %i in %d models\n", total, mod_loaded);
	// update statistics
	freeup = Mod_HasFreeSpace();
	Com_Printf("Used %d of %d models%s.\n", used, mod_max, freeup ? ", has free space" : "");
}

void
RE_EndRegistration(void)
{
	int i;
	model_t *mod;

	if (Mod_HasFreeSpace() && Vk_ImageHasFreeSpace())
	{
		// should be enough space for load next maps
		return;
	}

	for (i = 0, mod = models_known; i < mod_numknown; i++, mod++)
	{
		if (!mod->name[0])
		{
			continue;
		}

		if (mod->registration_sequence != registration_sequence)
		{
			/* don't need this model */
			ri.Mod_FreeFile(mod->name);
			Mod_Free(mod);
		}
	}

	Vk_FreeUnusedImages();
}
