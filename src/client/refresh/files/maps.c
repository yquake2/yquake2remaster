/*
 * Copyright (C) 1997-2001 Id Software, Inc.
 * Copyright (c) 2005-2015 David HENRY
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
 * The maps file format
 *
 * =======================================================================
 */

#include <limits.h>

#include "../ref_shared.h"

/*
=================
Mod_SetParent
=================
*/
static void
Mod_SetParent(mnode_t *node, mnode_t *parent)
{
	node->parent = parent;
	if (node->contents != CONTENTS_NODE)
	{
		return;
	}

	Mod_SetParent(node->children[0], node);
	Mod_SetParent(node->children[1], node);
}

/*
=================
Mod_NumberLeafs
=================
*/
static void
Mod_NumberLeafs(mleaf_t *leafs, mnode_t *node, int *r_leaftovis, int *r_vistoleaf,
	int *numvisleafs)
{
	if (node->contents != CONTENTS_NODE)
	{
		const mleaf_t *leaf;
		int leafnum;

		leaf = (mleaf_t *)node;
		leafnum = leaf - leafs;
		if (leaf->contents & CONTENTS_SOLID)
		{
			return;
		}

		r_leaftovis[leafnum] = *numvisleafs;
		r_vistoleaf[*numvisleafs] = leafnum;
		(*numvisleafs) ++;
		return;
	}

	Mod_NumberLeafs(leafs, node->children[0], r_leaftovis, r_vistoleaf,
		numvisleafs);
	Mod_NumberLeafs(leafs, node->children[1], r_leaftovis, r_vistoleaf,
		numvisleafs);
}

static void
Mod_LoadQNodes(const char *name, cplane_t *planes, int numplanes, mleaf_t *leafs,
	int numleafs, mnode_t **nodes, int *numnodes, vec3_t mins, vec3_t maxs,
	const byte *mod_base, const lump_t *l)
{
	dqnode_t *in;
	mnode_t *out;
	int i, count;

	in = (void *)(mod_base + l->fileofs);

	if (l->filelen % sizeof(*in))
	{
		Com_Error(ERR_DROP, "%s: funny lump size in %s",
				__func__, name);
		return;
	}

	count = l->filelen / sizeof(*in);
	out = Hunk_Alloc((count + EXTRA_LUMP_NODES) * sizeof(*out));

	*nodes = out;
	*numnodes = count;

	/* Set initial min/max */
	if (count)
	{
		for (i = 0; i < 3; i++)
		{
			mins[i] = in->mins[i];
			maxs[i] = in->maxs[i];
		}
	}
	else
	{
		for (i = 0; i < 3; i++)
		{
			mins[i] = 0;
			maxs[i] = 0;
		}
	}

	for (i = 0; i < count; i++, in++, out++)
	{
		int j, planenum;

		for (j = 0; j < 3; j++)
		{
			out->minmaxs[j] = in->mins[j];
			out->minmaxs[3 + j] = in->maxs[j];

			/* update min/max */
			if (mins[j] > in->mins[j])
			{
				mins[j] = in->mins[j];
			}

			if (maxs[j] < in->maxs[j])
			{
				maxs[j] = in->maxs[j];
			}
		}

		planenum = LittleLong(in->planenum) & 0xFFFFFFFF;
		if (planenum  < 0 || planenum >= numplanes)
		{
			Com_Error(ERR_DROP, "%s: Incorrect %d < %d planenum.",
					__func__, planenum, numplanes);
			return;
		}
		out->plane = planes + planenum;

		out->firstsurface = in->firstface;
		out->numsurfaces = in->numfaces;
		out->contents = CONTENTS_NODE; /* differentiate from leafs */

		for (j = 0; j < 2; j++)
		{
			int leafnum;

			leafnum = in->children[j];

			if (leafnum >= 0)
			{
				if (leafnum >= *numnodes)
				{
					Com_Error(ERR_DROP, "%s: Incorrect %d nodenum as leaf.",
							__func__, leafnum);
					return;
				}

				out->children[j] = *nodes + leafnum;
			}
			else
			{
				leafnum = -1 - leafnum; /* leafnum is always possitive */
				if (leafnum >= numleafs)
				{
					Com_Error(ERR_DROP, "%s: Incorrect %d leafnum.",
							__func__, leafnum);
					return;
				}

				out->children[j] = (mnode_t *)(leafs + leafnum);
			}
		}
	}
}

void
Mod_LoadQBSPNodes(const char *name, cplane_t *planes, int numplanes, mleaf_t *leafs,
	int numleafs, mnode_t **nodes, int *numnodes, vec3_t mins, vec3_t maxs,
	const byte *mod_base, const lump_t *l, int ident)
{
	int *r_leaftovis, *r_vistoleaf;
	int numvisleafs;

	r_leaftovis = malloc(numleafs * sizeof(int));
	r_vistoleaf = malloc(numleafs * sizeof(int));
	if (!r_leaftovis || !r_vistoleaf)
	{
		free(r_leaftovis);
		free(r_vistoleaf);
		Com_Error(ERR_DROP, "%s: Can't allocate %d leaf temporary buf.",
				__func__, numleafs);
		return;
	}

	Mod_LoadQNodes(name, planes, numplanes, leafs, numleafs, nodes, numnodes,
		mins, maxs, mod_base, l);

	Mod_SetParent(*nodes, NULL); /* sets nodes and leafs */

	numvisleafs = 0;
	Mod_NumberLeafs(leafs, *nodes, r_leaftovis, r_vistoleaf, &numvisleafs);

	free(r_leaftovis);
	free(r_vistoleaf);
}

/*
=================
Mod_LoadVertexes

extra for skybox
=================
*/
static void
Mod_LoadVertexes(const char *name, mvertex_t **vertexes, int *numvertexes,
	const byte *mod_base, const lump_t *l)
{
	dvertex_t	*in;
	mvertex_t	*out;
	int	i, count;

	in = (void *)(mod_base + l->fileofs);

	if (l->filelen % sizeof(*in))
	{
		Com_Error(ERR_DROP, "%s: funny lump size in %s",
				__func__, name);
		return;
	}

	count = l->filelen / sizeof(*in);
	out = Hunk_Alloc((count + EXTRA_LUMP_VERTEXES) * sizeof(*out));

	/*
	 * FIXME: Recheck with soft render
	 * Fix for the problem where the games dumped core
	 * when changing levels.
	 */
	memset(out, 0, (count + EXTRA_LUMP_VERTEXES) * sizeof(*out));

	*vertexes = out;
	*numvertexes = count;

	for (i = 0; i < count; i++, in++, out++)
	{
		out->position[0] = in->point[0];
		out->position[1] = in->point[1];
		out->position[2] = in->point[2];
	}
}

/*
=================
Mod_LoadLighting
=================
*/
static void
Mod_LoadLighting(byte **lightdata, int *size, const byte *mod_base, const lump_t *l)
{
	if (!l->filelen)
	{
		*lightdata = NULL;
		*size = 0;
		return;
	}

	*size = l->filelen;
	*lightdata = Hunk_Alloc(*size);
	memcpy(*lightdata, mod_base + l->fileofs, *size);
}

void
Mod_LoadSetSurfaceLighting(byte *lightdata, int size, msurface_t *out,
	const byte *styles, int lightofs)
{
	int i;

	/* lighting info */
	for (i = 0; i < MAXLIGHTMAPS; i++)
	{
		out->styles[i] = styles[i];
	}

	if (lightofs == -1 || lightdata == NULL || lightofs >= size)
	{
		out->samples = NULL;
	}
	else
	{
		out->samples = lightdata + lightofs;
	}
}

/*
 * Fills in s->texturemins[] and s->extents[]
 */
void
Mod_CalcSurfaceExtents(const int *surfedges, int numsurfedges, mvertex_t *vertexes, medge_t *edges,
	msurface_t *s)
{
	double mins[2], maxs[2];
	mtexinfo_t *tex;
	int i;

	mins[0] = mins[1] = 999999;
	maxs[0] = maxs[1] = -99999;

	tex = s->texinfo;

	for (i = 0; i < s->numedges; i++)
	{
		int e, j;
		mvertex_t *v;

		if ((s->firstedge + i) >= numsurfedges)
		{
			Com_Error(ERR_DROP, "%s: incorect edge value %d > %d",
					__func__, (s->firstedge + i), numsurfedges);
			return;
		}

		e = surfedges[s->firstedge + i];

		if (e >= 0)
		{
			v = &vertexes[edges[e].v[0]];
		}
		else
		{
			v = &vertexes[edges[-e].v[1]];
		}

		for (j = 0; j < 2; j++)
		{
			long double val;

			val = (long double)v->position[0] * tex->vecs[j][0] +
				  (long double)v->position[1] * tex->vecs[j][1] +
				  (long double)v->position[2] * tex->vecs[j][2] +
				  (long double)tex->vecs[j][3];

			if (val < mins[j])
			{
				mins[j] = val;
			}

			if (val > maxs[j])
			{
				maxs[j] = val;
			}
		}
	}

	for (i = 0; i < 2; i++)
	{
		int bmins, bmaxs;

		bmins = floor(mins[i] / (1 << s->lmshift));
		bmaxs = ceil(maxs[i] / (1 << s->lmshift));

		s->texturemins[i] = bmins * (1 << s->lmshift);
		s->extents[i] = (bmaxs - bmins) * (1 << s->lmshift);
		if (s->extents[i] < 16)
		{
			/* take at least one cache block */
			s->extents[i] = 16;
		}
	}
}

static void
Mod_LoadTexinfoQ2(const char *name, mtexinfo_t **texinfo, int *numtexinfo,
	const byte *mod_base, const lump_t *l, findimage_t find_image,
	struct image_s *notexture)
{
	xtexinfo_t *in;
	mtexinfo_t *out;
	int i, count;

	in = (void *)(mod_base + l->fileofs);

	if (l->filelen % sizeof(*in))
	{
		Com_Error(ERR_DROP, "%s: funny lump size in %s",
				__func__, name);
		return;
	}

	count = l->filelen / sizeof(*in);
	/* extra for skybox in soft render */
	out = Hunk_Alloc((count + EXTRA_LUMP_TEXINFO) * sizeof(*out));

	*texinfo = out;
	*numtexinfo = count;

	for ( i=0 ; i<count ; i++, in++, out++)
	{
		struct image_s *image;
		int j, next;
		char imagename[sizeof(in->texture) + 1];

		for (j = 0; j < 4; j++)
		{
			out->vecs[0][j] = in->vecs[0][j];
			out->vecs[1][j] = in->vecs[1][j];
		}

		out->flags = in->flags;

		next = LittleLong(in->nexttexinfo);
		if (next > 0)
		{
			out->next = *texinfo + next;
		}
		else
		{
			/*
			 * Fix for the problem where the game
			 * domed core when loading a new level.
			 */
			out->next = NULL;
		}

		memcpy(imagename, in->texture, sizeof(in->texture));
		/* add last zero if name is too long */
		imagename[sizeof(in->texture)] = 0;
		image = GetTexImage(imagename, find_image);
		if (!image)
		{
			Com_Printf("%s: Couldn't load %s\n",
				__func__, imagename);
			image = notexture;
		}

		out->image = image;
	}
}

/*
=================
Mod_LoadTexinfo

extra for skybox in soft render
=================
*/
static void
Mod_LoadTexinfo(const char *name, mtexinfo_t **texinfo, int *numtexinfo,
	const byte *mod_base, const lump_t *l, findimage_t find_image,
	struct image_s *notexture)
{
	int i;

	Mod_LoadTexinfoQ2(name, texinfo, numtexinfo, mod_base, l, find_image,
		notexture);

	// count animation frames
	for (i = 0; i < *numtexinfo; i++)
	{
		const mtexinfo_t *step;
		mtexinfo_t *out;

		out = (*texinfo) + i;
		out->numframes = 1;

		for (step = out->next; step && step != out; step = step->next)
		{
			out->numframes++;
		}
	}
}

/*
=================
Mod_LoadQEdges

extra is used for skybox, which adds 6 surfaces
=================
*/
static void
Mod_LoadQBSPEdges(const char *name, medge_t **edges, int *numedges,
	const byte *mod_base, const lump_t *l)
{
	dqedge_t *in;
	medge_t *out;
	int 	i, count;

	in = (void *)(mod_base + l->fileofs);
	if (l->filelen % sizeof(*in))
	{
		Com_Error(ERR_DROP, "%s: funny lump size in %s",
				__func__, name);
		return;
	}

	count = l->filelen / sizeof(*in);
	out = Hunk_Alloc((count + EXTRA_LUMP_EDGES) * sizeof(*out));

	*edges = out;
	*numedges = count;

	for (i = 0; i < count; i++, in++, out++)
	{
		out->v[0] = (unsigned int)in->v[0];
		out->v[1] = (unsigned int)in->v[1];
	}
}

/*
=================
Mod_LoadSurfedges
=================
*/
static void
Mod_LoadSurfedges(const char *name, int **surfedges, int *numsurfedges,
	const byte *mod_base, const lump_t *l)
{
	const int *in;
	int count;
	int *out;

	in = (void *)(mod_base + l->fileofs);

	if (l->filelen % sizeof(*in))
	{
		Com_Error(ERR_DROP, "%s: funny lump size in %s",
				__func__, name);
		return;
	}

	count = l->filelen / sizeof(*in);
	out = Hunk_Alloc((count + EXTRA_LUMP_SURFEDGES) * sizeof(*out));	// extra for skybox

	*surfedges = out;
	*numsurfedges = count;

	memcpy(out, in, count * sizeof(*in));
}

/*
===============
Mod_PointInLeaf
===============
*/
mleaf_t *
Mod_PointInLeaf(const vec3_t p, mnode_t *node)
{
	if (!node)
	{
		Com_Error(ERR_DROP, "%s: bad node.", __func__);
		return NULL;
	}

	while (1)
	{
		float d;
		cplane_t *plane;

		if (node->contents != CONTENTS_NODE)
		{
			return (mleaf_t *)node;
		}

		plane = node->plane;
		d = DotProduct(p, plane->normal) - plane->dist;

		if (d > 0)
		{
			node = node->children[0];
		}
		else
		{
			node = node->children[1];
		}
	}

	return NULL; /* never reached */
}

const void *
Mod_LoadBSPXFindLump(const bspx_header_t *bspx_header, const char *lumpname,
	int *plumpsize, const byte *mod_base)
{
	bspx_lump_t *lump;
	int i, numlumps;

	if (!bspx_header) {
		return NULL;
	}

	numlumps = LittleLong(bspx_header->numlumps);

	lump = (bspx_lump_t*)(bspx_header + 1);
	for (i = 0; i < numlumps; i++, lump++)
	{
		if (!strncmp(lump->lumpname, lumpname, sizeof(lump->lumpname)))
		{
			if (plumpsize)
			{
				*plumpsize = LittleLong(lump->filelen);
			}

			return mod_base + LittleLong(lump->fileofs);
		}
	}

	return NULL;
}

qboolean
Mod_ValidateBSPXQ3Patches(const byte *data, size_t size, int numsurfaces,
	size_t *numcells)
{
	bspx_q3patch_header_t header;
	size_t count, i, next_control, lastface = 0, cells = 0;
	int flags;

	if (!data || !numcells || numsurfaces < 0 || size < sizeof(header))
	{
		return false;
	}
	memcpy(&header, data, sizeof(header));
	flags = LittleLong(header.flags);
	if (LittleLong(header.version) != BSPX_Q3PATCH_VERSION ||
		(flags != 0 && flags != BSPX_Q3PATCH_DEFERRED) ||
		LittleLong(header.numpatches) <= 0)
	{
		return false;
	}
	count = LittleLong(header.numpatches);
	if (count > (size - sizeof(header)) / sizeof(bspx_q3patch_t))
	{
		return false;
	}
	next_control = sizeof(header) + count * sizeof(bspx_q3patch_t);
	for (i = 0; i < count; i++)
	{
		bspx_q3patch_t record;
		int width, height, firstface, facecount, offset;
		size_t vertices, bytes, j;

		memcpy(&record, data + sizeof(header) + i * sizeof(record), sizeof(record));
		width = LittleLong(record.surface.patch_width);
		height = LittleLong(record.surface.patch_height);
		firstface = LittleLong(record.firstface);
		facecount = LittleLong(record.numfaces);
		offset = LittleLong(record.control_offset);
		if (LittleLong(record.surface.type) != 2 ||
			width < 3 || width > 129 || !(width & 1) ||
			height < 3 || height > 129 || !(height & 1) ||
			LittleLong(record.surface.numverts) < width * height ||
			firstface < 0 || facecount != ((width - 1) / 2) * ((height - 1) / 2) *
				(flags == BSPX_Q3PATCH_DEFERRED ? 1 : 32) ||
			(size_t)firstface < lastface || firstface > numsurfaces ||
			facecount > numsurfaces - firstface ||
			offset < 0 || (size_t)offset != next_control)
		{
			return false;
		}
		vertices = (size_t)width * height;
		bytes = vertices * sizeof(q3drawvert_t);
		if (next_control > size || bytes > size - next_control)
		{
			return false;
		}
		for (j = 0; j < vertices; j++)
		{
			q3drawvert_t vert;
			int k;

			memcpy(&vert, data + next_control + j * sizeof(vert), sizeof(vert));
			for (k = 0; k < 3; k++)
			{
				if (!isfinite(LittleFloat(vert.xyz[k])) ||
					!isfinite(LittleFloat(vert.normal[k])))
				{
					return false;
				}
			}
			for (k = 0; k < 2; k++)
			{
				if (!isfinite(LittleFloat(vert.st[k])) ||
					!isfinite(LittleFloat(vert.lightmap[k])))
				{
					return false;
				}
			}
		}
		next_control += bytes;
		lastface = (size_t)firstface + facecount;
		cells += ((width - 1) / 2) * ((height - 1) / 2);
	}
	if (next_control != size)
	{
		return false;
	}
	*numcells = cells;
	return true;
}

static unsigned int
Mod_ReadBSPXFaceNormalIndex(const byte *data)
{
	int value;

	memcpy(&value, data, sizeof(value));
	return (unsigned int)LittleLong(value);
}

static qboolean
Mod_ApplyBSPXFaceNormals(model_t *model, const byte *data, size_t size)
{
	const byte *vectors, *indices;
	size_t count, corners, i, j;
	unsigned int numvectors;

	if (size < sizeof(int) || model->numsurfaces < 0)
	{
		return false;
	}

	numvectors = Mod_ReadBSPXFaceNormalIndex(data);
	size -= sizeof(int);
	if (numvectors > size / (3 * sizeof(float)))
	{
		return false;
	}

	vectors = data + sizeof(int);
	indices = vectors + (size_t)numvectors * 3 * sizeof(float);
	size -= (size_t)numvectors * 3 * sizeof(float);
	corners = 0;
	for (i = 0; i < (size_t)model->numsurfaces; i++)
	{
		if (model->surfaces[i].numedges < 0 ||
			(size_t)model->surfaces[i].numedges > size / (3 * sizeof(int)) - corners)
		{
			return false;
		}
		corners += model->surfaces[i].numedges;
	}
	if (corners != size / (3 * sizeof(int)) || size % (3 * sizeof(int)))
	{
		return false;
	}

	for (i = 0; i < corners; i++)
	{
		vec3_t normal;
		unsigned int index;
		float length;

		for (j = 0; j < 3; j++)
		{
			if (Mod_ReadBSPXFaceNormalIndex(indices + (i * 3 + j) * sizeof(int)) >= numvectors)
			{
				return false;
			}
		}
		index = Mod_ReadBSPXFaceNormalIndex(indices + i * 3 * sizeof(int));
		for (j = 0; j < 3; j++)
		{
			memcpy(&normal[j], vectors + ((size_t)index * 3 + j) * sizeof(float), sizeof(float));
			normal[j] = LittleFloat(normal[j]);
		}
		length = DotProduct(normal, normal);
		if (!isfinite(length) || length <= 0.0f)
		{
			return false;
		}
	}

	count = 0;
	for (i = 0; i < (size_t)model->numsurfaces; i++)
	{
		msurface_t *surface = &model->surfaces[i];
		mpoly_t *poly = surface->polys;

		if (!(surface->flags & SURF_DRAWTURB) && poly &&
			poly->numverts == surface->numedges)
		{
			for (j = 0; j < (size_t)surface->numedges; j++)
			{
				unsigned int index = Mod_ReadBSPXFaceNormalIndex(
					indices + (count + j) * 3 * sizeof(int));
				int k;

				for (k = 0; k < 3; k++)
				{
					float value;

					memcpy(&value, vectors + ((size_t)index * 3 + k) * sizeof(float),
						sizeof(value));
					poly->verts[j].normal[k] = LittleFloat(value);
				}
			}
		}
		count += surface->numedges;
	}
	return true;
}

void
Mod_LoadBSPXFaceNormals(model_t *model, const bspx_header_t *bspx_header,
	const byte *mod_base)
{
	const byte *data;
	int size;

	data = Mod_LoadBSPXFindLump(bspx_header, "FACENORMALS", &size, mod_base);
	if (data && !Mod_ApplyBSPXFaceNormals(model, data, size))
	{
		Com_Printf("%s: ignoring invalid FACENORMALS in %s\n", __func__, model->name);
	}
}

const bspx_header_t *
Mod_LoadBSPX(int filesize, const byte *mod_base)
{
	const bspx_header_t *xheader;
	const dheader_t *header;
	int i, numlumps, xofs;
	bspx_lump_t *lump;

	/* find end of last lump */
	header = (dheader_t*)mod_base;
	xofs = 0;

	for (i = 0; i < HEADER_LUMPS; i++)
	{
		xofs = Q_max(xofs,
			(header->lumps[i].fileofs + header->lumps[i].filelen + 3) & ~3);
	}

	if (xofs + sizeof(bspx_header_t) > filesize)
	{
		return NULL;
	}

	xheader = (bspx_header_t*)(mod_base + xofs);
	if (LittleLong(xheader->ident) != BSPXHEADER)
	{
		Com_Printf("%s: Incorrect header ident.\n", __func__);
		return NULL;
	}

	numlumps = LittleLong(xheader->numlumps);

	if (numlumps < 0 ||
		(xofs + sizeof(bspx_header_t) + numlumps * sizeof(bspx_lump_t)) > filesize)
	{
		return NULL;
	}

	// byte-swap and check sanity
	lump = (bspx_lump_t*)(xheader + 1); // lumps immediately follow the header
	for (i = 0; i < numlumps; i++, lump++)
	{
		int fileofs, filelen;

		fileofs = LittleLong(lump->fileofs);
		filelen = LittleLong(lump->filelen);
		if (fileofs < 0 || filelen < 0 || (fileofs + filelen) > filesize)
		{
			return NULL;
		}
	}

	// success
	return xheader;
}

/* Extension to support lightmaps that aren't tied to texture scale. */
int
Mod_LoadBSPXDecoupledLM(const dlminfo_t* lminfos, int surfnum, msurface_t *out)
{
	int lmwidth, lmheight, i;
	const dlminfo_t *lminfo;
	float v0, v1;

	if (lminfos == NULL)
	{
		return -1;
	}

	lminfo = lminfos + surfnum;

	lmwidth = LittleShort(lminfo->lmwidth);
	lmheight = LittleShort(lminfo->lmheight);

	if (lmwidth <= 0 || lmheight <= 0)
	{
		return -1;
	}

	for (i = 0; i < 2; i++)
	{
		int j;

		for (j = 0; j < 4; j++)
		{
			out->lmvecs[i][j] = LittleFloat(lminfo->vecs[i][j]);
		}
	}

	out->extents[0] = (short)(lmwidth - 1);
	out->extents[1] = (short)(lmheight - 1);
	out->lmshift = 0;
	out->texturemins[0] = 0;
	out->texturemins[1] = 0;

	v0 = VectorLength(out->lmvecs[0]);
	out->lmvlen[0] = v0 > 0.0f ? 1.0f / v0 : 0.0f;

	v1 = VectorLength(out->lmvecs[1]);
	out->lmvlen[1] = v1 > 0.0f ? 1.0f / v1 : 0.0f;

	return LittleLong(lminfo->lightofs);
}

static void
Mod_LoadQBSPMarksurfaces(const char *name, msurface_t ***marksurfaces, unsigned int *nummarksurfaces,
	msurface_t *surfaces, int numsurfaces, const byte *mod_base, const lump_t *l)
{
	int i, count;
	const unsigned int *in;
	msurface_t **out;

	in = (void *)(mod_base + l->fileofs);

	if (l->filelen % sizeof(*in))
	{
		Com_Error(ERR_DROP, "%s: funny lump size in %s",
				__func__, name);
		return;
	}

	count = l->filelen / sizeof(*in);
	out = Hunk_Alloc(count * sizeof(*out));

	*marksurfaces = out;
	*nummarksurfaces = count;

	for (i = 0; i < count; i++)
	{
		int j;
		j = in[i];

		if (j >= numsurfaces)
		{
			Com_Error(ERR_DROP, "%s: bad surface number",
					__func__);
			return;
		}

		out[i] = surfaces + j;
	}
}

void
Mod_LoadQBSPLeafs(const char *name, mleaf_t **leafs, int *numleafs,
	msurface_t **marksurfaces, unsigned int nummarksurfaces,
	int *numclusters, const byte *mod_base, const lump_t *l)
{
	dqleaf_t *in;
	mleaf_t *out;
	int i, j, count;

	in = (void *)(mod_base + l->fileofs);

	if (l->filelen % sizeof(*in))
	{
		Com_Error(ERR_DROP, "%s: funny lump size in %s",
				__func__, name);
		return;
	}

	count = l->filelen / sizeof(*in);
	out = Hunk_Alloc((count + EXTRA_LUMP_LEAFS) * sizeof(*out));

	*leafs = out;
	*numleafs = count;
	*numclusters = 0;

	for (i = 0; i < count; i++, in++, out++)
	{
		unsigned int firstleafface;

		for (j = 0; j < 3; j++)
		{
			out->minmaxs[j] = in->mins[j];
			out->minmaxs[3 + j] = in->maxs[j];
		}

		out->contents = in->contents;
		out->cluster = in->cluster;
		out->area = in->area;

		firstleafface = in->firstleafface;
		out->nummarksurfaces = in->numleaffaces;

		out->firstmarksurface = marksurfaces + firstleafface;
		if ((firstleafface + out->nummarksurfaces) > nummarksurfaces)
		{
			Com_Error(ERR_DROP, "%s: wrong marksurfaces position in %s",
				__func__, name);
			return;
		}

		if (out->cluster >= *numclusters)
		{
			*numclusters = out->cluster + 1;
		}
	}
}

/* Need to clean */
struct rctx_s {
	const byte *data;
	int ofs, size;
};

static byte
Mod_LoadBSPXReadByte(struct rctx_s *ctx)
{
	if ((ctx->ofs < 0) || (ctx->ofs >= ctx->size))
	{
		Com_Error(ERR_DROP, "%s: Read from outside %d\n",
			__func__, ctx->ofs);
		return 0;
	}

	return ctx->data[ctx->ofs++];
}

static int
Mod_LoadBSPXReadInt(struct rctx_s *ctx)
{
	int r = (int)Mod_LoadBSPXReadByte(ctx) << 0;
		r|= (int)Mod_LoadBSPXReadByte(ctx) << 8;
		r|= (int)Mod_LoadBSPXReadByte(ctx) << 16;
		r|= (int)Mod_LoadBSPXReadByte(ctx) << 24;
	return r;
}

static float
Mod_LoadBSPXReadFloat(struct rctx_s *ctx)
{
	union {float f; int i;} u;
	u.i = Mod_LoadBSPXReadInt(ctx);
	return u.f;
}

static bspxlightgrid_t *
Mod_LoadBSPXLightGrid(const bspx_header_t *bspx_header, const byte *mod_base)
{
	vec3_t step, mins;
	int size[3];
	bspxlightgrid_t *grid;
	unsigned int numstyles, numnodes, numleafs, rootnode;
	unsigned int nodestart, leafsamps = 0, i, j, k, s;
	struct bspxlgsamp_s *samp;
	struct rctx_s ctx = {0};

	ctx.data = Mod_LoadBSPXFindLump(bspx_header, "LIGHTGRID_OCTREE", &ctx.size, mod_base);
	if (!ctx.data)
	{
		return NULL;
	}

	for (j = 0; j < 3; j++)
	{
		step[j] = Mod_LoadBSPXReadFloat(&ctx);
	}

	for (j = 0; j < 3; j++)
	{
		size[j] = Mod_LoadBSPXReadInt(&ctx);
	}

	for (j = 0; j < 3; j++)
	{
		mins[j] = Mod_LoadBSPXReadFloat(&ctx);
	}

	numstyles = Mod_LoadBSPXReadByte(&ctx);	//urgh, misaligned the entire thing
	rootnode = Mod_LoadBSPXReadInt(&ctx);
	numnodes = Mod_LoadBSPXReadInt(&ctx);
	nodestart = ctx.ofs;
	ctx.ofs += (3 + 8) * 4 * numnodes;
	numleafs = Mod_LoadBSPXReadInt(&ctx);
	for (i = 0; i < numleafs; i++)
	{
		unsigned int lsz[3];
		ctx.ofs += 3 * 4;
		for (j = 0; j < 3; j++)
		{
			lsz[j] = Mod_LoadBSPXReadInt(&ctx);
		}

		j = lsz[0] * lsz[1] * lsz[2];
		leafsamps += j;
		while (j --> 0)
		{
			// this loop is annonying, memcpy dreams...
			s = Mod_LoadBSPXReadByte(&ctx);
			if (s == 255)
				continue;
			ctx.ofs += s * 4;
		}
	}

	grid = Hunk_Alloc(sizeof(*grid) + sizeof(*grid->leafs)*numleafs +
		sizeof(*grid->nodes)*numnodes + sizeof(struct bspxlgsamp_s)*leafsamps);
	memset(grid, 0xcc, sizeof(*grid) + sizeof(*grid->leafs)*numleafs +
		sizeof(*grid->nodes)*numnodes + sizeof(struct bspxlgsamp_s)*leafsamps);
	grid->leafs = (void*)(grid+1);
	grid->nodes = (void*)(grid->leafs + numleafs);
	samp = (void*)(grid->nodes+numnodes);

	for (j = 0; j < 3; j++)
	{
		grid->gridscale[j] = 1 / step[j];	//prefer it as a multiply
	}

	VectorCopy(mins, grid->mins);
	VectorCopy(size, grid->count);
	grid->numnodes = numnodes;
	grid->numleafs = numleafs;
	grid->rootnode = rootnode;
	(void)numstyles;

	//rewind to the nodes. *sigh*
	ctx.ofs = nodestart;
	for (i = 0; i < numnodes; i++)
	{
		for (j = 0; j < 3; j++)
		{
			grid->nodes[i].mid[j] = Mod_LoadBSPXReadInt(&ctx);
		}

		for (j = 0; j < 8; j++)
		{
			grid->nodes[i].child[j] = Mod_LoadBSPXReadInt(&ctx);
		}
	}

	ctx.ofs += 4;
	for (i = 0; i < numleafs; i++)
	{
		for (j = 0; j < 3; j++)
		{
			grid->leafs[i].mins[j] = Mod_LoadBSPXReadInt(&ctx);
		}

		for (j = 0; j < 3; j++)
		{
			grid->leafs[i].size[j] = Mod_LoadBSPXReadInt(&ctx);
		}

		grid->leafs[i].rgbvalues = samp;

		j = grid->leafs[i].size[0] * grid->leafs[i].size[1] * grid->leafs[i].size[2];
		while (j --> 0)
		{
			s = Mod_LoadBSPXReadByte(&ctx);
			if (s == 0xff)
			{
				memset(samp, 0xff, sizeof(*samp));
			}
			else
			{
				for (k = 0; k < s; k++)
				{
					if (k >= 4)
					{
						Mod_LoadBSPXReadInt(&ctx);
					}
					else
					{
						samp->map[k].style = Mod_LoadBSPXReadByte(&ctx);
						samp->map[k].rgb[0] = Mod_LoadBSPXReadByte(&ctx);
						samp->map[k].rgb[1] = Mod_LoadBSPXReadByte(&ctx);
						samp->map[k].rgb[2] = Mod_LoadBSPXReadByte(&ctx);
					}
				}

				for (; k < 4; k++)
				{
					samp->map[k].style = (byte)~0u;
					samp->map[k].rgb[0] =
					samp->map[k].rgb[1] =
					samp->map[k].rgb[2] = 0;
				}
			}
			samp++;
		}
	}

	if (ctx.ofs != ctx.size)
	{
		grid = NULL;
	}

	return grid;
}

const bspx_header_t *
Mod_LoadSectionsBeforeFacesExtra(const byte *mod_base, size_t modfilelen,
	model_t *mod, findimage_t find_image, struct image_s *notexture, size_t extra_hunk)
{
	int lightgridsize = 0, hunkSize;
	const bspx_header_t *bspx_header;
	const dheader_t *header;

	header = (dheader_t *)mod_base;

	/* check for BSPX extensions */
	bspx_header = Mod_LoadBSPX(modfilelen, mod_base);
	{
		const byte *patches;
		int patchsize = 0;
		size_t cells;

		patches = Mod_LoadBSPXFindLump(bspx_header, BSPX_Q3PATCH_NAME,
			&patchsize, mod_base);
		if (patches)
		{
			if (!Mod_ValidateBSPXQ3Patches(patches, patchsize,
				header->lumps[LUMP_FACES].filelen / sizeof(dqface_t), &cells))
			{
				Com_Error(ERR_DROP, "%s: invalid Q3 patch data in %s", __func__, mod->name);
				return NULL;
			}
			mod->q3_surface_visibility = true;
		}
	}

	// calculate the needed hunksize from the lumps
	hunkSize = Mod_CalcNonModelLumpHunkSize(mod_base, header);

	hunkSize += Mod_CalcLumpHunkSize(&header->lumps[LUMP_MODELS],
		sizeof(dmodel_t), sizeof(model_t), 0);

	/* Get size of octree on disk, need to recheck real size */
	if (Mod_LoadBSPXFindLump(bspx_header, "LIGHTGRID_OCTREE", &lightgridsize, mod_base))
	{
		hunkSize += lightgridsize * 4;
	}

	if (hunkSize < 0 || hunkSize > INT_MAX - 64 ||
		extra_hunk > (size_t)(INT_MAX - 64 - hunkSize))
	{
		Com_Error(ERR_DROP, "%s: %s has oversized patch data", __func__, mod->name);
		return NULL;
	}
	if (extra_hunk)
	{
		hunkSize += extra_hunk + 64;
	}
	mod->extradata = Hunk_Begin(hunkSize);

	if (bspx_header)
	{
		mod->grid = Mod_LoadBSPXLightGrid(bspx_header, mod_base);
	}
	else
	{
		mod->grid = NULL;
	}

	mod->type = mod_brush;

	Mod_LoadVertexes(mod->name, &mod->vertexes, &mod->numvertexes, mod_base,
		&header->lumps[LUMP_VERTEXES]);
	Mod_LoadQBSPEdges(mod->name, &mod->edges, &mod->numedges,
		mod_base, &header->lumps[LUMP_EDGES]);
	Mod_LoadSurfedges(mod->name, &mod->surfedges, &mod->numsurfedges,
		mod_base, &header->lumps[LUMP_SURFEDGES]);
	Mod_LoadLighting(&mod->lightdata, &mod->numlightdata, mod_base,
		&header->lumps[LUMP_LIGHTING]);
	Mod_LoadPlanes(mod->name, &mod->planes, &mod->numplanes,
		mod_base, &header->lumps[LUMP_PLANES]);
	Mod_LoadTexinfo(mod->name, &mod->texinfo, &mod->numtexinfo,
		mod_base, &header->lumps[LUMP_TEXINFO], find_image, notexture);

	return bspx_header;
}

const bspx_header_t *
Mod_LoadSectionsBeforeFaces(const byte *mod_base, size_t modfilelen,
	model_t *mod, findimage_t find_image, struct image_s *notexture)
{
	return Mod_LoadSectionsBeforeFacesExtra(mod_base, modfilelen, mod,
		find_image, notexture, 0);
}

static void
Mod_LoadSubmodels(model_t *loadmodel, const byte *mod_base, const lump_t *l)
{
	dmodel_t *in;
	model_t *out;
	int i, j, count;

	in = (void *)(mod_base + l->fileofs);

	if (l->filelen % sizeof(*in))
	{
		Com_Error(ERR_DROP, "%s: funny lump size in %s",
				__func__, loadmodel->name);
		return;
	}

	count = l->filelen / sizeof(*in);
	out = Hunk_Alloc(count * sizeof(*out));

	loadmodel->submodels = out;
	loadmodel->numsubmodels = count;

	for (i = 0; i < count; i++, in++, out++)
	{
		if (i == 0)
		{
			/* copy parent as template for first model */
			memcpy(out, loadmodel, sizeof(*out));
		}
		else
		{
			/* copy first as template for model */
			memmove(out, loadmodel->submodels, sizeof(*out));
		}

		Com_sprintf (out->name, sizeof(out->name), "*%d", i);

		for (j = 0; j < 3; j++)
		{
			/* spread the mins / maxs by a pixel */
			out->mins[j] = in->mins[j] - 1;
			out->maxs[j] = in->maxs[j] + 1;
			out->origin[j] = in->origin[j];
		}

		out->radius = Mod_RadiusFromBounds(out->mins, out->maxs);
		out->firstnode = in->headnode;
		out->firstmodelsurface = in->firstface;
		out->nummodelsurfaces = in->numfaces;
		/* visleafs */
		out->numleafs = 0;
		/* check limits */
		if (out->firstnode >= loadmodel->numnodes)
		{
			Com_Error(ERR_DROP, "%s: Inline model %i has bad firstnode",
					__func__, i);
			return;
		}
	}
}

void
Mod_LoadSectionsAfterFaces(const byte *mod_base, model_t *mod)
{
	const dheader_t *header;

	header = (dheader_t *)mod_base;

	Mod_LoadQBSPMarksurfaces(mod->name, &mod->marksurfaces, &mod->nummarksurfaces,
		mod->surfaces, mod->numsurfaces, mod_base, &header->lumps[LUMP_LEAFFACES]);
	Mod_LoadVisibility(mod->name, &mod->vis, &mod->numvisibility, mod_base,
		&header->lumps[LUMP_VISIBILITY]);
	Mod_LoadQBSPLeafs(mod->name, &mod->leafs, &mod->numleafs,
		mod->marksurfaces, mod->nummarksurfaces, &mod->numclusters,
		mod_base, &header->lumps[LUMP_LEAFS]);
	Mod_LoadQBSPNodes(mod->name, mod->planes, mod->numplanes, mod->leafs,
		mod->numleafs, &mod->nodes, &mod->numnodes, mod->mins, mod->maxs,
		mod_base, &header->lumps[LUMP_NODES], header->ident);
	Mod_LoadSubmodels(mod, mod_base, &header->lumps[LUMP_MODELS]);
	mod->numframes = 2; /* regular and alternate animation */

	if (mod->vis && mod->numclusters != mod->vis->numclusters)
	{
		Com_Error(ERR_DROP, "%s: Map %s has incorrect number of clusters %d != %d",
			__func__, mod->name, mod->numclusters, mod->vis->numclusters);
		return;
	}

	Mod_VisRealloc(mod);
}

static int
calcTexinfoAndQFacesSize(const byte *mod_base, const lump_t *fl, const lump_t *tl)
{
	dqface_t* face_in = (void *)(mod_base + fl->fileofs);
	const xtexinfo_t* texinfo_in = (void *)(mod_base + tl->fileofs);

	if (fl->filelen % sizeof(*face_in) || tl->filelen % sizeof(*texinfo_in))
	{
		// will error out when actually loading it
		return 0;
	}

	int ret = 0;

	int face_count = fl->filelen / sizeof(*face_in);
	int texinfo_count = tl->filelen / sizeof(*texinfo_in);

	{
		int baseSize = (face_count + EXTRA_LUMP_FACES) * sizeof(msurface_t);
		baseSize = (baseSize + 31) & ~31;
		ret += baseSize;

		int ti_size = texinfo_count * sizeof(mtexinfo_t);
		ti_size = (ti_size + 31) & ~31;
		ret += ti_size;
	}

	int numWarpFaces = 0;

	for (int surfnum = 0; surfnum < face_count; surfnum++, face_in++)
	{
		unsigned int numverts = face_in->numedges;
		int ti = face_in->texinfo;
		int texFlags = texinfo_in[ti].flags;
		if ((ti < 0) || (ti >= texinfo_count))
		{
			return 0; // will error out
		}

		/* set the drawing flags */
		if (texFlags & SURF_WARP)
		{
			if (numverts > 60)
			{
				return 0; // will error out in R_SubdividePolygon()
			}

			// R_SubdivideSurface(out, loadmodel); /* cut up polygon for warps */
			// for each (pot. recursive) call to R_SubdividePolygon():
			//   sizeof(mpoly_t) + ((numverts - 4) + 2) * sizeof(mvtx_t)

			// this is tricky, how much is allocated depends on the size of the surface
			// which we don't know (we'd need the vertices etc to know, but we can't load
			// those without allocating...)
			// so we just count warped faces and use a generous estimate below

			++numWarpFaces;
		}
		else
		{
			// LM_BuildPolygonFromSurface(out);
			// => poly = Hunk_Alloc(sizeof(mpoly_t) + (numverts - 4) * sizeof(mvtx_t));
			int polySize = sizeof(mpoly_t) + (numverts - 4) * sizeof(mvtx_t);
			polySize = (polySize + 31) & ~31;
			ret += polySize;
		}
	}

	// yeah, this is a bit hacky, but it looks like for each warped face
	// 256-55000 bytes are allocated (usually on the lower end),
	// so just assume 48k per face to be safe
	ret += numWarpFaces * 49152;

	return ret;
}

int
Mod_CalcNonModelLumpHunkSize(const byte *mod_base, const dheader_t *header)
{
	int hunkSize = 0;

	hunkSize += Mod_CalcLumpHunkSize(&header->lumps[LUMP_VERTEXES],
		sizeof(dvertex_t), sizeof(mvertex_t), EXTRA_LUMP_VERTEXES);
	hunkSize += Mod_CalcLumpHunkSize(&header->lumps[LUMP_EDGES],
		sizeof(dqedge_t), sizeof(medge_t), EXTRA_LUMP_EDGES);
	hunkSize += calcTexinfoAndQFacesSize(mod_base,
		&header->lumps[LUMP_FACES], &header->lumps[LUMP_TEXINFO]);
	hunkSize += Mod_CalcLumpHunkSize(&header->lumps[LUMP_LEAFFACES],
		sizeof(int), sizeof(msurface_t *), 0); // yes, out is indeed a pointer!
	hunkSize += Mod_CalcLumpHunkSize(&header->lumps[LUMP_LEAFS],
		sizeof(dqleaf_t), sizeof(mleaf_t), 0);
	hunkSize += Mod_CalcLumpHunkSize(&header->lumps[LUMP_NODES],
		sizeof(dqnode_t), sizeof(mnode_t), EXTRA_LUMP_NODES);
	hunkSize += Mod_CalcLumpHunkSize(&header->lumps[LUMP_SURFEDGES],
		sizeof(int), sizeof(int), EXTRA_LUMP_SURFEDGES);
	hunkSize += Mod_CalcLumpHunkSize(&header->lumps[LUMP_LIGHTING],
		1, 1, 0);
	hunkSize += Mod_CalcLumpHunkSize(&header->lumps[LUMP_PLANES],
		sizeof(dplane_t), sizeof(cplane_t), EXTRA_LUMP_PLANES);
	hunkSize += Mod_CalcLumpHunkSize(&header->lumps[LUMP_VISIBILITY],
		1, 1, 0);

	hunkSize += 5000000; // and 5MB extra just in case

	return hunkSize;
}
