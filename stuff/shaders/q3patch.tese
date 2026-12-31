#version 450

layout(quads, equal_spacing, cw) in;
in gl_PerVertex { vec4 gl_Position; } gl_in[];
out gl_PerVertex { vec4 gl_Position; };
layout(location = 0) in vec2 texCoordIn[];
layout(location = 1) in vec2 lightmapIn[];
layout(location = 2) in float viewLightmapsIn[];
layout(location = 3) in vec3 worldCoordIn[];
layout(location = 5) flat in uint lightFlagsIn[];
layout(location = 0) out vec2 texCoord;
layout(location = 1) out vec2 texCoordLmap;
layout(location = 2) out float viewLightmaps;
layout(location = 3) out vec3 worldCoord;
layout(location = 4) out vec3 worldNormal;
layout(location = 5) flat out uint lightFlags;

void main()
{
    float u = gl_TessCoord.x;
    float v = gl_TessCoord.y;
    vec3 bu = vec3((1.0-u)*(1.0-u), 2.0*u*(1.0-u), u*u);
    vec3 bv = vec3((1.0-v)*(1.0-v), 2.0*v*(1.0-v), v*v);
    vec3 du = vec3(-2.0*(1.0-u), 2.0-4.0*u, 2.0*u);
    vec3 dv = vec3(-2.0*(1.0-v), 2.0-4.0*v, 2.0*v);
    vec3 tangentU = vec3(0.0);
    vec3 tangentV = vec3(0.0);
    gl_Position = vec4(0.0);
    texCoord = vec2(0.0);
    texCoordLmap = vec2(0.0);
    worldCoord = vec3(0.0);
    for (int y = 0; y < 3; y++)
    {
        for (int x = 0; x < 3; x++)
        {
            int i = y * 3 + x;
            float w = bu[x] * bv[y];
            gl_Position += gl_in[i].gl_Position * w;
            texCoord += texCoordIn[i] * w;
            texCoordLmap += lightmapIn[i] * w;
            worldCoord += worldCoordIn[i] * w;
            tangentU += worldCoordIn[i] * du[x] * bv[y];
            tangentV += worldCoordIn[i] * bu[x] * dv[y];
        }
    }
    vec3 n = cross(tangentV, tangentU);
    worldNormal = dot(n, n) > 1e-12 ? normalize(n) : vec3(0.0, 0.0, 1.0);
    viewLightmaps = viewLightmapsIn[0];
    lightFlags = lightFlagsIn[0];
}
