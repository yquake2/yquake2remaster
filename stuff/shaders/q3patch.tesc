#version 450

layout(vertices = 9) out;
in gl_PerVertex { vec4 gl_Position; } gl_in[];
out gl_PerVertex { vec4 gl_Position; } gl_out[];
layout(location = 0) in vec2 texCoordIn[];
layout(location = 1) in vec2 lightmapIn[];
layout(location = 2) in float viewLightmapsIn[];
layout(location = 3) in vec3 worldCoordIn[];
layout(location = 5) flat in uint lightFlagsIn[];
layout(location = 0) out vec2 texCoordOut[];
layout(location = 1) out vec2 lightmapOut[];
layout(location = 2) out float viewLightmapsOut[];
layout(location = 3) out vec3 worldCoordOut[];
layout(location = 5) flat out uint lightFlagsOut[];

void main()
{
    gl_out[gl_InvocationID].gl_Position = gl_in[gl_InvocationID].gl_Position;
    texCoordOut[gl_InvocationID] = texCoordIn[gl_InvocationID];
    lightmapOut[gl_InvocationID] = lightmapIn[gl_InvocationID];
    viewLightmapsOut[gl_InvocationID] = viewLightmapsIn[gl_InvocationID];
    worldCoordOut[gl_InvocationID] = worldCoordIn[gl_InvocationID];
    lightFlagsOut[gl_InvocationID] = lightFlagsIn[gl_InvocationID];
    if (gl_InvocationID == 0)
    {
        gl_TessLevelInner[0] = 4.0;
        gl_TessLevelInner[1] = 4.0;
        gl_TessLevelOuter[0] = 4.0;
        gl_TessLevelOuter[1] = 4.0;
        gl_TessLevelOuter[2] = 4.0;
        gl_TessLevelOuter[3] = 4.0;
    }
}
