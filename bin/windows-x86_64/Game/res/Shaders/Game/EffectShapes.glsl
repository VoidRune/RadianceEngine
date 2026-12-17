const uint ShapeOrb = 8u;
const uint ShapeLightning = 9u;
const uint ShapeRune = 10u;
const uint ShapeSlash = 11u;
const uint ShapeSnowflake = 12u;
const uint ShapeBeam = 13u;
const uint ShapeInferno = 14u;
const uint ShapeHex = 15u;
const uint ShapeLeaf = 16u;
const uint ShapeBubble = 17u;
const uint ShapePearl = 18u;
const uint ShapeCrescent = 22u;

const uint DecalRunes = 0u;
const uint DecalSector = 1u;
const uint DecalLane = 2u;
const uint DecalRing = 3u;
const uint DecalGlow = 4u;
const uint DecalScorch = 5u;
const uint DecalFrost = 6u;
const uint DecalCracks = 7u;
const uint DecalFracture = 8u;
const uint DecalCharge = 9u;
const uint DecalFrostLane = 10u;
const uint DecalFissure = 11u;
const uint DecalCaustic = 12u;
const uint DecalNova = 13u;
const uint DecalVoid = 14u;
const uint DecalCometMark = 15u;
const uint DecalStormMark = 16u;
const uint DecalVoidMark = 17u;
const uint DecalFirebombMark = 18u;
const uint DecalContact = 19u;
const uint DecalAftershockMark = 20u;
const uint DecalResonanceMark = 21u;
const uint DecalHeartRune = 22u;
const uint DecalRitualMark = 23u;
const uint DecalCrater = 24u;
const uint DecalFrostMark = 25u;
const uint DecalFrostFan = 26u;
const uint DecalEclipseMark = 27u;
const uint DecalEclipsePath = 28u;

const float Tau = 6.28318531;

float HashUnit(uint x)
{
	return float(Hash(x) & 0xFFFFu) / 65535.0;
}

float ValueNoise(vec2 p)
{
	vec2 cell = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	uvec2 c = uvec2(ivec2(cell) + 4096);
	float a = float(Hash(c.x * 1973u + c.y * 9277u) & 0xFFFFu) / 65535.0;
	float b = float(Hash((c.x + 1u) * 1973u + c.y * 9277u) & 0xFFFFu) / 65535.0;
	float d = float(Hash(c.x * 1973u + (c.y + 1u) * 9277u) & 0xFFFFu) / 65535.0;
	float e = float(Hash((c.x + 1u) * 1973u + (c.y + 1u) * 9277u) & 0xFFFFu) / 65535.0;
	return mix(mix(a, b, f.x), mix(d, e, f.x), f.y);
}

float Fbm(vec2 p)
{
	return ValueNoise(p) * 0.55 + ValueNoise(p * 2.03 + 17.1) * 0.3 + ValueNoise(p * 4.11 + 31.7) * 0.15;
}

vec2 Rotate(vec2 p, float angle)
{
	float c = cos(angle);
	float s = sin(angle);
	return vec2(c * p.x - s * p.y, s * p.x + c * p.y);
}

float SegmentDistance(vec2 p, vec2 a, vec2 b)
{
	vec2 pa = p - a;
	vec2 ba = b - a;
	float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-8), 0.0, 1.0);
	return length(pa - ba * h);
}

float Line(float distance, float width, float pixel)
{
	return 1.0 - smoothstep(width - pixel, width + pixel, distance);
}

float GlyphDistance(vec2 p, uint seed)
{
	uint h = Hash(seed * 2654435761u + 7u);
	float best = (h & 3u) != 0u ? SegmentDistance(p, vec2(0.0, -0.85), vec2(0.0, 0.85)) : 1e3;
	for (uint k = 0u; k < 3u; k++)
	{
		uint s = Hash(seed * 747796405u + k * 2891336453u + 1u);
		uint a = s % 9u;
		uint b = (s >> 9) % 9u;
		b = a == b ? (b + 4u) % 9u : b;
		vec2 pa = (vec2(float(a % 3u), float(a / 3u)) - 1.0) * vec2(0.6, 0.85);
		vec2 pb = (vec2(float(b % 3u), float(b / 3u)) - 1.0) * vec2(0.6, 0.85);
		best = min(best, SegmentDistance(p, pa, pb));
	}
	return best;
}

float RuneCircle(vec2 uv, float pixel, float radius, float progress, float appear, float inner, float spin, uint seed, float time)
{
	float r = length(uv);
	float angle = atan(uv.y, uv.x);
	float turn = fract(angle / Tau + 0.25);
	float reveal = clamp((appear * 1.06 - turn) / 0.06, 0.0, 1.0) * smoothstep(0.0, 0.25, appear);
	float width = max(0.024 / radius, pixel * 0.6);
	float rotation = time * spin;
	float outer = 0.965;
	float glow = Line(abs(r - outer), width * 1.4, pixel) + 0.55 * Line(abs(r - (outer - width * 4.5)), width * 0.7, pixel);

	float band = clamp(0.3 / radius, 0.07, 0.24);
	float bandTop = outer - width * 8.0;
	float bandMid = bandTop - band * 0.5;
	float cells = max(5.0, floor(Tau * bandMid / (band * 0.9)));
	float spun = fract((angle + rotation) / Tau) * cells;
	float glyphScale = band * 0.42;
	vec2 glyphPoint = vec2((fract(spun) - 0.5) * Tau * bandMid / cells, r - bandMid) / glyphScale;
	float glyphs = Line(GlyphDistance(glyphPoint, uint(floor(spun)) + seed * 131u), width / glyphScale, pixel / glyphScale) * step(abs(glyphPoint.y), 1.2);
	glow += 0.75 * glyphs + 0.5 * Line(abs(r - (bandTop - band)), width * 0.7, pixel);

	if (inner <= 0.0)
	{
		float tickRing = bandTop - band - width * 5.0;
		float tickTurn = fract((angle - rotation * 0.7) / Tau * 64.0);
		float ticks = Line(abs(tickTurn - 0.5) * Tau * tickRing / 64.0, width * 0.6, pixel) * step(tickRing - 0.045, r) * step(r, tickRing);
		glow += 0.55 * ticks + 0.6 * Line(abs(r - (tickRing - 0.05)), width * 0.7, pixel);
		uint points = 5u + seed % 4u;
		uint skip = points >= 7u ? 3u : 2u;
		float starRadius = tickRing - 0.09;
		float star = 1e3;
		for (uint i = 0u; i < 8u; i++)
		{
			if (i >= points)
				break;
			float a0 = Tau * float(i) / float(points) - rotation * 0.4;
			float a1 = Tau * float((i + skip) % points) / float(points) - rotation * 0.4;
			star = min(star, SegmentDistance(uv, starRadius * vec2(cos(a0), sin(a0)), starRadius * vec2(cos(a1), sin(a1))));
		}
		glow += 0.65 * Line(star, width * 0.75, pixel) + 0.5 * Line(abs(r - starRadius), width * 0.6, pixel);
		glow += 0.6 * Line(abs(r - starRadius * 0.3), width * 0.7, pixel) + exp(-r * r / max(0.0015, width * width * 4.0));
	}
	else
		glow += Line(abs(r - inner), width * 1.4, pixel) + 0.55 * Line(abs(r - (inner + width * 4.5)), width * 0.7, pixel);

	float area = step(r, outer) * step(inner, r);
	float fill = 0.03 * area;
	if (progress >= 0.0)
	{
		float front = mix(inner, outer, progress);
		fill += area * step(r, front) * 0.07 + 0.85 * Line(abs(r - front), width * 1.6, pixel) * step(inner, r);
		glow *= 0.75 + 0.5 * progress;
	}
	return (glow + fill) * reveal;
}

float LightningBolt(vec2 uv, uint seed, float segments, float amplitude, float pixel);

const uint RuneCounts[16] = uint[16](3u, 2u, 2u, 2u, 2u, 1u, 3u, 3u, 3u, 2u, 3u, 3u, 3u, 2u, 3u, 3u);

const vec3 RuneDots[16] = vec3[16](
	vec3(0.0), vec3(0.0), vec3(0.0, 0.0, 0.13), vec3(0.0), vec3(0.0), vec3(0.12, 0.0, 0.14), vec3(0.0), vec3(0.0, 0.35, 0.11),
	vec3(0.0), vec3(0.0), vec3(0.0), vec3(0.0), vec3(0.0), vec3(0.28, -0.45, 0.11), vec3(0.0), vec3(0.0));

const vec2 RuneStrokes[144] = vec2[144](
	vec2(0.0, -0.9), vec2(0.0, 0.0), vec2(0.0, 0.9),
	vec2(0.0, 0.05), vec2(0.12, 0.45), vec2(0.45, 0.8),
	vec2(0.0, 0.05), vec2(-0.12, 0.45), vec2(-0.45, 0.8),

	vec2(-0.1, -0.9), vec2(-0.1, 0.0), vec2(-0.1, 0.9),
	vec2(-0.1, 0.6), vec2(0.65, 0.35), vec2(-0.1, -0.05),
	vec2(0.0), vec2(0.0), vec2(0.0),

	vec2(0.0, 0.88), vec2(0.7, 0.0), vec2(0.0, -0.88),
	vec2(0.0, 0.88), vec2(-0.7, 0.0), vec2(0.0, -0.88),
	vec2(0.0), vec2(0.0), vec2(0.0),

	vec2(-0.45, 0.85), vec2(0.15, 0.05), vec2(0.45, -0.85),
	vec2(0.45, 0.85), vec2(-0.15, 0.05), vec2(-0.45, -0.85),
	vec2(0.0), vec2(0.0), vec2(0.0),

	vec2(0.0, -0.9), vec2(0.0, -0.3), vec2(0.0, 0.3),
	vec2(-0.5, 0.88), vec2(0.0, 0.05), vec2(0.5, 0.88),
	vec2(0.0), vec2(0.0), vec2(0.0),

	vec2(0.35, 0.85), vec2(-0.75, 0.0), vec2(0.35, -0.85),
	vec2(0.0), vec2(0.0), vec2(0.0),
	vec2(0.0), vec2(0.0), vec2(0.0),

	vec2(0.0, -0.9), vec2(0.0, 0.0), vec2(0.0, 0.88),
	vec2(-0.45, 0.35), vec2(-0.1, 0.55), vec2(0.0, 0.88),
	vec2(0.45, 0.35), vec2(0.1, 0.55), vec2(0.0, 0.88),

	vec2(-0.45, 0.35), vec2(0.0, 1.0), vec2(0.45, 0.35),
	vec2(-0.45, 0.35), vec2(0.0, -0.3), vec2(0.45, 0.35),
	vec2(0.0, 0.0), vec2(0.0, -0.45), vec2(0.0, -0.9),

	vec2(0.0, -0.9), vec2(0.0, 0.0), vec2(0.0, 0.9),
	vec2(0.0, 0.5), vec2(0.5, 0.0), vec2(0.0, -0.5),
	vec2(0.0, 0.5), vec2(-0.5, 0.0), vec2(0.0, -0.5),

	vec2(-0.05, 0.9), vec2(-0.55, 0.45), vec2(-0.05, 0.05),
	vec2(0.05, -0.05), vec2(0.55, -0.45), vec2(0.05, -0.9),
	vec2(0.0), vec2(0.0), vec2(0.0),

	vec2(0.0, -0.9), vec2(0.0, -0.45), vec2(0.0, 0.3),
	vec2(-0.5, 0.88), vec2(-0.45, 0.2), vec2(0.0, 0.05),
	vec2(0.5, 0.88), vec2(0.45, 0.2), vec2(0.0, 0.05),

	vec2(0.0, -0.9), vec2(0.0, 0.0), vec2(0.0, 0.9),
	vec2(-0.45, 0.6), vec2(0.0, 0.5), vec2(0.45, 0.3),
	vec2(-0.45, -0.05), vec2(0.0, -0.15), vec2(0.45, -0.35),

	vec2(0.0, -0.9), vec2(0.15, 0.0), vec2(0.0, 0.9),
	vec2(0.05, 0.6), vec2(0.3, 0.5), vec2(0.5, 0.78),
	vec2(0.08, -0.05), vec2(-0.25, -0.15), vec2(-0.5, 0.08),

	vec2(0.0, -0.88), vec2(-0.6, 0.15), vec2(0.05, 0.85),
	vec2(0.05, 0.85), vec2(0.55, 0.4), vec2(0.1, 0.1),
	vec2(0.0), vec2(0.0), vec2(0.0),

	vec2(-0.42, -0.65), vec2(-0.55, 0.15), vec2(-0.25, 0.7),
	vec2(0.0, -0.88), vec2(0.08, 0.0), vec2(0.0, 0.9),
	vec2(0.42, -0.65), vec2(0.55, 0.15), vec2(0.25, 0.7),

	vec2(0.0, -0.9), vec2(0.0, 0.0), vec2(0.0, 0.9),
	vec2(-0.5, 0.25), vec2(0.0, 0.55), vec2(0.5, 0.25),
	vec2(0.0, -0.9), vec2(0.35, -0.85), vec2(0.48, -0.55));

vec4 BrushStroke(vec2 p, vec2 a, vec2 b, vec2 c, float width)
{
	vec4 best = vec4(1e3, 0.0, 0.0, width);
	vec2 prev = a;
	for (int i = 1; i <= 6; i++)
	{
		float s = float(i) / 6.0;
		vec2 next = mix(mix(a, b, s), mix(b, c, s), s);
		vec2 pa = p - prev;
		vec2 ba = next - prev;
		float len = max(length(ba), 1e-5);
		float h = clamp(dot(pa, ba) / (len * len), 0.0, 1.0);
		float along = (float(i - 1) + h) / 6.0;
		float w = width * (0.6 + 0.55 * smoothstep(0.0, 0.1, along) - 0.15 * smoothstep(0.1, 0.3, along)) * (1.0 - 0.78 * smoothstep(0.35, 1.0, along));
		float sd = length(pa - ba * h) - w;
		if (sd < best.x)
			best = vec4(sd, along, (ba.x * pa.y - ba.y * pa.x) / len, w);
		prev = next;
	}
	return best;
}

vec4 RuneGlyph(vec2 g, uint key, float pixel)
{
	uint h = Hash(key * 2654435761u + 17u);
	uint index = h % 16u;
	g.x = (h & 0x10000u) != 0u ? -g.x : g.x;
	g = Rotate(g, (HashUnit(h ^ 0x5BD1u) - 0.5) * 0.2);
	g /= mix(0.92, 1.05, HashUnit(h ^ 0x1F3Du));
	float width = 0.155 * mix(0.85, 1.15, HashUnit(h ^ 0x7A11u));
	vec4 best = vec4(1e3, 0.0, 0.0, width);
	float stroke = 0.0;
	for (uint s = 0u; s < 3u; s++)
	{
		if (s >= RuneCounts[index])
			break;
		uint base = index * 9u + s * 3u;
		vec4 candidate = BrushStroke(g, RuneStrokes[base], RuneStrokes[base + 1u], RuneStrokes[base + 2u], width * (s == 0u ? 1.1 : 0.92));
		if (candidate.x < best.x)
		{
			best = candidate;
			stroke = float(s);
		}
	}
	vec3 blot = RuneDots[index];
	if (blot.z > 0.0)
	{
		float sd = length(g - blot.xy) - blot.z;
		if (sd < best.x)
		{
			best = vec4(sd, 0.3, 0.0, blot.z);
			stroke = 3.0;
		}
	}
	float salt = float(h & 255u) * 0.37;
	float across = best.z / max(best.w, 1e-3);
	float ragged = ValueNoise(vec2(best.y * 11.0 + stroke * 7.3 + salt, sign(across) * 2.5 + 5.0));
	float sd = best.x + (ragged - 0.5) * 0.5 * best.w;
	float fibre = ValueNoise(vec2(across * 3.6 + stroke * 5.1 + salt, best.y * 2.4));
	float dry = smoothstep(0.2, 0.6, fibre + 0.32 - 0.45 * smoothstep(0.5, 1.0, best.y));
	float ink = 1.0 - smoothstep(-pixel, pixel, sd);
	float depth = clamp(-sd / max(best.w, 1e-3), 0.0, 1.0);
	float paint = ink * mix(0.2, 0.6, dry);
	float core = smoothstep(0.25, 0.85, depth + 0.25 * (dry - 0.5)) * mix(0.45, 1.0, dry) * ink;
	float outside = max(sd, 0.0);
	float halo = exp(-outside * outside / 0.05);
	return vec4(ink, paint, core, halo);
}

struct RuneInk
{
	float Ink;
	float Glow;
	float Hot;
	float Cell;
};

RuneInk RuneRing(float r, float angle, float inner, float outer, float spin, uint seed, float pixel, float time)
{
	RuneInk runes = RuneInk(0.0, 0.0, 0.0, 0.0);
	float band = outer - inner;
	float mid = 0.5 * (inner + outer);
	if (abs(r - mid) > band)
		return runes;
	float cells = max(6.0, floor(Tau * mid / (band * 1.05)));
	float spun = fract((angle + spin) / Tau) * cells;
	float cellWidth = Tau * mid / cells;
	float scale = band * 0.44;
	runes.Cell = floor(spun);
	uint key = uint(runes.Cell) + seed * 131u;
	float wave = pow(0.5 + 0.5 * cos(angle - time * 1.3 + float(seed & 31u)), 10.0);
	vec2 g = vec2((fract(spun) - 0.5) * cellWidth, r - mid) / scale;
	if (abs(g.y) < 1.4)
	{
		vec4 glyph = RuneGlyph(g, key, pixel / scale);
		float pulse = 0.8 + 0.2 * sin(time * 2.3 + HashUnit(key * 31u) * Tau);
		float lit = (0.75 + 0.9 * wave) * pulse;
		runes.Ink = glyph.x;
		runes.Glow = (glyph.y * 0.6 + glyph.z * 0.95 + glyph.w * 0.22) * lit;
		runes.Hot = glyph.z * 0.6 * lit * (0.35 + 0.65 * wave);
	}
	float gap = (0.5 - abs(fract(spun) - 0.5)) * cellWidth;
	float diamond = gap / (band * 0.06) + abs(r - mid) / (band * 0.15);
	float separator = 1.0 - smoothstep(1.0 - 2.0 * pixel / (band * 0.06), 1.0, diamond);
	float frameRadius = inner - band * 0.1;
	float frameWidth = band * (0.022 + 0.03 * ValueNoise(vec2(angle * mid * 6.0, 1.0 + float(seed & 15u))));
	float frame = 1.0 - smoothstep(frameWidth - pixel, frameWidth + pixel, abs(r - frameRadius));
	float trim = (separator * 0.7 + frame * 0.45) * (0.8 + 0.6 * wave);
	runes.Ink = max(runes.Ink, max(separator, frame) * 0.8);
	runes.Glow += trim;
	return runes;
}

vec3 MarkRunes(vec3 mark, RuneInk runes, float strength, float darken)
{
	return vec3(max(mark.x, runes.Ink * darken), mark.y + runes.Glow * strength, mark.z + runes.Hot * strength);
}

float MarkRim(float r, float radius, float width, float pixel)
{
	float d = r - radius;
	return Line(abs(d), max(width, pixel * 0.7), pixel) + 0.3 * exp(-d * d / (width * width * 14.0));
}

float MarkOutline(float r, float radius)
{
	float d = (r - radius - 0.07) / 0.06;
	return 0.55 * exp(-d * d);
}

vec3 MarkAccumulate(vec3 mark, float glow, float hot)
{
	return vec3(mark.x, mark.y + glow, mark.z + glow * hot);
}

vec3 CometMarkShape(vec2 p, float radius, float pixel, float progress, float appear, uint seed, float time)
{
	float grow = smoothstep(0.0, 1.0, appear);
	float r = length(p) / mix(0.88, 1.0, grow);
	float n = r / radius;
	if (n > 1.12 || grow <= 0.0)
		return vec3(0.0);
	float angle = atan(p.y, p.x);
	bool live = progress >= 0.0;
	float t = clamp(progress, 0.0, 1.0);
	vec2 offset = vec2(float(seed & 255u), float((seed >> 8) & 255u)) * 0.53;
	vec3 mark = vec3(MarkOutline(r, radius), 0.0, 0.0);

	float soft = live ? mix(0.6, 0.05, t) : 0.3;
	float shadow = (1.0 - smoothstep(1.0 - soft, 1.0, n)) * (live ? mix(0.15, 0.72, t * t) : 0.08);
	mark.x = max(mark.x, shadow);

	mark = MarkAccumulate(mark, MarkRim(r, radius, 0.034, pixel) * (1.0 + 0.3 * t), 0.15 * t);
	mark = MarkRunes(mark, RuneRing(r, angle, radius - 0.5, radius - 0.12, time * 0.12, seed, pixel, time), 0.55 + 0.4 * t, 0.75);

	if (live)
	{
		float front = 1.0 - t;
		float heated = smoothstep(front - 0.01, front + 0.02, n) * step(n, 1.0);
		float ember = 0.55 + 0.9 * Fbm(p * 1.4 + offset + vec2(time * 0.25, -time * 0.18));
		float ridge = 1.0 - abs(ValueNoise(p * 2.7 + offset * 1.7) * 2.0 - 1.0);
		float veins = smoothstep(0.955, 0.99, ridge) * heated * smoothstep(0.35, 0.85, t);
		mark = MarkAccumulate(mark, heated * (0.03 + 0.06 * t) * ember, 0.0);
		mark = MarkAccumulate(mark, veins * 0.45, 0.1);
		float gap = (n - front) * radius / 0.12;
		float edge = Line(abs(n - front) * radius, max(0.026, pixel * 0.7), pixel) + 0.25 * exp(-gap * gap);
		mark = MarkAccumulate(mark, edge * (0.75 + 0.35 * t) * smoothstep(0.0, 0.1, front), 0.25);
	}
	return vec3(mark.x, mark.y, mark.z / max(mark.y, 1e-4)) * vec3(grow, grow, 1.0);
}

vec3 StormMarkShape(vec2 p, float radius, float pixel, float progress, float appear, uint seed, float time)
{
	float grow = smoothstep(0.0, 1.0, appear);
	float r = length(p) / mix(0.8, 1.0, grow);
	float n = r / radius;
	if (n > 1.15 || grow <= 0.0)
		return vec3(0.0);
	float angle = atan(p.y, p.x);
	bool live = progress >= 0.0;
	float t = clamp(progress, 0.0, 1.0);
	float beat = floor(time * mix(14.0, 36.0, t));
	float flicker = 0.75 + 0.25 * HashUnit(uint(beat) * 7919u + seed);
	vec3 mark = vec3(MarkOutline(r, radius) + (1.0 - smoothstep(0.2, 1.0, n)) * 0.3 * t, 0.0, 0.0);

	float wobble = (ValueNoise(vec2(angle * 5.0 + 30.0, time * 20.0 + float(seed & 63u))) - 0.5) * (0.016 + 0.03 * t);
	mark = MarkAccumulate(mark, MarkRim(r + wobble, radius, 0.032, pixel) * flicker * (1.0 + 0.4 * t), 0.08 + 0.15 * t);

	RuneInk runes = RuneRing(r, angle, radius - 0.4, radius - 0.1, -time * 0.25, seed, pixel, time);
	float lit = HashUnit(uint(runes.Cell) * 977u + uint(beat) * 131u + seed) < (live ? 0.4 + 0.55 * t : 0.65) ? 1.0 : 0.3;
	mark = MarkRunes(mark, runes, 0.7 * lit, 0.6);

	if (live)
	{
		uint arcBeat = uint(time * 16.0);
		for (uint k = 0u; k < 4u; k++)
		{
			uint h = Hash(seed * 2654435761u + arcBeat * 40503u + k * 977u);
			if (HashUnit(h ^ 0x3333u) > 0.45 + 0.6 * t)
				continue;
			float a = (float(k) + HashUnit(h)) / 4.0 * Tau;
			vec2 start = vec2(cos(a), sin(a)) * (radius - 0.04);
			float b = a + (HashUnit(h ^ 0x9E37u) - 0.5) * 1.1;
			vec2 end = vec2(cos(b), sin(b)) * radius * mix(0.7, 0.05, t) * mix(0.8, 1.1, HashUnit(h ^ 0x51F1u));
			vec2 axis = end - start;
			float span = max(length(axis), 1e-3);
			vec2 along = axis / span;
			vec2 local = vec2(dot(p - start, along), dot(p - start, vec2(-along.y, along.x))) / span;
			mark = MarkAccumulate(mark, LightningBolt(local, h, 6.0, 0.3, pixel / span) * (0.9 + 0.6 * t), 0.6);
		}
	}
	return vec3(mark.x, mark.y, mark.z / max(mark.y, 1e-4)) * vec3(grow, grow, 1.0);
}

vec3 VoidMarkShape(vec2 p, float radius, float pixel, float progress, float appear, uint seed, float time)
{
	float grow = smoothstep(0.0, 1.0, appear);
	float r = length(p) / mix(0.9, 1.0, grow);
	float n = r / radius;
	if (n > 1.12 || grow <= 0.0)
		return vec3(0.0);
	float angle = atan(p.y, p.x);
	float t = clamp(progress, 0.0, 1.0);
	vec3 mark = vec3(MarkOutline(r, radius), 0.0, 0.0);
	mark = MarkAccumulate(mark, MarkRim(r, radius, 0.04, pixel) * (1.0 + 0.3 * t), 0.0);
	mark = MarkRunes(mark, RuneRing(r, angle, radius - 0.6, radius - 0.14, -(time * 0.2 + t * t * 1.2), seed, pixel, time), 0.5 + 0.35 * t, 0.8);
	return vec3(mark.x, mark.y, mark.z / max(mark.y, 1e-4)) * vec3(grow, grow, 1.0);
}

vec3 FirebombMarkShape(vec2 p, float radius, float pixel, float progress, float appear, uint seed, float time)
{
	float grow = smoothstep(0.0, 1.0, appear);
	float r = length(p) / mix(0.85, 1.0, grow);
	float n = r / radius;
	if (n > 1.12 || grow <= 0.0)
		return vec3(0.0);
	float angle = atan(p.y, p.x);
	bool live = progress >= 0.0;
	float t = clamp(progress, 0.0, 1.0);
	vec2 offset = vec2(float(seed & 255u), float((seed >> 8) & 255u)) * 0.61;
	vec2 dir = p / max(length(p), 1e-4);
	float phase = live ? 3.0 * t + 4.0 * t * t : time * 1.2;
	float tick = fract(phase);
	float beat = exp(-tick * 7.0) * (live ? 1.0 : 0.4);
	vec3 mark = vec3(MarkOutline(r, radius) + (1.0 - smoothstep(0.3, 1.0, n)) * (live ? 0.06 + 0.22 * t : 0.04), 0.0, 0.0);

	mark = MarkAccumulate(mark, MarkRim(r, radius, 0.034, pixel) * (0.85 + 0.65 * beat), 0.08 + 0.3 * beat * t);
	float inner = radius - 0.46;
	mark = MarkRunes(mark, RuneRing(r, angle, inner, radius - 0.12, time * 0.15, seed, pixel, time), 0.5 + 0.25 * t + 0.3 * beat, 0.7);

	if (live)
	{
		float edge = inner - 0.08;
		float depth = edge - r;
		float tongue = ValueNoise(dir * edge * 4.5 + offset + vec2(time * 2.3, -time * 1.1));
		float height = mix(0.08, 0.32, t) * (0.3 + 1.4 * tongue * tongue);
		float body = clamp(1.0 - depth / max(height, 1e-3), 0.0, 1.0) * step(0.0, depth);
		float erode = Fbm(p * 3.8 - dir * time * 2.2 + offset * 1.3);
		float flame = smoothstep(0.0, 0.25, body) * smoothstep(0.4, 0.62, erode * 0.75 + body * 0.5);
		mark = MarkAccumulate(mark, flame * (0.25 + 0.65 * body) * (0.55 + 0.5 * t), 0.1 * body);
	}
	return vec3(mark.x, mark.y, mark.z / max(mark.y, 1e-4)) * vec3(grow, grow, 1.0);
}

vec3 AftershockMarkShape(vec2 p, float radius, float pixel, float progress, float appear, uint seed, float time)
{
	float grow = smoothstep(0.0, 1.0, appear);
	float r = length(p) / mix(0.9, 1.0, grow);
	float n = r / radius;
	if (n > 1.12 || grow <= 0.0)
		return vec3(0.0);
	float angle = atan(p.y, p.x);
	bool live = progress >= 0.0;
	float t = clamp(progress, 0.0, 1.0);
	const float crater = 0.625;
	vec2 offset = vec2(float(seed & 255u), float((seed >> 8) & 255u)) * 0.47;
	float s = (n - crater) / (1.0 - crater);
	float band = smoothstep(-0.06, 0.04, s) * (1.0 - smoothstep(0.95, 1.0, s));
	vec3 mark = vec3(max(MarkOutline(r, radius), band * (live ? mix(0.1, 0.5, t * t) : 0.08)), 0.0, 0.0);

	float tremor = live ? (ValueNoise(vec2(angle * 9.0, time * 26.0 + float(seed & 63u))) - 0.5) * 0.03 * t : 0.0;
	mark = MarkAccumulate(mark, MarkRim(r + tremor, radius, 0.032, pixel) * (0.9 + 0.5 * t), 0.12 * t);
	mark = MarkRunes(mark, RuneRing(r, angle, radius - 0.48, radius - 0.12, -time * 0.08, seed, pixel, time), 0.45 + 0.4 * t, 0.75);

	float jag = (ValueNoise(vec2(angle * 11.0, 3.0) + offset) - 0.5) * 0.12;
	float broken = smoothstep(0.3, 0.45, ValueNoise(vec2(angle * 5.0, 9.0) + offset));
	mark = MarkAccumulate(mark, Line(abs(r - radius * crater + jag), max(0.02, pixel * 0.6), pixel) * 0.5 * broken, 0.0);

	const float count = 13.0;
	float cell = floor((angle / Tau + 0.5) * count);
	uint key = uint(cell) + seed * 977u;
	float centre = (cell + 0.3 + 0.4 * HashUnit(key)) / count * Tau - 0.5 * Tau;
	float wander = (ValueNoise(vec2(s * 4.0, float(key & 255u) * 1.7)) - 0.5) * 0.3 + (ValueNoise(vec2(s * 13.0, float(key & 255u) * 3.1)) - 0.5) * 0.08;
	float d = mod(angle - centre - wander + 0.5 * Tau, Tau) - 0.5 * Tau;
	float span = mix(0.55, 1.0, HashUnit(key ^ 0x5151u));
	float reach = (live ? 0.15 + 0.85 * smoothstep(0.0, 0.85, t) : 0.35) * span;
	float along = clamp(s / max(reach, 1e-3), 0.0, 1.0);
	float crack = Line(abs(d) * r, max(mix(0.06, 0.012, along), pixel * 0.6), pixel) * (1.0 - smoothstep(reach - 0.1, reach, s)) * step(0.0, s);
	float heat = live ? 0.5 + 0.9 * t : 0.35;
	mark.x = max(mark.x, crack * 0.85);
	mark = MarkAccumulate(mark, crack * heat * (0.65 + 0.6 * Fbm(p * 2.0 + offset + vec2(time * 0.3, -time * 0.2))), 0.3 * t);

	if (live)
	{
		float wave = fract(s * 2.5 - time * 1.6);
		float ring = exp(-pow((wave - 0.5) / 0.05, 2.0)) * band * (0.06 + 0.22 * t);
		mark = MarkAccumulate(mark, ring, 0.0);
	}
	return vec3(mark.x, mark.y, mark.z / max(mark.y, 1e-4)) * vec3(grow, grow, 1.0);
}

vec3 ResonanceMarkShape(vec2 p, float radius, float pixel, float progress, float appear, uint seed, float time)
{
	float grow = smoothstep(0.0, 1.0, appear);
	float r = length(p) / mix(0.75, 1.0, grow);
	float n = r / radius;
	if (n > 1.14 || grow <= 0.0)
		return vec3(0.0);
	float angle = atan(p.y, p.x);
	bool live = progress >= 0.0;
	float t = clamp(progress, 0.0, 1.0);
	vec3 mark = vec3(MarkOutline(r, radius) + (1.0 - smoothstep(0.2, 1.0, n)) * 0.12 * t, 0.0, 0.0);

	float hum = sin(time * mix(18.0, 46.0, t)) * (live ? 0.012 + 0.03 * t : 0.01);
	mark = MarkAccumulate(mark, MarkRim(r, radius + hum, 0.026, pixel), 0.1 * t);
	mark = MarkAccumulate(mark, MarkRim(r, radius - hum, 0.016, pixel) * 0.55, 0.0);
	mark = MarkRunes(mark, RuneRing(r, angle, radius - 0.44, radius - 0.12, time * 0.35 * (1.0 + 2.0 * t * t), seed, pixel, time), 0.5 + 0.4 * t, 0.7);

	float inner = max(radius - 0.52, 0.1) / radius;
	float field = 1.0 - smoothstep(inner - 0.05, inner, n);
	float phase = fract(n * 3.0 / inner + (live ? time * 0.9 + t * 2.5 : time * 0.5));
	float ripple = exp(-pow((phase - 0.5) / 0.045, 2.0)) * field * smoothstep(0.08, 0.3, n);
	float notes = 0.6 + 0.4 * ValueNoise(vec2(angle * 4.0 + float(seed & 31u), n * 6.0 - time));
	mark = MarkAccumulate(mark, ripple * notes * (live ? 0.15 + 0.5 * t : 0.1), 0.15 * t);
	return vec3(mark.x, mark.y, mark.z / max(mark.y, 1e-4)) * vec3(grow, grow, 1.0);
}

vec3 RitualMarkShape(vec2 p, float radius, float inner, float pixel, float progress, uint seed, float time)
{
	float r = length(p);
	if (r > radius + 0.25)
		return vec3(0.0);
	float angle = atan(p.y, p.x);
	float t = clamp(progress, 0.0, 1.0);
	uint stones = seed >> 16u;
	bool paved = stones > 0u && inner > 0.0;
	uint salt = seed & 0xFFFFu;
	float outer = paved ? radius : radius - 0.12;
	float band = paved ? radius - inner : min(0.62, radius * 0.2);
	float bottom = outer - band;
	float mid = 0.5 * (bottom + outer);
	float crawl = pow(0.5 + 0.5 * cos(angle * 2.0 - time * 0.5 + float(salt & 31u)), 6.0);
	vec3 mark = vec3(0.0);
	if (paved && (r < bottom - 0.05 || r > outer + 0.05))
		return vec3(0.0);

	if (!paved)
	{
		float arcs = smoothstep(0.36, 0.5, ValueNoise(vec2(angle * radius * 0.8 + float(salt & 63u), 3.7)));
		float rimWidth = 0.035 * (0.55 + 0.9 * ValueNoise(vec2(angle * radius * 6.0, 9.1 + float(salt & 15u))));
		float rim = (1.0 - smoothstep(rimWidth - pixel, rimWidth + pixel, abs(r - radius))) * arcs;
		mark.x = max(mark.x, rim * 0.75);
		mark = MarkAccumulate(mark, rim * (0.3 + 0.3 * crawl) * mix(0.6, 1.0, t), 0.0);
	}

	float cells = paved ? float(stones) : max(6.0, floor(Tau * mid / (band * 1.3)));
	float spun = fract(angle / Tau) * cells;
	float cell = floor(spun);
	float cellWidth = Tau * mid / cells;
	uint key = uint(cell) + salt * 131u;
	float roll = HashUnit(key * 7u + 3u);
	float breathe = 0.5 + 0.5 * sin(time * 0.8 + HashUnit(key * 29u) * Tau);
	float lit = mix(0.5, 1.0, t) * (0.75 + 0.25 * breathe) * (0.85 + 0.45 * crawl);
	if (roll < (paved ? 0.7 : 0.6))
	{
		float lift = paved ? 0.0 : (HashUnit(key * 13u + 5u) - 0.5) * band * 0.3;
		float scale = band * (paved ? 0.34 : 0.4) * mix(0.85, 1.05, HashUnit(key * 17u + 9u));
		vec2 g = vec2((fract(spun) - 0.5) * cellWidth, r - mid - lift) / scale;
		if (abs(g.y) < 1.6)
		{
			vec4 glyph = RuneGlyph(g, key, pixel / scale);
			mark.x = max(mark.x, glyph.x * 0.85);
			mark.y += (glyph.y * 0.45 + glyph.z * 0.95 + glyph.w * 0.2) * lit;
			mark.z += glyph.z * 0.5 * lit * t;
		}
	}
	else if (!paved)
	{
		vec2 dotAt = vec2((HashUnit(key * 41u) - 0.5) * 0.6, (HashUnit(key * 43u) - 0.5) * 0.5) * band;
		vec2 q = vec2((fract(spun) - 0.5) * cellWidth, r - mid) - dotAt;
		float blot = band * 0.07 * (0.6 + 0.8 * HashUnit(key * 47u));
		float dotInk = 1.0 - smoothstep(blot - pixel, blot + pixel, length(q) + (ValueNoise(q * 40.0 + float(salt & 63u)) - 0.5) * blot * 0.6);
		mark.x = max(mark.x, dotInk * 0.7);
		mark.y += dotInk * 0.25 * lit;
	}
	return vec3(mark.x, mark.y, mark.z / max(mark.y, 1e-4));
}

vec3 FrostMarkShape(vec2 p, float radius, float pixel, float progress, float appear, uint seed, float time)
{
	float grow = smoothstep(0.0, 1.0, appear);
	float r = length(p) / mix(0.85, 1.0, grow);
	vec2 offset = vec2(float(seed & 255u), float((seed >> 8) & 255u)) * 0.61;
	vec2 dir = p / max(length(p), 1e-4);
	float edge = radius * (1.0 + (Fbm(dir * 2.2 + offset) - 0.5) * 0.2);
	float n = r / edge;
	if (n > 1.2 || grow <= 0.0)
		return vec3(0.0);
	bool live = progress >= 0.0;
	float t = clamp(progress, 0.0, 1.0);
	float rime = Fbm(p * 3.1 + offset + vec2(time * 0.05, 0.0));
	vec3 mark = vec3(MarkOutline(r, edge) * 0.6, 0.0, 0.0);
	mark.x = max(mark.x, (1.0 - smoothstep(0.7, 1.0, n)) * (live ? mix(0.1, 0.55, t * t) : 0.06));
	mark = MarkAccumulate(mark, MarkRim(r, edge, 0.026, pixel) * (0.45 + 0.7 * rime) * (0.8 + 0.5 * t), 0.1 * t);
	if (live)
	{
		float front = 1.0 - t;
		float frosted = smoothstep(front - 0.06, front + 0.05, n + (rime - 0.5) * 0.3) * step(n, 1.0);
		float ridge = 1.0 - abs(ValueNoise(p * 3.3 + offset * 1.3) * 2.0 - 1.0);
		float veins = smoothstep(0.95, 0.99, ridge) * frosted * smoothstep(0.45, 1.0, n);
		mark = MarkAccumulate(mark, frosted * (0.05 + 0.1 * t) * (0.4 + rime), 0.0);
		mark = MarkAccumulate(mark, veins * (0.1 + 0.2 * t), 0.1 * t);
	}
	return vec3(mark.x, mark.y, mark.z / max(mark.y, 1e-4)) * vec3(grow, grow, 1.0);
}

vec3 EclipsePathShape(vec2 p, vec4 params, float pixel, float time)
{
	float halfSpan = params.x;
	float bow = params.y;
	float halfWidth = params.z;
	float radius = halfSpan / sin(bow);
	vec2 q = vec2(p.x, abs(p.y) + radius * cos(bow));
	float across = abs(length(q) - radius);
	float along = (atan(q.x, q.y) + bow) * radius;
	float left = length(p - vec2(halfSpan, 0.0)) - params.w;
	float width = max(0.03, pixel * 0.6);
	float shown = smoothstep(0.5, 0.9, along) * smoothstep(0.0, max(pixel * 1.5, 0.04), left);
	float inside = 1.0 - smoothstep(halfWidth - pixel, halfWidth + pixel, across);
	float border = Line(abs(halfWidth - across), width, pixel);
	float chevron = fract((along + across * 0.8) / 0.7 - time * 2.2);
	float chevrons = 0.75 * Line(abs(chevron - 0.5) * 0.7, 0.05, pixel) * step(across, halfWidth * 0.72);
	float bed = 1.0 - smoothstep(halfWidth, halfWidth + 0.14, across);
	return vec3(bed * shown, (border + chevrons + 0.13 * inside) * shown, p.y < 0.0 ? -1.0 : 1.0);
}

vec3 SpellMarkShape(uint shape, vec2 p, float radius, float inner, float pixel, float progress, float appear, uint seed, float time)
{
	if (shape == DecalRitualMark)
		return RitualMarkShape(p, radius, inner, pixel, progress, seed, time);
	if (shape == DecalCometMark)
		return CometMarkShape(p, radius, pixel, progress, appear, seed, time);
	if (shape == DecalStormMark)
		return StormMarkShape(p, radius, pixel, progress, appear, seed, time);
	if (shape == DecalFirebombMark)
		return FirebombMarkShape(p, radius, pixel, progress, appear, seed, time);
	if (shape == DecalAftershockMark)
		return AftershockMarkShape(p, radius, pixel, progress, appear, seed, time);
	if (shape == DecalResonanceMark)
		return ResonanceMarkShape(p, radius, pixel, progress, appear, seed, time);
	if (shape == DecalFrostMark)
		return FrostMarkShape(p, radius, pixel, progress, appear, seed, time);
	return VoidMarkShape(p, radius, pixel, progress, appear, seed, time);
}

float SectorShape(vec2 uv, float pixel, float radius, float halfArc, float progress, float appear)
{
	float r = length(uv);
	float angle = abs(atan(uv.y, uv.x));
	float width = max(0.03 / radius, pixel * 0.6);
	float inArc = step(angle, halfArc);
	float reveal = clamp((appear * 1.1 - r) / 0.1, 0.0, 1.0);
	float sides = Line(r * sin(min(abs(angle - halfArc), 1.5)), width, pixel) * step(r, 0.97);
	float rim = Line(abs(r - 0.965), width * 1.4, pixel) * inArc;
	float rings = 0.4 * (Line(abs(r - 0.36), width * 0.6, pixel) + Line(abs(r - 0.68), width * 0.6, pixel)) * inArc;
	float spacing = 0.35 / radius;
	float tick = Line(abs(fract(angle * r / spacing) - 0.5) * spacing, width * 0.6, pixel) * step(0.9, r) * step(r, 0.95) * inArc;
	float area = inArc * step(r, 0.965);
	float fill = 0.035 * area;
	if (progress >= 0.0)
	{
		float front = 0.965 * progress;
		fill += area * step(r, front) * 0.08 + 0.85 * Line(abs(r - front), width * 1.8, pixel) * inArc;
	}
	return (rim + sides + rings + 0.5 * tick + fill) * reveal;
}

float LaneShape(vec2 uv, vec2 extent, float pixel, float progress, float appear, float time)
{
	vec2 p = uv * extent;
	float width = max(0.03, pixel * 0.6);
	float across = step(abs(p.y), extent.y);
	float along = step(abs(p.x), extent.x);
	float inside = across * along;
	float border = Line(extent.y - abs(p.y), width, pixel) * along;
	float cap = Line(abs(p.x - (extent.x - width * 1.5)), width * 1.4, pixel) * across;
	float start = 0.5 * Line(abs(p.x + extent.x - width), width, pixel) * across;
	float chevron = fract((p.x + abs(p.y) * 0.7) / 0.8 - time * 1.4);
	float chevrons = 0.22 * Line(abs(chevron - 0.5) * 0.8, 0.05, pixel) * step(abs(p.y), extent.y * 0.8) * along;
	float fill = 0.035 * inside;
	float reveal = clamp((appear * 2.2 * extent.x - (p.x + extent.x)) / 0.3, 0.0, 1.0);
	if (progress >= 0.0)
	{
		float front = extent.x * (2.0 * progress - 1.0);
		fill += inside * step(p.x, front) * 0.08 + 0.85 * Line(abs(p.x - front), width * 1.8, pixel) * across;
	}
	return (border + cap + start + chevrons + fill) * reveal;
}

float RingGlow(float r, float center, float width, float pixel)
{
	float halo = (r - center) / (width * 4.0 + 0.01);
	return (Line(abs(r - center), width, pixel) + 0.3 * exp(-halo * halo)) * (1.0 - smoothstep(0.85, 1.0, r));
}

float RingShape(vec2 uv, float pixel, float radius, float thickness, float center, float dashes, float spin, float time, uint pattern)
{
	float r = length(uv);
	float width = max(thickness / radius, pixel * 0.6);
	float turn = fract(atan(uv.y, uv.x) / Tau + time * spin);
	float window = 1.0 - smoothstep(0.85, 1.0, r);
	float ring = pattern == 2u ? RingGlow(r, center - width * 1.7, width * 0.65, pixel) + RingGlow(r, center + width * 1.7, width * 0.65, pixel) : RingGlow(r, center, width, pixel);
	if (pattern == 1u)
	{
		float dash = fract(turn * 6.0);
		ring *= smoothstep(0.06, 0.14, dash) * (1.0 - smoothstep(0.62, 0.7, dash));
	}
	else if (pattern == 3u)
	{
		float along = abs(fract(turn * 12.0 + 0.5) - 0.5) * Tau * center / 12.0;
		float d = length(vec2(along, r - center));
		ring = (Line(d, width * 1.9, pixel) + 0.35 * exp(-d * d / (width * width * 9.0))) * window;
	}
	else if (pattern == 4u || pattern == 5u)
	{
		float count = pattern == 4u ? 3.0 : 4.0;
		float along = abs(fract(turn * count + 0.5) - 0.5) * Tau * r / count;
		float reach = width * (pattern == 4u ? 6.5 : 5.0);
		float spoke = pattern == 4u ? r - center : center - r;
		float shape = pattern == 4u ? Line(along, width * 1.25, pixel) : Line(along, width * 2.6 * (1.0 - clamp(spoke / reach, 0.0, 1.0)), pixel);
		ring = max(ring, shape * step(0.0, spoke) * (1.0 - smoothstep(reach * 0.8, reach, spoke)) * window);
	}
	if (dashes > 0.0)
	{
		float dash = fract(turn * dashes);
		ring *= smoothstep(0.1, 0.2, dash) * (1.0 - smoothstep(0.7, 0.8, dash));
	}
	return ring;
}

vec2 ScorchShape(vec2 uv, float heat, uint seed)
{
	float r = length(uv);
	vec2 offset = vec2(float(seed & 255u), float((seed >> 8) & 255u)) * 0.731;
	float n = Fbm(uv * 2.6 + offset);
	float edge = (1.0 - smoothstep(0.5, 0.98, r + (n - 0.5) * 0.45)) * (1.0 - smoothstep(0.8, 1.0, r));
	float coverage = edge * (0.55 + 0.45 * Fbm(uv * 7.0 + offset * 1.3));
	float ridge = 1.0 - abs(ValueNoise(uv * 4.5 + offset) * 2.0 - 1.0);
	float cracks = smoothstep(0.88, 0.98, ridge) * (1.0 - smoothstep(0.25, 0.85, r));
	vec2 cell = floor(uv * 22.0 + 100.0);
	float ember = step(0.97, HashUnit(uint(cell.x) * 7919u + uint(cell.y) * 104729u + seed)) * edge;
	float core = edge * (1.0 - smoothstep(0.0, 0.55, r));
	return vec2(coverage, heat * (cracks * 1.1 + ember * 0.9 + core * 0.25 * heat));
}

float CrackPath(float r, uint key, float amplitude)
{
	float x = r * 6.0;
	float i = floor(x);
	float a = (HashUnit(key * 7u + uint(i)) - 0.5) * amplitude;
	float b = (HashUnit(key * 7u + uint(i) + 1u) - 0.5) * amplitude;
	return mix(a, b, x - i);
}

float CrustHash(vec2 p)
{
	vec3 p3 = fract(vec3(p.xyx) * 0.1031);
	p3 += dot(p3, p3.yzx + 33.33);
	return fract((p3.x + p3.y) * p3.z);
}

vec2 CrustHash2(vec2 p)
{
	vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.103, 0.0973));
	p3 += dot(p3, p3.yzx + 33.33);
	return fract((p3.xx + p3.yz) * p3.zy);
}

vec2 CrustCells(vec2 p)
{
	vec2 cell = floor(p);
	vec2 f = fract(p);
	vec2 nearest = vec2(0.0);
	vec2 nearestCell = vec2(0.0);
	float best = 8.0;
	for (int j = -1; j <= 1; j++)
		for (int i = -1; i <= 1; i++)
		{
			vec2 g = vec2(float(i), float(j));
			vec2 d = g + 0.1 + 0.8 * CrustHash2(cell + g) - f;
			float dd = dot(d, d);
			if (dd < best)
			{
				best = dd;
				nearest = d;
				nearestCell = g;
			}
		}
	float border = 8.0;
	for (int j = -1; j <= 1; j++)
		for (int i = -1; i <= 1; i++)
		{
			vec2 g = nearestCell + vec2(float(i), float(j));
			vec2 d = g + 0.1 + 0.8 * CrustHash2(cell + g) - f;
			vec2 between = d - nearest;
			if (dot(between, between) > 1e-5)
				border = min(border, dot(0.5 * (nearest + d), normalize(between)));
		}
	return vec2(border, CrustHash(cell + nearestCell));
}

vec2 FractureShape(vec2 p, float pixel, float heat, float time)
{
	const float scale = 2.6;
	vec2 cells = CrustCells(p * scale);
	float spread = smoothstep(cells.y, cells.y + 0.25, heat * 1.25);
	float crack = Line(cells.x / scale, mix(0.004, 0.022, heat) * spread, pixel * 0.5) * spread;
	float flicker = 0.85 + 0.15 * sin(time * 11.0 + cells.y * 40.0);
	return vec2(crack, crack * heat * flicker);
}

struct Rime
{
	float Coverage;
	float Glow;
	vec3 Shade;
	float Roughness;
	vec2 Lean;
};

const Rime NoRime = Rime(0.0, 0.0, vec3(1.0), 0.7, vec2(0.0));
const vec3 RimeIce = vec3(0.012, 0.085, 0.2);
const vec3 RimeCloud = vec3(0.26, 0.62, 0.84);
const vec3 RimeSnow = vec3(0.62, 0.86, 1.08);

struct IcePlate
{
	float Border;
	float Tone;
	float Tilt;
	float Gleam;
	vec2 Outward;
	vec2 Lean;
};

IcePlate IcePlates(vec2 q, float size, uint seed)
{
	float stretch = size * 3.2;
	float run = length(q);
	float turn = atan(q.y, q.x) / Tau;
	float row = floor(run / stretch);
	float nearest = 1e3;
	float second = 1e3;
	uint chosen = 0u;
	vec2 toward = vec2(0.0);
	vec2 axis = vec2(1.0, 0.0);
	for (int j = -1; j <= 1; j++)
	{
		float ring = row + float(j);
		if (ring < 0.0)
			continue;
		float count = ring < 0.5 ? 5.0 : round(Tau * (ring + 0.5) * stretch / size * 0.85);
		float place = floor(turn * count);
		for (int i = -1; i <= 1; i++)
		{
			float index = place + float(i);
			uint key = Hash(uint(mod(index, count)) * 7919u + uint(ring) * 104729u + seed);
			float angle = (index + 0.1 + 0.8 * float((key >> 8) & 255u) / 255.0) / count * Tau;
			vec2 at = vec2(cos(angle), sin(angle)) * ((ring + 0.12 + 0.76 * float(key & 255u) / 255.0) * stretch);
			angle += (float((key >> 16) & 255u) / 255.0 - 0.5) * 0.9;
			vec2 along = vec2(cos(angle), sin(angle));
			vec2 offset = at - q;
			vec2 d = vec2(dot(offset, along) / stretch, dot(offset, vec2(-along.y, along.x)) / size);
			float away = length(d);
			if (away < nearest)
			{
				second = nearest;
				nearest = away;
				chosen = key;
				toward = d;
				axis = along;
			}
			else
				second = min(second, away);
		}
	}
	uint more = Hash(chosen);
	float lean = float(more & 255u) / 255.0 * Tau;
	vec2 tilt = vec2(cos(lean), sin(lean));
	float gleam = float((more >> 16) & 255u) / 255.0;
	vec2 side = vec2(-axis.y, axis.x);
	vec2 outward = -(axis * toward.x * 0.5 + side * toward.y);
	return IcePlate(0.75 * (second * second - nearest * nearest), float((more >> 8) & 255u) / 255.0, dot(toward, tilt), gleam, outward / max(length(outward), 1e-3), tilt * (0.06 + 0.24 * gleam));
}

Rime FrostGround(vec2 p, vec2 heading, float run, float span, float inside, float fringe, float pixel, float glow, uint seed, float time)
{
	if (inside < -fringe)
		return NoRime;
	vec2 offset = vec2(float(seed & 255u), float((seed >> 8) & 255u)) * 0.613;
	float width = min(0.34, span * 0.45);
	vec2 bend = vec2(ValueNoise(p * 1.4 + offset), ValueNoise(p * 1.4 + offset + 31.7)) - 0.5;
	float broad = ValueNoise(p * 2.1 - offset);
	vec2 wind = heading * (span / width) + offset + bend * 1.5;
	float gust = ValueNoise(wind + run * vec2(0.85, 0.5));
	float strand = ValueNoise(wind * 3.1 + run * vec2(1.3, 2.1) + bend * 2.0 + 13.0);
	float away = smoothstep(0.2, 0.6, run / span);
	strand = mix(ValueNoise(p * 4.7 + offset + 13.0), strand, away);
	gust = mix(broad, gust, away);
	float drift = 0.26 * broad + 0.42 * gust + 0.32 * strand;
	float e = inside / fringe;
	float deep = clamp(e, 0.0, 1.0);
	float size = width * 0.85;
	IcePlate plate = IcePlates(heading * run + 0.3 * bend, size, seed);
	float sheet = e + 1.1 * (plate.Tone - 0.5) + 1.2 * (drift - 0.5);
	float soft = max(pixel / size, 0.02);
	float gap = 0.95 * (1.0 - smoothstep(-0.35, 0.75, sheet)) - 0.04;
	float ice = smoothstep(gap, gap + soft * 1.5, plate.Border) * step(gap, 0.9);
	vec2 speck = Rotate(p, 0.6) * 14.0 + bend * 5.0 + offset;
	float grain = 0.6 * ValueNoise(speck) + 0.4 * ValueNoise(Rotate(speck, 0.9) * 2.3);
	float dust = smoothstep(0.2, 0.75, grain) * smoothstep(0.42, 0.75, drift + 0.3 * smoothstep(-0.9, 0.1, e) - 0.22 * deep) * smoothstep(-0.65, 0.05, e);
	float cover = max(ice, dust * 0.5);
	if (cover <= 0.004)
		return NoRime;
	float slope = 1.0 - smoothstep(0.02, 0.3, plate.Border - max(gap, 0.0));
	float facet = clamp(0.45 + 0.7 * plate.Tilt + 0.5 * (plate.Gleam - 0.5) + 0.25 * slope, 0.0, 1.0);
	float cloud = smoothstep(0.35, 0.7, 0.6 * strand + 0.4 * broad);
	float bright = clamp(0.55 * facet * facet + 0.2 * cloud, 0.0, 1.0);
	float powder = dust * (0.15 + 0.3 * cloud);
	vec2 cell = floor(p * 11.0 + 300.0);
	uint key = Hash(uint(cell.x) * 7919u + uint(cell.y) * 104729u + seed);
	vec2 spot = (cell + 0.2 + 0.6 * vec2(float((key >> 8) & 255u), float((key >> 16) & 255u)) / 255.0 - 300.0) / 11.0;
	float spark = max(0.008, pixel * 0.7);
	float glint = step(0.86, float(key & 255u) / 255.0) * exp(-dot(p - spot, p - spot) / (spark * spark)) * pow(0.5 + 0.5 * sin(time * 2.6 + float(key >> 24) * 0.16), 6.0) * cover;
	Rime rime;
	rime.Lean = (plate.Lean * (1.0 - slope) + plate.Outward * (0.6 * slope * slope)) * (1.0 - 0.7 * powder) * ice + (vec2(strand, gust) - 0.5) * 0.3;
	rime.Coverage = max(ice * mix(0.74, 0.95, bright), dust * 0.34);
	rime.Shade = mix(mix(RimeIce, RimeCloud, bright), RimeSnow * (0.72 + 0.4 * drift), mix(1.0, powder, ice));
	rime.Roughness = mix(0.65, 0.2 + 0.25 * plate.Gleam + 0.3 * powder, ice);
	rime.Glow = glow * (ice * (0.012 + 0.13 * facet * facet * cloud + 0.03 * bright) * (0.35 + 0.65 * deep) + 0.02 * dust) + glint * (0.35 + 0.5 * glow);
	return rime;
}

Rime FrostShape(vec2 uv, float radius, float pixel, float glow, uint seed, float time)
{
	vec2 p = uv * radius;
	float r = length(p);
	return FrostGround(p, p / max(r, 1e-4), r, radius * 0.6, radius * 0.62 - r, radius * 0.34, pixel, glow, seed, time);
}

Rime FrostLaneShape(vec2 uv, vec2 extent, float pixel, float glow, uint seed, float time)
{
	const float far = 12.0;
	vec2 p = uv * extent;
	float run = max(extent.x - extent.y, 0.0);
	vec2 anchored = vec2(p.x + run, p.y);
	float radius = extent.y * 0.52 * mix(0.4, 1.0, smoothstep(0.0, 0.9, anchored.x));
	float d = SegmentDistance(p, vec2(-run, 0.0), vec2(run, 0.0));
	float fresh = clamp(anchored.x / max(2.0 * run, 1e-3), 0.0, 1.0);
	vec2 heading = normalize(vec2(far, p.y + 0.35 * abs(p.y)));
	return FrostGround(anchored, heading, anchored.x + far, far, radius - d, extent.y * 0.44, pixel, glow * mix(0.3, 1.0, fresh * fresh), seed, time);
}

const float FanNarrow = 0.35 / 1.3;

Rime FrostFanShape(vec2 uv, vec2 extent, float pixel, vec4 params, uint seed, float time)
{
	vec2 p = uv * extent;
	float pad = params.w;
	float reach = 2.0 * (extent.x - pad);
	float along = p.x + extent.x - pad;
	float wide = extent.y - pad;
	float front = clamp(params.x, 0.0, params.y) * reach;
	float t = clamp(along / reach, 0.0, 1.0);
	float apex = reach * FanNarrow / (1.0 - FanNarrow);
	vec2 ray = vec2(max(along, -0.5 * apex) + apex, p.y);
	float run = length(ray);
	float flank = wide * mix(FanNarrow, 1.0, t) + 0.1 - abs(p.y);
	float inside = min(flank, min(along + 0.1, front + 0.2 - along));
	float wave = exp(-pow((along - front) / 0.5, 2.0)) * (1.0 - smoothstep(params.y + 0.02, params.y + 0.14, params.x));
	return FrostGround(p, ray / max(run, 1e-3), run, apex + 0.6 * reach, inside, 0.42, pixel, params.z * (0.4 + 0.6 * t) + 1.4 * wave, seed, time);
}

vec2 CracksShape(vec2 uv, float pixel, float radius, float heat, uint seed)
{
	float r = length(uv);
	float turn = fract(atan(uv.y, uv.x) / Tau + 0.5);
	float count = 9.0 + float(seed % 4u);
	float sector = floor(turn * count);
	uint key = uint(sector) + seed * 31u;
	float local = turn * count - sector;
	float path = 0.5 + (HashUnit(key) - 0.5) * 0.35 + CrackPath(r, key, 0.5);
	float reach = 0.5 + 0.45 * HashUnit(key * 13u + 5u);
	float width = mix(0.045, 0.012, clamp(r / reach, 0.0, 1.0)) / radius;
	float crack = Line(abs(local - path) / count * Tau * r, width, pixel) * (1.0 - smoothstep(reach - 0.12, reach, r)) * smoothstep(0.06, 0.14, r);
	float fork = 0.25 + 0.3 * HashUnit(key * 17u + 3u);
	float side = HashUnit(key * 19u + 1u) > 0.5 ? 1.0 : -1.0;
	float branchPath = path + side * max(r - fork, 0.0) * 0.9 + CrackPath(r + 0.37, key + 101u, 0.25);
	float branchEnd = fork + 0.12 + 0.2 * HashUnit(key * 23u + 9u);
	float branch = Line(abs(local - branchPath) / count * Tau * r, width * 0.7, pixel) * step(fork, r) * (1.0 - smoothstep(branchEnd - 0.06, branchEnd, r));
	float lines = max(crack, branch);
	return vec2(max(lines, (1.0 - smoothstep(0.0, 0.3, r)) * 0.55), lines * heat * 0.7);
}

struct CraterLook
{
	float Coverage;
	float Glow;
	vec3 Albedo;
};

CraterLook CraterShape(vec2 uv, float radius, float pixelWorld, float heat, uint seed)
{
	CraterLook look = CraterLook(0.0, 0.0, vec3(0.0));
	float r = length(uv);
	if (r >= 0.98)
		return look;
	vec2 p = uv * radius;
	float pixel = pixelWorld / radius;
	vec2 dir = uv / max(r, 1e-4);
	vec2 offset = vec2(float(seed & 255u), float((seed >> 8) & 255u)) * 0.731;
	float detail = 1.0 - smoothstep(0.012, 0.04, pixelWorld);
	float lobes = ValueNoise(dir * 1.4 + offset) - 0.5;
	float wobble = ValueNoise(dir * 5.0 + offset * 1.7) - 0.5;
	float edge = 0.46 * (1.0 + 0.36 * lobes + 0.12 * wobble);
	float grain = ValueNoise(p * 8.0 + offset * 3.1);
	float fine = mix(0.5, ValueNoise(p * 26.0 - offset), detail);
	float swept = ValueNoise(dir * 11.0 + offset * 2.3);

	float rim = edge * (1.0 + 0.08 * (grain - 0.5));
	float burn = 1.0 - smoothstep(rim * 0.8, rim, r);
	float halo = (1.0 - smoothstep(rim, rim * 1.45, r)) * 0.4;
	float charred = max(burn * (0.9 + 0.08 * swept + 0.06 * (fine - 0.5)), halo * (0.7 + 0.3 * fine));

	float angle = atan(uv.y, uv.x);
	float turn = fract(angle / Tau + 0.5);
	float rays = 0.0;
	float splats = 0.0;
	for (int layer = 0; layer < 2; layer++)
	{
		float count = layer == 0 ? 29.0 : 61.0;
		float sector = floor(turn * count);
		for (int k = -1; k <= 1; k++)
		{
			float s = sector + float(k);
			uint key = Hash(uint(mod(s, count)) * 7u + seed * 131u + uint(layer) * 977u);
			if (HashUnit(key + 8u) < (layer == 0 ? 0.12 : 0.35))
				continue;
			float rayAngle = ((s + 0.2 + 0.6 * HashUnit(key)) / count - 0.5) * Tau;
			vec2 d = vec2(cos(rayAngle), sin(rayAngle));
			float along = dot(uv, d);
			if (along <= 0.0)
				continue;
			float across = abs(dot(uv, vec2(-d.y, d.x)));
			float start = edge * 0.75;
			float len = layer == 0 ? edge * 1.15 + 0.4 * HashUnit(key + 1u) : edge * (1.05 + 0.3 * HashUnit(key + 1u));
			float t = clamp((along - start) / (len - start), 0.0, 1.0);
			float base = layer == 0 ? 0.02 + 0.028 * HashUnit(key + 2u) : 0.012 + 0.014 * HashUnit(key + 2u);
			float width = base * (1.0 - 0.85 * pow(t, 0.8));
			float breakup = smoothstep(0.3, 0.6, ValueNoise(vec2(along * radius * 5.0, float(key & 1023u))));
			float ray = Line(across, width, pixel) * step(start, along) * (1.0 - smoothstep(len * 0.9, len, along)) * mix(1.0, breakup, 0.6 * t * t);
			float strength = pow(1.0 - t, 0.5) * (0.6 + 0.4 * HashUnit(key + 3u)) * (layer == 0 ? 1.0 : 0.85);
			rays = max(rays, ray * strength);
			if (layer == 0 && HashUnit(key + 4u) > 0.6)
			{
				float size = base * (0.45 + 0.35 * HashUnit(key + 6u));
				vec2 drop = vec2((along - len * (1.02 + 0.1 * HashUnit(key + 5u))) / 2.4, across);
				splats = max(splats, Line(length(drop), size, pixel) * (0.6 + 0.3 * HashUnit(key + 7u)));
			}
		}
	}

	float dust = smoothstep(edge * 0.75, edge * 1.1, r) * (1.0 - smoothstep(0.6, 0.94, r)) * smoothstep(0.3, 0.75, grain * 0.65 + fine * 0.35 + 0.08);

	vec2 cell = floor(p * 6.0 + 400.0);
	uint fleckKey = Hash(uint(cell.x) * 7919u + uint(cell.y) * 104729u + seed);
	vec2 spot = (cell + 0.2 + 0.6 * vec2(float((fleckKey >> 8) & 255u), float((fleckKey >> 16) & 255u)) / 255.0 - 400.0) / 6.0;
	float fleckSize = 0.007 + 0.014 * float(fleckKey >> 24) / 255.0;
	float zone = smoothstep(edge * 0.9, edge * 1.1, r) * (1.0 - smoothstep(edge * 1.4, edge * 1.9, r));
	float fleck = step(0.72, float(fleckKey & 255u) / 255.0) * Line(length(p - spot), fleckSize, pixelWorld) * zone;

	float soot = clamp(max(max(charred, rays * 0.95), max(splats, fleck * 0.85)), 0.0, 1.0);
	float film = dust * 0.5 * (1.0 - soot);
	look.Coverage = soot + film;
	vec3 sootColor = mix(vec3(0.03, 0.027, 0.025), vec3(0.085, 0.07, 0.055), smoothstep(0.0, edge, r) * (1.0 - burn * 0.5));
	vec3 dustColor = vec3(0.44, 0.4, 0.35) * (0.85 + 0.3 * fine);
	look.Albedo = (sootColor * soot + dustColor * film) / max(look.Coverage, 1e-4);

	float h = clamp(heat, 0.0, 1.0);
	if (h > 0.003)
	{
		float hot = ValueNoise(p * 2.2 + offset * 1.9) * 0.6 + ValueNoise(p * 5.5 - offset) * 0.4 + 0.55 * (1.0 - r / (edge * 0.6));
		float level = 1.25 - 0.55 * h;
		float core = smoothstep(level, level + 0.18, hot) * (0.7 + 0.3 * fine);
		vec2 emberCell = floor(p * 3.2 + 300.0);
		float emberGlow = 0.0;
		for (int j = 0; j <= 1; j++)
			for (int i = 0; i <= 1; i++)
			{
				vec2 c = emberCell + vec2(float(i), float(j)) - (1.0 - step(0.5, fract(p * 3.2 + 300.0)));
				uint ek = Hash(uint(c.x) * 7919u + uint(c.y) * 104729u + seed * 3u + 11u);
				if (float(ek & 255u) / 255.0 > 0.18)
					continue;
				vec2 at = (c + 0.15 + 0.7 * vec2(float((ek >> 8) & 255u), float((ek >> 16) & 255u)) / 255.0 - 300.0) / 3.2;
				float size = 0.025 + 0.04 * float(ek >> 24) / 255.0;
				float dist = length(p - at);
				emberGlow = max(emberGlow, exp(-dist * dist / (size * size)) * (1.0 - smoothstep(edge * 0.3, edge * 0.6, length(at) / radius)));
			}
		look.Glow = (core * 0.55 + emberGlow * 0.8) * pow(h, 1.2) * burn;
	}
	return look;
}

Rime NovaShape(vec2 uv, float extent, float pixel, float glow, float front, float crack, float frost, uint seed, float time)
{
	vec2 p = uv * extent;
	float r = length(p);
	float reach = frost * front;
	float edge = exp(-pow((r - reach) / (frost * 0.12), 2.0)) * (1.0 - front) * step(0.02, front);
	float hot = exp(-pow((r / frost - 0.5) / 0.26, 2.0));
	return FrostGround(p, p / max(r, 1e-4), r, frost * 0.62, reach * 1.02 - r, frost * 0.22 * (0.35 + 0.65 * front), pixel, glow * (0.7 + 0.6 * hot) + crack * 0.5 * hot + 2.0 * edge, seed, time);
}

float VoidSpiral(vec2 p, float r, float angle, float count, float twist, float spin, float jitter, float width, float pixel, vec2 offset, float time, bool varied, out float flow)
{
	float logr = log(max(r, 0.04));
	float turn = (angle + spin - twist * logr + jitter) / Tau * count;
	float arm = floor(turn + 0.5);
	float distance = abs(turn - arm) / count * Tau * r / sqrt(1.0 + twist * twist);
	float broken = smoothstep(0.32, 0.5, ValueNoise(vec2(logr * 3.2 + offset.x, mod(arm, count) * 7.3 + offset.y)));
	float taper = varied ? mix(1.6, 0.6, ValueNoise(vec2(logr * 5.0 - offset.y, mod(arm, count) * 3.1))) : 1.0;
	flow = 0.35 + 0.65 * pow(0.5 + 0.5 * sin(logr * 9.0 + time * 7.0 + mod(arm, count) * 2.3), 3.0);
	return Line(distance, max(width * taper, pixel * 0.6), pixel) * broken;
}

vec2 VoidFieldShape(vec2 uv, float extent, float pixel, float front, float glow, float spin, float scar, uint seed, float time)
{
	vec2 p = uv * extent;
	float radius = extent / 1.04;
	float r = length(p);
	float n = r / radius;
	if (n > 1.02 || front <= 0.0)
		return vec2(0.0);
	vec2 offset = vec2(float(seed & 255u), float((seed >> 8) & 255u)) * 0.37;
	float angle = atan(p.y, p.x);
	vec2 heading = p / max(r, 1e-4);
	float reach = front * (0.93 + 0.12 * (ValueNoise(heading * 2.6 + offset) - 0.5));
	float inside = 1.0 - smoothstep(reach - 0.14, reach, n);
	float mottled = ValueNoise(p * 1.25 + offset);
	float dark = inside * (0.3 + 0.62 * pow(max(1.0 - n / max(reach, 1e-3), 0.0), 1.3)) * (0.75 + 0.5 * mottled);
	if (scar > 0.0)
	{
		vec2 cracks = CracksShape(p / (radius * 0.9), pixel / (radius * 0.9), radius * 0.9, 1.0, seed * 5u + 1u);
		return vec2(max(dark * 0.7, cracks.x * 0.8 * inside), cracks.y * 0.9 * glow * inside);
	}
	float jitter = 0.45 * (ValueNoise(p * 2.8 + offset) - 0.5);
	float flowA;
	float flowB;
	float major = VoidSpiral(p, r, angle, 5.0, 1.35, spin, jitter, 0.04, pixel, offset, time, true, flowA);
	float minor = VoidSpiral(p, r, angle, 9.0, 2.6, spin * 1.35 + 1.7, jitter * 1.4, 0.018, pixel, offset + 9.1, time * 1.3, false, flowB);
	float depth = smoothstep(0.04, 0.2, n) * inside;
	float fissures = (major * flowA + minor * flowB * 0.55) * depth;
	float rim = Line(abs(n - reach) * radius, 0.035 + 0.02 * ValueNoise(heading * 9.0 + offset), pixel) * step(0.05, front);
	float wisps = pow(ValueNoise(vec2((angle + spin * 0.6) / Tau * 40.0, n * 6.0 + time * 1.5) + offset), 6.0) * (1.0 - smoothstep(0.0, 0.18, reach - n)) * inside;
	float coverage = clamp(dark + (major + minor * 0.5) * depth * 0.5, 0.0, 0.94);
	return vec2(coverage, glow * (fissures * 1.1 + rim * 0.22 + wisps * 0.6));
}

vec2 FissureShape(vec2 uv, vec2 extent, float pixel, float glow, float reach, float torn, uint seed, float time)
{
	vec2 p = uv * extent;
	float span = 2.0 * extent.x;
	float along = p.x + extent.x;
	vec2 offset = vec2(float(seed & 255u), float((seed >> 8) & 255u)) * 0.613;
	float front = reach * span;
	float opened = 1.0 - smoothstep(front - 0.3, front, along);
	float wander = (ValueNoise(vec2(along * 2.3, 5.0) + offset) - 0.5) * 0.24 + (ValueNoise(vec2(along * 7.5, 9.0) + offset) - 0.5) * 0.07;
	float q = p.y - wander;
	float taper = smoothstep(0.0, 0.3, along) * (1.0 - 0.6 * smoothstep(span - 0.6, span, along));
	float width = mix(0.024, 0.04, torn) * taper + 0.006;
	float crack = Line(abs(q), max(width, pixel * 0.6), pixel);
	float core = Line(abs(q), max(width * 0.4, pixel * 0.5), pixel);
	float cell = floor(along / 0.5);
	float local = along - cell * 0.5;
	uint key = uint(cell + 64.0) * 977u + seed * 31u;
	float side = HashUnit(key) > 0.5 ? 1.0 : -1.0;
	float start = 0.08 + 0.2 * HashUnit(key + 7u);
	float run = local - start;
	float reachOut = 0.12 + 0.24 * HashUnit(key + 3u);
	float branch = Line(abs(q - side * run * (0.7 + 0.7 * HashUnit(key + 11u))), max(width * 0.55, pixel * 0.5), pixel) * step(0.0, run) * (1.0 - smoothstep(reachOut * 0.6, reachOut, run));
	vec2 tip = vec2(span - 0.06, 0.0);
	vec2 at = vec2(along, q);
	float chevron = Line(min(SegmentDistance(at, tip, vec2(span - 0.5, 0.3)), SegmentDistance(at, tip, vec2(span - 0.5, -0.3))), max(width * 1.2, pixel * 0.7), pixel) * smoothstep(span - 0.5, span - 0.1, front) * (1.0 - torn);
	float n = Fbm(p * 2.4 + offset);
	float halfWidth = extent.y * (0.5 + 0.4 * n) * mix(0.75, 1.0, torn);
	float band = (1.0 - smoothstep(halfWidth * 0.45, halfWidth, abs(q))) * taper;
	vec2 grit = floor(p * 11.0 + 300.0);
	float pebble = step(0.93, HashUnit(uint(grit.x) * 7919u + uint(grit.y) * 104729u + seed)) * band;
	float lines = max(crack, max(branch * 0.85, chevron)) * opened;
	float shimmer = 0.75 + 0.25 * sin(time * 8.0 - along * 2.5);
	float coverage = max(lines, (band * mix(0.22, 0.55, torn) + pebble * 0.35) * opened);
	return vec2(coverage, glow * opened * (max(core, max(branch * 0.5, chevron)) * shimmer + band * 0.04));
}

float LightningBolt(vec2 uv, uint seed, float segments, float amplitude, float pixel)
{
	float x = clamp(uv.x, 0.0, 1.0) * segments;
	float i = floor(x);
	float a = (HashUnit(seed + uint(i) * 7919u) - 0.5) * amplitude * sin(3.14159265 * i / segments);
	float b = (HashUnit(seed + uint(i + 1.0) * 7919u) - 0.5) * amplitude * sin(3.14159265 * (i + 1.0) / segments);
	float d = abs(uv.y - mix(a, b, x - i));
	float taper = smoothstep(-0.02, 0.08, uv.x) * (1.0 - smoothstep(0.7, 1.0, uv.x));
	return (Line(d, max(0.018, pixel * 0.6), pixel) + 0.3 * exp(-d * d * 120.0)) * taper;
}

vec2 ChargeShape(vec2 uv, float pixel, float progress, uint seed, float time)
{
	float r = length(uv);
	float angle = atan(uv.y, uv.x);
	float window = 1.0 - smoothstep(0.92, 1.0, r);
	float wobble = (ValueNoise(vec2(angle * 6.0 + 40.0, time * 9.0 + float(seed & 63u))) - 0.5) * 0.06;
	float edge = r - 0.86 - wobble;
	float rim = Line(abs(edge), max(0.014, pixel * 0.7), pixel) + 0.35 * exp(-edge * edge * 196.0);
	float flicker = 0.7 + 0.3 * sin(time * 61.0 + float(seed & 255u));
	uint beat = uint(time * 14.0);
	float arcs = 0.0;
	for (uint k = 0u; k < 4u; k++)
	{
		uint h = Hash(seed * 2654435761u + beat * 40503u + k * 977u);
		if (HashUnit(h ^ 0x3333u) > 0.35 + 0.6 * progress)
			continue;
		float a = HashUnit(h) * Tau;
		vec2 start = vec2(cos(a), sin(a)) * 0.86;
		float b = a + (HashUnit(h ^ 0x9E37u) - 0.5) * 2.2;
		vec2 end = vec2(cos(b), sin(b)) * mix(0.1, 0.55, HashUnit(h ^ 0x51F1u)) * (1.2 - progress);
		vec2 axis = end - start;
		float span = max(length(axis), 1e-3);
		vec2 along = axis / span;
		vec2 local = vec2(dot(uv - start, along), dot(uv - start, vec2(-along.y, along.x))) / span;
		arcs += LightningBolt(local, h, 5.0, 0.35, pixel / span);
	}
	float core = exp(-r * r * 6.0) * progress * progress;
	float fill = (1.0 - smoothstep(0.75, 0.88, r)) * (0.05 + 0.1 * progress);
	float glow = (rim * (0.5 + 0.9 * progress) * flicker + arcs * (0.6 + 0.8 * progress) + core * 0.9 + fill) * window;
	return vec2((1.0 - smoothstep(0.7, 0.9, r)) * 0.3 * progress, glow);
}

float LightningShape(vec2 uv, uint seed, float pixel)
{
	float bolt = LightningBolt(uv, seed, 6.0, 0.5, pixel);
	vec2 branch = Rotate(uv - vec2(0.45, 0.0), 0.7) * 1.6;
	return bolt + 0.7 * LightningBolt(branch, seed * 31u + 7u, 4.0, 0.4, pixel);
}

float OrbShape(vec2 uv, uint seed, float time)
{
	float r2 = dot(uv, uv);
	vec2 offset = vec2(float(seed & 63u), float((seed >> 6) & 63u)) * 0.37;
	float swirl = ValueNoise(Rotate(uv, time * 2.5) * 3.0 + offset);
	float body = exp(-4.0 * r2) * (0.7 + 0.6 * swirl);
	float core = exp(-24.0 * r2);
	return (body + 1.5 * core) * (1.0 - smoothstep(0.8, 1.0, sqrt(r2)));
}

float SlashShape(vec2 uv, vec4 params, float pixel)
{
	float r = length(uv);
	float angle = atan(uv.y, uv.x) * (params.w < 0.0 ? -1.0 : 1.0);
	float halfArc = params.x;
	float head = mix(-halfArc, halfArc, params.y);
	float behind = head - angle;
	float trail = exp(-max(behind, 0.0) / max(abs(params.w), 0.05)) * smoothstep(-0.12, 0.0, behind) * step(-halfArc - 0.1, angle);
	float band = smoothstep(params.z, params.z + 0.2, r) * (1.0 - smoothstep(0.95, 1.0, r));
	float blade = (0.9 * Line(abs(r - 0.9), 0.025, pixel) + 0.35 * exp(-pow((r - 0.88) / 0.07, 2.0))) * (1.0 - smoothstep(0.95, 1.0, r));
	return (band * 0.2 + blade) * trail;
}

float CrescentShape(vec2 uv, vec4 params, uint seed, float pixel)
{
	float r = length(uv);
	float angle = atan(uv.y, uv.x) * (params.w < 0.0 ? -1.0 : 1.0);
	float halfArc = params.x;
	float head = mix(-halfArc, halfArc, params.y);
	float span = max(abs(params.w), 0.05);
	float t = (head - angle) / span;
	if (t < -0.04 || t > 1.0 || angle < -halfArc - 0.02 || r > 1.02)
		return 0.0;
	float s = clamp(t, 0.0, 1.0);
	float profile = (1.0 - exp(-s * 16.0)) * pow(1.0 - s, 1.35) * smoothstep(-0.04, 0.0, t);
	float thick = params.z * profile;
	float inner = 1.0 - thick;
	float depth = clamp((r - inner) / max(thick, 1e-3), 0.0, 1.0);
	float body = smoothstep(inner - 0.01, inner + 0.03, r) * (1.0 - smoothstep(1.0 - pixel * 1.5, 1.0, r));
	float streak = pow(max(sin(r * 140.0 + float(seed & 255u) * 0.37 + s * 3.0), 0.0), 10.0) * 0.35 * (1.0 - depth);
	float edge = Line(abs(r - 0.985), 0.008 + 0.01 * profile, pixel) * smoothstep(0.0, 0.05, profile);
	return (body * (0.14 + 0.66 * depth * depth) + streak * body) * (1.0 - s * s) + 0.9 * edge * (1.0 - s);
}

float SnowflakeShape(vec2 uv, float pixel)
{
	float r = length(uv);
	float sector = Tau / 6.0;
	float a = mod(atan(uv.y, uv.x) + sector * 0.5, sector) - sector * 0.5;
	vec2 p = vec2(cos(a), abs(sin(a))) * r;
	float arms = SegmentDistance(p, vec2(0.0), vec2(0.88, 0.0));
	arms = min(arms, SegmentDistance(p, vec2(0.45, 0.0), vec2(0.66, 0.2)));
	arms = min(arms, SegmentDistance(p, vec2(0.68, 0.0), vec2(0.82, 0.12)));
	return Line(arms, 0.085, pixel) + 0.5 * exp(-r * r * 30.0);
}

float BeamShape(vec2 uv)
{
	float across = exp(-uv.y * uv.y * 9.0) * 0.6 + exp(-uv.y * uv.y * 70.0);
	float along = smoothstep(-1.0, -0.85, uv.x) * (1.0 - smoothstep(-0.2, 1.0, uv.x));
	return across * along;
}

float InfernoShape(vec2 uv, uint seed, vec4 params, float time)
{
	float r = length(uv);
	vec2 offset = vec2(float(seed & 63u), float((seed >> 6) & 63u)) * 0.53;
	vec2 outward = uv / max(r, 1e-4);
	float body = clamp(params.x, 0.05, 0.95);
	vec2 spun = Rotate(uv, time * params.z);
	float flow = time * params.y;
	float tongues = Fbm(spun * 2.0 - outward * flow + offset);
	float lick = ValueNoise(spun * 4.2 - outward * (flow * 1.4) + offset * 1.7 + 9.2);
	float rise = max(uv.y, 0.0) / max(r, 1e-4);
	float reach = body + (1.0 - body) * params.w * (1.2 * tongues - 0.2 + 0.12 * lick + 0.35 * rise * tongues);
	float shell = 1.0 - smoothstep(reach - 0.18 * (1.0 - body) - 0.05, reach, r);
	float churn = Fbm(spun * 3.4 + vec2(0.0, flow * 0.7) + offset * 2.3);
	float core = exp(-3.0 * r * r / (body * body));
	float density = shell * (0.4 + 0.6 * churn) * (0.55 + 0.45 * smoothstep(0.0, body, r)) + core * (0.6 + 0.4 * churn);
	return density * (1.0 - smoothstep(0.88, 1.0, r));
}

float HexNorm(vec2 p)
{
	p = abs(p);
	return max(p.y, p.x * 0.8660254 + p.y * 0.5) / 0.8660254;
}

float HexShape(vec2 uv, uint seed, vec4 params, float pixel)
{
	if (params == vec4(0.0))
		params = vec4(0.85, 0.8, 0.0, 0.0);
	float h = HexNorm(uv);
	float edge = (1.0 - h) * 0.8660254;
	float inside = clamp(edge / max(pixel, 1e-4) + 0.5, 0.0, 1.0);
	if (inside <= 0.0)
		return 0.0;
	float rim = Line(edge, max(0.045, pixel * 0.75), pixel) + 0.45 * exp(-edge * 9.0);
	float bevel = 0.3 * Line(abs(edge - 0.15), max(0.012, pixel * 0.5), pixel);
	float glow = params.x * (0.18 + 0.82 * h * h * h) + params.y * (rim + bevel);
	if (params.z > 0.0)
	{
		vec2 q = uv - (vec2(HashUnit(seed * 3u + 1u), HashUnit(seed * 3u + 2u)) - 0.5) * 0.6;
		float r = length(q);
		float angle = atan(q.y, q.x);
		float count = 4.0 + float(seed % 3u);
		float turn = fract(angle / Tau + HashUnit(seed * 5u + 3u)) * count;
		float sector = floor(turn);
		uint key = uint(sector) + seed * 31u;
		float path = 0.5 + (HashUnit(key) - 0.5) * 0.45 + CrackPath(r, key, 0.55);
		float reach = params.z * (1.3 + 0.65 * HashUnit(key * 13u + 5u));
		float width = max(mix(0.035, 0.012, clamp(r / 1.2, 0.0, 1.0)), pixel * 0.6);
		float crack = Line(abs(turn - sector - path) / count * Tau * r, width, pixel) * (1.0 - smoothstep(reach - 0.15, reach, r));
		float ring = Line(abs(r - 0.3 - 0.06 * sin(angle * 3.0 + float(seed & 7u))), max(0.012, pixel * 0.5), pixel) * smoothstep(0.35, 0.7, params.z);
		glow *= 1.0 - 0.3 * params.z;
		glow += (crack + 0.7 * ring) * (0.9 + 0.6 * params.z) + 0.6 * params.z * exp(-r * r * 60.0);
	}
	glow += params.w * (0.55 + 0.45 * (1.0 - h) + 0.5 * rim);
	return glow * inside;
}

float RimVeins(float angle, float r, float pixel, float salt, float time, float reachScale)
{
	float d = 1.0 - r;
	float span = max(r, 0.05);
	float vein = 0.0;
	for (int i = 0; i < 14; i++)
	{
		float fi = float(i);
		float h1 = fract(sin(fi * 12.9898 + salt) * 43758.5453);
		float h2 = fract(sin(fi * 78.233 + salt * 1.7) * 24634.6345);
		float h3 = fract(sin(fi * 39.425 + salt * 2.3) * 14375.8573);
		float reach = (0.22 + 0.38 * h2) * reachScale;
		if (d > reach + 0.02)
			continue;
		float t = clamp(d / reach, 0.0, 1.0);
		float a = (fi + 0.8 * h1) * 0.44879895;
		float meander = (0.75 * sin(d * (3.0 + 2.0 * h3) + fi * 2.1 + time * 0.2) + 0.12 * sin(d * 13.0 + fi * 5.3 - time * 0.15)) * d;
		float diff = abs(mod(angle - a - meander + 3.14159265, 6.2831853) - 3.14159265) * span;
		float w = (0.022 + 0.014 * h3) * pow(1.0 - t, 0.9) + 0.002;
		vein = max(vein, (1.0 - smoothstep(w - pixel, w + pixel, diff)) * (0.65 + 0.35 * h3));
		float start = reach * (0.3 + 0.3 * h1);
		float stretch = reach * (0.4 + 0.3 * h2);
		float s = d - start;
		if (s >= 0.0 && s <= stretch)
		{
			float side = h3 > 0.5 ? 1.0 : -1.0;
			float u = s / stretch;
			float bend = a + meander + side * (0.55 * s * (1.0 - 0.6 * u) + 0.06 * sin(s * 9.0 + fi));
			float bd = abs(mod(angle - bend + 3.14159265, 6.2831853) - 3.14159265) * span;
			float bw = 0.6 * w * pow(1.0 - u, 0.8) + 0.0015;
			vein = max(vein, (1.0 - smoothstep(bw - pixel, bw + pixel, bd)) * 0.75);
		}
	}
	return vein;
}

float BubbleShape(vec2 uv, uint seed, vec4 params, float pixel, float time)
{
	float r = length(uv);
	if (r >= 1.0)
		return 0.0;
	float z = sqrt(max(1.0 - r * r, 0.0));
	float silhouette = 1.0 - smoothstep(1.0 - pixel * 2.0, 1.0, r);
	float salt = float(seed & 255u) * 0.71;
	float strength = params.x > 0.0 ? params.x : 1.0;
	float flash = params.y;
	if (params.w > 0.5)
	{
		float shell = pow(1.0 - z, 3.5) * 0.9 + pow(1.0 - z, 1.2) * 0.06;
		float shimmer = 0.6 + 0.4 * sin(uv.y * 9.0 + uv.x * 3.0 - time * 1.4);
		vec2 p = Rotate(uv / max(z, 0.3), time * 0.08) * 2.6 + float(seed & 63u) * 1.7;
		vec2 cell = floor(p);
		vec2 local = p - cell;
		float first = 8.0;
		float second = 8.0;
		uint owner = 0u;
		for (int y = -1; y <= 1; y++)
			for (int x = -1; x <= 1; x++)
			{
				vec2 g = vec2(float(x), float(y));
				ivec2 c = ivec2(cell + g) + 1024;
				uint h = uint(c.x) * 73856093u ^ uint(c.y) * 19349663u;
				vec2 d = g + vec2(HashUnit(h), HashUnit(h * 7u + 3u)) * 0.8 + 0.1 - local;
				float dd = dot(d, d);
				if (dd < first)
				{
					second = first;
					first = dd;
					owner = h;
				}
				else if (dd < second)
					second = dd;
			}
		float border = sqrt(second) - sqrt(first);
		float crack = 1.0 - smoothstep(0.015, 0.06, border);
		float facet = HashUnit(owner * 13u + 5u);
		float glint = pow(0.5 + 0.5 * sin(time * 1.3 + facet * 30.0), 12.0);
		float reach = 0.12 + 0.88 * pow(1.0 - z, 0.8);
		float fracture = (crack * 0.32 + facet * 0.025 + glint * 0.06) * reach;
		return (shell * shimmer + fracture + flash * 0.3 * pow(1.0 - z, 2.0)) * strength * silhouette;
	}
	vec2 sphere = vec2(asin(clamp(uv.x / max(sqrt(1.0 - uv.y * uv.y), 1e-3), -1.0, 1.0)), asin(clamp(uv.y, -1.0, 1.0)));
	vec2 drift = vec2(time * 0.04, time * 0.09);
	float thick = 1.0 / max(z, 0.07);
	float edge = smoothstep(0.1, 0.95, 1.0 - z);
	float pool = 0.75 + 0.5 * ValueNoise(sphere * 1.1 + drift + salt);
	float veins = RimVeins(atan(uv.y, uv.x), r, pixel * 1.2, salt, time, 0.75);
	if (params.z > 0.5)
	{
		float film = 1.0 - exp(-0.075 * thick * pool * (0.6 + 0.4 * strength));
		return clamp(film + veins * 0.66, 0.0, 0.92) * silhouette;
	}
	float rim = pow(1.0 - z, 4.0) * (1.4 + 0.8 * flash) + pow(1.0 - z, 1.6) * 0.18;
	vec2 glint = uv - vec2(-0.36, 0.44);
	float wet = exp(-dot(glint, glint) * 90.0) * 0.9 + exp(-dot(glint, glint) * 14.0) * 0.12;
	return ((rim * (0.75 + 0.25 * strength) + flash * 0.2 * edge) * (1.0 - 0.45 * veins) + veins * 0.16 * (0.4 + 0.6 * edge) + wet) * silhouette;
}

float PearlShape(vec2 uv, uint seed, float time)
{
	float r = length(uv);
	if (r >= 1.0)
		return 0.0;
	float angle = atan(uv.y, uv.x);
	float facets = 7.0;
	float wedge = 6.2831853 / facets;
	float turn = float(seed & 63u) * 0.37 + time * 0.6;
	float local = mod(angle + turn, wedge);
	float mid = angle - local + 0.5 * wedge;
	bool table = r < 0.46;
	vec3 n = table ? vec3(0.0, 0.0, 1.0) : normalize(vec3(cos(mid) * 0.85, sin(mid) * 0.85, 1.0));
	float light = max(dot(n, normalize(vec3(-0.45, 0.55, 0.7))), 0.0);
	float shade = 0.25 + 0.75 * light * light;
	float seam = table ? 0.0 : 1.0 - smoothstep(0.0, 0.05, min(local, wedge - local) * r);
	float girdle = exp(-pow((r - 0.46) / 0.03, 2.0));
	float glint = pow(max(dot(n, normalize(vec3(-0.3, 0.4, 0.87))), 0.0), 60.0) * 1.4;
	float core = exp(-r * r * 6.0) * 0.5;
	float rim = pow(r, 6.0) * 0.6;
	return (shade * 0.7 + core + seam * 0.6 + girdle * 0.5 + glint + rim) * (1.0 - smoothstep(0.92, 1.0, r));
}

float LeafShape(vec2 uv, uint seed, float pixel)
{
	float spin = float(seed % 628u) * 0.01;
	vec2 p = vec2(cos(spin) * uv.x - sin(spin) * uv.y, sin(spin) * uv.x + cos(spin) * uv.y);
	vec2 q = p - vec2(0.0, -0.08);
	float r = length(q);
	float theta = atan(q.x, q.y);
	float lobe = 0.0;
	for (int i = 0; i < 5; i++)
	{
		float direction = float(i - 2) * 1.15;
		float reach = i == 2 ? 1.0 : (i == 1 || i == 3) ? 0.85 : 0.5;
		float offset = abs(mod(theta - direction + 3.14159265, 6.28318531) - 3.14159265);
		lobe = max(lobe, reach * pow(clamp(1.0 - offset / 0.62, 0.0, 1.0), 1.35));
	}
	float edge = 0.2 + lobe * 0.62 - 0.03 * abs(sin(theta * 20.0)) * (0.4 + lobe);
	float blade = 1.0 - smoothstep(-pixel, pixel, r - edge);
	float stem = (1.0 - smoothstep(0.0, pixel * 1.5, abs(p.x) - 0.025)) * step(p.y, -0.08) * step(-0.62, p.y);
	return max(blade, stem);
}

float PeriodicNoise(vec2 p, float period)
{
	vec2 cell = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	uint x0 = uint(mod(cell.x, period));
	uint x1 = uint(mod(cell.x + 1.0, period));
	uint y0 = uint(int(cell.y) + 4096);
	uint y1 = y0 + 1u;
	float a = float(Hash(x0 * 1973u + y0 * 9277u) & 0xFFFFu) / 65535.0;
	float b = float(Hash(x1 * 1973u + y0 * 9277u) & 0xFFFFu) / 65535.0;
	float c = float(Hash(x0 * 1973u + y1 * 9277u) & 0xFFFFu) / 65535.0;
	float d = float(Hash(x1 * 1973u + y1 * 9277u) & 0xFFFFu) / 65535.0;
	return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

vec2 FlameWallField(vec2 uv, uint seed, vec4 params, float time)
{
	const float Period = 24.0;
	float x = params.x + uv.x * params.z;
	float y = uv.y * 0.5 + 0.5;
	float t = time * 2.4;
	float salt = float(seed & 63u) * 3.7;
	float wx = PeriodicNoise(vec2(x, y * 1.6 - t + salt), Period) - 0.5;
	float wy = PeriodicNoise(vec2(x + 7.0, y * 1.6 - t * 1.3 + salt), Period) - 0.5;
	vec2 w = vec2(x + wx * 0.6, y + wy * 0.25);
	float r1 = 1.0 - abs(PeriodicNoise(vec2(w.x * 2.0, w.y * 2.2 - t + salt), Period * 2.0) * 2.0 - 1.0);
	float r2 = 1.0 - abs(PeriodicNoise(vec2(w.x * 4.0, w.y * 3.5 - t * 1.4 + salt + 11.0), Period * 4.0) * 2.0 - 1.0);
	float filaments = pow(r1, 3.0) * 0.75 + pow(r2, 5.0) * 0.45;
	float cloud = 0.6 * PeriodicNoise(vec2(w.x * 2.0, w.y * 1.8 - t + salt + 5.0), Period * 2.0) + 0.4 * PeriodicNoise(vec2(w.x * 4.0, w.y * 3.6 - t * 1.5 + salt + 23.0), Period * 4.0);
	float swell = PeriodicNoise(vec2(x * 0.5, salt - t * 0.15), Period * 0.5);
	float reach = params.y * (0.45 + 0.75 * cloud) * (0.55 + 0.75 * swell);
	float body = (1.0 - smoothstep(reach * 0.35, reach, y)) * smoothstep(0.0, 0.06, y);
	float alpha = clamp(body * (0.35 + 0.8 * cloud) + filaments * body * 1.1, 0.0, 1.0);
	float heat = (body * (0.55 + 0.5 * cloud) + filaments * body * 0.7) * mix(1.15, 0.5, clamp(y / max(params.y, 0.05), 0.0, 1.0)) * params.w;
	float side = cos(uv.x * 1.5707963);
	float window = side * side * (1.0 - smoothstep(0.9, 1.0, uv.y));
	return vec2(alpha, heat) * window;
}

vec2 FireField(uint shape, vec2 uv, uint seed, vec4 params, float time)
{
	if (shape == ShapeFlameWall)
		return FlameWallField(uv, seed, params, time);
	bool puff = shape == ShapeFire;
	float age = puff ? params.x : 0.0;
	float wild = puff ? 1.0 : params.x;
	float speed = puff ? 1.4 : params.y;
	vec2 p = vec2(uv.y, uv.x);
	vec2 offset = vec2(float(seed & 255u), float((seed >> 8) & 255u)) * 0.731;
	float comet = puff ? 0.0 : clamp(params.z, 0.0, 1.0);
	float body;
	float rise;
	float head = 0.0;
	if (puff)
	{
		vec2 q = vec2(p.x * (1.3 + 0.9 * (p.y + 1.0)), p.y * 0.85 + 0.15);
		body = exp(-3.2 * dot(q, q));
		rise = clamp(p.y * 0.5 + 0.5, 0.0, 1.0);
	}
	else
	{
		float tail = p.y + mix(0.45, 0.6, comet);
		vec2 q = vec2(p.x * mix(1.5, 1.7, comet) * (1.0 + mix(1.2, 0.7, comet) * clamp(tail, 0.0, 2.0)), tail * (tail > 0.0 ? mix(0.8, 0.6, comet) : mix(1.9, 2.4, comet)));
		body = exp(-2.4 * dot(q, q));
		rise = clamp(tail / mix(1.2, 1.5, comet), 0.0, 1.0);
		vec2 c = vec2(p.x * 3.4, tail * 4.2);
		head = comet * exp(-dot(c, c));
		float round = clamp(params.w, 0.0, 1.0);
		vec2 b = vec2(p.x, p.y > 0.0 ? p.y * 0.72 : p.y);
		body = mix(body, exp(-3.4 * dot(b, b)), round);
		rise = mix(rise, clamp(p.y * 0.6 + 0.4, 0.0, 1.0), round);
		head = max(head, round * 0.4 * exp(-8.0 * dot(p, p)));
	}
	float t = time * speed;
	vec2 warp = vec2(ValueNoise(p * 1.8 + vec2(0.0, -t) + offset), ValueNoise(p * 1.8 + vec2(5.2, -t * 1.3) + offset)) - 0.5;
	vec2 w = p + warp * (0.45 + 0.3 * wild) * (1.0 - 0.7 * comet);
	vec2 grain = mix(vec2(2.2, 0.9), vec2(4.2, 0.55), comet);
	float r1 = 1.0 - abs(ValueNoise(vec2(w.x * grain.x, w.y * grain.y - t) + offset * 1.3) * 2.0 - 1.0);
	float r2 = 1.0 - abs(ValueNoise(vec2(w.x * grain.x * 1.8, w.y * grain.y * 1.6 - t * 1.4) + offset * 2.1 + 11.0) * 2.0 - 1.0);
	float filaments = pow(r1, 3.0) * 0.75 + pow(r2, 5.0) * 0.45;
	float cloud = Fbm(w * 2.0 + vec2(0.0, -t) + offset);
	float fade = puff ? 1.0 - smoothstep(0.5, 1.0, age) : 1.0;
	float alpha = clamp(pow(body, 0.7) * (0.2 + 0.9 * cloud * cloud) + filaments * body * 1.2 + head, 0.0, 1.0) * fade;
	float heat = (body * (0.55 + 0.55 * cloud) + filaments * body * 0.7) * mix(1.1, 0.55, rise) * (puff ? mix(1.1, 0.5, age) : 1.0) + head * 0.55;
	float window = (1.0 - smoothstep(0.82, 1.0, abs(uv.x))) * (1.0 - smoothstep(0.82, 1.0, abs(uv.y)));
	return vec2(alpha, heat) * window;
}

float ShockFrontShape(vec2 uv, uint seed)
{
	float r = length(uv);
	if (r > 1.0)
		return 0.0;
	float turn = atan(uv.y, uv.x) / Tau + 0.5;
	float salt = float(seed & 1023u);
	float lobes = PeriodicNoise(vec2(turn * 7.0 + salt, salt * 0.13), 7.0);
	float fine = PeriodicNoise(vec2(turn * 23.0 + salt * 0.7, 5.0 + salt * 0.29), 23.0);
	float gaps = PeriodicNoise(vec2(turn * 11.0 + salt * 1.3, 9.0 + salt * 0.41), 11.0);
	float front = 0.8 + 0.08 * (lobes - 0.5) + 0.035 * (fine - 0.5);
	float width = 0.035 + 0.06 * lobes;
	float d = r - front;
	float crest = exp(-d * d / (width * width * (d > 0.0 ? 0.35 : 2.5)));
	float streak = PeriodicNoise(vec2(turn * 70.0 + salt, r * 1.6 + salt * 0.17), 70.0);
	float wake = smoothstep(front - 0.4, front, r) * step(r, front) * pow(streak, 4.0) * 0.8;
	float arcs = mix(0.25, 1.0, smoothstep(0.3, 0.65, gaps));
	return clamp((crest * (0.75 + 0.5 * fine) + wake) * arcs, 0.0, 1.0) * (1.0 - smoothstep(0.93, 1.0, r));
}

float ParticleShape(uint shape, vec2 uv, uint seed, vec4 params, float pixel, float time)
{
	if (shape == ShapeFire || shape == ShapeFlameSheet || shape == ShapeFlameWall)
		return FireField(shape, uv, seed, params, time).y;
	float r2 = dot(uv, uv);
	float edge = 1.0 - smoothstep(0.75, 1.0, sqrt(r2));
	if (shape == ShapeSpark)
		return exp(-3.0 * uv.x * uv.x - 9.0 * uv.y * uv.y) * edge;
	if (shape == ShapeSmoke)
	{
		vec2 offset = vec2(float(seed & 255u), float((seed >> 8) & 255u)) * 0.37;
		float noise = ValueNoise(uv * 2.2 + offset) * 0.65 + ValueNoise(uv * 4.7 + offset * 1.7) * 0.35;
		return pow(clamp(1.0 - r2, 0.0, 1.0), 1.5) * smoothstep(0.15, 0.75, noise);
	}
	if (shape == ShapeRing)
	{
		if (params.x > 0.0)
			return RingGlow(sqrt(r2), params.y, max(params.x, pixel * 0.6), pixel);
		return ShockFrontShape(uv, seed);
	}
	if (shape == ShapeStar)
	{
		float core = exp(-9.0 * r2);
		float flare = exp(-40.0 * uv.x * uv.x - 2.5 * uv.y * uv.y) + exp(-40.0 * uv.y * uv.y - 2.5 * uv.x * uv.x);
		return min((core + 0.55 * flare) * edge, 1.0);
	}
	if (shape == ShapeShard)
	{
		vec2 p = params.x > 0.5 ? uv.yx : uv;
		return 1.0 - smoothstep(0.8, 1.0, abs(p.x) * 2.2 + abs(p.y));
	}
	if (shape == ShapeDebris)
		return 1.0 - smoothstep(0.65, 0.85, max(abs(uv.x), abs(uv.y)));
	if (shape == ShapeFlame)
	{
		vec2 p = vec2(uv.x * (1.3 + 0.9 * (uv.y + 1.0)), uv.y * 0.85 + 0.15);
		return exp(-3.2 * dot(p, p)) * edge;
	}
	if (shape == ShapeOrb)
		return OrbShape(uv, seed, time);
	if (shape == ShapeLightning)
		return LightningShape(uv, seed, pixel);
	if (shape == ShapeRune)
		return RuneCircle(uv, pixel, max(params.w, 0.05), params.x, params.y, 0.0, params.z, seed, time);
	if (shape == ShapeSlash)
		return SlashShape(uv, params, pixel);
	if (shape == ShapeCrescent)
		return CrescentShape(uv, params, seed, pixel);
	if (shape == ShapeSnowflake)
		return SnowflakeShape(uv, pixel);
	if (shape == ShapeBeam)
		return BeamShape(uv);
	if (shape == ShapeInferno)
		return InfernoShape(uv, seed, params, time);
	if (shape == ShapeHex)
		return HexShape(uv, seed, params, pixel);
	if (shape == ShapeLeaf)
		return LeafShape(uv, seed, pixel);
	if (shape == ShapeBubble)
		return BubbleShape(uv, seed, params, pixel, time);
	if (shape == ShapePearl)
		return PearlShape(uv, seed, time);
	return exp(-4.0 * r2) * edge;
}

const uint DecalHorizon = 30u;

vec2 HorizonShape(vec2 uv, float extent, float pixel, float edge, float power, uint seed, float time)
{
	vec2 p = uv * extent;
	float radius = extent * edge;
	float r = length(p);
	float n = r / radius;
	if (n > 1.2 || power <= 0.0)
		return vec2(0.0);
	vec2 offset = vec2(float(seed & 255u), float((seed >> 8) & 255u)) * 0.41;
	vec2 heading = p / max(r, 1e-4);
	float rim = 1.0 + 0.1 * (ValueNoise(heading * 2.3 + offset + vec2(0.05 * time, 0.0)) - 0.5) + 0.06 * (ValueNoise(heading * 5.1 - offset - vec2(0.0, 0.07 * time)) - 0.5);
	float inside = 1.0 - smoothstep(rim - 0.24, rim + 0.03, n);
	if (inside <= 0.0)
		return vec2(0.0);
	const float Period = 6.0;
	float lanes = 0.0;
	for (int k = 0; k < 2; k++)
	{
		float phase = fract(time / Period + 0.5 * float(k));
		float weight = 1.0 - abs(2.0 * phase - 1.0);
		vec2 q = Rotate(p, -0.6 * phase * Period * n) / radius;
		lanes += weight * smoothstep(0.5, 0.8, Fbm(q * 3.4 + offset + float(k) * 7.3));
	}
	float veil = smoothstep(rim - 0.4, rim - 0.06, n) * inside * smoothstep(0.35, 0.75, ValueNoise(heading * 7.0 + offset + vec2(0.0, 0.12 * time)));
	const float Cell = 0.7;
	vec2 cell = floor(p / Cell);
	vec2 local = (fract(p / Cell) - 0.5) * Cell;
	uint h = Hash(uint(int(cell.x) + 4096) * 7919u + uint(int(cell.y) + 4096) * 104729u + seed);
	vec2 spot = (vec2(float(h & 255u), float((h >> 8) & 255u)) / 255.0 - 0.5) * (0.7 * Cell);
	float d = length(local - spot);
	float twinkle = 0.5 + 0.5 * sin(time * (0.3 + 0.5 * HashUnit(h)) + float(h >> 20));
	float glint = exp(-d * d / (0.0012 + 2.0 * pixel * pixel)) * twinkle * step(0.6, HashUnit(h ^ 0x9E37u)) * smoothstep(0.15, 0.5, n);
	float depth = 1.0 - min(n, 1.0);
	float stir = smoothstep(0.02, 0.2, n) * (0.2 + 0.8 * depth * depth);
	float coverage = power * inside * (0.08 + 0.2 * depth * depth);
	float glow = power * inside * (0.03 + 0.55 * lanes * stir + 0.14 * veil + 0.9 * glint);
	return vec2(coverage, glow);
}
