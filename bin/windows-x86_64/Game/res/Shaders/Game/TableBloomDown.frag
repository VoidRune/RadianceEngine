#version 450

layout(set = 0, binding = 1) uniform sampler2D Source;
layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

void main()
{
	vec2 texel = 1.0 / vec2(textureSize(Source, 0));
	vec3 a = texture(Source, inUv + texel * vec2(-1.0, -1.0)).rgb + texture(Source, inUv + texel * vec2(1.0, -1.0)).rgb
	       + texture(Source, inUv + texel * vec2(-1.0, 1.0)).rgb + texture(Source, inUv + texel * vec2(1.0, 1.0)).rgb;
	vec3 b = texture(Source, inUv).rgb;
	outColor = vec4(min(a * 0.125 + b * 0.5, vec3(60.0)), 1.0);
}
