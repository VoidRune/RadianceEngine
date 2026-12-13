#version 450
#include "Trail.glsl"
#include "Fire.glsl"
#include "SkyTone.glsl"

layout(std430, set = 0, binding = 1) readonly buffer StyleBuffer { TrailStyle Styles[]; };
layout(set = 0, binding = 2) uniform sampler2D SceneDepth;

layout(location = 0) in vec2 inUv;
layout(location = 1) in vec4 inColor;
layout(location = 2) in vec2 inAge;
layout(location = 3) flat in uint inTrail;

layout(location = 0) out vec4 outScene;
layout(location = 1) out vec4 outEmission;

float Hash(vec2 p)
{
	vec3 q = fract(vec3(p.xyx) * 0.1031);
	q += dot(q, q.yzx + 33.33);
	return fract((q.x + q.y) * q.z);
}

float Noise(vec2 p)
{
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	float a = Hash(i);
	float b = Hash(i + vec2(1.0, 0.0));
	float c = Hash(i + vec2(0.0, 1.0));
	float d = Hash(i + vec2(1.0, 1.0));
	return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float Glints(float s, float v, float seed, float density, float time)
{
	float cell = floor(s * density);
	float f = fract(s * density);
	float h = Hash(vec2(cell, seed));
	float y = (Hash(vec2(cell, seed + 7.13)) - 0.5) * 1.2;
	vec2 d = vec2((f - 0.5) * 2.0, (v - y) * 2.4);
	float star = max(1.0 - length(d), 0.0);
	star = star * star * star * (1.0 + 2.0 * max(1.0 - abs(d.x) * 9.0, 0.0) + 2.0 * max(1.0 - abs(d.y) * 9.0, 0.0));
	return star * step(0.45, h) * (0.55 + 0.45 * sin(time * 17.0 + h * 40.0));
}

const vec3 SilkLight = vec3(-0.36, 0.55, 0.75);
const float SilkCap = 0.45;
const float SilkCapFade = 0.35;

float Silk(vec2 g, float time, float seed)
{
	return 0.55 * sin(g.x * 2.1 + g.y * 1.4 + time * 3.0 + seed) + 0.3 * sin(g.x * 3.9 - g.y * 2.6 + time * 4.6 + seed * 1.7) + 0.7 * (Noise(vec2(g.x * 1.2 + time * 0.9, g.y * 1.8 + seed)) - 0.5);
}

float Surge(float run, float seed)
{
	float cell = floor(run * 0.95);
	float f = fract(run * 0.95);
	return (0.25 + 0.75 * Hash(vec2(cell, seed + 31.0))) * f * f * (1.0 - smoothstep(0.86, 1.0, f));
}

vec2 Plasma(float d, float y, float extent, float rest, vec2 travel, float glow, float meld, float seed, float time)
{
	float q = travel.x - d;
	float run = q - travel.y;
	float pulse = Surge(run, seed);
	float loose = mix(smoothstep(0.1, 1.3, d), 1.0, 0.8 * meld * exp(-d * 1.6));
	float jag = Noise(vec2(q * 11.0, seed + time * 4.0)) - 0.5;
	float lean = y - (Noise(vec2(q * 1.4, seed + 5.0 + time * 1.7)) - 0.5) * 0.34 * loose;
	float cap = mix(min(d / 0.22, 1.0), 1.0, meld);
	float thick = 0.2 * sqrt(1.0 - (1.0 - cap) * (1.0 - cap)) * pow(rest, 0.75) * (0.75 + 0.8 * pulse) + 0.004;
	float lick = pow(Noise(vec2(q * 5.0, seed + (lean > 0.0 ? 11.0 : 23.0) + time * 3.0)), 2.0);
	float edge = abs(lean) / (thick * (1.0 + 1.1 * lick));
	float torn = Noise(vec2(q * 4.0, lean * 13.0 + seed + time * 2.5));
	float mass = smoothstep(1.0, 0.45, edge + 0.5 * (torn - 0.5));
	float vein = exp(-abs(Noise(vec2(q * 3.2, lean * 15.0 + seed + 1.5 * jag + time * 2.0)) - 0.5) / 0.045);
	float heat = mass * (0.12 + (0.35 + 0.6 * pulse) * vein + (0.2 + 0.85 * pulse) * exp(-edge * edge * 3.0) * rest);
	for (int i = 0; i < 6; i++)
	{
		float h = Hash(vec2(float(i) + 0.5, seed));
		float reach = extent * (0.22 + 0.62 * h);
		float line = (2.0 * Noise(vec2(q * (0.7 + 0.8 * h), float(i) * 7.3 + seed + time * (1.8 + 1.4 * h))) - 1.0) * reach * (0.12 + 0.88 * loose);
		line += 0.07 * loose * (Noise(vec2(q * 11.0, float(i) * 3.1 + seed + time * 5.0)) - 0.5);
		float spark = Surge(run + 0.37 * float(i) + h, seed + float(i) * 3.7);
		float ragged = smoothstep(0.25, 0.85, Noise(vec2(q * 2.1, float(i) * 11.0 + seed + time * 2.2)));
		float away = abs(y - line);
		float width = 0.007 + (0.012 * ragged + 0.016 * spark) * rest;
		heat += (0.35 * ragged + 1.15 * spark) * (0.95 * exp(-away / width) + 0.07 * exp(-away / 0.06)) * smoothstep(0.0, 0.12, d + 0.12 * meld) * pow(rest, 0.6);
	}
	vec2 core = vec2((d - 0.13) * 0.8, y);
	heat += (1.0 - meld) * ((0.8 + 0.5 * glow) * exp(-dot(core, core) / 0.0045) + 0.14 * exp(-length(core) / 0.11));
	float halo = (0.05 + 0.1 * pulse) * exp(-edge * 0.8) * rest;
	float rim = 1.0 - smoothstep(0.75, 1.0, abs(y) / extent);
	float shown = smoothstep(0.0, 0.22, rest) * mix(1.0, smoothstep(0.0, 0.12, d), meld);
	return vec2(heat + halo, mass) * rim * shown;
}

void main()
{
	TrailStyle style = Styles[inTrail];
	uint look = uint(style.Look.x + 0.5);
	float time = pc.Eye.w;
	float seed = style.Pattern.z * 0.0137;
	float v = inUv.y;
	float v2 = v * v;
	float age = clamp(inAge.x, 0.0, 1.0);
	float s = inUv.x * style.Pattern.x + time * style.Pattern.y;
	float window = 1.0 - v2;
	float body = 0.0;
	float core = 0.0;
	vec3 tone = inColor.rgb;
	float hot = 1.0;
	if (look == TrailBlaze)
	{
		float bend = v + (Noise(vec2(s * 0.8, v * 1.5 + seed)) - 0.5) * 0.3;
		float r1 = 1.0 - abs(Noise(vec2(s * 0.6, bend * 3.5 + seed)) * 2.0 - 1.0);
		float r2 = 1.0 - abs(Noise(vec2(s * 1.2, bend * 6.5 - seed)) * 2.0 - 1.0);
		float filaments = (pow(r1, 4.0) * 0.75 + pow(r2, 6.0) * 0.5) * (1.0 - 0.7 * age);
		float cloud = Noise(vec2(s * 1.2, v * 2.2 + seed * 3.0));
		float shape = exp(-v2 * 2.2);
		float line = exp(-v2 * 14.0) * (1.0 - age) * (1.0 - age);
		body = clamp(shape * (0.25 + 0.45 * cloud) * (1.0 - 0.7 * age) + filaments * shape * 1.1 + line, 0.0, 1.0);
		float heat = (shape * (0.35 + 0.4 * cloud) + filaments * shape * 0.8 + line * 0.7) * mix(1.0, 0.4, age);
		tone = FireRamp(inColor.rgb, heat);
		hot = FireHot(heat);
	}
	else if (look == TrailFlame)
	{
		float n = 0.65 * Noise(vec2(s * 3.0, v * 1.7 + seed)) + 0.35 * Noise(vec2(s * 7.0, v * 3.5 - seed));
		float reach = max(1.0 - (0.35 + 0.6 * age) * n, 0.08);
		body = smoothstep(0.0, 0.55, 1.0 - abs(v) / reach) * (0.6 + 0.4 * n);
		core = exp(-v2 * 9.0) * (1.0 - age) * (0.55 + 0.45 * n);
	}
	else if (look == TrailFrost)
	{
		body = exp(-v2 * 8.0) * 0.85 + exp(-v2 * 1.8) * 0.3 * Noise(vec2(s * 2.5, v * 2.0 + seed));
		core = Glints(s, v, seed, 4.0, time) * (1.0 - 0.6 * age);
	}
	else if (look == TrailObsidian)
	{
		body = exp(-v2 * 2.5) * (0.65 + 0.35 * Noise(vec2(s * 2.0, v + seed)));
		float sheen = (abs(v) - 0.5) / 0.16;
		core = exp(-sheen * sheen) * (1.0 - age) * (0.6 + 0.4 * Noise(vec2(s * 4.0, seed)));
	}
	else if (look == TrailChain)
	{
		float link = abs(fract(s) - 0.5) * 2.0;
		body = exp(-v2 * 4.0) * 0.4;
		core = exp(-v2 * 12.0) * smoothstep(0.25, 0.65, link) * (1.0 - 0.5 * age);
	}
	else if (look == TrailSmoke)
	{
		float n = Noise(vec2(s * 1.6, v * 1.3 + seed)) * 0.7 + Noise(vec2(s * 4.1, v * 2.9 - seed)) * 0.3;
		body = smoothstep(0.05, 0.7, window * (0.35 + 0.9 * n)) * (0.45 + 0.55 * age);
		core = Glints(s, v, seed, 5.0, time * 0.6) * (1.0 - age) * (1.0 - age) + exp(-v2 * 10.0) * (1.0 - age) * (1.0 - age) * 0.6;
	}
	else if (look == TrailShade)
	{
		float d = abs(v);
		float aa = max(fwidth(v), 1e-3) * 1.5;
		float ragged = Noise(vec2(s * 1.1 + time * 1.4, seed + (v > 0.0 ? 3.1 : 7.7)));
		float edge = 1.0 - 0.22 * ragged * (0.3 + 0.7 * age);
		float inside = 1.0 - smoothstep(edge - aa, edge, d);
		float x = d / edge;
		vec2 g = vec2(s, v);
		float h = Silk(g, time, seed);
		vec3 n = normalize(vec3((h - Silk(g + vec2(0.04, 0.0), time, seed)) * 14.0, (h - Silk(g + vec2(0.0, 0.04), time, seed)) * 14.0, 1.0));
		float light = max(dot(n, SilkLight), 0.0);
		float fold = smoothstep(0.35, 0.95, h * 0.5 + 0.5);
		tone = inColor.rgb * (0.2 + 0.6 * light) * mix(0.5, 1.0, fold);
		body = inside * mix(1.0, 0.85, x * x);
		float energy = exp(-inAge.y / 1.1);
		float filament = pow(Noise(vec2(s * 0.45 + time * 0.6, v * 8.0 + seed)), 6.0) * 2.5 * energy;
		float rim = pow(smoothstep(0.85, 1.0, x), 2.0);
		core = (smoothstep(0.88, 0.98, light) * fold * 0.45 + rim * 0.4 + filament * 0.7) * inside * mix(0.35, 1.0, pow(1.0 - age, 1.5));
		float cap = SilkCap * (1.0 - sqrt(max(1.0 - v2, 0.0)));
		float lead = inAge.y - cap + (Noise(vec2(v * 3.0 + seed, time * 2.5)) - 0.5) * 0.25;
		float head = smoothstep(0.0, SilkCapFade, lead);
		body *= head;
		core *= head;
	}
	else if (look == TrailPlasma)
	{
		vec2 plasma = Plasma(inAge.y, v * style.Pattern.w, style.Pattern.w, (1.0 - age) * style.Core.z, style.Pattern.xy, style.Core.x, style.Core.y, style.Pattern.z * 0.113, time);
		tone = HoldTone(SkyTone(style.Core.w, plasma.x * (1.0 + 0.15 * style.Core.x)), 1.6) / max(plasma.y, 1e-3);
		body = max(plasma.y, 1e-3);
	}
	else if (look == TrailWisp)
	{
		float y1 = 0.45 * sin(s * 2.3 + seed * 3.0);
		float y2 = -0.45 * sin(s * 1.7 + seed * 5.0 + 1.3);
		float a = (v - y1) / 0.13;
		float b = (v - y2) / 0.13;
		core = (exp(-a * a) + exp(-b * b)) * (1.0 - age);
		body = exp(-v2 * 3.0) * (0.25 + 0.3 * Noise(vec2(s * 1.8, v * 2.0 + seed)));
	}
	else
	{
		body = exp(-v2 * 3.5) * (0.75 + 0.25 * Noise(vec2(s * 1.5, v * 4.0 + seed)));
		core = exp(-v2 * 16.0) * (1.0 - age) * (1.0 - age);
	}
	if (look != TrailShade && look != TrailPlasma)
	{
		body *= window;
		core *= window;
	}

	vec2 screen = gl_FragCoord.xy * pc.Screen.zw;
	float near = pc.Camera.x;
	float far = pc.Camera.y;
	float sceneZ = near * far / (far - textureLod(SceneDepth, screen, 0.0).r * (far - near));
	float trailZ = near * far / (far - gl_FragCoord.z * (far - near));
	float fade = clamp((sceneZ - trailZ) / style.Look.w, 0.0, 1.0);
	float alpha = inColor.a * fade;
	float additive = style.Look.z;
	vec3 radiance = (tone * body + (look == TrailPlasma ? vec3(0.0) : style.Core.rgb * (core * style.Core.a))) * alpha;
	outScene = vec4(radiance, clamp(body * alpha, 0.0, 1.0) * (1.0 - additive));
	outEmission = vec4(radiance * (style.Look.y * 2.0 * hot), 0.0);
}
