#version 450

layout(set = 0, binding = 1) uniform sampler2D Scene;
layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

const float Spread = 0.010;

vec3 aces(vec3 x) { return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }

void main()
{
	vec2 size = vec2(textureSize(Scene, 0));
	float sigma = Spread * size.y;
	int taps = clamp(int(ceil(sigma * 3.0)), 4, 64);
	float falloff = -0.5 / (sigma * sigma);
	vec3 sum = textureLod(Scene, inUv, 0.0).rgb;
	float total = 1.0;
	for (int i = 1; i <= taps; i++)
	{
		float weight = exp(float(i * i) * falloff);
		vec2 offset = vec2(0.0, float(i) / size.y);
		sum += (textureLod(Scene, inUv + offset, 0.0).rgb + textureLod(Scene, inUv - offset, 0.0).rgb) * weight;
		total += 2.0 * weight;
	}
	outColor = vec4(pow(aces(sum / total * 1.6), vec3(1.0 / 2.2)), 2.0);
}
