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
 * Surface generation and drawing
 *
 * =======================================================================
 */

#include <assert.h>

#include "header/local.h"

int c_visible_textures;
static vec3_t modelorg; /* relative to viewpoint */
msurface_t *r_alpha_surfaces;
qboolean vk_has_q3_patches;

static void
R_DrawPoly(const msurface_t *fa, image_t *texture, const float *color)
{
	VkBuffer vbo;
	VkDeviceSize vboOffset;
	float sscroll, tscroll;
	const mpoly_t *p;

	p = fa->polys;

	R_FlowingScroll(&r_newrefdef, fa->texinfo->flags, &sscroll, &tscroll);

	uint8_t *vertData = QVk_GetVertexBuffer(sizeof(mvtx_t) * p->numverts, &vbo, &vboOffset);
	memcpy(vertData, p->verts, sizeof(mvtx_t) * p->numverts);

	if (sscroll || tscroll)
	{
		mvtx_t *verts = (mvtx_t *)vertData;
		int i;

		for (i = 0; i < p->numverts; i++)
		{
			verts[i].texCoord[0] += sscroll;
			verts[i].texCoord[1] += tscroll;
		}
	}

	QVk_BindPipeline(&vk_drawPolyPipeline);

	VkDeviceSize dstOffset;
	VkBuffer *buffer;
	uint32_t uboOffset;
	VkDescriptorSet uboDescriptorSet;
	uint8_t *uboData  = QVk_GetUniformBuffer(sizeof(float) * 4, &uboOffset, &uboDescriptorSet);
	memcpy(uboData,  color, sizeof(float) * 4);

	VkDescriptorSet descriptorSets[] = {
		texture->vk_texture.descriptorSet,
		uboDescriptorSet
	};

	float gamma = 2.1F - vid_gamma->value;

	vkCmdPushConstants(vk_activeCmdbuffer, vk_drawTexQuadPipeline[vk_state.current_renderpass].layout,
		VK_SHADER_STAGE_FRAGMENT_BIT, PUSH_CONSTANT_VERTEX_SIZE * sizeof(float), sizeof(gamma), &gamma);

	Mesh_IndexesRealloc((p->numverts - 2) * 3);
	R_GenFanIndexes(vertIdxData, 0, p->numverts - 2);
	buffer = UpdateIndexBuffer(vertIdxData, (p->numverts - 2) * 3 * sizeof(uint16_t), &dstOffset);

	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
		vk_drawPolyPipeline.layout, 0, 2, descriptorSets, 1, &uboOffset);
	vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &vbo, &vboOffset);
	vkCmdBindIndexBuffer(vk_activeCmdbuffer, *buffer, dstOffset, VK_INDEX_TYPE_UINT16);
	vkCmdDrawIndexed(vk_activeCmdbuffer, (p->numverts - 2) * 3, 1, 0, 0, 0);
	vk_num3Ddraws++;
}

#define LINE_VTX_COUNT (256 * 6)

typedef struct {
	vec3_t v;
	vec3_t color;
} triVert_t;

static void
R_DrawQ3PatchOutlines(const mq3patch_t *patch)
{
	vec3_t points[5][5];
	VkDeviceSize offset;
	VkBuffer vbo;
	triVert_t *vertices = (triVert_t *)QVk_GetVertexBuffer(
		32 * 6 * sizeof(*vertices), &vbo, &offset);
	int x, y, i, j, k, n = 0;

	for (y = 0; y <= 4; y++)
	{
		float v = y * 0.25f;
		float bv[3] = {(1-v)*(1-v), 2*v*(1-v), v*v};
		for (x = 0; x <= 4; x++)
		{
			float u = x * 0.25f;
			float bu[3] = {(1-u)*(1-u), 2*u*(1-u), u*u};
			VectorClear(points[y][x]);
			for (i = 0; i < 3; i++)
			{
				for (j = 0; j < 3; j++)
				{
					for (k = 0; k < 3; k++)
					{
						points[y][x][k] += patch->control[i * 3 + j].pos[k] * bv[i] * bu[j];
					}
				}
			}
		}
	}
	for (y = 0; y < 4; y++)
	{
		for (x = 0; x < 4; x++)
		{
			const float *corners[] = {
				points[y][x], points[y][x+1], points[y+1][x], points[y+1][x+1]
			};
			static const int edges[] = {0, 1, 1, 2, 2, 0, 1, 3, 3, 2, 2, 1};
			for (i = 0; i < ARRLEN(edges); i++, n++)
			{
				VectorCopy(corners[edges[i]], vertices[n].v);
				VectorSet(vertices[n].color, 1.f, 1.f, 1.f);
			}
		}
	}
	vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &vbo, &offset);
	vkCmdDraw(vk_activeCmdbuffer, n, 1, 0, 0);
	vk_num3Ddraws++;
}

static void
R_DrawTriangleOutlines(void)
{
	VkDeviceSize vboOffset;
	VkBuffer vbo;
	const msurface_t *surf;
	size_t i, curr_vtx;

	if (!r_showtris->value)
	{
		return;
	}

	vec3_t color = { 1.f, 1.f, 1.f };

	static triVert_t triVert[LINE_VTX_COUNT];

	QVk_BindPipeline(&vk_showTrisPipeline);
	uint32_t uboOffset;
	VkDescriptorSet uboDescriptorSet;
	uint8_t *uboData = QVk_GetUniformBuffer(sizeof(r_viewproj_matrix), &uboOffset, &uboDescriptorSet);
	memcpy(uboData, r_viewproj_matrix, sizeof(r_viewproj_matrix));
	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk_showTrisPipeline.layout, 0, 1, &uboDescriptorSet, 1, &uboOffset);

	curr_vtx = 0;
	for (i = 0, surf = r_worldmodel->surfaces; i < r_worldmodel->numsurfaces; i++, surf++)
	{
		const mpoly_t *p;

		if (surf->visframe != r_framecount)
		{
			continue;
		}
		if (surf->q3patch_skip)
		{
			continue;
		}
		if (surf->q3patch)
		{
			R_DrawQ3PatchOutlines(surf->q3patch);
			continue;
		}

		p = surf->polys;
		for (; p; p = p->chain)
		{
			size_t j;

			for (j = 2; j < p->numverts; j++)
			{
					if (curr_vtx > (LINE_VTX_COUNT - 6))
					{
						uint8_t *vertData;

						vertData = QVk_GetVertexBuffer(sizeof(triVert_t) * curr_vtx, &vbo, &vboOffset);
						memcpy(vertData, triVert, sizeof(triVert_t) * curr_vtx);

						vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &vbo, &vboOffset);
						vkCmdDraw(vk_activeCmdbuffer, curr_vtx, 1, 0, 0);
						vk_num3Ddraws++;
						curr_vtx = 0;
					}

					VectorCopy(p->verts[0].pos, triVert[curr_vtx + 0].v);
					memcpy(triVert[curr_vtx + 0].color, color, sizeof(color));
					VectorCopy(p->verts[j - 1].pos, triVert[curr_vtx + 1].v);
					memcpy(triVert[curr_vtx + 1].color, color, sizeof(color));

					VectorCopy(p->verts[j - 1].pos, triVert[curr_vtx + 2].v);
					memcpy(triVert[curr_vtx + 2].color, color, sizeof(color));
					VectorCopy(p->verts[j].pos, triVert[curr_vtx + 3].v);
					memcpy(triVert[curr_vtx + 3].color, color, sizeof(color));

					VectorCopy(p->verts[j].pos, triVert[curr_vtx + 4].v);
					memcpy(triVert[curr_vtx + 4].color, color, sizeof(color));
					VectorCopy(p->verts[0].pos, triVert[curr_vtx + 5].v);
					memcpy(triVert[curr_vtx + 5].color, color, sizeof(color));

					curr_vtx += 6;
			}
		}
	}

	if (curr_vtx > 0)
	{
		uint8_t *vertData;

		vertData = QVk_GetVertexBuffer(sizeof(triVert_t) * curr_vtx, &vbo, &vboOffset);
		memcpy(vertData, triVert, sizeof(triVert_t) * curr_vtx);

		vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &vbo, &vboOffset);
		vkCmdDraw(vk_activeCmdbuffer, curr_vtx, 1, 0, 0);
		vk_num3Ddraws++;
	}
}

static void
R_RenderBrushPoly(msurface_t *fa, const float *modelMatrix, float alpha,
	const entity_t *currententity)
{
	vec4_t color = { 1.f, 1.f, 1.f, alpha };
	qboolean is_dynamic = false;
	image_t *image;
	size_t maps;

	c_brush_polys++;

	image = R_TextureAnimation(currententity, fa->texinfo);

	if (fa->flags & SURF_DRAWTURB)
	{
		color[0] = color[1] = color[2] = vk_state.inverse_intensity;
		color[3] = 1.f;
		// warp texture, no lightmaps
		EmitWaterPolys(fa, image, modelMatrix, color, alpha == 1.f);
		return;
	}

	//======
	//PGM
	R_DrawPoly(fa, image, color);
	//PGM
	//======

	/* check for lightmap modification */
	for (maps = 0; maps < MAXLIGHTMAPS && fa->styles[maps] != 255; maps++)
	{
		if (r_newrefdef.lightstyles[fa->styles[maps]].white !=
			fa->cached_light[maps])
		{
			goto dynamic;
		}
	}

	/* dynamic this frame or dynamic previously */
	if (fa->dlightframe == r_framecount)
	{
	dynamic:

		if (r_dynamic->value)
		{
			if (!(fa->texinfo->flags &
				  (SURF_SKY | SURF_TRANSPARENT | SURF_WARP)))
			{
				is_dynamic = true;
			}
		}
	}

	if (is_dynamic)
	{
		if (maps < MAXLIGHTMAPS &&
			((fa->styles[maps] >= 32) ||
			 (fa->styles[maps] == 0)) &&
			  (fa->dlightframe != r_framecount))
		{
			int smax, tmax, size;
			byte *temp;

			smax = (fa->extents[0] >> fa->lmshift) + 1;
			tmax = (fa->extents[1] >> fa->lmshift) + 1;

			size = smax * tmax * LIGHTMAP_BYTES;
			temp = R_GetTemporaryLMBuffer(size);

			R_BuildLightMap(fa, temp, smax * 4,
				&r_newrefdef, r_modulate->value, NULL, NULL);
			R_SetCacheState(fa, &r_newrefdef);

			QVk_UpdateTextureData(&vk_state.lightmap_textures[fa->lightmaptexturenum],
				(byte*)temp, fa->light_s, fa->light_t, smax, tmax);

			fa->lightmapchain = r_lms.lightmap_surfaces[fa->lightmaptexturenum];
			r_lms.lightmap_surfaces[fa->lightmaptexturenum] = fa;
		}
		else
		{
			fa->lightmapchain = r_lms.lightmap_surfaces[0];
			r_lms.lightmap_surfaces[0] = fa;
		}
	}
	else
	{
		fa->lightmapchain = r_lms.lightmap_surfaces[fa->lightmaptexturenum];
		r_lms.lightmap_surfaces[fa->lightmaptexturenum] = fa;
	}
}

/*
 * Draw water surfaces and windows.
 * The BSP tree is waled front to back, so unwinding the chain
 * of alpha_surfaces will draw back to front, giving proper ordering.
 */
void
R_DrawAlphaSurfaces(void)
{
	msurface_t *s;
	float intens;

	// the textures are prescaled up for a better lighting range,
	// so scale it back down
	intens = vk_state.inverse_intensity;
	vec4_t color = { intens, intens, intens, 1.f };

	for (s = r_alpha_surfaces; s; s = s->texturechain)
	{
		c_brush_polys++;

		if (s->texinfo->flags & SURF_TRANS33)
		{
			color[3] = 0.33f;
		}
		else if (s->texinfo->flags & SURF_TRANS66)
		{
			color[3] = 0.66f;
		}

		if (s->flags & SURF_DRAWTURB)
		{
			EmitWaterPolys(s, s->texinfo->image, NULL, color, false);
		}
		else
		{
			R_DrawPoly(s, s->texinfo->image, color);
		}
	}

	r_alpha_surfaces = NULL;
}

/*
 * Tag the surface vertices with the dynamic lights reaching this surface, the
 * lightmapped surface shader applies them per fragment.
 */
static void
SetLightFlags(const msurface_t *surf)
{
	unsigned int lightFlags = 0;
	mpoly_t *p;

	if (r_dynamic->value && surf->dlightframe == r_framecount)
	{
		lightFlags = surf->dlightbits;
	}

	for (p = surf->polys; p; p = p->chain)
	{
		int i;

		for (i = 0; i < p->numverts; i++)
		{
			p->verts[i].lightFlags = lightFlags;
		}
	}
}

/*
 * Brush model surfaces are marked against the model's own frame counter, so
 * let the shader consider every light and sort it out by distance.
 */
static void
SetAllLightFlags(const msurface_t *surf)
{
	unsigned int lightFlags = r_dynamic->value ? 0xffffffff : 0;
	mpoly_t *p;

	for (p = surf->polys; p; p = p->chain)
	{
		int i;

		for (i = 0; i < p->numverts; i++)
		{
			p->verts[i].lightFlags = lightFlags;
		}
	}
}

static void
FlushLmChainBatch(int *pos_vect, int *index_pos)
{
	VkDeviceSize vboOffset, dstOffset;
	VkBuffer vbo, *buffer;
	uint8_t *vertData;
	int count = *pos_vect, indexes = *index_pos;

	if (count <= 0)
	{
		return;
	}

	vertData = QVk_GetVertexBuffer(sizeof(mvtx_t) * count, &vbo, &vboOffset);
	memcpy(vertData, verts_buffer, sizeof(mvtx_t) * count);

	buffer = UpdateIndexBuffer(vertIdxData, indexes * sizeof(uint16_t), &dstOffset);

	vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &vbo, &vboOffset);
	vkCmdBindIndexBuffer(vk_activeCmdbuffer, *buffer, dstOffset, VK_INDEX_TYPE_UINT16);
	vkCmdDrawIndexed(vk_activeCmdbuffer, indexes, 1, 0, 0, 0);
	vk_num3Ddraws++;

	*pos_vect = 0;
	*index_pos = 0;
}

/*
   ================
   DrawLightmappedChains

   Render lightmapped world surfaces batched by texture and lightmap.
   Called after BSP traversal chains surfaces to image->texturechain.
   ================
*/
static void
Vk_DrawQ3Patch(const msurface_t *surface, const image_t *image,
	VkDescriptorSet ubo, uint32_t ubo_offset, unsigned int light_flags)
{
	VkBuffer vbo;
	VkDeviceSize vbo_offset;
	mvtx_t *vertices = (mvtx_t *)QVk_GetVertexBuffer(
		sizeof(surface->q3patch->control), &vbo, &vbo_offset);
	VkDescriptorSet descriptors[] = {
		image->vk_texture.descriptorSet, ubo,
		vk_state.lightmap_textures[surface->lightmaptexturenum].descriptorSet,
		vk_dlightUboDescriptorSet
	};
	uint32_t offsets[] = {ubo_offset, vk_dlightUboOffset};
	float sscroll, tscroll;
	int i;

	memcpy(vertices, surface->q3patch->control, sizeof(surface->q3patch->control));
	R_FlowingScroll(&r_newrefdef, surface->texinfo->flags, &sscroll, &tscroll);
	for (i = 0; i < 9; i++)
	{
		vertices[i].lightFlags = light_flags;
		vertices[i].texCoord[0] += sscroll;
		vertices[i].texCoord[1] += tscroll;
	}
	QVk_BindPipeline(&vk_drawQ3PatchPipeline);
	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
		vk_drawQ3PatchPipeline.layout, 0, ARRLEN(descriptors), descriptors,
		ARRLEN(offsets), offsets);
	vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &vbo, &vbo_offset);
	vkCmdDraw(vk_activeCmdbuffer, 9, 1, 0, 0);
	vk_num3Ddraws++;
}

static void
DrawLightmappedChains(const entity_t *currententity)
{
	int i;
	msurface_t *s;
	image_t *image;

	struct {
		float model[16];
		float viewLightmaps;
		uint32_t numDynLights;
	} lmapPolyUbo;

	lmapPolyUbo.viewLightmaps = r_lightmap->value ? 1.f : 0.f;
	lmapPolyUbo.numDynLights = vk_dlightCount;
	Mat_Identity(lmapPolyUbo.model);

	uint32_t uboOffset;
	VkDescriptorSet uboDescriptorSet;
	uint8_t *uboData = QVk_GetUniformBuffer(sizeof(lmapPolyUbo),
			&uboOffset, &uboDescriptorSet);
	memcpy(uboData, &lmapPolyUbo, sizeof(lmapPolyUbo));

	QVk_BindPipeline(&vk_drawPolyLmapPipeline);
	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
			vk_drawPolyLmapPipeline.layout, 1, 1, &uboDescriptorSet, 1, &uboOffset);
	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
			vk_drawPolyLmapPipeline.layout, 3, 1, &vk_dlightUboDescriptorSet,
			1, &vk_dlightUboOffset);

	c_visible_textures = 0;

	for (i = 0, image = vktextures; i < numvktextures; i++, image++)
	{
		if (!image->registration_sequence || !image->texturechain)
		{
			continue;
		}

		c_visible_textures++;

		VkDescriptorSet lastLmDs = VK_NULL_HANDLE;
		int pos_vect = 0, index_pos = 0;
		unsigned int lastLmtex = ~0u;

		for (s = image->texturechain; s; s = s->texturechain)
		{
			int map;
			qboolean is_dynamic = false;
			unsigned lmtex;
			float sscroll, tscroll;
			const mpoly_t *p;

			if (s->flags & SURF_DRAWTURB)
			{
				continue;
			}

			if (!s->polys)
			{
				continue;
			}

			if (s->q3patch)
			{
				unsigned int flags = r_dynamic->value ? 0xffffffffu : 0;
				FlushLmChainBatch(&pos_vect, &index_pos);
				Vk_DrawQ3Patch(s, image, uboDescriptorSet, uboOffset, flags);
				QVk_BindPipeline(&vk_drawPolyLmapPipeline);
				vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
					vk_drawPolyLmapPipeline.layout, 1, 1, &uboDescriptorSet, 1, &uboOffset);
				vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
					vk_drawPolyLmapPipeline.layout, 3, 1, &vk_dlightUboDescriptorSet,
					1, &vk_dlightUboOffset);
				lastLmtex = ~0u;
				continue;
			}

			SetLightFlags(s);

			lmtex = s->lightmaptexturenum;

			/* check for a light style that changed since the lightmap was
			   built, dynamic lights are applied by the shader */
			for (map = 0; map < MAXLIGHTMAPS && s->styles[map] != 255; map++)
			{
				if (r_newrefdef.lightstyles[s->styles[map]].white !=
						s->cached_light[map])
				{
					if (r_dynamic->value &&
						!(s->texinfo->flags &
							(SURF_SKY | SURF_TRANSPARENT | SURF_WARP)))
					{
						is_dynamic = true;
					}

					break;
				}
			}

			if (is_dynamic)
			{
				int smax, tmax, size, dlightframe;
				byte *temp;

				smax = (s->extents[0] >> s->lmshift) + 1;
				tmax = (s->extents[1] >> s->lmshift) + 1;

				size = smax * tmax * LIGHTMAP_BYTES;
				temp = R_GetTemporaryLMBuffer(size);

				/* R_BuildLightMap bakes the dynamic lights of a marked
				   surface in, which the shader already applies */
				dlightframe = s->dlightframe;
				s->dlightframe = -1;
				R_BuildLightMap(s, temp, smax * 4,
						&r_newrefdef, r_modulate->value, NULL, NULL);
				s->dlightframe = dlightframe;

				if (map < MAXLIGHTMAPS && (s->styles[map] >= 32 || s->styles[map] == 0))
				{
					R_SetCacheState(s, &r_newrefdef);
					lmtex = s->lightmaptexturenum;
				}
				else
				{
					lmtex = s->lightmaptexturenum + DYNLIGHTMAP_OFFSET;
				}

				QVk_UpdateTextureData(
						&vk_state.lightmap_textures[lmtex],
						(byte*)temp, s->light_s, s->light_t,
						smax, tmax);
			}

			/* lightmap changed — flush current batch and rebind */
			if (lmtex != lastLmtex)
			{
				/* flush previous batch */
				FlushLmChainBatch(&pos_vect, &index_pos);

				lastLmtex = lmtex;
				lastLmDs = vk_state.lightmap_textures[lmtex].descriptorSet;

				VkDescriptorSet descriptorSets[] = {
					image->vk_texture.descriptorSet,
					uboDescriptorSet,
					lastLmDs
				};

				vkCmdBindDescriptorSets(vk_activeCmdbuffer,
						VK_PIPELINE_BIND_POINT_GRAPHICS,
						vk_drawPolyLmapPipeline.layout,
						0, 3, descriptorSets, 1, &uboOffset);
			}

			/* accumulate geometry into batch */
			R_FlowingScroll(&r_newrefdef, s->texinfo->flags,
					&sscroll, &tscroll);

			for (p = s->polys; p; p = p->chain)
			{
				const int nv = p->numverts;

				if (pos_vect + nv > UINT16_MAX)
				{
					FlushLmChainBatch(&pos_vect, &index_pos);
				}

				if (Mesh_VertsRealloc(pos_vect + nv))
				{
					Com_Error(ERR_FATAL, "%s: can't allocate memory",
							__func__);
					return;
				}

				if (Mesh_IndexesRealloc(index_pos + (nv - 2) * 3))
				{
					Com_Error(ERR_FATAL, "%s: can't allocate memory",
							__func__);
					return;
				}

				memcpy(verts_buffer + pos_vect, p->verts,
						sizeof(mvtx_t) * nv);

				if (sscroll || tscroll)
				{
					for (int j = 0; j < nv; j++)
					{
						verts_buffer[pos_vect + j].texCoord[0] += sscroll;
						verts_buffer[pos_vect + j].texCoord[1] += tscroll;
					}
				}

				R_GenFanIndexes(vertIdxData + index_pos,
						pos_vect, nv - 2 + pos_vect);
				pos_vect += nv;
				index_pos += (nv - 2) * 3;
			}

			c_brush_polys++;
		}

		/* flush final batch for this texture */
		FlushLmChainBatch(&pos_vect, &index_pos);
	}
}

/*
   ================
   DrawTextureChains

   Draw world surfaces (mostly solid with alpha == 1.f)
   ================
*/
static void
DrawTextureChains(const entity_t *currententity)
{
	int i;
	msurface_t *s;
	image_t *image;

	for (i = 0, image = vktextures; i < numvktextures; i++, image++)
	{
		if (!image->registration_sequence)
		{
			continue;
		}

		s = image->texturechain;
		if (!s)
		{
			continue;
		}

		for (; s; s = s->texturechain)
		{
			if (s->flags & SURF_DRAWTURB)
			{
				R_RenderBrushPoly(s, NULL, 1.f, currententity);
			}
		}

		image->texturechain = NULL;
	}
}


static void
Vk_RenderLightmappedPoly(msurface_t *surf, float alpha,
		const entity_t *currententity, VkDescriptorSet *uboDescriptorSet,
		uint32_t *uboOffset)
{
	int		map;
	image_t *image = R_TextureAnimation(currententity, surf->texinfo);
	qboolean is_dynamic = false;
	unsigned lmtex = surf->lightmaptexturenum;
	const mpoly_t *p;

	if (surf->q3patch)
	{
		Vk_DrawQ3Patch(surf, image, *uboDescriptorSet, *uboOffset,
			r_dynamic->value ? 0xffffffffu : 0);
		return;
	}

	/* check for a light style that changed since the lightmap was built,
	   dynamic lights are applied by the shader */
	for (map = 0; map < MAXLIGHTMAPS && surf->styles[map] != 255; map++)
	{
		if (r_newrefdef.lightstyles[surf->styles[map]].white != surf->cached_light[map])
		{
			if (r_dynamic->value &&
				!(surf->texinfo->flags & (SURF_SKY | SURF_TRANSPARENT | SURF_WARP)))
			{
				is_dynamic = true;
			}

			break;
		}
	}

	if (is_dynamic)
	{
		int smax, tmax, size, dlightframe;
		byte *temp;

		smax = (surf->extents[0] >> surf->lmshift) + 1;
		tmax = (surf->extents[1] >> surf->lmshift) + 1;

		size = smax * tmax * LIGHTMAP_BYTES;
		temp = R_GetTemporaryLMBuffer(size);

		/* R_BuildLightMap bakes the dynamic lights of a marked surface in,
		   which the shader already applies */
		dlightframe = surf->dlightframe;
		surf->dlightframe = -1;
		R_BuildLightMap(surf, temp, smax * 4,
			&r_newrefdef, r_modulate->value, NULL, NULL);
		surf->dlightframe = dlightframe;

		if (map < MAXLIGHTMAPS && (surf->styles[map] >= 32 || surf->styles[map] == 0))
		{
			R_SetCacheState(surf, &r_newrefdef);

			lmtex = surf->lightmaptexturenum;
		}
		else
		{
			lmtex = surf->lightmaptexturenum + DYNLIGHTMAP_OFFSET;
		}

		QVk_UpdateTextureData(&vk_state.lightmap_textures[lmtex],
			(byte*)temp, surf->light_s, surf->light_t, smax, tmax);
	}

	VkDeviceSize vboOffset, dstOffset;
	VkBuffer vbo, *buffer;
	uint8_t *vertData;
	float sscroll, tscroll;
	int pos_vect = 0, index_pos = 0, total_verts = 0;

	c_brush_polys++;

	//==========
	//PGM
	R_FlowingScroll(&r_newrefdef, surf->texinfo->flags, &sscroll, &tscroll);

	for (p = surf->polys; p; p = p->chain)
		total_verts += p->numverts;
	vertData = QVk_GetVertexBuffer(sizeof(mvtx_t) * total_verts, &vbo, &vboOffset);
	mvtx_t *verts = (mvtx_t *)vertData;

	for (p = surf->polys; p; p = p->chain)
	{
		const int nv = p->numverts;
		if (Mesh_IndexesRealloc(index_pos + (nv - 2) * 3))
		{
			Com_Error(ERR_FATAL, "%s: can't allocate memory", __func__);
			return;
		}

		memcpy(verts + pos_vect, p->verts, sizeof(mvtx_t) * nv);

		if (sscroll || tscroll)
		{
			int i;

			for (i = 0; i < nv; i++)
			{
				verts[pos_vect + i].texCoord[0] += sscroll;
				verts[pos_vect + i].texCoord[1] += tscroll;
			}
		}

		R_GenFanIndexes(vertIdxData + index_pos,
			pos_vect, nv - 2 + pos_vect);
		pos_vect += nv;
		index_pos += (nv - 2) * 3;
	}

	QVk_BindPipeline(&vk_drawPolyLmapPipeline);

	VkDescriptorSet descriptorSets[] = {
		image->vk_texture.descriptorSet,
		*uboDescriptorSet,
		vk_state.lightmap_textures[lmtex].descriptorSet,
		vk_dlightUboDescriptorSet
	};
	uint32_t dynamicOffsets[] = { *uboOffset, vk_dlightUboOffset };

	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
		vk_drawPolyLmapPipeline.layout, 0, ARRLEN(descriptorSets), descriptorSets,
		ARRLEN(dynamicOffsets), dynamicOffsets);

	buffer = UpdateIndexBuffer(vertIdxData, index_pos * sizeof(uint16_t), &dstOffset);

	vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &vbo, &vboOffset);
	vkCmdBindIndexBuffer(vk_activeCmdbuffer, *buffer, dstOffset, VK_INDEX_TYPE_UINT16);
	vkCmdDrawIndexed(vk_activeCmdbuffer, index_pos, 1, 0, 0, 0);
	vk_num3Ddraws++;
	//PGM
	//==========
}

static void
R_DrawInlineBModel(const entity_t *currententity, const model_t *currentmodel,
	const float *modelMatrix)
{
	msurface_t *psurf;
	size_t i;
	float alpha = 1.f;

	/* calculate dynamic lighting for bmodel */
	if (!r_flashblend->value)
	{
		R_PushDlights(&r_newrefdef, currentmodel->nodes + currentmodel->firstnode,
			r_dlightframecount, currentmodel->surfaces);
	}

	psurf = &currentmodel->surfaces[currentmodel->firstmodelsurface];

	if (currententity->flags & RF_TRANSLUCENT)
	{
		alpha = .25f;
	}

	struct {
		float model[16];
		float viewLightmaps;
		uint32_t numDynLights;
	} lmapPolyUbo;

	lmapPolyUbo.viewLightmaps = r_lightmap->value ? 1.f : 0.f;
	lmapPolyUbo.numDynLights = vk_dlightCount;

	if (modelMatrix)
	{
		memcpy(lmapPolyUbo.model, modelMatrix, sizeof(float) * 16);
	}
	else
	{
		Mat_Identity(lmapPolyUbo.model);
	}

	uint32_t uboOffset;
	VkDescriptorSet uboDescriptorSet;
	uint8_t *uboData = QVk_GetUniformBuffer(sizeof(lmapPolyUbo), &uboOffset, &uboDescriptorSet);
	memcpy(uboData, &lmapPolyUbo, sizeof(lmapPolyUbo));
	if (r_zfix->value)
		vkCmdSetDepthBias(vk_activeCmdbuffer, 1.0f, 0.0f, 0.05f);
	QVk_BindPipeline(&vk_drawPolyLmapPipeline);
	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
		vk_drawPolyLmapPipeline.layout, 1, 1, &uboDescriptorSet, 1, &uboOffset);

	/* draw texture */
	for (i = 0; i < currentmodel->nummodelsurfaces; i++, psurf++)
	{
		cplane_t *pplane;
		float dot;

		if (psurf->q3patch_skip)
		{
			continue;
		}

		/* find which side of the node we are on */
		pplane = psurf->plane;

		dot = DotProduct(modelorg, pplane->normal) - pplane->dist;

		/* draw the polygon */
		if (currentmodel->q3_surface_visibility ||
			((psurf->flags & SURF_PLANEBACK) && (dot < -BACKFACE_EPSILON)) ||
			(!(psurf->flags & SURF_PLANEBACK) && (dot > BACKFACE_EPSILON)))
		{
			if (psurf->texinfo->flags & SURF_TRANSPARENT)
			{
				/* add to the translucent chain */
				psurf->texturechain = r_alpha_surfaces;
				r_alpha_surfaces = psurf;
			}
			else if (!(psurf->flags & SURF_DRAWTURB) &&
				(psurf->q3patch || !r_showtris->value))
			{
				SetAllLightFlags(psurf);
				Vk_RenderLightmappedPoly(psurf, alpha, currententity,
					&uboDescriptorSet, &uboOffset);
			}
			else
			{
				R_RenderBrushPoly(psurf, modelMatrix, alpha, currententity);
			}
		}
	}
	if (r_zfix->value)
	{
		vkCmdSetDepthBias(vk_activeCmdbuffer, 0.0f, 0.0f, 0.0f);
	}
}

void
R_DrawBrushModel(entity_t *currententity, const model_t *currentmodel)
{
	vec3_t mins, maxs;
	qboolean rotated;
	float model[16];

	if (currentmodel->nummodelsurfaces == 0)
	{
		return;
	}

	if (currententity->angles[0] || currententity->angles[1] || currententity->angles[2])
	{
		int	i;

		rotated = true;

		for (i = 0; i < 3; i++)
		{
			mins[i] = currententity->origin[i] - currentmodel->radius;
			maxs[i] = currententity->origin[i] + currentmodel->radius;
		}
	}
	else
	{
		rotated = false;
		VectorAdd(currententity->origin, currentmodel->mins, mins);
		VectorAdd(currententity->origin, currentmodel->maxs, maxs);
	}

	if (r_cull->value && R_CullBox(mins, maxs))
	{
		return;
	}

	memset(r_lms.lightmap_surfaces, 0, sizeof(r_lms.lightmap_surfaces));

	VectorSubtract(r_newrefdef.vieworg, currententity->origin, modelorg);

	if (rotated)
	{
		vec3_t temp;
		vec3_t forward, right, up;

		VectorCopy(modelorg, temp);
		AngleVectors(currententity->angles, forward, right, up);
		modelorg[0] = DotProduct(temp, forward);
		modelorg[1] = -DotProduct(temp, right);
		modelorg[2] = DotProduct(temp, up);
	}

	Mat_Identity(model);

	currententity->angles[0] = -currententity->angles[0];	// stupid quake bug
	currententity->angles[2] = -currententity->angles[2];	// stupid quake bug
	R_RotateForEntity(currententity, model);
	currententity->angles[0] = -currententity->angles[0];	// stupid quake bug
	currententity->angles[2] = -currententity->angles[2];	// stupid quake bug

	R_DrawInlineBModel(currententity, currentmodel, model);
}

static void
R_RenderFace(entity_t *currententity, msurface_t *surf, int clipflags)
{
	if (surf->q3patch_skip)
	{
		return;
	}

	if (surf->texinfo->flags & SURF_SKY)
	{
		/* just adds to visible sky bounds */
		RE_AddSkySurface(surf);
	}
	else if (surf->texinfo->flags & SURF_TRANSPARENT)
	{
		/* add to the translucent chain */
		surf->texturechain = r_alpha_surfaces;
		r_alpha_surfaces = surf;
	}
	else if (surf->texinfo->flags & SURF_NODRAW)
	{
		/* Surface should be skipped */
	}
	else
	{
		image_t *image;

		/* the polygon is visible, so add it to the texture sorted chain */
		image = R_TextureAnimation(currententity, surf->texinfo);
		surf->texturechain = image->texturechain;
		image->texturechain = surf;
	}
}

void
R_DrawWorld(void)
{
	entity_t ent;

	if ((!r_drawworld->value) || (r_newrefdef.rdflags & RDF_NOWORLDMODEL))
	{
		return;
	}

	VectorCopy(r_newrefdef.vieworg, modelorg);

	/* auto cycle the world frame for texture animation */
	memset(&ent, 0, sizeof(ent));
	ent.frame = (int)(r_newrefdef.time * 2);
	ent.model = r_worldmodel;
	VectorCopy(r_newrefdef.vieworg, ent.origin);

	memset(r_lms.lightmap_surfaces, 0, sizeof(r_lms.lightmap_surfaces));

	RE_ClearSkyBox();
	R_RecursiveWorldNode(&ent, r_worldmodel->nodes, ALIAS_XY_CLIP_MASK,
		R_RenderFace);

	/*
	** theoretically nothing should happen in the next two functions
	** if multitexture is enabled - in practice, this code renders non-transparent liquids!
	*/
	DrawLightmappedChains(&ent);
	DrawTextureChains(&ent);
	R_DrawSkyBox();
	R_DrawTriangleOutlines();
}
