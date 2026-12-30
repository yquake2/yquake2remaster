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
 * Lightmaps and dynamic lighting
 *
 * =======================================================================
 */

#include "header/local.h"

int r_dlightframecount;
vec3_t lightspot;

void
R_RenderDlights(void)
{
	typedef struct {
		vec3_t verts;
		float color[3];
	} lightVert_t;

	VkBuffer vbo, *ibuffer;
	VkDeviceSize vboOffset, dstOffset;
	VkDescriptorSet uboDescriptorSet;
	lightVert_t *vertData;
	uint8_t *uboData;
	uint32_t uboOffset;
	int k;

	if (!r_flashblend->value)
	{
		return;
	}

	/* because the count hasn't advanced yet for this frame */
	r_dlightframecount = r_framecount + 1;

	if (!r_newrefdef.num_dlights)
	{
		return;
	}

	QVk_BindPipeline(&vk_drawDLightPipeline);

	vertData = (lightVert_t *)QVk_GetVertexBuffer(
		sizeof(lightVert_t) * 18 * r_newrefdef.num_dlights, &vbo, &vboOffset);
	uboData = QVk_GetUniformBuffer(sizeof(r_viewproj_matrix),
		&uboOffset, &uboDescriptorSet);
	memcpy(uboData, r_viewproj_matrix, sizeof(r_viewproj_matrix));

	for (k = 0; k < r_newrefdef.num_dlights; k++)
	{
		const dlight_t *light = &r_newrefdef.dlights[k];
		lightVert_t *lv = vertData + k * 18;
		float rad = light->intensity * 0.35;
		int i, j;

		if (light->radius > 0.0f)
		{
			memset(lv, 0, sizeof(*lv) * 18);
			continue;
		}

		for (i = 0; i < 3; i++)
		{
			lv[0].verts[i] = light->origin[i] - vpn[i] * rad;
		}

		lv[0].color[0] = light->color[0] * 0.2;
		lv[0].color[1] = light->color[1] * 0.2;
		lv[0].color[2] = light->color[2] * 0.2;

		for (i = 16; i >= 0; i--)
		{
			float a = i / 16.0 * M_PI * 2;
			float crad = cos(a) * rad;
			float srad = sin(a) * rad;

			for (j = 0; j < 3; j++)
			{
				lv[i + 1].verts[j] = light->origin[j]
					+ vright[j] * crad
					+ vup[j] * srad;
				lv[i + 1].color[j] = 0.f;
			}
		}
	}

	Mesh_IndexesRealloc(48);
	R_GenFanIndexes(vertIdxData, 0, 16);
	ibuffer = UpdateIndexBuffer(vertIdxData, 48 * sizeof(uint16_t), &dstOffset);

	vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &vbo, &vboOffset);
	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
		vk_drawDLightPipeline.layout, 0, 1, &uboDescriptorSet, 1, &uboOffset);
	vkCmdBindIndexBuffer(vk_activeCmdbuffer, *ibuffer, dstOffset, VK_INDEX_TYPE_UINT16);

	for (k = 0; k < r_newrefdef.num_dlights; k++)
	{
		vkCmdDrawIndexed(vk_activeCmdbuffer, 48, 1, 0, k * 18, 0);
		vk_num3Ddraws++;
	}
}

uint32_t vk_dlightUboOffset;
VkDescriptorSet vk_dlightUboDescriptorSet;
uint32_t vk_dlightCount;

/*
 * Hand this frame's dynamic lights to the lightmapped surface shader. The
 * buffer is bound on every lightmapped draw, so it has to be filled even when
 * nothing ends up lit.
 */
static void
Vk_UpdateDynamicLights(void)
{
	typedef struct
	{
		float origin[3];
		float radius;
		float color[3];
		float intensity;
		float direction[3];
		float cone_cosine;
	} vkUniDynLight_t;

	vkUniDynLight_t *udl;
	const dlight_t *l;
	int i, num_dlights;

	/* the descriptor exposes UNIFORM_ALLOC_SIZE bytes at the bound offset,
	   the whole light array has to fit in that window */
	YQ2_STATIC_ASSERT(sizeof(vkUniDynLight_t) * MAX_DLIGHTS <= UNIFORM_ALLOC_SIZE,
		"dynamic light block does not fit a uniform buffer allocation");

	udl = (vkUniDynLight_t *)QVk_GetUniformBuffer(
		sizeof(vkUniDynLight_t) * MAX_DLIGHTS, &vk_dlightUboOffset,
		&vk_dlightUboDescriptorSet);

	num_dlights = r_dynamic->value ? r_newrefdef.num_dlights : 0;

	if (num_dlights > MAX_DLIGHTS)
	{
		num_dlights = MAX_DLIGHTS;
	}

	vk_dlightCount = num_dlights;

	for (i = 0, l = r_newrefdef.dlights; i < num_dlights; i++, l++)
	{
		VectorCopy(l->origin, udl[i].origin);
		VectorCopy(l->color, udl[i].color);
		VectorCopy(l->direction, udl[i].direction);
		udl[i].radius = l->radius;
		udl[i].intensity = l->intensity;
		udl[i].cone_cosine = l->cone_cosine;
	}

	/* surfaces only ever reference lights below num_dlights, but leave no
	   stale values behind for the shader to read */
	if (i < MAX_DLIGHTS)
	{
		memset(&udl[i], 0, (MAX_DLIGHTS - i) * sizeof(*udl));
	}
}

void
RI_PushDlights(void)
{
	Vk_UpdateDynamicLights();

	if (r_flashblend->value || !r_dynamic->value || !r_worldmodel)
	{
		return;
	}

	/* because the count hasn't advanced yet for this frame */
	r_dlightframecount = r_framecount + 1;

	R_PushDlights(&r_newrefdef, r_worldmodel->nodes,
			r_dlightframecount, r_worldmodel->surfaces);
}
