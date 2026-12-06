#version 450
#include "Table.glsl"

layout(set = 0, binding = 1) uniform sampler2D Current;
layout(set = 0, binding = 2) uniform sampler2D History;
layout(set = 0, binding = 3) uniform sampler2D Depth;
layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

void main()
{
	vec4 c = texture(Current, inUv);
	float z = texture(Depth, inUv).a;
	vec3 rd = camRay(inUv); vec3 P = uCamPos + rd * (z / max(dot(rd, uCamFwd), 1e-3));
	vec3 v = P - uPrevPos; float pz = dot(v, uPrevFwd);
	vec2 pn = vec2(dot(v, uPrevRight) / (pz * uPrevTan.x), dot(v, uPrevUp) / (pz * uPrevTan.y));
	vec2 puv = vec2(pn.x * 0.5 + 0.5, 0.5 - pn.y * 0.5);
	if (uValid < 0.5 || pz < 1e-3 || any(lessThan(puv, vec2(0.0))) || any(greaterThan(puv, vec2(1.0)))) { outColor = c; return; }
	vec2 tx = 1.0 / vec2(textureSize(Current, 0));
	vec3 m1 = vec3(0.0), m2 = vec3(0.0);
	for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) { vec3 s = texture(Current, inUv + vec2(x, y) * tx).rgb; m1 += s; m2 += s * s; }
	m1 /= 9.0; vec3 sd = sqrt(max(m2 / 9.0 - m1 * m1, 0.0));
	vec3 ext = sd * 3.0 + m1 * 0.1 * 3.0;
	vec4 h = texture(History, puv);
	h.rgb = clamp(h.rgb, m1 - ext, m1 + ext);
	outColor = vec4(mix(h.rgb, c.rgb, 0.12), c.a);
}
