#version 450

layout(location = 0) in vec3 inVertex;
layout(location = 1) in vec2 inTexCoord;
layout(location = 3) in vec3 inNormal;

layout(push_constant) uniform PushConstant { mat4 vpMatrix; } pc;
layout(set = 1, binding = 0) uniform UniformBufferObject
{
	mat4 model;
	vec4 color;
	float time;
	float sscroll;
	float tscroll;
} ubo;

layout(location = 0) out vec2 texCoord;
layout(location = 1) out vec4 color;
layout(location = 2) out vec3 position;
layout(location = 3) out vec4 clipNormal;
layout(location = 4) out float time;
layout(location = 5) out vec2 scroll;

void main()
{
	gl_Position = pc.vpMatrix * ubo.model * vec4(inVertex, 1.0);
	texCoord = inTexCoord;
	color = ubo.color;
	position = inVertex;
	clipNormal = pc.vpMatrix * ubo.model * vec4(inNormal, 0.0);
	time = ubo.time;
	scroll = vec2(ubo.sscroll, ubo.tscroll);
}
