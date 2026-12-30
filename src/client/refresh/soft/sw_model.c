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
 * Model loading and caching. Includes the .bsp file format
 *
 * =======================================================================
 */

// models are the only shared resource between a client and server running
// on the same machine.

#include <limits.h>
#include "header/local.h"

static model_t mod_known[MAX_MOD_KNOWN];
static int mod_numknown = 0;
static int mod_max = 0;
int registration_sequence;

//===============================================================================

static qboolean
Mod_HasFreeSpace(void)
{
	int		i, used;
	model_t	*mod;

	used = 0;

	for (i=0, mod=mod_known ; i < mod_numknown ; i++, mod++)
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
	return (mod_numknown + mod_max) < MAX_MOD_KNOWN;
}

void
Mod_Modellist_f(void)
{
	int i, total, used;
	model_t *mod;
	qboolean freeup;

	total = 0;
	used = 0;
	Com_Printf("Loaded models:\n");

	for (i = 0, mod = mod_known; i < mod_numknown; i++, mod++)
	{
		char *in_use = "";

		if (mod->registration_sequence == registration_sequence)
		{
			in_use = "*";
			used ++;
		}

		if (!mod->name[0])
		{
			continue;
		}

		Com_Printf("%8i : %s %s r: %.2f #%d\n",
			 mod->extradatasize, mod->name, in_use, mod->radius, mod->numsubmodels);
		total += mod->extradatasize;
	}

	Com_Printf("Total resident: %i\n", total);
	// update statistics
	freeup = Mod_HasFreeSpace();
	Com_Printf("Used %d of %d models%s.\n", used, mod_max, freeup ? ", has free space" : "");
}

void
Mod_Init(void)
{
	mod_max = 0;
	Mod_VisInit();
}

static qboolean
Mod_ResampleDecoupledLM(byte *samples, int source_width, int source_height,
	int target_width, int target_height, int numstyles,
	const float source_vecs[2][4], const float texture_vecs[2][4],
	const short texturemins[2])
{
	byte *input;
	size_t input_size;
	float matrix[2][2], offset[2], determinant;
	int style;

	determinant = DotProduct(texture_vecs[0], texture_vecs[0]) *
		DotProduct(texture_vecs[1], texture_vecs[1]) -
		DotProduct(texture_vecs[0], texture_vecs[1]) *
		DotProduct(texture_vecs[0], texture_vecs[1]);
	if (determinant <= 0.0f)
	{
		return false;
	}

	for (style = 0; style < 2; style++)
	{
		float component[2];
		int axis;

		for (axis = 0; axis < 2; axis++)
		{
			component[axis] = DotProduct(source_vecs[style],
				texture_vecs[axis]);
		}

		matrix[style][0] =
			(component[0] * DotProduct(texture_vecs[1], texture_vecs[1]) -
			component[1] * DotProduct(texture_vecs[0], texture_vecs[1])) /
			determinant;
		matrix[style][1] =
			(component[1] * DotProduct(texture_vecs[0], texture_vecs[0]) -
			component[0] * DotProduct(texture_vecs[0], texture_vecs[1])) /
			determinant;
		offset[style] = source_vecs[style][3] -
			matrix[style][0] * texture_vecs[0][3] -
			matrix[style][1] * texture_vecs[1][3];
	}

	input_size = (size_t)source_width * source_height * numstyles * 3;
	input = malloc(input_size);
	if (!input)
	{
		return false;
	}
	memcpy(input, samples, input_size);

	for (style = 0; style < numstyles; style++)
	{
		const byte *source;
		byte *target;
		int y;

		source = input + style * source_width * source_height * 3;
		target = samples + style * target_width * target_height * 3;

		for (y = 0; y < target_height; y++)
		{
			int x;

			for (x = 0; x < target_width; x++)
			{
				float source_x, source_y;
				float texture_x, texture_y;
				int sx, sy, sx1, sy1;
				float fx, fy;
				int component;

				texture_x = texturemins[0] + x * 16.0f;
				texture_y = texturemins[1] + y * 16.0f;
				source_x = matrix[0][0] * texture_x +
					matrix[0][1] * texture_y + offset[0];
				source_y = matrix[1][0] * texture_x +
					matrix[1][1] * texture_y + offset[1];

				source_x = Q_clamp(source_x, 0.0f,
					(float)(source_width - 1));
				source_y = Q_clamp(source_y, 0.0f,
					(float)(source_height - 1));
				sx = (int)source_x;
				sy = (int)source_y;
				fx = source_x - sx;
				fy = source_y - sy;
				sx1 = Q_min(sx + 1, source_width - 1);
				sy1 = Q_min(sy + 1, source_height - 1);

				for (component = 0; component < 3; component++)
				{
					float p00 = source[(sy * source_width + sx) *
						3 + component];
					float p10 = source[(sy * source_width + sx1) *
						3 + component];
					float p01 = source[(sy1 * source_width + sx) *
						3 + component];
					float p11 = source[(sy1 * source_width + sx1) *
						3 + component];
					float top = p00 + (p10 - p00) * fx;
					float bottom = p01 + (p11 - p01) * fx;

					*target++ = (byte)Q_clamp(top +
						(bottom - top) * fy, 0.0f, 255.0f);
				}
			}
		}
	}

	free(input);
	return true;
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

	lminfos = Mod_LoadBSPXFindLump(bspx_header, "DECOUPLED_LM", &lminfosize,
		mod_base);
	if ((lminfos != NULL) &&
		(lminfosize / sizeof(dlminfo_t) != loadmodel->numsurfaces))
	{
		Com_Printf("%s: [%s] decoupled_lm size " YQ2_COM_PRIdS " does not match surface count %d\n",
			__func__, loadmodel->name, lminfosize / sizeof(dlminfo_t),
			loadmodel->numsurfaces);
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

		memcpy(out->lmvecs, out->texinfo->vecs, sizeof(out->lmvecs));
		out->lmshift = DEFAULT_LMSHIFT;
		out->lmvlen[0] = 1.0f;
		out->lmvlen[1] = 1.0f;

		Mod_CalcSurfaceExtents(loadmodel->surfedges, loadmodel->numsurfedges,
			loadmodel->vertexes, loadmodel->edges, out);

		lightofs = Mod_LoadBSPXDecoupledLM(lminfos, surfnum, out);
		if (lightofs >= 0)
		{
			int source_width, source_height;
			int target_width, target_height;
			int numstyles;
			size_t source_size;
			float source_vecs[2][4];

			source_width = out->extents[0] + 1;
			source_height = out->extents[1] + 1;
			memcpy(source_vecs, out->lmvecs, sizeof(source_vecs));

			memcpy(out->lmvecs, out->texinfo->vecs, sizeof(out->lmvecs));
			out->lmshift = DEFAULT_LMSHIFT;
			out->lmvlen[0] = 1.0f;
			out->lmvlen[1] = 1.0f;
			Mod_CalcSurfaceExtents(loadmodel->surfedges,
				loadmodel->numsurfedges, loadmodel->vertexes,
				loadmodel->edges, out);

			target_width = (out->extents[0] >> out->lmshift) + 1;
			target_height = (out->extents[1] >> out->lmshift) + 1;

			for (numstyles = 0; numstyles < MAXLIGHTMAPS &&
				in->styles[numstyles] != 255; numstyles++)
			{
			}

			source_size = (size_t)source_width * source_height *
				numstyles * 3;

			if ((size_t)lightofs <= loadmodel->numlightdata &&
				source_size <= (size_t)loadmodel->numlightdata - lightofs &&
				(size_t)target_width * target_height <=
				(size_t)source_width * source_height)
			{
				if (!Mod_ResampleDecoupledLM(
					loadmodel->lightdata + lightofs, source_width,
					source_height, target_width, target_height,
					numstyles, source_vecs, out->texinfo->vecs,
					out->texturemins))
				{
					Com_Printf("%s: couldn't resample decoupled lightmap "
						"for %s surface %d\n", __func__,
						loadmodel->name, surfnum);
					lightofs = -1;
				}
			}
			else
			{
				lightofs = -1;
			}
		}

		if (lightofs < 0)
		{
			memcpy(out->lmvecs, out->texinfo->vecs, sizeof(out->lmvecs));
			out->lmshift = DEFAULT_LMSHIFT;
			out->lmvlen[0] = 1.0f;
			out->lmvlen[1] = 1.0f;
			Mod_CalcSurfaceExtents(loadmodel->surfedges,
				loadmodel->numsurfedges, loadmodel->vertexes,
				loadmodel->edges, out);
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

		//==============
		// this marks flowing surfaces as turbulent.
		if (out->texinfo->flags & SURF_SCROLL)
		{
			out->flags |= SURF_DRAWTURB;
			for (i = 0; i < 2; i++)
			{
				out->extents[i] = 16384;
				out->texturemins[i] = -8192;
			}
			continue;
		}
		//==============
	}
}

static void
Mod_LoadBrushModel(model_t *mod, const void *buffer, int modfilelen)
{
	const bspx_header_t *bspx_header;
	dheader_t *header;
	byte *mod_base;

	if (mod != mod_known)
	{
		Com_Error(ERR_DROP, "%s: Loaded a brush model after the world", __func__);
		return;
	}

	mod_base = (byte *)buffer;
	header = (dheader_t *)mod_base;

	/* load into heap */
	bspx_header = Mod_LoadSectionsBeforeFaces(mod_base, modfilelen, mod,
		(findimage_t)R_FindImage, r_notexture_mip);

	Mod_LoadQFaces(mod, mod_base, &header->lumps[LUMP_FACES], bspx_header);

	Mod_LoadSectionsAfterFaces(mod_base, mod);

	R_InitSkyBox(mod);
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
	for (i = 0, mod = mod_known; i < mod_numknown; i++, mod++)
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
	for (i = 0, mod = mod_known; i < mod_numknown; i++, mod++)
	{
		if (!mod->name[0])
		{
			break; /* free spot */
		}
	}

	if (i == mod_numknown)
	{
		if (mod_numknown == MAX_MOD_KNOWN)
		{
			Com_Error(ERR_DROP, "%s: mod_numknown == MAX_MOD_KNOWN", __func__);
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
	modfilelen = ri.Mod_LoadFile(filename, &buf);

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
					(findimage_t)R_FindImage, &(mod->type));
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
		Com_Printf("%s: Unload %s\n", __func__, mod->name);
	}

	Hunk_Free(mod->extradata);

	if (mod->type == mod_alias || mod->type == mod_sprite)
	{
		/* skins are allocated separately */
		free(mod->skins);
	}

	memset(mod, 0, sizeof(*mod));
}

void
Mod_FreeAll(void)
{
	int i;

	for (i = 0; i < mod_numknown; i++)
	{
		if (mod_known[i].extradatasize)
		{
			Mod_Free(&mod_known[i]);
		}
	}

	Mod_VisFree();
}

/*
 * Specifies the model that will be used as the world
 */
void
RE_BeginRegistration(const char *model)
{
	char fullname[MAX_QPATH];
	const cvar_t *flushmap;

	registration_sequence++;
	r_oldviewcluster = -1; /* force markleafs */

	R_PicPathCacheClean();

	Com_sprintf(fullname, sizeof(fullname), "maps/%s.bsp", model);

	D_FlushCaches ();
	/* explicitly free the old map if different
	   this guarantees that mod_known[0] is the
	   world map */
	flushmap = ri.Cvar_Get("flushmap", "0", 0);

	if (strcmp(mod_known[0].name, fullname) || flushmap->value)
	{
		Mod_Free(&mod_known[0]);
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
				(findimage_t)R_FindImage, mod->extradata, mod->type);
		}
	}

	return mod;
}

void
RE_EndRegistration(void)
{
	int i;
	model_t *mod;

	if (Mod_HasFreeSpace() && R_ImageHasFreeSpace())
	{
		// should be enough space for load next maps
		return;
	}

	for (i = 0, mod = mod_known; i < mod_numknown; i++, mod++)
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

	R_FreeUnusedImages();
}
