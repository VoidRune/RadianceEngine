#version 450
#include "Table.glsl"

layout(location = 0) in vec2 inQ;
layout(location = 1) flat in vec3 inBase;
layout(location = 2) flat in vec4 inSpec;
layout(location = 3) flat in vec4 inAxis;
layout(location = 4) flat in vec4 inDepth;
layout(location = 0) out vec4 outColor;

void main()
{
	vec2 q = inQ * (1.0 / 0.88), across = vec2(-inAxis.y, inAxis.x);
	vec2 e = vec2(dot(q, inAxis.xy), dot(q, across) * inAxis.z);
	float rr = dot(e, e);
	float k = floor((atan(e.y, e.x) + inDepth.w) * (5.0 / 6.2831853) + 0.5), ac = k * (6.2831853 / 5.0) - inDepth.w;
	vec2 fd = vec2(cos(ac), sin(ac));
	if (rr > 1.0 || dot(e, fd) > 0.86) discard;
	vec2 f = rr < 0.3 ? vec2(0.0) : fd * 0.8;
	vec2 m = mix(e, f, 0.75) * inAxis.w;
	vec2 n = m.x * inAxis.xy + m.y * across;
	vec3 N = normalize(uCamRight * n.x + uCamUp * n.y - uCamFwd * sqrt(max(1.0 - dot(m, m), 0.0)));
	vec3 L = uLightDir, H = normalize(L - uCamFwd);
	float NoL = max(dot(N, L), 0.0);
	vec3 col = inBase * (0.3 + 0.7 * NoL) + inSpec.rgb * min(D_GGX(max(dot(N, H), 0.0), inSpec.w) * inDepth.z, 6.0) * NoL;
	outColor = vec4(col, inDepth.x - inDepth.y * sqrt(max(1.0 - rr, 0.0)));
}
