#version 450

layout(triangles, equal_spacing, cw) in;
layout(location = 0) in vec2 texCoordIn[];
layout(location = 1) in vec4 colorIn[];
layout(location = 2) in vec3 positionIn[];
layout(location = 3) in vec4 clipNormalIn[];
layout(location = 4) in float timeIn[];
layout(location = 5) in vec2 scrollIn[];
layout(location = 0) out vec2 texCoord;
layout(location = 1) out vec4 color;
layout(location = 2) out float aTreshold;

void main()
{
	vec3 b = gl_TessCoord;
	vec3 p = positionIn[0] * b.x + positionIn[1] * b.y + positionIn[2] * b.z;
	vec2 uv = texCoordIn[0] * b.x + texCoordIn[1] * b.y + texCoordIn[2] * b.z;
	vec4 n = clipNormalIn[0] * b.x + clipNormalIn[1] * b.y + clipNormalIn[2] * b.z;
	float t = timeIn[0];
	float displacement = sin((p.x + p.y) * 0.025 + t * 2.0) * (27.0 * b.x * b.y * b.z);
	gl_Position = gl_in[0].gl_Position * b.x + gl_in[1].gl_Position * b.y +
		gl_in[2].gl_Position * b.z + n * displacement;
	texCoord = uv + vec2(sin(2.0 * t + uv.y * 3.28), sin(2.0 * t + uv.x * 3.28)) * 0.05 + scrollIn[0];
	color = colorIn[0];
	aTreshold = 0.0;
}
