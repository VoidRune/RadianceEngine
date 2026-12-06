#version 450
#define TABLE_SHADOW
#include "Table.glsl"

layout(location = 0) out vec3 outColor;
layout(location = 1) out float outZ;
layout(location = 2) out vec2 outQ;

const vec2 Corners[6] = vec2[](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, 1.0));

void main()
{
	float id = float(gl_InstanceIndex);
	vec3 h = hash33(vec3(id * 0.137, id * 0.0731 + 3.1, 7.7));
	vec3 hh = hash33(h * 91.7);
	float t = uTime;
	vec3 P = uDustC + vec3((h.x - 0.5) * 2.4, 0.03 + 0.4 * h.y * h.y, (h.z - 0.5) * 2.4);
	P += vec3(sin(t * 0.06 + hh.x * 40.0), 0.4 * sin(t * 0.07 + hh.y * 40.0), cos(t * 0.09 + hh.z * 40.0)) * 0.035;
	vec3 v = P - uCamPos; float z = dot(v, uCamFwd);
	outQ = Corners[gl_VertexIndex];
	if (z < uNear * 2.0) { gl_Position = vec4(2.0, 2.0, 2.0, 1.0); outColor = vec3(0.0); outZ = 0.0; return; }
	float d = z - uFocus, coc = uAperture * max(abs(d) - uDead * uFocus, 0.0) / z * (d < 0.0 ? 0.7 : 1.0);
	float sz = clamp(max(3.2, 2.0 * coc), 3.2, 56.0);
	vec2 res = vec2(uPxFocal * 2.0 * uTan.y * uAspect, uPxFocal * 2.0 * uTan.y);
	vec2 ndc = vec2(dot(v, uCamRight) / (z * uTan.x), -dot(v, uCamUp) / (z * uTan.y));
	gl_Position = vec4(ndc + outQ * sz / res, 0.0, 1.0);
	float phase = dustPhase(dot(normalize(v), uLightDir)) * 4.0 * PI;
	float beam = goboRaw(P) * pool(P.xz);
	float vis = beam * beam * 1.6 * gshadow(P, 0.003);
	float glint = pow(0.5 + 0.5 * sin(t * (0.6 + 0.9 * hh.z) + hh.y * 60.0), 3.0);
	outColor = uLightCol * uDustK * vis * phase * (0.4 + 0.6 * hh.x) * (0.25 + 1.5 * glint) * (3.2 / sz) * (3.2 / sz);
	outZ = z;
}
