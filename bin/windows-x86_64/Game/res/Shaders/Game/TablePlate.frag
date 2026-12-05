#version 450
#define TABLE_HEIGHT
#define TABLE_SHADOW
#define TABLE_CAUSTIC
#include "Table.glsl"

layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

vec3 studio(vec3 R)
{
	float k = max(dot(R, uLightDir), 0.0);
	return uLightCol * (pow(k, 24.0) * 0.1 + pow(k, 4.0) * 0.006) + vec3(0.002, 0.0018, 0.0016) * (0.4 + 0.6 * max(R.y, 0.0));
}
vec2 puv(vec3 P) { return P.xz / (2.0 * uPH) + 0.5; }

void main()
{
	vec3 ro = uCamPos, rd = camRay(inUv);
	if (rd.y > -1e-4) { outColor = vec4(studio(rd) * 0.2, uFar); gl_FragDepth = 1.0; return; }
	float t0 = (uHMax - ro.y) / rd.y, t1 = -ro.y / rd.y;
	float t = t0, tp = t0; bool hit = false;
	const int N = 48; float stepT = (t1 - t0) / float(N);
	for (int i = 0; i <= N; i++) { vec3 Q = ro + rd * t; if (Q.y <= pile0(puv(Q))) { hit = true; break; } tp = t; t += stepT; }
	if (hit) { for (int i = 0; i < 6; i++) { float tm = 0.5 * (tp + t); vec3 Q = ro + rd * tm; if (Q.y <= pile0(puv(Q))) t = tm; else tp = tm; } }
	else t = t1;
	vec3 P = ro + rd * t; vec2 uv = puv(P);
	float hh = pile0(uv);
	float zv = dot(P - ro, uCamFwd);
	float sandK = smoothstep(0.0004, 0.0025, hh);
	vec2 du = vec2(1.5 / 2048.0, 0.0);
	vec2 sl = vec2(pile1(uv + du.xy) - pile1(uv - du.xy), pile1(uv + du.yx) - pile1(uv - du.yx)) / (4.0 * du.x * uPH);
	vec3 Ns = normalize(vec3(-sl.x, 1.0, -sl.y));
	vec3 Np = normalize(vec3((vnoise(vec3(P.xz * 5.0, 1.0)) - 0.5) * 0.025, 1.0, (vnoise(vec3(P.xz * 5.0, 7.0)) - 0.5) * 0.025));
	vec3 V = -rd, L = uLightDir, H = normalize(L + V);
	float sh = 1.0; vec2 dir = normalize(L.xz); float slope = L.y / length(L.xz);
	for (int i = 1; i <= 18; i++)
	{
		float dist = float(i) * 0.004 * (1.0 + float(i) * 0.12);
		float h2 = pile0(uv + dir * dist / (2.0 * uPH));
		sh = min(sh, clamp(1.0 - (h2 - (P.y + 0.0005 + dist * slope)) / (dist * 0.05 + 0.0008), 0.0, 1.0));
	}
	sh = min(sh, gshadow(P, 0.0015));
	float pl = pool(P.xz);
	vec3 Lc = uLightCol * pl * goboS(P);
	float ao = clamp(1.0 - max(pile4(uv) - hh, 0.0) * 30.0, 0.3, 1.0) * (1.0 - 0.3 * sandK * (1.0 - Ns.y));
	vec3 col;
	{
		vec3 N = Np;
		float NoL = max(dot(N, L), 0.0), NoV = max(dot(N, V), 1e-3), NoH = max(dot(N, H), 0.0), VoH = max(dot(V, H), 0.0);
		float sm = vnoise(vec3(P.xz * 3.0, 4.0)) * 0.6 + vnoise(vec3(P.xz * 11.0, 5.0)) * 0.4;
		float wipe = vnoise(vec3(length(P.xz) * 90.0, atan(P.z, P.x + 1e-7) * 5.0, 2.0));
		float rough = 0.3 * mix(0.7, 1.5, sm) + (wipe - 0.5) * 0.06, a = rough * rough;
		vec3 coat = vec3(1.0, 0.8, 0.52);
		col = vec3(0.010, 0.0085, 0.007) / PI * Lc * NoL * sh;
		col += D_GGX(NoH, a) * V_Smith(NoV, NoL, a) * F_Schlick(vec3(0.04), VoH) * coat * Lc * NoL * sh * 0.3 * mix(1.15, 0.75, sm);
		col += studio(reflect(rd, N)) * F_Schlick(vec3(0.04), NoV) * coat * ao * pl;
		col += vec3(0.010, 0.009, 0.008) * uFillCol * ao;
		float fade = smoothstep(3.2, 1.2, zv);
		vec2 gc = P.xz * 700.0; vec2 gi = floor(gc); vec3 h3 = hash33(vec3(gi, 3.0));
		if (h3.x > 0.86)
		{
			vec2 fp = fract(gc) - 0.5 - (h3.yz - 0.5) * 0.5; float cov = smoothstep(0.25, 0.05, length(fp));
			vec3 fn = normalize(vec3((hash33(vec3(gi, 9.0)).xy - 0.5) * 0.6, 1.0).xzy);
			col += Lc * vec3(1.0, 0.8, 0.5) * pow(max(dot(fn, H), 0.0), 600.0) * cov * 5.0 * sh * fade;
		}
	}
	{
		vec3 N = Ns;
		float NoL = max(dot(N, L), 0.0), NoV = max(dot(N, V), 1e-3), NoH = max(dot(N, H), 0.0), VoH = max(dot(V, H), 0.0);
		vec3 alb = pileAlbedo() * (0.8 + 0.4 * vnoise(vec3(P.xz * 300.0, 2.0)));
		float a = 0.6 * 0.6; vec3 f0 = mix(vec3(0.04), alb, 0.4);
		vec3 cs = (alb * 0.6 / PI + D_GGX(NoH, a) * V_Smith(NoV, NoL, a) * F_Schlick(f0, VoH)) * Lc * NoL * sh;
		cs += alb * uFillCol * max(dot(N, uFillDir), 0.0) * 0.08 * ao + alb * 0.006 * ao;
		col = mix(col, cs, sandK);
		col += causticLight(P.xz) * uLightCol * mix(vec3(0.05), pileAlbedo() * 0.55, sandK);
	}
	col += uLightCol * uHaze * pow(max(dot(rd, uLightDir), 0.0), 5.0) * 0.012;
	gl_FragDepth = clamp((zv - uNear) / (uFar - uNear), 0.0, 1.0);
	outColor = vec4(col, zv);
}
