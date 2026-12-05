#version 450
#define TABLE_HEIGHT
#include "Table.glsl"

layout(set = 0, binding = 6) uniform sampler2D SceneLin;
layout(set = 0, binding = 7) uniform sampler2D Scene;
layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

vec3 toScreen(vec3 P)
{
	vec3 v = P - uCamPos; float z = dot(v, uCamFwd);
	return vec3(0.5 + 0.5 * dot(v, uCamRight) / (z * uTan.x), 0.5 - 0.5 * dot(v, uCamUp) / (z * uTan.y), z);
}

void main()
{
	ivec2 px = ivec2(gl_FragCoord.xy);
	vec4 s = texelFetch(Scene, px, 0);
	outColor = s;
	vec3 rd = camRay(inUv);
	if (rd.y > -1e-4) return;
	vec3 P = uCamPos + rd * (s.a / dot(rd, uCamFwd));
	if (abs(P.y) > 0.0012) return;
	float bare = 1.0 - smoothstep(0.0003, 0.002, pile0(P.xz / (2.0 * uPH) + 0.5));
	if (bare <= 0.0) return;
	float sm = vnoise(vec3(P.xz * 3.0, 4.0)) * 0.6 + vnoise(vec3(P.xz * 11.0, 5.0)) * 0.4;
	float rough = 0.3 * mix(0.7, 1.5, sm);
	vec3 N = normalize(vec3((vnoise(vec3(P.xz * 5.0, 1.0)) - 0.5) * 0.025, 1.0, (vnoise(vec3(P.xz * 5.0, 7.0)) - 0.5) * 0.025));
	vec3 R = reflect(rd, N);
	float jit = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
	float t = 0.003, tp = 0.0, conf = 0.0; bool hit = false;
	for (int i = 0; i < 56; i++)
	{
		vec3 q = toScreen(P + R * t);
		if (q.z < uNear || any(lessThan(q.xy, vec2(0.0))) || any(greaterThan(q.xy, vec2(1.0)))) break;
		float dz = q.z - textureLod(Scene, q.xy, 0.0).a;
		float thick = 0.006 + t * 0.08;
		if (dz > 0.0 && dz < thick) { hit = true; conf = 1.0 - smoothstep(0.5 * thick, thick, dz); break; }
		tp = t; t += 0.002 + t * 0.085;
	}
	if (!hit) return;
	for (int i = 0; i < 5; i++)
	{
		float tm = 0.5 * (tp + t); vec3 q = toScreen(P + R * tm);
		if (q.z > textureLod(Scene, q.xy, 0.0).a) t = tm; else tp = tm;
	}
	vec3 q = toScreen(P + R * t);
	vec2 texel = 1.0 / vec2(textureSize(Scene, 0));
	float rad = clamp(t * rough * 220.0, 1.5, 18.0);
	vec3 refl = vec3(0.0); float wsum = 0.0;
	for (int i = 0; i < 10; i++)
	{
		float an = (float(i) + jit) * 2.3999632;
		vec2 o = vec2(cos(an), sin(an)) * rad * sqrt((float(i) + 0.5) / 10.0);
		vec3 c = textureLod(SceneLin, q.xy + o * texel, 0.0).rgb;
		float w = 1.0 / (1.0 + dot(c, vec3(0.3, 0.55, 0.15)));
		refl += c * w; wsum += w;
	}
	refl /= wsum;
	vec2 e = min(q.xy, 1.0 - q.xy);
	float fade = smoothstep(0.0, 0.06, min(e.x, e.y)) * smoothstep(1.6, 0.5, t);
	float NoV = max(dot(N, -rd), 0.0);
	float F = 0.045 + 0.955 * pow(1.0 - NoV, 5.0);
	outColor.rgb += refl * vec3(1.0, 0.9, 0.76) * F * bare * fade * conf * 3.0;
}
