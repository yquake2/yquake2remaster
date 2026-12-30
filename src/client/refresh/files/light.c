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
 * Light logic
 *
 * =======================================================================
 */

#include "../ref_shared.h"

int r_framecount = 1; /* used for dlight push checking */
static float *s_blocklights = NULL, *s_blocklights_max = NULL;
static byte *s_bufferlights = NULL, *s_bufferlights_max = NULL;


static int
BSPX_LightGridSingleValue(const bspxlightgrid_t *grid, const lightstyle_t *lightstyles, int x, int y, int z, vec3_t res_diffuse)
{
	unsigned int node;

	node = grid->rootnode;
	while (!(node & LGNODE_LEAF))
	{
		struct bspxlgnode_s *n;
		if (node & LGNODE_MISSING)
			return 0;	//failure
		n = grid->nodes + node;
		node = n->child[
				((x>=n->mid[0])<<2)|
				((y>=n->mid[1])<<1)|
				((z>=n->mid[2])<<0)];
	}

	{
		struct bspxlgleaf_s *leaf = &grid->leafs[node & ~LGNODE_LEAF];
		struct bspxlgsamp_s *samp;
		int i;

		x -= leaf->mins[0];
		y -= leaf->mins[1];
		z -= leaf->mins[2];
		if (x >= leaf->size[0] ||
			y >= leaf->size[1] ||
			z >= leaf->size[2])
			return 0;	//sample we're after is out of bounds...

		i = x + leaf->size[0]*(y + leaf->size[1]*z);
		samp = leaf->rgbvalues + i;

		//no hdr support
		for (i = 0; i < 4; i++)
		{
			const float *rgb;
			int j;

			if (samp->map[i].style == ((byte)(~0u)))
			{
				break;	//no more
			}

			rgb = lightstyles[samp->map[i].style].rgb;

			for (j = 0; j < 3; j++)
			{
				res_diffuse[j] += samp->map[i].rgb[j] * rgb[j];
			}
		}
	}
	return 1;
}

static void
BSPX_LightGridValue(const bspxlightgrid_t *grid, const lightstyle_t *lightstyles,
	const vec3_t point, vec3_t res_diffuse)
{
	int tile[3];
	int i;
	int s;

	VectorSet(res_diffuse, 0, 0, 0);	//assume worst

	for (i = 0; i < 3; i++)
		tile[i] = (point[i] - grid->mins[i]) * grid->gridscale[i];

	for (i = 0, s = 0; i < 8; i++)
		s += BSPX_LightGridSingleValue(grid, lightstyles,
			tile[0]+!!(i&1),
			tile[1]+!!(i&2),
			tile[2]+!!(i&4), res_diffuse);

	if (s == 0)
	{
		return;
	}

	/* average the successful ones, and bring the byte samples to 0..1 */
	VectorScale(res_diffuse, 1.0f / (s * 255.0f), res_diffuse);
}

static int
R_RecursiveLightPoint(const msurface_t *surfaces, const mnode_t *node,
	const lightstyle_t *lightstyles, const vec3_t start, const vec3_t end,
	vec3_t pointcolor, vec3_t lightspot, float modulate)
{
	float		front, back, frac;
	int			side;
	cplane_t	*plane;
	vec3_t		mid;
	const msurface_t	*surf;
	int			s, t, ds, dt;
	int			i;
	byte		*lightmap;
	int			maps;
	int			r;

	if (node->contents != CONTENTS_NODE)
	{
		return -1;     /* didn't hit anything */
	}

	/* calculate mid point */
	plane = node->plane;
	front = DotProduct(start, plane->normal) - plane->dist;
	back = DotProduct(end, plane->normal) - plane->dist;
	side = front < 0;

	if ((back < 0) == side)
	{
		return R_RecursiveLightPoint(surfaces, node->children[side],
			lightstyles, start, end, pointcolor, lightspot, modulate);
	}

	frac = front / (front - back);
	mid[0] = start[0] + (end[0] - start[0]) * frac;
	mid[1] = start[1] + (end[1] - start[1]) * frac;
	mid[2] = start[2] + (end[2] - start[2]) * frac;

	/* go down front side */
	r = R_RecursiveLightPoint(surfaces, node->children[side],
		lightstyles, start, mid, pointcolor, lightspot, modulate);
	if (r >= 0)
	{
		return r;     /* hit something */
	}

	if ((back < 0) == side)
	{
		return -1;     /* didn't hit anuthing */
	}

	/* check for impact on this node */
	VectorCopy(mid, lightspot);

	surf = surfaces + node->firstsurface;
	for (i = 0; i < node->numsurfaces; i++, surf++)
	{
		if (surf->flags & (SURF_DRAWTURB | SURF_DRAWSKY))
		{
			continue; /* no lightmaps */
		}

		s = DotProduct(mid, surf->lmvecs[0]) + surf->lmvecs[0][3];
		t = DotProduct(mid, surf->lmvecs[1]) + surf->lmvecs[1][3];

		if ((s < surf->texturemins[0]) ||
			(t < surf->texturemins[1]))
		{
			continue;
		}

		ds = s - surf->texturemins[0];
		dt = t - surf->texturemins[1];

		if ((ds > surf->extents[0]) || (dt > surf->extents[1]))
		{
			continue;
		}

		if (!surf->samples)
		{
			return 0;
		}

		ds >>= surf->lmshift;
		dt >>= surf->lmshift;

		lightmap = surf->samples;
		VectorCopy(vec3_origin, pointcolor);

		lightmap += 3 * (dt * ((surf->extents[0] >> surf->lmshift) + 1) + ds);

		for (maps = 0; maps < MAXLIGHTMAPS && surf->styles[maps] != 255; maps++)
		{
			const float *rgb;
			int j;

			rgb = lightstyles[surf->styles[maps]].rgb;

			/* Apply light level to models */
			for (j = 0; j < 3; j++)
			{
				float	scale;

				scale = rgb[j] * modulate;
				pointcolor[j] += lightmap[j] * scale * (1.0 / 255);
			}

			lightmap += 3 * ((surf->extents[0] >> surf->lmshift) + 1) *
						((surf->extents[1] >> surf->lmshift) + 1);
		}

		return 1;
	}

	/* go down back side */
	return R_RecursiveLightPoint(surfaces, node->children[!side],
		lightstyles, mid, end, pointcolor, lightspot, modulate);
}

void
R_LightPoint(const model_t *model, const entity_t *currententity,
	const vec3_t p, vec3_t color, vec3_t lightspot)
{
	vec3_t dist, pointcolor = {0, 0, 0};
	float modulate;
	int lnum;
	dlight_t *dl;

	if (!currententity || !model)
	{
		color[0] = color[1] = color[2] = 1.0;
		return;
	}

	modulate = r_modulate->value;

	/* fallback so a failed/skipped floor trace can't leave a stale
	 * lightspot from a previous entity or frame, which would make
	 * shadows float at the wrong height */
	VectorCopy(p, lightspot);

	if (model->grid)
	{
		BSPX_LightGridValue(model->grid, r_newrefdef.lightstyles,
			currententity->origin, color);
	}
	else
	{
		vec3_t end;
		float r;

		end[0] = p[0];
		end[1] = p[1];
		end[2] = p[2] - 2048;

		r = R_RecursiveLightPoint(model->surfaces, model->nodes, r_newrefdef.lightstyles,
			p, end, pointcolor, lightspot, modulate);

		if (r == -1)
		{
			VectorCopy(vec3_origin, color);
			VectorCopy(p, lightspot);
		}
		else
		{
			VectorCopy(pointcolor, color);
		}
	}

	/* add dynamic lights */
	dl = r_newrefdef.dlights;

	for (lnum = 0; lnum < r_newrefdef.num_dlights; lnum++, dl++)
	{
		float add, distance, radius, strength, cone = 1.0f;

		VectorSubtract(currententity->origin,
				dl->origin, dist);
		distance = VectorLength(dist);
		radius = dl->radius > 0.0f ? dl->radius : dl->intensity;
		strength = dl->radius > 0.0f ? dl->intensity : 1.0f;

		if (dl->cone_cosine >= 0.0f && distance > 0.0f)
		{
			float cosine;

			VectorScale(dist, 1.0f / distance, dist);
			cosine = DotProduct(dist, dl->direction);
			cone = cosine <= dl->cone_cosine ? 0.0f :
				(cosine - dl->cone_cosine) /
				(1.0f - dl->cone_cosine);
			cone = cone * cone * (3.0f - 2.0f * cone);
		}

		add = (radius - distance) * (1.0f / 256.0f) *
			strength * cone;

		if (add > 0)
		{
			VectorMA(color, add, dl->color, color);
		}
	}

	VectorScale(color, modulate, color);
}

void
R_ApplyModelLight(const model_t *model, const entity_t *currententity,
	vec3_t shadelight, vec3_t lightspot, const byte *lightdata)
{
	int i;

	/* get lighting information */
	if (currententity->flags &
		(RF_SHELL_HALF_DAM | RF_SHELL_GREEN | RF_SHELL_RED |
		 RF_SHELL_BLUE | RF_SHELL_DOUBLE))
	{
		VectorClear(shadelight);

		if (currententity->flags & RF_SHELL_HALF_DAM)
		{
			shadelight[0] = 0.56;
			shadelight[1] = 0.59;
			shadelight[2] = 0.45;
		}

		if (currententity->flags & RF_SHELL_DOUBLE)
		{
			shadelight[0] = 0.9;
			shadelight[1] = 0.7;
		}

		if (currententity->flags & RF_SHELL_RED)
		{
			shadelight[0] = 1.0;
		}

		if (currententity->flags & RF_SHELL_GREEN)
		{
			shadelight[1] = 1.0;
		}

		if (currententity->flags & RF_SHELL_BLUE)
		{
			shadelight[2] = 1.0;
		}
	}
	else if (currententity->flags & RF_FULLBRIGHT)
	{
		for (i = 0; i < 3; i++)
		{
			shadelight[i] = 1.0;
		}
	}
	else
	{
		if (!lightdata)
		{
			shadelight[0] = shadelight[1] = shadelight[2] = 1.0F;
		}
		else
		{
			R_LightPoint(model, currententity, currententity->origin,
				shadelight, lightspot);
		}

		/* player lighting hack for communication back to server */
		if (currententity->flags & RF_WEAPONMODEL)
		{
			/* pick the greatest component, which should be
			   the same as the mono value returned by software */
			if (shadelight[0] > shadelight[1])
			{
				if (shadelight[0] > shadelight[2])
				{
					r_lightlevel->value = 150 * shadelight[0];
				}
				else
				{
					r_lightlevel->value = 150 * shadelight[2];
				}
			}
			else
			{
				if (shadelight[1] > shadelight[2])
				{
					r_lightlevel->value = 150 * shadelight[1];
				}
				else
				{
					r_lightlevel->value = 150 * shadelight[2];
				}
			}
		}
	}

	if (currententity->flags & RF_MINLIGHT)
	{
		for (i = 0; i < 3; i++)
		{
			if (shadelight[i] > 0.1)
			{
				break;
			}
		}

		if (i == 3)
		{
			shadelight[0] = 0.1;
			shadelight[1] = 0.1;
			shadelight[2] = 0.1;
		}
	}

	if (currententity->flags & RF_GLOW)
	{
		/* bonus items will pulse with time */
		float scale;

		scale = 0.1 * sin(r_newrefdef.time * 7);

		for (i = 0; i < 3; i++)
		{
			float	min;

			min = shadelight[i] * 0.8;
			shadelight[i] += scale;

			if (shadelight[i] < min)
			{
				shadelight[i] = min;
			}
		}
	}
}

void
R_SetCacheState(msurface_t *surf, const refdef_t *refdef)
{
	int maps;

	for (maps = 0; maps < MAXLIGHTMAPS && surf->styles[maps] != 255;
		 maps++)
	{
		surf->cached_light[maps] =
			refdef->lightstyles[surf->styles[maps]].white;
	}
}

static void
R_AddDynamicLights(const msurface_t *surf, const refdef_t *r_newrefdef,
	float *s_blocklights)
{
	int lnum;
	int smax, tmax;

	smax = (surf->extents[0] >> surf->lmshift) + 1;
	tmax = (surf->extents[1] >> surf->lmshift) + 1;

	for (lnum = 0; lnum < r_newrefdef->num_dlights; lnum++)
	{
		float ftacc, fdist, frad, fminlight, cone = 1.0f;
		vec3_t impact, local;
		float *plightdest;
		dlight_t *dl;
		int t, i;

		if (!(surf->dlightbits & (1 << lnum)))
		{
			continue; /* not lit by this light */
		}

		dl = &r_newrefdef->dlights[lnum];
		frad = dl->radius > 0.0f ? dl->radius : dl->intensity;
		fdist = DotProduct(dl->origin, surf->plane->normal) -
				surf->plane->dist;
		frad -= fabs(fdist);

		/* rad is now the highest intensity on the plane */
		fminlight = DLIGHT_CUTOFF;

		if (frad < fminlight)
		{
			continue;
		}

		fminlight = frad - fminlight;

		for (i = 0; i < 3; i++)
		{
			impact[i] = dl->origin[i] -
						surf->plane->normal[i] * fdist;
		}

		if (dl->cone_cosine >= 0.0f)
		{
			vec3_t to_impact;
			float distance;

			VectorSubtract(impact, dl->origin, to_impact);
			distance = VectorLength(to_impact);
			if (distance > 0.0f)
			{
				float cosine;

				VectorScale(to_impact, 1.0f / distance, to_impact);
				cosine = DotProduct(to_impact, dl->direction);
				cone = cosine <= dl->cone_cosine ? 0.0f :
					(cosine - dl->cone_cosine) /
					(1.0f - dl->cone_cosine);
				cone = cone * cone * (3.0f - 2.0f * cone);
			}
			else
			{
				cone = 0.0f;
			}
		}

		if (cone <= 0.0f)
		{
			continue;
		}

		local[0] = DotProduct(impact, surf->lmvecs[0]) +
			surf->lmvecs[0][3] - surf->texturemins[0];
		local[1] = DotProduct(impact, surf->lmvecs[1]) +
			surf->lmvecs[1][3] - surf->texturemins[1];

		plightdest = s_blocklights;

		for (t = 0, ftacc = 0; t < tmax; t++, ftacc += (1 << surf->lmshift))
		{
			float fsacc;
			int s, td;

			td = local[1] - ftacc;

			if (td < 0)
			{
				td = -td;
			}

			td *= surf->lmvlen[1];

			for (s = 0, fsacc = 0; s < smax; s++, fsacc += (1 << surf->lmshift))
			{
				int sd;

				sd = Q_ftol(local[0] - fsacc);

				if (sd < 0)
				{
					sd = -sd;
				}

				sd *= surf->lmvlen[0];

				if (sd > td)
				{
					fdist = sd + (td >> 1);
				}
				else
				{
					fdist = td + (sd >> 1);
				}

				if (fdist < fminlight)
				{
					float diff = frad - fdist;
					int j;

					diff *= cone;
					if (dl->radius > 0.0f)
					{
						diff *= dl->intensity;
					}

					for (j = 0; j < 3; j++)
					{
						*plightdest += diff * dl->color[j];
						plightdest ++;
					}
				}
				else
				{
					plightdest += 3;
				}
			}
		}
	}
}

void
R_InitTemporaryLMBuffer(void)
{
	/* buffer for generate light maps */
	s_blocklights = NULL;
	s_blocklights_max = NULL;
	/* buffer for temporary copy light maps */
	s_bufferlights = NULL;
	s_bufferlights_max = NULL;
}

void
R_FreeTemporaryLMBuffer(void)
{
	/* Cleanup buffers */
	if (s_blocklights)
	{
		free(s_blocklights);
	}

	s_blocklights = NULL;
	s_blocklights_max = NULL;

	/* Cleanup temp buffers */
	if (s_bufferlights)
	{
		free(s_bufferlights);
	}

	s_bufferlights = NULL;
	s_bufferlights_max = NULL;
}

static void
R_ResizeTemporaryLMBuffer(size_t size)
{
	if (!s_blocklights || ((s_blocklights + size) >= s_blocklights_max))
	{
		int new_size = ROUNDUP(size, 1024);

		if (new_size < 4096)
		{
			new_size = 4096;
		}

		if (s_blocklights)
		{
			free(s_blocklights);
		}

		s_blocklights = malloc(new_size * sizeof(float));
		s_blocklights_max = s_blocklights + new_size;

		if (!s_blocklights)
		{
			Com_Error(ERR_DROP, "Can't alloc s_blocklights");
			return;
		}
	}
}

/* Use this one instead allocate in stack */
byte*
R_GetTemporaryLMBuffer(size_t size)
{
	if (!s_bufferlights || ((s_bufferlights + size) >= s_bufferlights_max))
	{
		int new_size = ROUNDUP(size, 1024);

		if (new_size < 4096)
		{
			new_size = 4096;
		}

		if (s_bufferlights)
		{
			free(s_bufferlights);
		}

		s_bufferlights = malloc(new_size);
		s_bufferlights_max = s_bufferlights + new_size;

		if (!s_bufferlights)
		{
			Com_Error(ERR_DROP, "Can't alloc s_bufferlights");
			return NULL;
		}
	}

	return s_bufferlights;
}

static void
R_StoreLightMap(byte *dest, int stride, int smax, int tmax, const byte *gammatable,
	const byte *minlight)
{
	float *bl;
	int i;

	/* put into texture format */
	stride -= (smax << 2);
	bl = s_blocklights;

	for (i = 0; i < tmax; i++, dest += stride)
	{
		int j;

		for (j = 0; j < smax; j++)
		{
			int r, g, b, a, max;

			r = Q_ftol(bl[0]);
			g = Q_ftol(bl[1]);
			b = Q_ftol(bl[2]);

			/* catch negative lights */
			if (r < 0)
			{
				r = 0;
			}

			if (g < 0)
			{
				g = 0;
			}

			if (b < 0)
			{
				b = 0;
			}

			/* determine the brightest of the three color components */
			if (r > g)
			{
				max = r;
			}
			else
			{
				max = g;
			}

			if (b > max)
			{
				max = b;
			}

			/* alpha is ONLY used for the mono lightmap case. For this
			   reason we set it to the brightest of the color components
			   so that things don't get too dim. */
			a = max;

			/* rescale all the color components if the
			   intensity of the greatest channel exceeds
			   1.0 */
			if (max > 255)
			{
				float t = 255.0F / max;

				r = r * t;
				g = g * t;
				b = b * t;
				a = a * t;
			}

			if (minlight)
			{
				r = minlight[r];
				g = minlight[g];
				b = minlight[b];
			}

			if (gammatable)
			{
				dest[0] = gammatable[r];
				dest[1] = gammatable[g];
				dest[2] = gammatable[b];
			}
			else
			{
				dest[0] = r;
				dest[1] = g;
				dest[2] = b;
			}

			dest[3] = a;

			bl += 3;
			dest += LIGHTMAP_BYTES;
		}
	}
}

/*
 * Combine and scale multiple lightmaps into the floating format in blocklights
 */
void
R_BuildLightMap(const msurface_t *surf, byte *dest, int stride, const refdef_t *r_newrefdef,
	float modulate, const byte *gammatable, const byte *minlight)
{
	int smax, tmax;
	int size, numlightmaps;
	const byte *lightmap;
	const float *max_light;

	if (surf->texinfo->flags &
		(SURF_SKY | SURF_TRANSPARENT | SURF_WARP))
	{
		Com_Error(ERR_DROP, "%s called for non-lit surface", __func__);
		return;
	}

	smax = (surf->extents[0] >> surf->lmshift) + 1;
	tmax = (surf->extents[1] >> surf->lmshift) + 1;
	size = smax * tmax;

	R_ResizeTemporaryLMBuffer(size * 3);

	max_light = s_blocklights + size * 3;

	/* set to full bright if no light data */
	if (!surf->samples)
	{
		float *curr_light;

		curr_light = s_blocklights;

		do
		{
			*curr_light = 255;
			curr_light++;
		}
		while(curr_light < max_light);

		R_StoreLightMap(dest, stride, smax, tmax, gammatable, minlight);
		return;
	}

	/* count the # of maps */
	for (numlightmaps = 0; numlightmaps < MAXLIGHTMAPS && surf->styles[numlightmaps] != 255;
		 numlightmaps++)
	{
	}

	lightmap = surf->samples;

	/* add all the lightmaps */
	if (numlightmaps == 1)
	{
		int maps;

		for (maps = 0; maps < MAXLIGHTMAPS && surf->styles[maps] != 255; maps++)
		{
			float *curr_light;
			vec3_t scale;
			int i;

			curr_light = s_blocklights;

			for (i = 0; i < 3; i++)
			{
				scale[i] = modulate *
						   r_newrefdef->lightstyles[surf->styles[maps]].rgb[i];
			}

			if ((scale[0] == 1.0F) &&
				(scale[1] == 1.0F) &&
				(scale[2] == 1.0F))
			{
				do
				{
					*curr_light = *lightmap;
					curr_light++;
					lightmap++;
				}
				while(curr_light < max_light);
			}
			else
			{
				do
				{
					for (i = 0; i < 3; i++)
					{
						*curr_light = *lightmap * scale[i];
						curr_light++;
						lightmap++;
					}
				}
				while(curr_light < max_light);
			}
		}
	}
	else
	{
		int maps;

		memset(s_blocklights, 0, sizeof(s_blocklights[0]) * size * 3);

		for (maps = 0; maps < MAXLIGHTMAPS && surf->styles[maps] != 255; maps++)
		{
			float *curr_light;
			vec3_t scale;
			int i;

			curr_light = s_blocklights;

			for (i = 0; i < 3; i++)
			{
				scale[i] = modulate *
						   r_newrefdef->lightstyles[surf->styles[maps]].rgb[i];
			}

			if ((scale[0] == 1.0F) &&
				(scale[1] == 1.0F) &&
				(scale[2] == 1.0F))
			{
				do
				{
					*curr_light += *lightmap;
					curr_light++;
					lightmap++;
				}
				while(curr_light < max_light);
			}
			else
			{
				do
				{
					for (i = 0; i < 3; i++)
					{
						*curr_light += *lightmap * scale[i];
						curr_light++;
						lightmap++;
					}
				}
				while(curr_light < max_light);
			}
		}
	}

	/* add all the dynamic lights */
	if (surf->dlightframe == r_framecount)
	{
		R_AddDynamicLights(surf, r_newrefdef, s_blocklights);
	}

	R_StoreLightMap(dest, stride, smax, tmax, gammatable, minlight);
}

static void
R_MarkSurfaceLights(dlight_t *light, int bit, const mnode_t *node, int lightframecount,
	msurface_t *surfaces)
{
	msurface_t	*surf;
	int			i;

	/* mark the polygons */
	surf = surfaces + node->firstsurface;

	for (i = 0; i < node->numsurfaces; i++, surf++)
	{
		int sidebit;
		float dist;

		if (surf->dlightframe != lightframecount)
		{
			surf->dlightbits = 0;
			surf->dlightframe = lightframecount;
		}

		dist = DotProduct(light->origin, surf->plane->normal) - surf->plane->dist;

		if (dist >= 0)
		{
			sidebit = 0;
		}
		else
		{
			sidebit = SURF_PLANEBACK;
		}

		if ((surf->flags & SURF_PLANEBACK) != sidebit)
		{
			continue;
		}

		surf->dlightbits |= bit;
	}
}

/*
=============
R_MarkLights

bit: 1 << i for light number i, will be or'ed into msurface_t::dlightbits
if surface is affected by this light
=============
*/
static void
R_MarkLights(dlight_t *light, int bit, mnode_t *node, int lightframecount,
	msurface_t *surfaces)
{
	cplane_t	*splitplane;
	float		dist;
	float		intensity;

	if (node->contents != CONTENTS_NODE)
	{
		return;
	}

	splitplane = node->plane;
	dist = DotProduct(light->origin, splitplane->normal) - splitplane->dist;

	intensity = light->radius > 0.0f ? light->radius : light->intensity;

	if (dist > (intensity - DLIGHT_CUTOFF))	// (dist > light->intensity)
	{
		R_MarkLights(light, bit, node->children[0], lightframecount,
			surfaces);
		return;
	}

	if (dist < (-intensity + DLIGHT_CUTOFF))	// (dist < -light->intensity)
	{
		R_MarkLights(light, bit, node->children[1], lightframecount,
			surfaces);
		return;
	}

	R_MarkSurfaceLights(light, bit, node, lightframecount, surfaces);

	R_MarkLights(light, bit, node->children[0], lightframecount,
		surfaces);
	R_MarkLights(light, bit, node->children[1], lightframecount,
		surfaces);
}

void R_PushDlights(refdef_t *r_newrefdef, mnode_t *nodes, int lightframecount,
	msurface_t *surfaces)
{
	dlight_t *l;
	int i;

	l = r_newrefdef->dlights;

	for (i = 0; i < r_newrefdef->num_dlights; i++, l++)
	{
		R_MarkLights(l, 1 << i, nodes, lightframecount, surfaces);
	}
}

void
R_BuildLMPolygonFromSurface(model_t *currentmodel, msurface_t *fa,
	size_t block_width, size_t block_height, size_t image_width, size_t image_height)
{
	medge_t *pedges, *r_pedge;
	int i, lnumverts;
	const float *vec;
	mpoly_t *poly;
	vec3_t total;
	vec3_t normal;

	/* reconstruct the polygon */
	pedges = currentmodel->edges;
	lnumverts = fa->numedges;

	VectorClear(total);

	/* draw texture */
	poly = Hunk_Alloc(sizeof(mpoly_t) +
		   (lnumverts - 4) * sizeof(mvtx_t));
	poly->next = fa->polys;
	poly->flags = fa->flags;
	fa->polys = poly;
	poly->numverts = lnumverts;

	VectorCopy(fa->plane->normal, normal);

	if (fa->flags & SURF_PLANEBACK)
	{
		// if for some reason the normal sticks to the back of the plane, invert it
		// so it's usable for the shader
		for (i=0; i<3; ++i)
		{
			normal[i] = -normal[i];
		}
	}

	for (i = 0; i < lnumverts; i++)
	{
		mvtx_t* vert;
		float s, t;
		int lindex;

		vert = &poly->verts[i];

		lindex = currentmodel->surfedges[fa->firstedge + i];

		if (lindex > 0)
		{
			r_pedge = &pedges[lindex];
			vec = currentmodel->vertexes[r_pedge->v[0]].position;
		}
		else
		{
			r_pedge = &pedges[-lindex];
			vec = currentmodel->vertexes[r_pedge->v[1]].position;
		}

		s = DotProduct(vec, fa->texinfo->vecs[0]) + fa->texinfo->vecs[0][3];
		s /= image_width;

		t = DotProduct(vec, fa->texinfo->vecs[1]) + fa->texinfo->vecs[1][3];
		t /= image_height;

		if (fa->texinfo->flags & SURF_N64_UV)
		{
			s *= 0.5;
			t *= 0.5;
		}

		VectorAdd(total, vec, total);
		VectorCopy(vec, vert->pos);
		vert->texCoord[0] = s;
		vert->texCoord[1] = t;

		/* lightmap texture coordinates */
		s = DotProduct(vec, fa->lmvecs[0]) + fa->lmvecs[0][3];
		s -= fa->texturemins[0];
		s += fa->light_s * (1 << fa->lmshift);
		s += (1 << fa->lmshift) * 0.5;
		s /= block_width * (1 << fa->lmshift);

		t = DotProduct(vec, fa->lmvecs[1]) + fa->lmvecs[1][3];
		t -= fa->texturemins[1];
		t += fa->light_t * (1 << fa->lmshift);
		t += (1 << fa->lmshift) * 0.5;
		t /= block_height * (1 << fa->lmshift);

		vert->lmTexCoord[0] = s;
		vert->lmTexCoord[1] = t;

		VectorCopy(normal, vert->normal);
		vert->lightFlags = 0;
	}
}
