#version 450
#extension GL_EXT_nonuniform_qualifier : require
#include "UiCommon.glsl"

layout(set = 0, binding = 1) uniform sampler2D Textures[8];
layout(set = 0, binding = 2) uniform sampler2D BackdropLight;

const uint TierNone = 0u;
const uint TierCommon = 1u;
const uint TierRare = 2u;
const uint TierLegendary = 3u;
const uint TierApex = 4u;
const uint TierForbidden = 5u;

vec4 UnpackArtColor(uint packed)
{
	return vec4(float(packed & 255u), float((packed >> 8) & 255u), float((packed >> 16) & 255u), float(packed >> 24)) / 255.0;
}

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
	return mix(mix(Hash(i), Hash(i + vec2(1.0, 0.0)), f.x), mix(Hash(i + vec2(0.0, 1.0)), Hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

float Fbm(vec2 p)
{
	return (0.5 * Noise(p) + 0.25 * Noise(p * 2.03 + 5.3) + 0.125 * Noise(p * 4.01 + 9.1)) / 0.875;
}

vec3 Prism(float t)
{
	return clamp(0.6 + 0.42 * cos(TwoPi * (t + vec3(0.0, 0.34, 0.67))), 0.0, 1.0);
}

vec3 Fire(float heat)
{
	return mix(mix(vec3(0.85, 0.32, 0.05), vec3(1.0, 0.72, 0.22), smoothstep(0.0, 0.55, heat)), vec3(1.0, 0.96, 0.8), smoothstep(0.55, 1.0, heat));
}

vec3 DefaultAccent(uint tier)
{
	if (tier == TierRare)
		return vec3(0.71, 0.55, 1.0);
	if (tier == TierLegendary)
		return vec3(1.0, 0.8, 0.36);
	if (tier == TierApex)
		return vec3(1.0, 0.48, 0.79);
	if (tier == TierForbidden)
		return vec3(0.42, 0.97, 1.0);
	return vec3(0.5, 0.84, 1.0);
}

float MaskDistance(vec2 local, float extent, uint mask, float chamfer)
{
	if (mask == 1u)
		return length(local) - extent;
	vec2 q = abs(local);
	return max(max(q.x, q.y) - extent, (q.x + q.y - 2.0 * extent + chamfer) * 0.70710678);
}

float Sparkle(vec2 d, float size)
{
	vec2 a = abs(d) / size;
	return max(exp(-a.x * 14.0) * exp(-a.y * 1.6), exp(-a.y * 14.0) * exp(-a.x * 1.6)) + exp(-dot(a, a) * 6.0);
}

void main()
{
	Primitive primitive = primitives[inIndex];
	uint tier = primitive.Info.z;
	uint slot = primitive.Info.y;
	float margin = primitive.Shape.z;
	float extent = primitive.Rect.z - margin;
	float pixel = 1.0 / pc.Scale;
	float seed = primitive.Params.w;
	float time = pc.Time + seed * 37.0;
	float hover = primitive.Params.z;
	vec2 mouse = vec2(uintBitsToFloat(primitive.Colors.z), uintBitsToFloat(primitive.Colors.w));
	vec4 tint = UnpackArtColor(primitive.Colors.x);
	vec4 accentPacked = UnpackArtColor(primitive.Colors.y);
	vec3 accent = accentPacked.a > 0.0 ? accentPacked.rgb : DefaultAccent(tier);

	vec2 p = inLocal / extent;
	float detail = smoothstep(34.0, 96.0, extent * 2.0 * pc.Scale);
	float d = MaskDistance(inLocal, extent, uint(primitive.Shape.x + 0.5), primitive.Shape.y);
	float inside = Coverage(d, pixel);

	vec2 t = p * 0.5 + 0.5;
	vec2 uvMin = primitive.Uv.xy;
	vec2 uvSpan = primitive.Uv.zw - primitive.Uv.xy;
	vec2 gx = dFdx(t) * uvSpan;
	vec2 gy = dFdy(t) * uvSpan;
	vec2 baseUv = uvMin + clamp(t, 0.0, 1.0) * uvSpan;
	vec4 probe = textureGrad(Textures[nonuniformEXT(slot)], baseUv, gx, gy);
	float glow0 = smoothstep(0.45, 0.95, max(probe.r, max(probe.g, probe.b)));

	float tick = 0.0;
	float phase = 0.0;
	vec2 warp = vec2(0.0);
	if (tier == TierRare)
	{
		vec2 flow = vec2(Noise(t * 6.0 + vec2(time * 0.35, 0.0)), Noise(t * 6.0 + vec2(17.0, -time * 0.35))) - 0.5;
		warp += flow * 0.014 * glow0 * detail;
	}
	else if (tier == TierLegendary)
	{
		float rise = time * 0.8;
		warp.x += (Fbm(vec2(t.x * 5.0, t.y * 3.5 + rise)) - 0.5) * 0.022 * detail * (0.35 + 0.65 * glow0) * (1.15 - t.y);
		warp.y += (Fbm(vec2(t.x * 4.0 + 7.0, t.y * 3.0 + rise)) - 0.5) * 0.01 * detail;
	}
	else if (tier == TierApex)
	{
		float lift = max(probe.r, max(probe.g, probe.b)) - 0.35;
		warp -= mouse * lift * 0.035 * detail;
		warp += (t - 0.5) * 0.012 * sin(time * 0.9) * detail;
	}
	else if (tier == TierForbidden)
	{
		phase = fract(time / 2.8);
		tick = exp(-phase * 10.0);
		float front = phase * 1.7;
		float r = length(p);
		float wave = sin((r - front) * 20.0) * exp(-abs(r - front) * 7.0) * (1.0 - phase);
		warp += (r > 1e-3 ? p / r : vec2(0.0)) * wave * 0.01 * detail;
	}

	vec2 uv = uvMin + clamp(t + warp, 0.003, 0.997) * uvSpan;
	vec4 color = textureGrad(Textures[nonuniformEXT(slot)], uv, gx, gy);
	if (tier == TierForbidden && detail > 0.0)
	{
		vec2 split = (length(p) > 1e-3 ? normalize(p) : vec2(1.0, 0.0)) * (0.004 + 0.016 * tick) * detail * uvSpan;
		color.r = textureGrad(Textures[nonuniformEXT(slot)], uv + split, gx, gy).r;
		color.b = textureGrad(Textures[nonuniformEXT(slot)], uv - split, gx, gy).b;
	}

	float gray = dot(color.rgb, vec3(0.3, 0.59, 0.11));
	color.rgb = mix(vec3(gray), color.rgb, primitive.Params.x) * primitive.Params.y;
	float bright = max(color.r, max(color.g, color.b));
	float glow = smoothstep(0.42, 0.92, bright);
	float subject = smoothstep(0.12, 0.45, bright);

	if (tier != TierNone)
	{
		float amp = tier == TierCommon ? 0.12 : tier == TierRare ? 0.18 : tier == TierLegendary ? 0.26 : 0.2;
		float speed = tier == TierLegendary ? 2.1 : 1.5;
		color.rgb += color.rgb * glow * amp * (0.5 + 0.5 * sin(time * speed));

		float period = tier == TierCommon ? 7.0 : tier == TierRare ? 5.5 : tier == TierLegendary ? 4.2 : tier == TierApex ? 3.6 : 6.0;
		float along = (p.x - p.y) * 0.5;
		float sweep = fract(time / period) * 4.0 - 2.0;
		float band = exp(-pow((along - sweep) * 5.0, 2.0));
		float hoverBand = exp(-pow((along - (hover * 3.2 - 1.6)) * 4.0, 2.0)) * smoothstep(0.0, 0.15, hover) * (1.0 - smoothstep(0.85, 1.0, hover));
		vec3 sheen = tier == TierApex ? Prism(along * 0.6 + time * 0.1) : mix(vec3(1.0), accent, 0.35);
		color.rgb += sheen * (band * 0.32 + hoverBand * 0.4) * (0.25 + 0.75 * subject);
	}

	if (tier == TierRare && detail > 0.0)
	{
		vec2 grid = t * 5.0;
		vec2 cell = floor(grid);
		float twinkle = 0.0;
		for (int y = -1; y <= 1; y++)
			for (int x = -1; x <= 1; x++)
			{
				vec2 c = cell + vec2(x, y);
				vec2 at = c + vec2(Hash(c + 3.1), Hash(c + 7.7));
				float pulse = pow(max(sin(time * (0.9 + Hash(c) * 0.8) + Hash(c + 1.9) * TwoPi), 0.0), 14.0);
				twinkle += Sparkle(grid - at, 0.55) * pulse;
			}
		color.rgb += mix(vec3(1.0), accent, 0.4) * twinkle * 0.55 * detail;
	}
	else if (tier == TierLegendary)
	{
		color.rgb = mix(color.rgb, color.rgb * vec3(1.08, 0.98, 0.84) + vec3(0.05, 0.03, 0.0) * glow, 0.5);
	}
	else if (tier == TierApex)
	{
		float hue = fract(bright * 0.9 + dot(p, vec2(0.35, 0.25)) + dot(mouse, vec2(0.3, 0.2)) + time * 0.04);
		vec3 foil = Prism(hue);
		color.rgb = mix(color.rgb, color.rgb * (0.55 + foil * 0.95), 0.5 * smoothstep(0.12, 0.6, bright));
		float glare = exp(-pow(dot(p - mouse * 0.6, vec2(0.70710678)) * 2.6, 2.0));
		color.rgb += foil * glare * 0.22 * subject;
		vec2 fleck = floor(t * 56.0);
		float glitter = step(0.982, Hash(fleck + floor(time * 5.0 + Hash(fleck) * 5.0)));
		color.rgb += vec3(1.0) * glitter * subject * 0.6 * detail;
	}
	else if (tier == TierForbidden)
	{
		float vein = pow(1.0 - abs(Fbm(p * 4.5 + seed * 11.0) * 2.0 - 1.0), 7.0);
		float reachR = length(p) * (primitive.Shape.x > 0.5 ? 1.0 : 0.88) + (Fbm(p * 2.2 + seed * 5.0) - 0.5) * 0.4;
		float creep = 0.74 + 0.06 * sin(time * 0.5) - 0.1 * tick;
		float rim = smoothstep(creep, creep + 0.32, reachR);
		float frost = rim * (0.2 + 0.8 * vein) * (1.0 - 0.6 * subject);
		color.rgb = mix(color.rgb, vec3(0.6, 0.88, 1.0), frost * 0.6);
		color.rgb += vec3(0.55, 0.88, 1.0) * vein * rim * (0.22 + 0.3 * tick) * detail;
		color.rgb = mix(color.rgb, vec3(dot(color.rgb, vec3(0.3, 0.59, 0.11))) * vec3(0.8, 1.0, 1.08), 0.18 * (1.0 - tick));
		color.rgb += accent * tick * 0.3 * (0.3 + 0.7 * subject);
	}

	if (primitive.Shape.x > 0.5)
		color.rgb *= 1.0 - 0.4 * smoothstep(-extent * 0.3, 0.0, d);

	vec4 result = vec4(color.rgb * tint.rgb, 1.0) * inside * tint.a;

	if (tier != TierNone)
	{
		float strength = tier == TierCommon ? 0.18 : tier == TierRare ? 0.28 : 0.45;
		float reach = extent * (tier >= TierLegendary ? 0.16 : 0.1);
		float halo = exp(-max(d, 0.0) / reach) * (1.0 - inside) * strength * (0.75 + 0.25 * sin(time * 1.7));
		vec3 haloColor = tier == TierApex ? Prism(atan(p.y, p.x) / TwoPi + time * 0.08) : accent;
		if (tier == TierLegendary && detail > 0.0)
		{
			float embers = 0.0;
			for (int k = 0; k < 7; k++)
			{
				float h = Hash(vec2(float(k), seed * 91.0));
				float life = fract(time * (0.22 + 0.1 * h) + Hash(vec2(float(k) + 3.0, 1.0)));
				vec2 at = vec2(mix(-1.0, 1.0, h) + 0.08 * sin(time * 2.0 + float(k)), 1.15 - life * 2.5);
				embers += exp(-dot(p - at, p - at) / 0.0014) * smoothstep(0.0, 0.15, life) * (1.0 - smoothstep(0.7, 1.0, life));
			}
			halo += embers * 0.9 * detail;
			haloColor = mix(haloColor, Fire(0.8), clamp(embers, 0.0, 1.0));
		}
		result.rgb += haloColor * halo * tint.a;
		result.a += halo * 0.35 * tint.a;
	}

	if (pc.Backdrop > 2.0)
		result += texture(BackdropLight, vec2(0.5)) * 0.0;
	outColor = Finish(primitive, result);
}
