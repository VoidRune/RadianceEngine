#include "SkyTone.glsl"

const uint ShapeEclipseFlash = 23u;
const uint ShapeEclipse = 24u;
const uint ShapeEclipseBurst = 25u;
const uint DecalEclipseScar = 29u;

const float EclipseExtent = 2.6;
const float BurstExtent = 1.3;

struct Glare
{
	vec3 Color;
	float Cover;
};

bool IsEclipseShape(uint shape)
{
	return shape >= ShapeEclipseFlash && shape <= ShapeEclipseBurst;
}

float Turn(vec2 p)
{
	return atan(p.y, p.x) / Tau + 0.5;
}

float FlareSpikes(float r, float turn, float count, float salt, float reach, float width)
{
	float cell = turn * count;
	float light = 0.0;
	for (int o = -1; o <= 1; o++)
	{
		float id = mod(floor(cell) + float(o), count);
		uint key = uint(id) * 73u + uint(salt) * 131u;
		float a = HashUnit(key + 3u);
		float b = HashUnit(key + 19u);
		float middle = floor(cell) + float(o) + 0.5 + 0.7 * (a - 0.5);
		float span = reach * (0.22 + 0.78 * b * b);
		float x = clamp(r / span, 0.0, 1.0);
		float away = abs(cell - middle) / count * Tau * (r + 1.0);
		float taper = pow(1.0 - x, 2.4);
		light += exp(-away / (width * taper + 0.0035)) * (1.0 - x) * (0.55 + 0.45 * b);
	}
	return light;
}

float StarRays(float r, float turn, float count, float salt, float reach, float width)
{
	float cell = turn * count;
	float light = 0.0;
	for (int o = -1; o <= 1; o++)
	{
		float id = mod(floor(cell) + float(o), count);
		uint key = uint(id) * 73u + uint(salt) * 131u;
		float a = HashUnit(key + 3u);
		float b = HashUnit(key + 19u);
		float span = reach * (0.35 + 0.65 * b);
		float x = clamp(r / span, 0.0, 1.0);
		float away = abs(cell - floor(cell) - float(o) - 0.5 - 0.7 * (a - 0.5)) / count * Tau * r;
		float body = width * (0.5 + 0.8 * b) * sin(3.14159 * pow(x, 0.55)) + 0.002;
		light += exp(-away * away / (body * body)) * pow(1.0 - x, 0.7) + 0.06 * exp(-away / (body * 2.5)) * (1.0 - x);
	}
	return light;
}

float BrokenRing(float r, float turn, float radius, float salt, float erode, float width)
{
	float wobble = 0.1 * (PeriodicNoise(vec2(turn * 5.0 + salt, salt * 0.31), 5.0) - 0.5) + 0.09 * (PeriodicNoise(vec2(turn * 14.0 + salt, 3.0 + salt * 0.17), 14.0) - 0.5) + 0.05 * (PeriodicNoise(vec2(turn * 43.0 + salt, 7.0), 43.0) - 0.5);
	float away = abs(r - radius * (1.0 + wobble));
	float keep = smoothstep(erode, erode + 0.22, PeriodicNoise(vec2(turn * 9.0 + salt * 1.3, 11.0 + salt * 0.23), 9.0) * 0.7 + PeriodicNoise(vec2(turn * 23.0 + salt, 17.0), 23.0) * 0.3);
	float beads = 0.2 + 1.5 * pow(PeriodicNoise(vec2(turn * 19.0 + salt, 23.0), 19.0), 2.5);
	width *= 0.55 + beads;
	return (exp(-away / width) * beads + 0.2 * exp(-away / (width * 6.0))) * keep;
}

float SunSide(float r, float turn, vec2 p, float angle, float salt)
{
	float facing = dot(p / max(r, 1e-3), vec2(cos(angle), sin(angle)));
	return smoothstep(-0.4, 0.4, facing + 0.9 * (Fbm(p * 2.7 + salt) - 0.5));
}

float Reveal(float angle, float contact, float fill, float smoke)
{
	float away = abs(mod(angle - contact + 0.5 * Tau, Tau) - 0.5 * Tau);
	return smoothstep(0.0, 0.9, fill * 4.1 - away + 0.5 * (smoke - 0.5));
}

Glare EclipseGlare(vec2 p, vec4 params, float salt, float px, float time)
{
	float close = clamp(params.x, 0.0, 1.0);
	float over = max(params.x - 1.0, 0.0);
	float fill = params.z;
	float r = length(p);
	float turn = Turn(p);
	float angle = atan(p.y, p.x);
	float sun = SunSide(r, turn, p, params.y, salt);
	float ignite = smoothstep(0.45, 0.9, close);
	float flare = smoothstep(0.3, 0.9, close) + over;
	float smoke = Fbm(Rotate(p, 0.5 * close - 0.8 * r) * 2.6 + vec2(time * 0.7, salt));
	float sunContact = params.y + params.w;
	float moonContact = params.y + 3.14159 - params.w;
	float lit = max(Reveal(angle, sunContact, fill, smoke), Reveal(angle, moonContact, fill, smoke));

	float disc = 1.0 - smoothstep(1.0 - px, 1.0 + px, r);
	float cover = disc * smoothstep(0.2, 0.65, close * 1.15 + 0.35 * (smoke - 0.5) + 0.3 * (r - 0.6));
	float skirt = (1.0 - smoothstep(1.0, 1.9, r + 0.5 * (smoke - 0.5))) * (1.0 - disc);
	vec3 color = SkyTone(sun, 0.4) * pow(clamp(r, 0.0, 1.0), 5.0) * smoke * cover * 0.35;
	color += SkyTone(sun, 0.45) * smoke * smoke * skirt * 0.8 * lit;

	float edge = r - 1.0;
	float flow = PeriodicNoise(vec2(turn * 13.0 + salt, edge * 4.0 - time * 1.6), 13.0);
	float band = exp(-abs(edge) / (edge < 0.0 ? 0.045 : 0.05 + 0.17 * flow * flow)) * (0.35 + 1.1 * flow);
	float rim = exp(-abs(edge) / 0.026) + 0.3 * exp(-abs(edge) / (edge < 0.0 ? 0.035 : 0.09));
	color += SkyTone(sun, 0.72 + 0.28 * sun) * band * lit * (1.0 - 0.25 * ignite);
	color += SkyTone(max(sun, 0.35 * ignite), 1.0) * rim * lit * mix(0.3, 1.0, ignite);

	float pour = smoothstep(0.0, 0.2, fill) * (1.0 - smoothstep(0.45, 1.0, fill));
	if (pour > 0.0)
	{
		vec2 a = p - vec2(cos(sunContact), sin(sunContact));
		vec2 b = p - vec2(cos(moonContact), sin(moonContact));
		float spread = 0.02 + 0.09 * fill;
		color += (SunTone(1.0) * exp(-dot(a, a) / spread) + MoonTone(0.7) * exp(-dot(b, b) / spread)) * pour * 0.65;
	}
	if (edge > -0.06 && flare > 0.0)
	{
		float out1 = max(edge, 0.0);
		float spikes = FlareSpikes(out1, fract(turn + 0.013 * salt), 24.0, salt, 0.95 * flare, 0.085) + FlareSpikes(out1, fract(turn + 0.31), 13.0, salt + 5.0, 1.75 * flare, 0.06);
		color += SkyTone(max(sun, 0.55), 0.95) * spikes * 1.05 * flare * smoothstep(-0.06, 0.0, edge);
	}
	float window = 1.0 - smoothstep(EclipseExtent * 0.82, EclipseExtent * 0.98, r);
	return Glare(HoldTone(color, 1.5) * window, cover + skirt * lit * 0.3 * smoke);
}

Glare BurstGlare(vec2 p, vec4 params, float salt, float px, float time)
{
	float age = params.x;
	float core = params.y;
	float r = length(p);
	float turn = Turn(p);
	float sun = SunSide(r, turn, p, params.z, salt);
	float open = 1.0 - exp(-age * 8.0);
	float front = mix(core, 1.0, open);
	float swirl = Fbm(Rotate(p, 0.7 * open) * 3.4 + salt);
	float held = age < 0.1 ? 1.0 : exp(-(age - 0.1) * 3.5);
	float linger = age < 0.2 ? 1.0 : exp(-(age - 0.2) * 2.6);
	float ragged = 0.22 * (PeriodicNoise(vec2(turn * 9.0 + salt, age * 2.0), 9.0) - 0.5) + 0.1 * (PeriodicNoise(vec2(turn * 23.0 + salt, age * 3.0), 23.0) - 0.5);
	float blast = PeriodicNoise(vec2(turn * 19.0 + salt, r * 2.2 - age * 3.4), 19.0) * 0.6 + PeriodicNoise(vec2(turn * 41.0 - salt, r * 3.0 - age * 4.6), 41.0) * 0.4;
	vec3 color = vec3(0.0);

	float middle = r / (core * mix(0.6, 1.0, open));
	color += vec3(1.5, 1.2, 0.82) * ((1.6 * exp(-middle * middle * 11.0) + 0.14 * exp(-middle * 3.2)) * held * held);
	float within = 1.0 - smoothstep(core * 0.8, core * 1.08, r * (1.0 + ragged));
	color += SunTone(0.35 + 0.6 * blast) * within * (0.05 + 1.2 * blast * blast) * mix(0.4, 1.0, smoothstep(core * 0.2, core, r)) * linger * linger;

	float reach = mix(0.75, 1.24, open);
	float rays = StarRays(r, fract(turn + 0.017 * salt), 13.0, salt, reach, 0.036) + 0.7 * StarRays(r, fract(turn + 0.21), 23.0, salt + 7.0, 0.85 * reach, 0.02);
	rays += 0.8 * StarRays(r, fract(turn + 0.37), 17.0, salt + 19.0, 1.2 * smoothstep(0.06, 0.2, age) + 0.01, 0.024) * step(0.06, age);
	color += SkyTone(1.0 - smoothstep(core * 1.3, core * 2.1, r) * (1.0 - 0.6 * sun), 1.0) * rays * 0.7 * held;
	float past = max(r - core, 0.0);
	float crown = FlareSpikes(past / core, fract(turn + 0.013 * salt), 24.0, salt, mix(0.9, 1.25, open), 0.1) + FlareSpikes(past / core, fract(turn + 0.31), 13.0, salt + 5.0, mix(1.2, 1.6, open), 0.07);
	color += SkyTone(1.0 - 0.6 * smoothstep(core * 1.2, core * 2.0, r), 0.95) * crown * held * smoothstep(core * 0.92, core, r);

	float outside = smoothstep(core * 0.8, core * 1.1, r) * (1.0 - smoothstep(front * 0.84, front * 1.05, r * (1.0 + ragged)));
	float billow = Fbm(Rotate(p, 0.5 * open) * 6.5 * mix(1.35, 1.0, open) + vec2(salt, 3.0 * swirl));
	float flame = smoothstep(0.34, 0.78, 0.55 * billow + 0.45 * swirl + 0.22 * (blast - 0.5) * held);
	color += MoonTone(0.35 + 0.55 * flame) * outside * (0.05 + 1.5 * flame + 0.7 * pow(blast, 3.0) * held) * linger * mix(1.0, 0.7, sun);
	color += SunTone(1.05) * BrokenRing(r, turn, core, salt, 0.1 + 0.5 * age, 0.013) * smoothstep(0.0, 0.06, age) * linger;
	float surge = (r * (1.0 + ragged) - front) / 0.07;
	color += SkyTone(0.45 * sun, 1.0) * exp(-surge * surge) * 0.9 * exp(-age * 7.0);

	float window = (1.0 - smoothstep(BurstExtent * 0.86, BurstExtent * 0.99, r)) * (1.0 - smoothstep(0.95, 1.35, age));
	float soot = (outside * (1.0 - 0.5 * flame) + within * 0.8 * smoothstep(0.06, 0.3, age)) * smoothstep(1.1 * age - 0.25, 1.1 * age + 0.15, swirl);
	return Glare(HoldTone(color, 1.3) * window, clamp(soot, 0.0, 0.8) * window);
}

Glare FlashGlare(vec2 p, vec4 params, float salt)
{
	float age = params.x;
	float held = age < 0.08 ? 1.0 : exp(-(age - 0.08) * 6.5);
	float open = 1.0 - exp(-age * 16.0);
	float r = length(p);
	float turn = Turn(p);
	float middle = r / mix(0.12, 0.2, open);
	float rays = StarRays(r, fract(turn + 0.017 * salt), 11.0, salt + 3.0, mix(0.45, 0.95, open), 0.022) + 0.6 * StarRays(r, fract(turn + 0.11), 19.0, salt + 11.0, mix(0.3, 0.7, open), 0.012);
	vec3 color = vec3(1.5, 1.22, 0.86) * (1.2 * exp(-middle * middle) + 0.12 * exp(-middle * 1.1)) + SunTone(1.05) * rays * 0.7;
	return Glare(HoldTone(color * held, 1.2) * (1.0 - smoothstep(0.8, 1.0, r)), 0.0);
}

Glare EclipseShapeGlare(uint shape, vec2 uv, vec4 params, uint seed, float pixel, float time)
{
	float salt = float(seed % 211u);
	if (shape == ShapeEclipseFlash)
		return FlashGlare(uv, params, salt);
	if (shape == ShapeEclipse)
		return EclipseGlare(uv * EclipseExtent, params, salt, max(pixel * EclipseExtent, 1e-4), time);
	return BurstGlare(uv * BurstExtent, params, salt, max(pixel * BurstExtent, 1e-4), time);
}

Glare EclipseScarGlare(vec2 uv, vec4 params, uint seed, float time)
{
	float salt = float(seed % 211u);
	float heat = clamp(params.x, 0.0, 1.0);
	float core = params.y;
	vec2 p = uv * BurstExtent;
	float r = length(p);
	float turn = Turn(p);
	float erode = mix(0.8, 0.32, heat);
	float smoke = Fbm(p * 3.0 + salt + vec2(time * 0.25, 0.0));
	vec3 color = SunTone(1.0) * BrokenRing(r, turn, core, salt, erode, 0.012) * (0.25 + 0.75 * heat);
	color += MoonTone(0.5) * smoothstep(core * 0.8, core * 1.2, r) * (1.0 - smoothstep(0.7, 1.05, r)) * smoke * smoke * 0.55 * heat;
	color += SunTone(0.5) * (1.0 - smoothstep(core * 0.5, core * 1.05, r)) * smoke * smoke * 0.12 * heat * heat;
	return Glare(color, (1.0 - smoothstep(core * 0.1, core * 1.15, r + 0.5 * (smoke - 0.5))) * 0.5);
}

vec4 EclipseAimGlare(vec2 p, float radius, float core, float pixel, uint seed, float time)
{
	const vec3 Sun = vec3(1.0, 0.47, 0.1);
	const vec3 Moon = vec3(0.46, 0.32, 1.0);
	float r = length(p);
	if (r > radius + 0.4)
		return vec4(0.0);
	float angle = atan(p.y, p.x);
	float gate = smoothstep(0.55, 0.75, 0.5 * Tau - abs(angle));
	RuneInk runes = RuneRing(r, angle, radius - 0.48, radius - 0.12, 0.0, seed, pixel, time);
	float shade = max(MarkOutline(r, radius), MarkOutline(r, core));
	shade = max(shade, (1.0 - smoothstep(core * 0.7, core, r)) * 0.22);
	shade = max(shade, runes.Ink * 0.75 * gate);
	vec3 light = Moon * (1.15 * MarkRim(r, radius, 0.032, pixel) + runes.Glow * 0.95 * gate);
	light += Sun * (1.3 * MarkRim(r, core, 0.036, pixel) + 0.22 * smoothstep(core * 0.45, core, r) * step(r, core));
	return vec4(light, shade);
}

vec4 EclipseMarkGlare(vec2 p, float radius, float core, float progress, float appear, uint seed, float time)
{
	float grow = smoothstep(0.0, 1.0, appear);
	float r = length(p);
	if (grow <= 0.0 || r > radius + 0.4)
		return vec4(0.0);
	float t = clamp(progress, 0.0, 1.0);
	float turn = Turn(p);
	float salt = float(seed % 211u);
	float drift = PeriodicNoise(vec2(turn * 6.0 + salt, time * 0.5), 6.0);
	float flow = Fbm(p * 2.2 + vec2(time * 0.3, salt));
	float shade = 1.0 - smoothstep(core * 0.5, core * 1.05, r);
	float rim = 0.7 * exp(-pow(max(r - core, 0.0) / 0.16, 1.2)) * smoothstep(core * 0.6, core * 1.05, r);
	float skirt = smoothstep(core, core * 1.25, r) * (1.0 - smoothstep(radius * 0.72, radius * 1.04, r + 0.16 * (flow - 0.5)));
	vec3 light = vec3(1.0, 0.56, 0.15) * rim * (0.6 + 0.6 * drift) * mix(0.5, 0.95, t);
	light += vec3(0.36, 0.28, 1.0) * skirt * (0.16 + 0.5 * flow * flow) * mix(0.6, 0.95, t);
	return vec4(light, shade * mix(0.35, 0.75, t)) * grow;
}
