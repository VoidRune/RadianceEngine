#version 450
#include "Ashling.glsl"

layout(set = 0, binding = 1) uniform sampler2D SceneDepth;

layout(location = 0) in vec3 inWorld;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec3 inLocal;
layout(location = 3) in vec2 inCoords;
layout(location = 4) flat in vec4 inInfo;
layout(location = 5) flat in vec4 inMore;

layout(location = 0) out vec4 outScene;
layout(location = 1) out vec4 outEmission;

vec3 Ramp(float heat)
{
	const vec3 soot = vec3(0.045, 0.02, 0.014);
	const vec3 ember = vec3(0.42, 0.045, 0.012);
	const vec3 red = vec3(0.86, 0.17, 0.03);
	const vec3 orange = vec3(1.0, 0.45, 0.08);
	const vec3 yellow = vec3(1.0, 0.74, 0.3);
	const vec3 white = vec3(1.0, 0.94, 0.8);
	vec3 color = mix(soot, ember, smoothstep(0.0, 0.2, heat));
	color = mix(color, red, smoothstep(0.18, 0.38, heat));
	color = mix(color, orange, smoothstep(0.36, 0.58, heat));
	color = mix(color, yellow, smoothstep(0.56, 0.78, heat));
	color = mix(color, white, smoothstep(0.78, 0.98, heat));
	return color * (1.0 + 0.8 * smoothstep(0.9, 1.3, heat));
}

vec2 FacePoint(vec3 dir, vec3 center)
{
	vec3 right = normalize(cross(vec3(0.0, 1.0, 0.0), center));
	vec3 up = cross(center, right);
	return vec2(dot(dir - center, right), dot(dir - center, up));
}

void main()
{
	float t = pc.Eye.w;
	float fierce = inInfo.y;
	float blink = inInfo.z;
	float fade = inInfo.w;
	float seed = inMore.x;
	float glow = inMore.y;
	vec3 n = normalize(inNormal);
	vec3 view = normalize(pc.Eye.xyz - inWorld);
	float facing = clamp(dot(n, view), 0.0, 1.0);
	vec3 drift = vec3(seed * 0.71, seed * 0.29 - t * (2.6 + 1.2 * fierce), seed * 1.13);
	vec3 warped = inLocal + 0.06 * vec3(AshlingNoise3(inLocal * 6.0 + drift), 0.0, AshlingNoise3(inLocal * 6.0 + drift + 7.1));
	float streak = 0.62 * AshlingNoise3(warped * vec3(16.0, 3.0, 16.0) + drift) + 0.38 * AshlingNoise3(warped * vec3(30.0, 5.5, 30.0) + drift * 1.7);
	float heat;
	float alpha;
	float additive = 0.0;
	if (inInfo.x < 0.5)
	{
		float s = inCoords.y;
		vec3 q = inLocal;
		float belly = exp(-dot((q - vec3(0.0, 0.12, 0.12)) / vec3(0.2, 0.12, 0.2), (q - vec3(0.0, 0.12, 0.12)) / vec3(0.2, 0.12, 0.2)));
		float licks = smoothstep(0.32, 0.68, streak);
		heat = 0.4 + 0.46 * pow(facing, 0.8) + 0.24 * (licks - 0.5) - 0.22 * smoothstep(0.35, 1.0, s) + 0.2 * belly - 0.18 * (1.0 - facing) * (1.0 - facing);
		heat -= 0.3 * (1.0 - smoothstep(0.0, 0.08, q.y));
		heat += 0.15 * fierce;

		vec3 dir = normalize(q - vec3(0.0, AshlingCore, 0.0));
		float face = smoothstep(0.72, 0.95, dot(dir, normalize(vec3(0.0, 0.8, 0.75)))) * (1.0 - smoothstep(0.4, 0.62, s));
		heat = mix(heat, 0.22 + 0.08 * fierce, face * 0.8);
		float eyes = 0.0;
		float rims = 0.0;
		for (int i = 0; i < 2; i++)
		{
			float sgn = i == 0 ? -1.0 : 1.0;
			vec3 centre = normalize(vec3(sgn * 0.3, 0.78, 0.6));
			vec2 p = FacePoint(dir, centre);
			float c = cos(sgn * 0.45 * fierce);
			float sn = sin(sgn * 0.45 * fierce);
			p = vec2(c * p.x - sn * p.y, sn * p.x + c * p.y);
			vec2 radius = vec2(0.14, 0.2 * (1.0 - 0.92 * blink) * (1.0 - 0.2 * fierce));
			float e = length(p / radius);
			float lid = radius.y * mix(1.3, 0.1, fierce);
			eyes = max(eyes, (1.0 - smoothstep(0.82, 1.0, e)) * (1.0 - smoothstep(lid - 0.015, lid + 0.015, p.y)));
			rims = max(rims, smoothstep(0.82, 1.0, e) * (1.0 - smoothstep(1.0, 1.3, e)));
		}
		vec2 m = FacePoint(dir, normalize(vec3(0.0, 0.55, 0.84)));
		float mouth = (1.0 - smoothstep(0.012, 0.026, abs(length(m - vec2(0.0, 0.05)) - 0.08))) * smoothstep(0.03, 0.0, m.y) * (1.0 - fierce);
		heat = mix(heat, 0.04, max(rims * 0.85, mouth * 0.8));
		heat = mix(heat, 1.3 + 0.25 * fierce, eyes);
		float erode = streak + 0.75 - 1.9 * smoothstep(0.5, 0.98, s);
		alpha = smoothstep(0.0, max(fwidth(erode) * 1.5, 0.05), erode);
		alpha *= mix(smoothstep(0.03, 0.55, facing) * (0.75 + 0.5 * streak), 1.0, max(face, smoothstep(0.08, 0.0, q.y)));
		alpha = max(alpha, eyes);
	}
	else
	{
		float s = inCoords.y;
		vec3 rising = vec3(seed * 0.43, seed * 0.61 - t * (3.6 + 1.5 * fierce), seed * 0.27);
		vec3 bent = inLocal + 0.09 * vec3(AshlingNoise3(inLocal * 5.0 + rising), 0.0, AshlingNoise3(inLocal * 5.0 + rising + 4.3));
		float flame = 0.6 * AshlingNoise3(bent * vec3(15.0, 2.4, 15.0) + rising) + 0.4 * AshlingNoise3(bent * vec3(30.0, 4.6, 30.0) + rising * 1.6);
		flame = mix(flame, AshlingNoise3(bent * vec3(12.0, 2.0, 12.0) + vec3(seed * 1.9, -t * 2.2, t * 1.4)), 0.45);
		float crest = smoothstep(0.08, 0.45, s);
		flame = mix(flame, AshlingNoise3(bent * vec3(6.5, 1.8, 6.5) + vec3(seed * 0.8, -t * 2.6, t * 1.1)), 0.6 * crest);
		float band = smoothstep(0.03, 0.22, facing) * (1.0 - smoothstep(0.35, 0.72, facing));
		float low = 1.0 - smoothstep(0.18, 0.5, inLocal.y);
		float mask = 1.1 * flame + 0.7 * mix(band, 0.82, crest) - 0.8 - 0.9 * smoothstep(0.62, 1.05, s) + 0.2 * s - 0.35 * low;
		alpha = smoothstep(0.0, max(fwidth(mask) * 2.0, 0.12), mask) * smoothstep(0.02, 0.14, facing) * 0.9;
		heat = 0.82 - 0.62 * s + 0.4 * (flame - 0.5) + 0.12 * fierce;
		vec3 toward = normalize(inLocal - vec3(0.0, AshlingCore, 0.0));
		float front = smoothstep(0.35, 0.85, dot(toward, normalize(vec3(0.0, 0.72, 0.7)))) * (1.0 - smoothstep(0.45, 0.85, inLocal.y));
		alpha *= 1.0 - 0.95 * front;
		additive = 0.55;
	}
	alpha *= 1.0 - fade;
	vec2 screen = gl_FragCoord.xy / pc.Screen.xy;
	float sceneZ = AshlingLinearDepth(textureLod(SceneDepth, screen, 0.0).r);
	float selfZ = AshlingLinearDepth(gl_FragCoord.z);
	alpha *= clamp((sceneZ - selfZ) / pc.Camera.z, 0.0, 1.0);
	if (alpha < 0.01)
		discard;
	vec3 radiance = Ramp(heat) * glow;
	outScene = vec4(radiance * alpha, alpha * (1.0 - additive));
	outEmission = vec4(radiance * (pc.Camera.w * alpha * smoothstep(0.5, 1.0, heat)), alpha);
}
