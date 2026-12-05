#include "rendergl.h"
#include "../common/models/mesh.h"

static GLuint skins[16];
GLuint ftex;

typedef struct
{
	vec3_t pos;
	vec3_t base_pos;
	quat_t orient;
	quat_t delta;
} viewer_joint_pose_t;

static viewer_joint_pose_t *viewer_joint_poses;
static size_t viewer_joint_pose_count;
static vec4_t *viewer_skeletal_vertices;
static size_t viewer_skeletal_vertex_count;

void
upload_texture(GLubyte *pixels, int width, int height)
{
	GLuint id;

	if (skin_count >= 16)
	{
		return;
	}

	/* Generate OpenGL texture */
	glGenTextures (1, &id);
	glBindTexture (GL_TEXTURE_2D, id);

	glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

	glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, GL_FALSE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width,
			height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
			pixels);

	skins[skin_count] = id;

	skin_count ++;
}

/* Palette */
static unsigned char colormap[256][3] = {
#include "colormap.h"
};

void
SCR_LoadImageWithPalette(const char *filename, byte **pic, byte **palette,
	int *width, int *height, int *bitsPerPixel);

byte *
image_load(const char* name, int *w, int *h, int *b)
{
	int bytesPerPixel, i;
	byte *pic = NULL, *pic_decoded, *palette = NULL;

	SCR_LoadImageWithPalette(name, &pic, &palette, w, h, &bytesPerPixel);

	if (bytesPerPixel == 32 || !pic)
	{
		return pic;
	}

	if (!palette)
	{
		palette = malloc(768);
		memcpy(palette, colormap, 768);
	}

	pic_decoded = malloc((*w) * (*h) * 4);

	/* Convert indexed 8 bits texture to RGB 24 bits */
	for (i = 0; i < (*w) * (*h); ++i)
	{
		pic_decoded[(i * 4) + 0] = palette[pic[i] * 3 + 0];
		pic_decoded[(i * 4) + 1] = palette[pic[i] * 3 + 1];
		pic_decoded[(i * 4) + 2] = palette[pic[i] * 3 + 2];
		pic_decoded[(i * 4) + 3] = 255;
	}
	free(pic);
	free(palette);

	return pic_decoded;
}

struct image_s *
insert_skin(const char *name, byte *data, int width, int realwidth,
	int height, int realheight, size_t size, imagetype_t type, int bits)
{
	int i;

	GLubyte *pixels = (GLubyte *)malloc(width * height * 4);

	/* Convert indexed 8 bits texture to RGB 24 bits */
	for (i = 0; i < width * height; ++i)
	{
		pixels[(i * 4) + 0] = colormap[data[i]][0];
		pixels[(i * 4) + 1] = colormap[data[i]][1];
		pixels[(i * 4) + 2] = colormap[data[i]][2];
		pixels[(i * 4) + 3] = 255;
	}

	upload_texture(pixels, width, height);

	/* OpenGL has its own copy of image data */
	free(pixels);

	return NULL;
}

static void
RenderPacket(float interp, mem_glcmd_t *packet,
	const daliasxframe_t *pframe1, const daliasxframe_t *pframe2,
	const vec4_t *skeletal_vertices)
{
	vec3_t v_curr, v_next, v, norm, n_curr, n_next;
	const dxtrivertx_t *pvert1, *pvert2;
	int i;

	pvert1 = &pframe1->verts[packet->index];
	pvert2 = &pframe2->verts[packet->index];

	/* Pass texture coordinates to OpenGL */
	glTexCoord2f (packet->s, packet->t);

	/* Interpolate normals */
	for (i = 0; i < 3; i++)
	{
		n_curr[i] = pvert1->normal[i] / 127.f;
		n_next[i] = pvert2->normal[i] / 127.f;
	}

	norm[0] = n_curr[0] + interp * (n_next[0] - n_curr[0]);
	norm[1] = n_curr[1] + interp * (n_next[1] - n_curr[1]);
	norm[2] = n_curr[2] + interp * (n_next[2] - n_curr[2]);

	glNormal3fv (norm);

	/* Interpolate vertices */
	v_curr[0] = pframe1->scale[0] * pvert1->v[0] + pframe1->translate[0];
	v_curr[1] = pframe1->scale[1] * pvert1->v[1] + pframe1->translate[1];
	v_curr[2] = pframe1->scale[2] * pvert1->v[2] + pframe1->translate[2];

	v_next[0] = pframe2->scale[0] * pvert2->v[0] + pframe2->translate[0];
	v_next[1] = pframe2->scale[1] * pvert2->v[1] + pframe2->translate[1];
	v_next[2] = pframe2->scale[2] * pvert2->v[2] + pframe2->translate[2];

	v[0] = v_curr[0] + interp * (v_next[0] - v_curr[0]);
	v[1] = v_curr[1] + interp * (v_next[1] - v_curr[1]);
	v[2] = v_curr[2] + interp * (v_next[2] - v_curr[2]);

	if (skeletal_vertices)
	{
		glVertex3fv(skeletal_vertices[packet->index]);
	}
	else
	{
		glVertex3fv(v);
	}
}

static void
RenderPacketWithFrame(const dmdx_t *mod, int n, float interp, int *pglcmds,
	const vec4_t *skeletal_vertices)
{
	int i;
	int num_frames = mod->num_frames;

	/* Draw the model */
	while ((i = *(pglcmds++)) != 0)
	{
		if (i < 0)
		{
			glBegin(GL_TRIANGLE_FAN);
			i = -i;
		}
		else
		{
			glBegin(GL_TRIANGLE_STRIP);
		}

		/* Draw each vertex of this group */
		for (/* Nothing */; i > 0; --i, pglcmds += 3)
		{
			mem_glcmd_t *packet;
			const daliasxframe_t *pframe1, *pframe2;
			const byte *pframes;

			pframes = (byte*)mod + mod->ofs_frames;
			packet = (mem_glcmd_t *)pglcmds;
			pframe1 = (const daliasxframe_t*)(pframes + mod->framesize * n);
			pframe2 = (const daliasxframe_t*)(pframes + mod->framesize * ((n + 1) % num_frames));

			RenderPacket(interp, packet, pframe1, pframe2, skeletal_vertices);
		}

		glEnd ();
	}
}

static void
ViewerQuatIdentity(quat_t q)
{
	q[0] = 0.0f;
	q[1] = 0.0f;
	q[2] = 0.0f;
	q[3] = 1.0f;
}

static void
ViewerQuatSlerp(const quat_t a, const quat_t b, float weight, quat_t out)
{
	float dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
	quat_t adjusted_b;
	float weight_a, weight_b;
	int i;

	if (dot < 0.0f)
	{
		dot = -dot;
		for (i = 0; i < 4; ++i)
			adjusted_b[i] = -b[i];
	}
	else
	{
		memcpy(adjusted_b, b, sizeof(adjusted_b));
	}

	if (1.0f - dot > 0.00001f)
	{
		const float angle = acosf(dot);
		const float inverse_sine = 1.0f / sinf(angle);
		weight_a = sinf((1.0f - weight) * angle) * inverse_sine;
		weight_b = sinf(weight * angle) * inverse_sine;
	}
	else
	{
		weight_a = 1.0f - weight;
		weight_b = weight;
	}

	for (i = 0; i < 4; ++i)
		out[i] = weight_a * a[i] + weight_b * adjusted_b[i];
	Quat_normalize(out);
}

static int
ViewerSkeletalBuffers(const dmdx_t *mod)
{
	if ((size_t)mod->num_joints > viewer_joint_pose_count)
	{
		viewer_joint_pose_t *poses = realloc(viewer_joint_poses,
			(size_t)mod->num_joints * sizeof(*poses));
		if (!poses)
		{
			R_Printf(PRINT_ALL, "Unable to allocate viewer joint poses\n");
			return 0;
		}
		viewer_joint_poses = poses;
		viewer_joint_pose_count = (size_t)mod->num_joints;
	}
	if ((size_t)mod->num_xyz > viewer_skeletal_vertex_count)
	{
		vec4_t *vertices = realloc(viewer_skeletal_vertices,
			(size_t)mod->num_xyz * sizeof(*vertices));
		if (!vertices)
		{
			R_Printf(PRINT_ALL, "Unable to allocate viewer skeletal vertices\n");
			return 0;
		}
		viewer_skeletal_vertices = vertices;
		viewer_skeletal_vertex_count = (size_t)mod->num_xyz;
	}
	return 1;
}

static void
ViewerBuildJointRotation(const vec3_t angles, quat_t rotation)
{
	static const vec3_t axis_x = {1.0f, 0.0f, 0.0f};
	static const vec3_t axis_y = {0.0f, 1.0f, 0.0f};
	static const vec3_t axis_z = {0.0f, 0.0f, 1.0f};
	quat_t x, y, z, temp;

	QuatAngleAxis(axis_x, angles[0], x);
	QuatAngleAxis(axis_y, angles[1], y);
	QuatAngleAxis(axis_z, angles[2], z);
	QuatMultiply(y, x, temp);
	QuatMultiply(z, temp, rotation);
}

static const vec4_t *
ViewerBuildSkeletalVertices(const dmdx_t *mod, int frame, float interp,
	const vec3_t *joint_angles)
{
	const dmdx_joint_t *joints;
	const dmdx_weight_t *weights;
	const dmdx_vertex_t *vertices;
	const dmdx_baseframe_joint_t *poses, *next_poses;
	int next_frame = (frame + 1) % mod->num_frames;
	int i;
	qboolean has_rotation = false;

	if (!mod->num_joints || !mod->num_weights || !mod->ofs_baseframe_joints ||
		!ViewerSkeletalBuffers(mod))
	{
		return NULL;
	}

	for (i = 0; i < mod->num_joints; ++i)
	{
		if (joint_angles[i][0] != 0.0f || joint_angles[i][1] != 0.0f ||
			joint_angles[i][2] != 0.0f)
		{
			has_rotation = true;
			break;
		}
	}
	if (!has_rotation)
	{
		static const vec3_t move = {0.0f, 0.0f, 0.0f};
		static const vec3_t scale = {1.0f, 1.0f, 1.0f};
		R_LerpVerts(mod, next_frame, frame, interp, 1.0f - interp,
			(float *)viewer_skeletal_vertices, move, scale, false);
		return viewer_skeletal_vertices;
	}

	joints = (const dmdx_joint_t *)((const byte *)mod + mod->ofs_joints);
	weights = (const dmdx_weight_t *)((const byte *)mod + mod->ofs_weights);
	vertices = (const dmdx_vertex_t *)((const byte *)mod + mod->ofs_mesh_verteces);
	poses = (const dmdx_baseframe_joint_t *)((const byte *)mod + mod->ofs_baseframe_joints)
		+ (size_t)frame * (size_t)mod->num_joints;
	next_poses = (const dmdx_baseframe_joint_t *)((const byte *)mod + mod->ofs_baseframe_joints)
		+ (size_t)next_frame * (size_t)mod->num_joints;

	for (i = 0; i < mod->num_joints; ++i)
	{
		viewer_joint_pose_t *pose = &viewer_joint_poses[i];
		const int parent = joints[i].parent;
		quat_t local_rotation, parent_delta, combined_rotation;

		pose->base_pos[0] = poses[i].pos[0] + interp * (next_poses[i].pos[0] - poses[i].pos[0]);
		pose->base_pos[1] = poses[i].pos[1] + interp * (next_poses[i].pos[1] - poses[i].pos[1]);
		pose->base_pos[2] = poses[i].pos[2] + interp * (next_poses[i].pos[2] - poses[i].pos[2]);
		VectorCopy(pose->base_pos, pose->pos);
		ViewerQuatSlerp(poses[i].orient, next_poses[i].orient, interp, pose->orient);

		if (parent >= 0 && parent < i)
		{
			vec3_t offset, rotated_offset;
			VectorSubtract(pose->base_pos, viewer_joint_poses[parent].base_pos, offset);
			Quat_rotatePoint(viewer_joint_poses[parent].delta, offset, rotated_offset);
			VectorAdd(viewer_joint_poses[parent].pos, rotated_offset, pose->pos);
			memcpy(parent_delta, viewer_joint_poses[parent].delta, sizeof(parent_delta));
		}
		else
		{
			ViewerQuatIdentity(parent_delta);
		}

		ViewerBuildJointRotation(joint_angles[i], local_rotation);
		QuatMultiply(parent_delta, local_rotation, pose->delta);
		QuatMultiply(pose->delta, pose->orient, combined_rotation);
		Quat_normalize(combined_rotation);
		memcpy(pose->orient, combined_rotation, sizeof(pose->orient));
	}

	for (i = 0; i < mod->num_xyz; ++i)
	{
		const dmdx_vertex_t *vertex = &vertices[i];
		vec3_t result = {0.0f, 0.0f, 0.0f};
		int k;

		if (vertex->start < 0 || vertex->count < 0 ||
			vertex->start > mod->num_weights - vertex->count)
		{
			R_Printf(PRINT_ALL, "Model contains an invalid vertex weight range\n");
			return NULL;
		}
		for (k = 0; k < vertex->count; ++k)
		{
			const dmdx_weight_t *weight = &weights[vertex->start + k];
			const viewer_joint_pose_t *pose;
			vec3_t rotated;

			if (weight->joint < 0 || weight->joint >= mod->num_joints)
			{
				R_Printf(PRINT_ALL, "Model contains an invalid vertex joint\n");
				return NULL;
			}
			pose = &viewer_joint_poses[weight->joint];
			Quat_rotatePoint(pose->orient, weight->pos, rotated);
			VectorMA(result, weight->bias, rotated, result);
			VectorMA(result, weight->bias, pose->pos, result);
		}
		VectorCopy(result, viewer_skeletal_vertices[i]);
		viewer_skeletal_vertices[i][3] = 1.0f;
	}
	return viewer_skeletal_vertices;
}

/**
 * Free resources allocated for the model.
 */
static void
FreeModel(dmdx_t *mod)
{
	Hunk_Free(mod);

	if (skin_count)
	{
		/* Delete OpenGL textures */
		glDeleteTextures(skin_count, skins);
	}
	free(viewer_joint_poses);
	viewer_joint_poses = NULL;
	viewer_joint_pose_count = 0;
	free(viewer_skeletal_vertices);
	viewer_skeletal_vertices = NULL;
	viewer_skeletal_vertex_count = 0;
}

/**
 * Render the model with interpolation between frame n and n+1
 * using model's GL command list.
 * interp is the interpolation percent. (from 0.0 to 1.0)
 */
void
RenderFrameItp(int n, float interp, const dmdx_t *mod,
	const vec3_t *joint_angles)
{
	int num_mesh_nodes, i;
	dmdxmesh_t *mesh_nodes;
	const vec4_t *skeletal_vertices;

	n += mod->num_frames;
	n %= mod->num_frames;
	skeletal_vertices = joint_angles ?
		ViewerBuildSkeletalVertices(mod, n, interp, joint_angles) : NULL;

	/* Enable model's texture */
	if (skin_count)
	{
		glBindTexture(GL_TEXTURE_2D, skins[iskin % skin_count]);
	}

	irender %= 2;

	num_mesh_nodes = mod->num_meshes;
	mesh_nodes = (dmdxmesh_t *)((char*)mod + mod->ofs_meshes);

	imesh = (imesh + num_mesh_nodes + 1) % (num_mesh_nodes + 1);
	for (i = 0; i < num_mesh_nodes; i++)
	{
		if (imesh == 0 || (i == (num_mesh_nodes - imesh)))
		{

			if (!irender)
			{
				int *pglcmds;

				pglcmds = (int*)((byte*)mod + mod->ofs_glcmds);

				/* pglcmds points at the start of the command list */
				RenderPacketWithFrame(mod, n, interp,
					pglcmds + mesh_nodes[i].ofs_glcmds, skeletal_vertices);
			}
			else
			{
				const daliasxframe_t *pframe1, *pframe2;
				dtriangle_t *ptri;
				dstvert_t *pstverts;

				const byte *pframes;
				int k, tri_max;

				pframes = (byte*)mod + mod->ofs_frames;
				pframe1 = (const daliasxframe_t*)(pframes + mod->framesize * n);
				pframe2 = (const daliasxframe_t*)(pframes + mod->framesize * ((n + 1) % mod->num_frames));
				ptri = (dtriangle_t *)((byte *)mod + mod->ofs_tris);
				pstverts = (dstvert_t *)((byte *)mod + mod->ofs_st);

				tri_max = mesh_nodes[i].ofs_tris + mesh_nodes[i].num_tris;

				for (k = mesh_nodes[i].ofs_tris; k < tri_max; ++k)
				{
					int j;

					glBegin(GL_TRIANGLE_FAN);

					for (j = 0; j < 3; j++)
					{
						mem_glcmd_t packet;

						packet.index = ptri[k].index_xyz[j];
						packet.s = (float)pstverts[ptri[k].index_st[j]].s / mod->skinwidth;
						packet.t = (float)pstverts[ptri[k].index_st[j]].t / mod->skinheight;

						RenderPacket(interp, &packet, pframe1, pframe2, skeletal_vertices);
					}

					glEnd ();
				}
			}
		}
	}
}

/**
 * Calculate the current frame in animation beginning at frame
 * 'start' and ending at frame 'end', given interpolation percent.
 * interp will be reseted to 0.0 if the next frame is reached.
 */
void
Animate(int start, int end, int *frame, float *interp)
{
	if ((*frame < start) || (*frame > end))
		*frame = start;

	if (*interp >= 1.0f)
	{
		/* Move to next frame */
		*interp = 0.0f;
		(*frame)++;

		if (*frame >= end)
			*frame = start;
	}
}

struct image_s*
find_image(const char *name, imagetype_t type)
{
	int w, h, b;
	byte *data;

	if (!name || !name[0])
	{
		return NULL;
	}

	data = image_load(name, &w, &h, &b);
	if (!data)
	{
		R_Printf(PRINT_ALL, "%s: failed loading!\n", name);
	}
	else
	{
		R_Printf(PRINT_ALL, "upload %s %dx%d %d\n",name, w, h, b);
		upload_texture(data, w, h);
		free(data);
	}

	/* return false as code does not fully support image logic */
	return NULL;
}

void
cleanup(void)
{
	FreeModel(mem_mod);
}

/*
 * https://nehe.gamedev.net/article/replacement_for_gluperspective/21002/
 */
void perspectiveGL( GLdouble fovY, GLdouble aspect, GLdouble zNear, GLdouble zFar )
{
	GLdouble fW, fH;

	fH = tan(fovY / 360 * M_PI) * zNear;
	fW = fH * aspect;

	glFrustum( -fW, fW, -fH, fH, zNear, zFar );
}

void
reshape(int w, int h)
{
	if (h == 0)
	{
		h = 1;
	}

	glViewport (0, 0, (GLsizei)w, (GLsizei)h);

	glMatrixMode (GL_PROJECTION);
	glLoadIdentity ();
	perspectiveGL(45.0, w/(GLdouble)h, 0.1, 10000.0);

	glMatrixMode (GL_MODELVIEW);
	glLoadIdentity ();
}
