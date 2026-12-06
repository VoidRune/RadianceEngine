#version 450
#define TABLE_HEIGHT
#define TABLE_SHADOW
#include "Table.glsl"

layout(set = 0, binding = 7) uniform sampler2D Scene;
layout(set = 0, binding = 8) uniform sampler2D Mirror;
layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

const vec2 Taps[5] = vec2[](vec2(0.0), vec2(0.45, 1.0), vec2(1.0, -0.45), vec2(-0.45, -1.0), vec2(-1.0, 0.45));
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
	float dz = dot(rd, uCamFwd);
	vec3 P = uCamPos - rd * (uCamPos.y / rd.y);
	float zp = dot(P - uCamPos, uCamFwd);
	float bare = (1.0 - smoothstep(0.0003, 0.002, pile0(P.xz / (2.0 * uPH) + 0.5))) * smoothstep(0.004, 0.002, zp - s.a);
	if (bare <= 0.0) return;
	vec3 N = normalize(vec3((vnoise(vec3(P.xz * 5.0, 1.0)) - 0.5) * 0.025, 1.0, (vnoise(vec3(P.xz * 5.0, 7.0)) - 0.5) * 0.025));
	vec3 R = reflect(rd, N);
	float NoV = max(dot(N, -rd), 0.0);
	float Fr = 0.3 + 0.7 * pow(1.0 - NoV, 5.0);
	float th = -1.0;
	{
		const int HN = 40;
		float st = (uHMax - P.y) / max(R.y, 0.05) / float(HN), tq = 0.0;
		for (int i = 1; i <= HN; i++)
		{
			float tt = float(i) * st; vec3 Q = P + R * tt; float hp = pile0(Q.xz / (2.0 * uPH) + 0.5);
			if (hp > 0.008 && Q.y < hp - 0.0002) { th = tt; break; }
			tq = tt;
		}
		if (th > 0.0)
			for (int i = 0; i < 5; i++)
			{
				float tm = 0.5 * (tq + th); vec3 Q = P + R * tm;
				if (Q.y < pile0(Q.xz / (2.0 * uPH) + 0.5) - 0.0002) th = tm; else tq = tm;
			}
	}
	vec2 res = vec2(textureSize(Scene, 0));
	float zm = textureLod(Mirror, gl_FragCoord.xy / res, 0.0).a;
	float t = zm > 0.0 ? max((zm - zp) / dz, 0.0) : 0.6;
	vec3 q = toScreen((P + R * t) * vec3(1.0, -1.0, 1.0));
	vec3 refl = vec3(0.0); float cover = 0.0;
	if (uMirrorOn > 0.0)
	{
		float rad = clamp(t * 6.0, 0.6, 2.5);
		for (int i = 0; i < 5; i++)
		{
			vec2 o = Taps[i] * rad;
			vec4 c = texelFetch(Mirror, clamp(ivec2(q.xy * res + o), ivec2(0), ivec2(res) - 1), 0);
			if (i == 0 && c.a <= 0.0 && zm > 0.0) c = texelFetch(Mirror, px, 0);
			float hitK = step(1e-4, c.a) * (th > 0.0 ? step((c.a - zp) / dz, th + 0.006) : 1.0);
			refl += c.rgb * hitK; cover += hitK;
		}
		refl /= max(cover, 1.0); cover *= 0.2 * uMirrorOn;
	}
	vec3 fill = vec3(0.0);
	if (th > 0.0 && cover < 0.999)
	{
		vec3 Q = P + R * th; vec2 uv = Q.xz / (2.0 * uPH) + 0.5;
		vec2 du = vec2(1.5 / 1024.0, 0.0);
		vec2 sl = vec2(pile1(uv + du.xy) - pile1(uv - du.xy), pile1(uv + du.yx) - pile1(uv - du.yx)) / (4.0 * du.x * uPH);
		vec3 Nh = normalize(vec3(-sl.x, 1.0, -sl.y));
		float sh = 1.0; vec2 dir = normalize(uLightDir.xz); float slope = uLightDir.y / length(uLightDir.xz);
		for (int i = 1; i <= 10; i++)
		{
			float dist = float(i) * 0.006 * (1.0 + float(i) * 0.12);
			float h2 = pile0(uv + dir * dist / (2.0 * uPH));
			sh = min(sh, clamp(1.0 - (h2 - (Q.y + 0.0005 + dist * slope)) / (dist * 0.05 + 0.0008), 0.0, 1.0));
		}
		sh = min(sh, gshadow(Q, 0.0015));
		float ao = clamp(1.0 - max(pile4(uv) - Q.y, 0.0) * 30.0, 0.3, 1.0);
		fill = sandShade(Q, Nh, -R, sh, ao);
	}
	vec2 e = min(q.xy, 1.0 - q.xy);
	float edge = smoothstep(-0.02, 0.01, min(e.x, e.y));
	outColor.rgb += mix(fill, refl, cover * edge) * vec3(1.0, 0.9, 0.76) * Fr * bare * 3.0;
}
