#version 450

layout(set = 0, binding = 1) uniform sampler2D Source;
layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

const float Spread = 0.010;

void main()
{
	vec2 size = vec2(textureSize(Source, 0));
	float sigma = Spread * size.y;
	int taps = clamp(int(ceil(sigma * 3.0)), 4, 64);
	float falloff = -0.5 / (sigma * sigma);
	vec3 sum = min(textureLod(Source, inUv, 0.0).rgb, vec3(6.0));
	float total = 1.0;
	for (int i = 1; i <= taps; i++)
	{
		float weight = exp(float(i * i) * falloff);
		vec2 offset = vec2(float(i) / size.x, 0.0);
		sum += (min(textureLod(Source, inUv + offset, 0.0).rgb, vec3(6.0)) + min(textureLod(Source, inUv - offset, 0.0).rgb, vec3(6.0))) * weight;
		total += 2.0 * weight;
	}
	outColor = vec4(sum / total, 1.0);
}
