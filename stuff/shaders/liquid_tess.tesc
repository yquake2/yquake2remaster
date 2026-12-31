#version 450

layout(vertices = 3) out;
layout(location = 0) in vec2 texCoordIn[];
layout(location = 1) in vec4 colorIn[];
layout(location = 2) in vec3 positionIn[];
layout(location = 3) in vec4 clipNormalIn[];
layout(location = 4) in float timeIn[];
layout(location = 5) in vec2 scrollIn[];
layout(location = 0) out vec2 texCoordOut[];
layout(location = 1) out vec4 colorOut[];
layout(location = 2) out vec3 positionOut[];
layout(location = 3) out vec4 clipNormalOut[];
layout(location = 4) out float timeOut[];
layout(location = 5) out vec2 scrollOut[];

void main()
{
	gl_out[gl_InvocationID].gl_Position = gl_in[gl_InvocationID].gl_Position;
	texCoordOut[gl_InvocationID] = texCoordIn[gl_InvocationID];
	colorOut[gl_InvocationID] = colorIn[gl_InvocationID];
	positionOut[gl_InvocationID] = positionIn[gl_InvocationID];
	clipNormalOut[gl_InvocationID] = clipNormalIn[gl_InvocationID];
	timeOut[gl_InvocationID] = timeIn[gl_InvocationID];
	scrollOut[gl_InvocationID] = scrollIn[gl_InvocationID];
	if (gl_InvocationID == 0)
	{
		gl_TessLevelInner[0] = 4.0;
		gl_TessLevelOuter[0] = 4.0;
		gl_TessLevelOuter[1] = 4.0;
		gl_TessLevelOuter[2] = 4.0;
	}
}
