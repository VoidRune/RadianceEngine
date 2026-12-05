#version 450

layout(set = 0, binding = 1) uniform sampler2D Scene;
layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

vec3 aces(vec3 x) { return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }

void main()
{
	vec2 reach = 22.0 / vec2(textureSize(Scene, 0)) * 4.0;
	vec3 sum = vec3(0.0);
	float total = 0.0;
	for (int i = 0; i < 16; i++)
	{
		float angle = float(i) * 2.3999632;
		float radius = sqrt((float(i) + 0.5) / 16.0);
		float weight = 1.0 - 0.5 * radius;
		sum += textureLod(Scene, inUv + vec2(cos(angle), sin(angle)) * radius * reach, 0.0).rgb * weight;
		total += weight;
	}
	outColor = vec4(pow(aces(sum / total * 1.6), vec3(1.0 / 2.2)), 1.0);
}
