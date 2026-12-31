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
 * Header shared between different refreshers (but not with client)
 *
 * =======================================================================
 */

#ifndef SRC_CLIENT_REFRESH_REF_SHARED_H_
#define SRC_CLIENT_REFRESH_REF_SHARED_H_

#include "../vid/header/ref.h"
#include "../../common/header/cmodel.h"

#ifdef _MSC_VER

	#include <malloc.h>

	#define YQ2_VLA(TYPE, VARNAME, NUMELEMS) \
		TYPE * VARNAME = (TYPE *) _malloca(sizeof(TYPE) * NUMELEMS)
	#define YQ2_VLAFREE(VARNAME) \
		_freea(VARNAME); VARNAME=NULL;

#else // other compilers hopefully support C99 VLAs (gcc/mingw and clang do)

	#define YQ2_VLA(TYPE, VARNAME, NUMELEMS) \
		TYPE VARNAME[NUMELEMS]
	#define YQ2_VLAFREE(VARNAME)

#endif

#define ROUNDUP(a, b) (((a) + ((b)-1)) & ~((b)-1))

/*
 * skins will be outline flood filled and mip mapped
 * pics and sprites with alpha will be outline flood filled
 * pic won't be mip mapped
 *
 * model skin
 * sprite frame
 * wall texture
 * pic
 */
typedef enum
{
	it_skin,
	it_sprite,
	it_wall,
	it_pic,
	it_sky
} imagetype_t;

typedef enum
{
	mod_bad,
	mod_brush,
	mod_sprite,
	mod_alias
} modtype_t;

typedef enum
{
	rserr_ok,
	rserr_invalid_mode,
	rserr_unknown
} rserr_t;

#define MAX_LBM_WIDTH 512
#define DEFAULT_NOLERP_LIST "pics/conchars.* pics/ch1.* pics/ch2. pics/ch3.*"
#define DEFAULT_LMSHIFT 4
#define BACKFACE_EPSILON	0.01

#define MAX_MOD_KNOWN (MAX_MODELS * 2)
#define MAX_TEXTURES (MAX_IMAGES * 4)
#define MAX_FONTCODE 0x2000

extern void R_Printf(int level, const char* msg, ...) PRINTF_ATTR(2, 3);

/* Shared images load */
typedef struct image_s* (*loadimage_t)(const char *name, byte *pic, int width, int realwidth,
	int height, int realheight, size_t data_size, imagetype_t type, int bits);
extern void FixFileExt(const char *origname, const char *ext, char *filename, size_t size);
extern void GetPCXInfo(const char *origname, int *width, int *height);
extern void GetWalInfo(const char *name, int *width, int *height);
extern void GetM8Info(const char *name, int *width, int *height);
extern void GetM32Info(const char *name, int *width, int *height);
extern void GetSWLInfo(const char *name, int *width, int *height);

extern qboolean LoadSTB(const char *origname, const char* type, byte **pic, int *width, int *height);
extern qboolean ResizeSTB(const byte *input_pixels, int input_width, int input_height,
			  byte *output_pixels, int output_width, int output_height);
extern void SmoothColorImage(unsigned *dst, size_t width, size_t height, size_t rstep);
extern void scale2x(const byte *src, byte *dst, int width, int height);
extern void scale3x(const byte *src, byte *dst, int width, int height);

/* Shared models struct */

enum {
	SIDE_FRONT = 0,
	SIDE_BACK = 1,
	SIDE_ON = 2
};

// FIXME: differentiate from texinfo SURF_ flags
enum {
	SURF_PLANEBACK = 0x02,
	SURF_DRAWSKY = 0x04, // sky brush face
	SURF_DRAWTURB = 0x10,
	SURF_DRAWBACKGROUND = 0x40,
	SURF_UNDERWATER = 0x80
};

/* in memory representation */

typedef struct mvertex_s
{
	vec3_t	position;
} mvertex_t;

typedef struct medge_s
{
	unsigned int	v[2];
	/* used in soft only */
	unsigned int	cachededgeoffset;
} medge_t;

typedef struct mtexinfo_s
{
	float	vecs[2][4];
	int	flags;
	int	numframes;
	struct mtexinfo_s	*next; /* animation chain */
	struct image_s	*image;
} mtexinfo_t;

#define	CONTENTS_NODE	-1
typedef struct mnode_s
{
	/* common with leaf */
	int		contents;	/* CONTENTS_NODE, to differentiate from leafs */
	int		visframe;	/* node needs to be traversed if current */

	float		minmaxs[6];	/* for bounding box culling */

	struct mnode_s	*parent;

	/* node specific */
	cplane_t	*plane;
	struct mnode_s	*children[2];

	unsigned int	firstsurface;
	unsigned int	numsurfaces;
} mnode_t;

typedef struct mleaf_s
{
	/* common with leaf */
	int		contents;	/* CONTENTS_NODE, to differentiate from leafs */
	int		visframe;	/* node needs to be traversed if current */

	float		minmaxs[6];	/* for bounding box culling */

	struct mnode_s	*parent;

	/* leaf specific */
	int		cluster;
	int		area;

	struct msurface_s	**firstmarksurface;
	unsigned int nummarksurfaces;
	int		key;	/* BSP sequence number for leaf's contents */
} mleaf_t;

/*
 * used for vertex array elements when drawing brushes, sprites, sky and more
 * (ok, it has the layout used for rendering brushes, but is not used there)
 */
typedef struct mvtx_s {
	vec3_t	pos;
	float	texCoord[2];
	float	lmTexCoord[2]; /* lightmap texture coordinate (sometimes unused) */
	vec3_t	normal;
	int	lightFlags; /* bit i set means: dynlight i affects surface */
} mvtx_t;

typedef struct mq3patch_s
{
	mvtx_t control[9];
} mq3patch_t;

typedef struct mpoly_s
{
	struct mpoly_s	*next;
	struct mpoly_s	*chain;
	int	numverts;
	int	flags; /* for SURF_UNDERWATER (not needed anymore?) */
	mvtx_t	verts[4]; /* variable sized */
} mpoly_t;

/* soft render specific surface cache */
typedef struct surfcache_s
{
	struct surfcache_s	*next;
	struct surfcache_s	**owner;   /* NULL is an empty chunk of memory */
	int	lightadj[MAXLIGHTMAPS];    /* checked for strobe flush */
	int	dlight;
	int	size;                      /* including header */
	unsigned	width;
	unsigned	height;            /* DEBUG only needed for debug */
	float	mipscale;
	struct image_s	*image;
	byte	data[4];               /* width * height elements */
} surfcache_t;

typedef struct msurface_s
{
	int	visframe;                  /* should be drawn when node is crossed */

	cplane_t	*plane;
	int	flags;

	int	firstedge;                 /* look up in model->surfedges[], negative numbers */
	int	numedges;                  /* are backwards edges */

	short	texturemins[2];
	short	extents[2];
	short	lmshift;

	int	light_s, light_t;           /* lightmap coordinates */
	int	dlight_s, dlight_t;         /* lightmap coordinates for dynamic lightmaps */

	mpoly_t	*polys;                 /* multiple if warped */
	mq3patch_t *q3patch;
	qboolean q3patch_skip;
	struct msurface_s	*texturechain;
	struct msurface_s	*lightmapchain;
	int lmchain_frame;	// avoids adding this surface twice to the lightmap chain

	mtexinfo_t	*texinfo;

	/* decoupled lm */
	float	lmvecs[2][4];
	float	lmvlen[2];

	/* lighting info */
	int	dlightframe;
	int	dlightbits;
	qboolean dirty_lightmap;	// lightmap has dynamic lights from previous frame (mtex only)

	int	lightmaptexturenum;
	byte	styles[MAXLIGHTMAPS];
	byte	*samples;                /* [numstyles*surfsize] */

	/* unused in gl* renders */
	float	cached_light[MAXLIGHTMAPS];       /* values currently used in lightmap */

	/* used in soft only */
	struct msurface_s	*nextalphasurface;
	struct surfcache_s	*cachespots[MIPLEVELS]; /* surface generation data */
} msurface_t;

#define LIGHTMAP_BYTES	4
/* BSPX Light octtree */
#define LGNODE_LEAF		(1u<<31)
#define LGNODE_MISSING	(1u<<30)

/* this uses an octtree to trim samples. */
typedef struct bspxlgnode_s
{
	int mid[3];
	unsigned int child[8];
} bspxlgnode_t;

typedef struct bspxlglightstyle_s
{
	byte style;
	byte rgb[3];
} bspxlglightstyle_t;

typedef struct bspxlgsamp_s
{
	bspxlglightstyle_t map[4];
} bspxlgsamp_t;

typedef struct bspxlgleaf_s
{
	int mins[3];
	int size[3];
	bspxlgsamp_t *rgbvalues;
} bspxlgleaf_t;

typedef struct
{
	vec3_t gridscale;
	unsigned int count[3];
	vec3_t mins;
	unsigned int styles;

	unsigned int rootnode;

	unsigned int numnodes;
	bspxlgnode_t *nodes;
	unsigned int numleafs;
	bspxlgleaf_t *leafs;
} bspxlightgrid_t;

typedef struct model_s
{
	char name[MAX_QPATH];

	int registration_sequence;

	modtype_t type;
	int numframes;

	int flags;

	/* volume occupied by the model graphics */
	vec3_t mins, maxs;
	float radius;

	/* brush model */
	int firstmodelsurface, nummodelsurfaces;
	int lightmap; /* only for submodels */
	qboolean q3_surface_visibility;

	int numsubmodels;
	struct model_s *submodels;

	int numplanes;
	cplane_t *planes;

	int numleafs; /* number of visible leafs, not counting 0 */
	mleaf_t *leafs;

	int numvertexes;
	mvertex_t *vertexes;

	int numedges;
	medge_t *edges;

	int numnodes;
	int firstnode;
	mnode_t *nodes;

	int numtexinfo;
	mtexinfo_t *texinfo;

	int numsurfaces;
	msurface_t *surfaces;

	int numsurfedges;
	int *surfedges;

	unsigned int nummarksurfaces;
	msurface_t **marksurfaces;

	int numvisibility;
	int numclusters;
	dvis_t *vis;

	byte *lightdata;
	int numlightdata;

	/* for alias models and skins */
	struct image_s **skins;
	int numskins;

	int extradatasize;
	void *extradata;

	/* submodules */
	vec3_t origin;	/* for sounds or lights */

	/* octree  */
	bspxlightgrid_t *grid;
} model_t;

/* screen size info */
extern refdef_t r_newrefdef;
extern viddef_t vid;

/* vis cluster/frame */
extern int r_viewcluster, r_oldviewcluster;
extern int r_visframecount;
extern int r_currentkey;
/* sequence # of current frame since Quake started */
extern int r_framecount;

/* lightmap */
#define BLOCK_WIDTH 1024
#define BLOCK_HEIGHT 1024

/* scrap */
/*
=============================================================================

  scrap allocation

  Allocate all the little status bar objects into a single texture
  to crutch up inefficient hardware / drivers

=============================================================================
*/
#define SCRAP_WIDTH (BLOCK_WIDTH * 2)
#define SCRAP_HEIGHT (BLOCK_HEIGHT * 2)
/* define 4 scrap textures MAX_SCRAPS_NOLERP < MAX_SCRAPS */
#define MAX_SCRAPS_NOLERP 2
#define MAX_SCRAPS 4

qboolean CommonAllocBlock(int *allocated, size_t alloc_width, size_t alloc_height,
	unsigned w, unsigned h, int *x, int *y);
unsigned *Scrap_Upload(int texnum);
int Scrap_AllocBlock(unsigned w, unsigned h, int *x, int *y, const unsigned *pic,
	int scrap_offset);
void Scrap_Init(void);

/* Shared models func */
typedef struct image_s* (*findimage_t)(const char *name, imagetype_t type);
extern void *Mod_LoadModel(const char *mod_name, const void *buffer, int modfilelen,
	vec3_t mins, vec3_t maxs, struct image_s ***skins, int *numskins,
	findimage_t find_image, modtype_t *type);
extern int Mod_ReLoadSkins(const char *name, struct image_s **skins, findimage_t find_image,
	void *extradata, modtype_t type);
extern struct image_s *GetSkyImage(const char *skyname, const char* surfname,
	qboolean palettedtexture, findimage_t find_image);
extern struct image_s *GetTexImage(const char *name, findimage_t find_image);
extern struct image_s *R_FindPic(const char *name, findimage_t find_image);
extern void R_PicPathCacheClean(void);
extern qboolean R_PicIgnored(const char *name);
extern struct image_s *R_LoadConsoleChars(findimage_t find_image);
extern unsigned R_NextUTF8Code(const char **curr);
extern void R_FloodFillSkin(byte *skin, int skinwidth, int skinheight, const unsigned *table_8to24);
extern unsigned *R_Convert8to32(const byte *data, size_t width, size_t height, const unsigned *table_8to24);
extern void R_Convert8to32Solid(const byte *src, unsigned *dst, size_t size,
	const unsigned *table_8to24);
extern struct image_s *R_LoadImage(const char *name, const char* namewe, const char *ext,
	imagetype_t type, loadimage_t load_image);
extern void Mod_LoadQBSPNodes(const char *name, cplane_t *planes, int numplanes,
	mleaf_t *leafs, int numleafs, mnode_t **nodes, int *numnodes, vec3_t mins, vec3_t maxs,
	const byte *mod_base, const lump_t *l, int ident);
extern void Mod_LoadQBSPLeafs(const char *name, mleaf_t **leafs, int *numleafs,
	msurface_t **marksurfaces, unsigned int nummarksurfaces,
	int *numclusters, const byte *mod_base, const lump_t *l);
extern void Mod_LoadSetSurfaceLighting(byte *lightdata, int size, msurface_t *out,
	const byte *styles, int lightofs);
extern void Mod_CalcSurfaceExtents(const int *surfedges, int numsurfedges, mvertex_t *vertexes,
	medge_t *edges, msurface_t *s);
extern mleaf_t *Mod_PointInLeaf(const vec3_t p, mnode_t *node);
extern const void *Mod_LoadBSPXFindLump(const bspx_header_t *bspx_header,
	const char *lumpname, int *plumpsize, const byte *mod_base);
extern const bspx_header_t *Mod_LoadBSPX(int filesize, const byte *mod_base);
extern int Mod_LoadBSPXDecoupledLM(const dlminfo_t* lminfos, int surfnum, msurface_t *out);
extern void Mod_LoadBSPXFaceNormals(model_t *model, const bspx_header_t *bspx_header,
	const byte *mod_base);
extern int Mod_CalcNonModelLumpHunkSize(const byte *mod_base, const dheader_t *header);
extern void Mod_VisInit(void);
extern const byte *Mod_ClusterPVS(int cluster, const model_t *model);
extern void Mod_VisRealloc(const model_t *mod);
extern void Mod_VisFree(void);

/* Surface logic */
#define ALIAS_XY_CLIP_MASK	0x000F
#define XCENTERING (1.0 / 2.0)
#define YCENTERING (1.0 / 2.0)

typedef struct clipplane_s
{
	vec3_t	normal;
	float	dist;
	struct clipplane_s *next;
	byte	leftedge;
	byte	rightedge;
} clipplane_t;

extern clipplane_t view_clipplanes[4];
extern int *pfrustum_indexes[4];

typedef void (*facerender_t)(entity_t *currententity, msurface_t *surf, int clipflags);
extern void R_RecursiveWorldNode(entity_t *currententity, mnode_t *node, int clipflags, facerender_t facerender);
extern void R_TransformFrustum(vec3_t modelorg, vec3_t vright, vec3_t vup, vec3_t vpn);
extern void R_MarkLeaves(const model_t *r_worldmodel);
extern void R_SetClusters(const model_t *r_worldmodel, const vec3_t r_origin);
extern void R_PushDlights(refdef_t *r_newrefdef, mnode_t *nodes, int lightframecount,
	msurface_t *surfaces);
extern struct image_s *R_TextureAnimation(const entity_t *currententity,
	const mtexinfo_t *tex);
extern qboolean R_AreaVisible(const byte *areabits, const mleaf_t *pleaf);
extern qboolean R_CullBox(vec3_t mins, vec3_t maxs);
extern void R_SetFrustum(vec3_t vup, vec3_t vpn, vec3_t vright, vec3_t r_origin,
	float fov_x, float fov_y);
extern void R_SubdivideSurface(const int *surfedges, mvertex_t *vertexes, medge_t *edges,
	msurface_t *fa);
extern void R_BuildLMPolygonFromSurface(model_t *currentmodel, msurface_t *fa,
	size_t block_width, size_t block_height, size_t image_width, size_t image_height);

/* Mesh logic */
extern qboolean R_CullAliasModel(const model_t *currentmodel, vec3_t bbox[8], entity_t *e);
extern void R_LerpVerts(const dmdx_t *pheader, int frame, int oldframe, float frontlerp,
	float backlerp, float *lerp, const float move[3], const float *scale,
	qboolean colorOnly);
extern void R_ConvertNormalMDL(byte in_normal, signed char *normal);
extern vec4_t *R_VertBufferRealloc(size_t num);
extern float r_byteNormalScale[256];
extern void R_VertBufferInit(void);
extern void R_VertBufferFree(void);
extern void R_GenFanIndexes(unsigned short *data, unsigned from, unsigned to);
extern void R_GenStripIndexes(unsigned short *data, unsigned from, unsigned to);

/* Lights logic */
extern const bspx_header_t *Mod_LoadSectionsBeforeFaces(const byte *mod_base,
	size_t modfilelen, model_t *mod, findimage_t find_image, struct image_s *notexture);
extern const bspx_header_t *Mod_LoadSectionsBeforeFacesExtra(const byte *mod_base,
	size_t modfilelen, model_t *mod, findimage_t find_image, struct image_s *notexture,
	size_t extra_hunk);
extern qboolean Mod_ValidateBSPXQ3Patches(const byte *data, size_t size,
	int numsurfaces, size_t *numcells);
extern void Mod_LoadSectionsAfterFaces(const byte *mod_base, model_t *mod);
extern void R_LightPoint(const model_t *model, const entity_t *currententity,
	const vec3_t p, vec3_t color, vec3_t lightspot);
extern void R_ApplyModelLight(const model_t *model, const entity_t *currententity,
	vec3_t shadelight, vec3_t lightspot, const byte *lightdata);
extern void R_SetCacheState(msurface_t *surf, const refdef_t *refdef);
extern void R_BuildLightMap(const msurface_t *surf, byte *dest, int stride,
	const refdef_t *r_newrefdef, float modulate, const byte *gammatable,
	const byte *minlight);
extern void R_InitTemporaryLMBuffer(void);
extern void R_FreeTemporaryLMBuffer(void);
extern byte *R_GetTemporaryLMBuffer(size_t size);

/* Warp Sky logic */
extern void R_AddSkySurface(msurface_t *fa,
	float skymins[2][6], float skymaxs[2][6], vec3_t r_origin);
extern void R_ClearSkyBox(float skymins[2][6], float skymaxs[2][6]);
extern float R_GetNearValue(void);
extern float R_GetFarValue(const model_t *r_worldmodel);
extern void R_MakeSkyVec(float s, float t, int axis, mvtx_t* vert,
	const model_t *r_worldmodel, float sky_min, float sky_max);
extern void R_FlowingScroll(const refdef_t *r_newrefdef, int flags,
	float *sscroll, float *tscroll);

/* GL only code */
extern const char* glshader_version(int major_version, int minor_version);

/* Shared common code */
extern cvar_t *r_2D_unfiltered;
extern cvar_t *r_anisotropic;
extern cvar_t *r_clear;
extern cvar_t *r_cull;
extern cvar_t *r_customheight;
extern cvar_t *r_customwidth;
extern cvar_t *r_drawentities;
extern cvar_t *r_drawworld;
extern cvar_t *r_dynamic;
extern cvar_t *r_farsee;
extern cvar_t *r_fixsurfsky;
extern cvar_t *r_flashblend;
extern cvar_t *r_fullbright;
extern cvar_t *r_gunfov;
extern cvar_t *r_lefthand;
extern cvar_t *r_lerp_list;
extern cvar_t *r_lerpmodels;
extern cvar_t *r_lightlevel;
extern cvar_t *r_lightmap;
extern cvar_t *r_lockpvs;
extern cvar_t *r_mode;
extern cvar_t *r_modulate;
extern cvar_t *r_msaa_samples;
extern cvar_t *r_nolerp_list;
extern cvar_t *r_norefresh;
extern cvar_t *r_novis;
extern cvar_t *r_palettedtextures;
extern cvar_t *r_polyblend;
extern cvar_t *r_retexturing;
extern cvar_t *r_scale8bittextures;
extern cvar_t *r_scale32bittextures;
extern cvar_t *r_skeletalanimation;
extern cvar_t *r_shadows;
extern cvar_t *r_showtris;
extern cvar_t *r_speeds;
extern cvar_t *r_ttffont;
extern cvar_t *r_zfix;
extern cvar_t *r_validation;
extern cvar_t *r_videos_unfiltered;
extern cvar_t *r_vsync;
extern cvar_t *vid_fullscreen;
extern cvar_t *vid_gamma;
extern cvar_t *viewsize;

Q2_DLL_EXPORTED refexport_t GetRefAPI(refimport_t imp);
extern void R_CombineBlendWithFog(float *v_blend, qboolean native_fog);
extern void R_InitCvar(void);

#endif /* SRC_CLIENT_REFRESH_REF_SHARED_H_ */
