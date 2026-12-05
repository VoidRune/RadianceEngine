#version 450
#include "Table.glsl"

layout(set = 0, binding = 1) uniform sampler2D Source;
layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

float coc(float z) { float d = z - uFocus; float c = uAperture * sign(d) * max(abs(d) - uDead * uFocus, 0.0) / max(z, 1e-3); return clamp(d < 0.0 ? c * 0.7 : c, -uMaxCoc, uMaxCoc); }

void main()
{
	vec2 texel = 1.0 / vec2(textureSize(Source, 0));
	vec4 a = texture(Source, inUv + texel * vec2(-0.5, -0.5)), b = texture(Source, inUv + texel * vec2(0.5, -0.5));
	vec4 c = texture(Source, inUv + texel * vec2(-0.5, 0.5)), d = texture(Source, inUv + texel * vec2(0.5, 0.5));
	vec4 kw = 1.0 / (1.0 + vec4(dot(a.rgb, vec3(0.3, 0.6, 0.1)), dot(b.rgb, vec3(0.3, 0.6, 0.1)), dot(c.rgb, vec3(0.3, 0.6, 0.1)), dot(d.rgb, vec3(0.3, 0.6, 0.1))));
	outColor = vec4((a.rgb * kw.x + b.rgb * kw.y + c.rgb * kw.z + d.rgb * kw.w) / dot(kw, vec4(1.0)), coc(min(min(a.a, b.a), min(c.a, d.a))));
}
