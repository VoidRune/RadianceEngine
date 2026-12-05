#version 450
#include "Table.glsl"

layout(set = 0, binding = 1) uniform sampler2D Source;
layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

void main()
{
	vec2 texel = 1.0 / vec2(textureSize(Source, 0));
	vec4 c0 = texture(Source, inUv); float cc = abs(c0.a) * 0.5;
	float w0 = 1.0 / max(cc * cc, 1.0);
	vec3 sum = c0.rgb * w0; float wsum = w0;
	float R = uMaxCoc * 0.5; float rot = 6.2831853 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))) + uFrameRot);
	for (int i = 0; i < 64; i++)
	{
		float fi = float(i) + 0.5; float r = sqrt(fi / 64.0) * R; float ang = fi * 2.39996323 + rot;
		vec4 s = texture(Source, inUv + vec2(cos(ang), sin(ang)) * r * texel); float c = abs(s.a) * 0.5;
		if (s.a > c0.a) c = min(c, cc + 1.0);
		float cov = clamp(c - r + 1.0, 0.0, 1.0);
		float w = cov / max(c * c, 1.0) * (1.0 + 0.6 * smoothstep(0.4, 3.0, dot(s.rgb, vec3(0.3, 0.6, 0.1))));
		sum += s.rgb * w; wsum += w;
	}
	outColor = vec4(sum / wsum, c0.a);
}
