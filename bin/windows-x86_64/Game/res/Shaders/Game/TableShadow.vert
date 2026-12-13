#version 450
#define TABLE_HEIGHT
#define TABLE_STATUE
#include "Table.glsl"

layout(std430, set = 0, binding = 6) readonly buffer GrainBuffer { vec4 Grain[]; };

layout(location = 0) out vec2 outQ;

const vec2 Corners[6] = vec2[](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, 1.0));

void main()
{
	int id = gl_InstanceIndex; ivec2 c = ivec2(id % uGrainW, id / uGrainW);
	vec4 A = Grain[2 * id], B = Grain[2 * id + 1];
	float h = fract(float(id) * 0.6180339887), h2 = fract(float(id) * 0.7548776662 + 0.3);
	float size = B.z, r = mix(0.0016, 0.0042, size * size) * (h2 > 0.985 ? 1.6 : 1.0) * uGrainR;
	vec2 uv = A.xy * 0.5 + 0.5; float ph = pile0(uv);
	bool gm = size < 0.08 && B.w < 0.12;
	float y = A.z > 0.0 ? (!gm && statOn(c) ? A.z : ph + A.z) : ph - r * 0.5 * fract(h * 5.3);
	vec3 P = vec3(A.x * uPH, y + r * 0.55, A.y * uPH);
	vec4 ST;
	if (!gm && statBound(c, ST) && ST.w + 0.16 < uBackH && distance(P, statWorld(ST.xyz)) < 0.012)
	{
		gl_Position = vec4(2.0, 2.0, 2.0, 1.0); outQ = vec2(0.0);
		return;
	}
	vec3 s = lightSpace(P);
	float px = clamp(2.0 * r * (1.0 + 0.7 * fract(h * 11.3)) * uSmapPx, 1.0, 32.0);
	vec2 corner = Corners[gl_VertexIndex];
	gl_Position = vec4(s.xy * 2.0 - 1.0 + corner * px / vec2(2048.0, 1024.0), s.z, 1.0);
	outQ = corner;
}
