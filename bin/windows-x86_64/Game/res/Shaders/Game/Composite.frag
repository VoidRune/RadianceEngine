#version 450

layout(set = 0, binding = 0) uniform sampler2D Scene;
layout(set = 0, binding = 1) uniform sampler2D Bloom;
layout(set = 0, binding = 2) uniform sampler3D Grading;
layout(set = 0, binding = 3) uniform sampler2D Distortion;
layout(set = 0, binding = 4) uniform sampler2D SceneDepth;
layout(set = 0, binding = 5) uniform ChronoBlock
{
	mat4 InverseViewProjection;
	vec4 Caster;
	vec4 Feet;
	vec4 Grade;
	vec4 Rift;
	vec4 Tint;
	vec4 Pull;
	vec4 Release;
	vec4 Shade;
} chrono;

layout(push_constant) uniform PushConstants
{
	float BloomStrength;
	float Exposure;
	uint Tonemapper;
	uint Flags;
	vec4 Crop;
	vec4 Danger;
	vec4 Distort;
	vec4 Lenses[4];
} pc;

layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

const uint TonemapAgX = 0u;
const uint TonemapAces = 1u;
const uint TonemapNeutral = 2u;
const uint TonemapSoftClip = 3u;
const uint FlagGrading = 1u;
const uint FlagRaw = 2u;
const uint FlagDistort = 4u;
const uint FlagChrono = 8u;
const uint FlagShade = 16u;
const vec3 DangerEdge = vec3(0.3, 0.015, 0.025);

vec3 LinearToSrgb(vec3 color)
{
	return mix(color * 12.92, 1.055 * pow(color, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), color));
}

vec3 AgX(vec3 color)
{
	const mat3 inset = mat3(
		0.842479062253094, 0.0423282422610123, 0.0423756549057051,
		0.0784335999999992, 0.878468636469772, 0.0784336,
		0.0792237451477643, 0.0791661274605434, 0.879142973793104);
	const mat3 outset = mat3(
		1.19687900512017, -0.0528968517574562, -0.0529716355144438,
		-0.0980208811401368, 1.15190312990417, -0.0980434501171241,
		-0.0990297440797205, -0.0989611768448433, 1.15107367264116);
	const float minEv = -12.47393;
	const float maxEv = 4.026069;
	vec3 x = clamp((log2(max(inset * color, vec3(1e-10))) - minEv) / (maxEv - minEv), 0.0, 1.0);
	vec3 x2 = x * x;
	vec3 x4 = x2 * x2;
	x = 15.5 * x4 * x2 - 40.14 * x4 * x + 31.96 * x4 - 6.868 * x2 * x + 0.4298 * x2 + 0.1191 * x - 0.00232;
	return clamp(outset * x, 0.0, 1.0);
}

vec3 Neutral(vec3 color)
{
	const float startCompression = 0.76;
	const float desaturation = 0.15;
	float low = min(color.r, min(color.g, color.b));
	color -= low < 0.08 ? low - 6.25 * low * low : 0.04;
	float peak = max(color.r, max(color.g, color.b));
	if (peak < startCompression)
		return color;
	const float d = 1.0 - startCompression;
	float newPeak = 1.0 - d * d / (peak + d - startCompression);
	color *= newPeak / peak;
	float g = 1.0 - 1.0 / (desaturation * (peak - newPeak) + 1.0);
	return mix(color, vec3(newPeak), g);
}

vec3 SoftClip(vec3 color)
{
	const float shoulder = 0.9;
	const float room = 1.0 - shoulder;
	return min(color, vec3(shoulder)) + room * (1.0 - exp(-max(color - shoulder, 0.0) / room));
}

vec3 Aces(vec3 color)
{
	const mat3 inputMatrix = mat3(0.59719, 0.07600, 0.02840, 0.35458, 0.90834, 0.13383, 0.04823, 0.01566, 0.83777);
	const mat3 outputMatrix = mat3(1.60475, -0.10208, -0.00327, -0.53108, 1.10813, -0.07276, -0.07367, -0.00605, 1.07602);
	color = inputMatrix * color;
	vec3 a = color * (color + 0.0245786) - 0.000090537;
	vec3 b = color * (0.983729 * color + 0.4329510) + 0.238081;
	return clamp(outputMatrix * (a / b), 0.0, 1.0);
}

float ChronoHash(vec2 p)
{
	vec3 q = fract(vec3(p.xyx) * 0.1031);
	q += dot(q, q.yzx + 33.33);
	return fract((q.x + q.y) * q.z);
}

float ChronoNoise(vec2 p)
{
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(ChronoHash(i), ChronoHash(i + vec2(1.0, 0.0)), f.x), mix(ChronoHash(i + vec2(0.0, 1.0)), ChronoHash(i + vec2(1.0, 1.0)), f.x), f.y);
}

float ChronoFbm(vec2 p)
{
	float value = 0.5 * ChronoNoise(p);
	value += 0.25 * ChronoNoise(p * 2.03 + vec2(5.2, 1.3));
	value += 0.125 * ChronoNoise(p * 4.01 + vec2(1.7, 9.2));
	return value / 0.875;
}

const vec3 ShadeVeil = vec3(0.016, 0.014, 0.05);
const vec3 ShadeStrand = vec3(0.3, 0.28, 1.0);
const vec3 ShadeMoonTint = vec3(0.7, 0.82, 1.3);
const vec3 ShadeMoonLift = vec3(0.006, 0.01, 0.03);
const float ShadeMoonDesat = 0.5;
const float ShadeMoonMids = 0.84;

vec3 ShadeMoonlight(vec3 display, float amount)
{
	float luma = dot(display, vec3(0.2126, 0.7152, 0.0722));
	float chroma = max(display.r, max(display.g, display.b)) - min(display.r, min(display.g, display.b));
	float keep = 0.6 * smoothstep(0.45, 0.8, luma) * smoothstep(0.12, 0.3, chroma);
	vec3 moon = mix(display, vec3(luma), ShadeMoonDesat);
	moon *= mix(ShadeMoonMids, 1.0, smoothstep(0.55, 0.95, luma));
	float low = 1.0 - smoothstep(0.02, 0.5, luma);
	moon = mix(moon, moon * ShadeMoonTint + ShadeMoonLift, low);
	return mix(display, moon, min(amount, 1.0) * (1.0 - keep));
}

vec3 ShadeRelease(vec3 display, float release)
{
	float luma = dot(display, vec3(0.2126, 0.7152, 0.0722));
	return clamp(mix(vec3(luma), display, 1.0 + 0.22 * release) * (1.0 + 0.05 * release), 0.0, 1.0);
}

vec2 ShadeLens(vec2 screen, float time)
{
	vec2 d = screen - 0.5;
	float r2 = dot(d, d) * 2.0;
	float swim = ChronoNoise(screen * 3.0 + vec2(time * 0.35, -time * 0.27)) - 0.5;
	return 0.5 + d * (1.0 - chrono.Shade.y * r2 * (1.0 + 0.35 * swim)) / (1.0 + chrono.Shade.x);
}

vec3 ApplyShade(vec3 display, vec2 screen, float amount, float time)
{
	display = ShadeMoonlight(display, amount);
	vec2 q = (screen - 0.5) * 2.0;
	float e = length(q * vec2(0.92, 1.0));
	float angle = atan(q.y, q.x);
	vec2 ring = vec2(cos(angle), sin(angle));
	float boundary = mix(1.6, 0.92, amount) + (ChronoFbm(ring * 1.8 + vec2(time * 0.25, -time * 0.18)) - 0.5) * 0.18;
	float dist = e - boundary;
	float veil = 0.06 + 0.64 * smoothstep(-0.18, 0.35, dist);
	display = mix(display, ShadeVeil, veil * amount);
	float strands = 0.0;
	for (int i = 0; i < 4; i++)
	{
		float fi = float(i);
		float wave = 0.05 * sin(angle * (7.0 + 3.0 * fi) + time * (1.3 + 0.4 * fi) + fi * 1.7) + 0.06 * (ChronoNoise(ring * 3.0 + vec2(time * 0.6 + fi * 3.1, fi)) - 0.5);
		float d = (dist - (0.08 + 0.08 * fi) - wave) / (0.006 + 0.004 * fi);
		strands += exp(-d * d) * smoothstep(0.4, 0.75, ChronoNoise(ring * (3.0 + fi) + vec2(-time * (0.8 + 0.3 * fi), fi * 7.3)));
	}
	return display + ShadeStrand * (strands * 0.35 * amount);
}

float ChronoCapsule(vec3 p, vec3 a, vec3 b)
{
	vec3 ab = b - a;
	float t = clamp(dot(p - a, ab) / max(dot(ab, ab), 1e-4), 0.0, 1.0);
	return length(p - (a + ab * t));
}

vec3 ApplyChrono(vec3 display, vec2 uv)
{
	const vec3 gold = vec3(1.0, 0.76, 0.38);
	const vec3 cyan = vec3(0.55, 0.92, 1.0);
	float depth = textureLod(SceneDepth, uv, 0.0).r;
	bool sky = depth >= 0.99999;
	vec4 world = chrono.InverseViewProjection * vec4(uv * 2.0 - 1.0, depth, 1.0);
	vec3 p = world.xyz / world.w;
	float time = chrono.Rift.z;

	float bubble = 0.0;
	if (!sky && chrono.Feet.w > 0.0)
	{
		float ragged = (ChronoFbm(p.xz * 1.4 + vec2(time * 0.35, -time * 0.25)) - 0.5) * 0.7 * chrono.Feet.w;
		bubble = 1.0 - smoothstep(chrono.Feet.w * 0.45, chrono.Feet.w, ChronoCapsule(p, chrono.Feet.xyz, chrono.Caster.xyz) + ragged);
	}
	float luma = dot(display, vec3(0.2126, 0.7152, 0.0722));
	float magic = 0.75 * smoothstep(0.55, 0.9, luma) * smoothstep(0.1, 0.3, max(display.r, display.b) - display.g);
	float alive = max(bubble, magic);

	float curved = mix(luma, luma * luma * (3.0 - 2.0 * luma), 0.5);
	curved = clamp((curved - 0.5) * 1.12 + 0.5, 0.0, 1.0);
	vec3 split = mix(vec3(0.8, 0.9, 1.1), vec3(1.07, 1.0, 0.9), smoothstep(0.12, 0.78, curved));
	vec3 frozen = curved * split;
	frozen = mix(frozen, display * (curved / max(luma, 1e-3)), 0.1);
	frozen += (ChronoHash(floor(gl_FragCoord.xy * 0.5)) - 0.5) * 0.025;
	display = mix(display, frozen, chrono.Grade.y * (1.0 - alive));

	float warm = chrono.Caster.w * chrono.Grade.y * bubble * (0.55 + 0.45 * (1.0 - bubble) * 4.0 * bubble);
	vec3 hue = mix(gold, cyan, 0.25 * ChronoNoise(p.xz * 2.2 + time * 0.6));
	display = mix(display, display * hue * 1.3 + hue * 0.025, clamp(warm, 0.0, 1.0) * 0.4);

	if (chrono.Grade.x > 0.0)
	{
		vec3 inverted = 1.0 - display;
		inverted = mix(inverted, vec3(dot(inverted, vec3(0.2126, 0.7152, 0.0722))) * vec3(0.8, 1.0, 1.15), 0.45) * 0.72;
		display = mix(display, inverted, chrono.Grade.x);
	}

	if (chrono.Pull.x > 0.0)
	{
		vec2 offset = (inUv - chrono.Rift.xy) * vec2(chrono.Rift.w, 1.0);
		float d = length(offset);
		float radius = chrono.Pull.x;
		float inside = 1.0 - smoothstep(radius - 0.006, radius + 0.006, d);
		vec3 negative = 1.0 - display;
		negative = pow(negative * negative * (3.0 - 2.0 * negative), vec3(1.4));
		negative = mix(negative, vec3(dot(negative, vec3(0.2126, 0.7152, 0.0722))), 0.25) * vec3(0.86, 0.8, 1.12);
		display = mix(display, negative, inside);
		vec3 rim = vec3(exp(-abs(d - radius * 1.012) / 0.0035), exp(-abs(d - radius) / 0.0035), exp(-abs(d - radius * 0.988) / 0.0035));
		display += rim * chrono.Pull.y + vec3(0.7, 0.6, 1.0) * exp(-abs(d - radius) / 0.04) * 0.12 * chrono.Pull.y;
	}

	if (chrono.Pull.z > 0.0)
	{
		float aspect = chrono.Rift.w;
		vec2 q = vec2(inUv.x * aspect, inUv.y);
		float border = min(min(q.x, aspect - q.x), min(inUv.y, 1.0 - inUv.y));
		float wander = ChronoFbm(q * 5.0 + 3.7) - 0.5;
		float reach = chrono.Pull.z * 0.32;
		float mask = 1.0 - smoothstep(reach * 0.55, reach, border + wander * 0.09);
		if (mask > 0.0)
		{
			vec2 cell = q * 7.0 + vec2(wander * 0.6, -wander * 0.4);
			vec2 base = floor(cell);
			vec2 frac = fract(cell);
			float near = 8.0;
			float second = 8.0;
			for (int y = -1; y <= 1; y++)
				for (int x = -1; x <= 1; x++)
				{
					vec2 o = vec2(float(x), float(y));
					vec2 h = vec2(ChronoHash(base + o), ChronoHash(base + o + 17.3));
					float d = length(o + h - frac);
					if (d < near)
					{
						second = near;
						near = d;
					}
					else if (d < second)
						second = d;
				}
			float gap = second - near;
			float keep = smoothstep(0.35, 0.55, ChronoFbm(q * 9.0 - 1.3));
			float line = (1.0 - smoothstep(0.0, 0.025, gap)) * keep * mask;
			float glow = (1.0 - smoothstep(0.0, 0.09, gap)) * keep * mask;
			display *= 1.0 - 0.8 * line;
			display += mix(cyan, gold, 0.6 + 0.4 * sin(time * 3.0 + q.x * 4.0)) * glow * (0.12 + 0.25 * chrono.Pull.w);
			display = mix(display, display * vec3(0.45, 0.42, 0.4), mask * 0.35);
		}
	}

	if (chrono.Grade.w > 0.0)
	{
		vec2 centered = (inUv - 0.5) * vec2(1.0, 0.7);
		float edge = smoothstep(0.38, 0.95, length(centered) * 1.6);
		display = mix(display, display * vec3(0.5, 0.42, 0.33), edge * chrono.Grade.w);
	}
	if (chrono.Tint.w > 0.0)
	{
		float r = length((inUv - chrono.Rift.xy) * vec2(chrono.Rift.w, 1.0));
		display = mix(display, vec3(0.97, 0.94, 1.0), chrono.Tint.w * (0.75 + 0.25 * exp(-r * 2.5)));
	}
	return clamp(display, 0.0, 1.0);
}

vec2 ChronoLens(vec2 screen)
{
	if (chrono.Pull.x <= 0.0)
		return screen;
	vec2 offset = (screen - chrono.Rift.xy) * vec2(chrono.Rift.w, 1.0);
	float d = length(offset);
	float band = (d - chrono.Pull.x) / 0.06;
	float bulge = exp(-band * band) * 0.028 * chrono.Pull.y;
	float inside = 1.0 - smoothstep(chrono.Pull.x - 0.02, chrono.Pull.x + 0.02, d);
	vec2 away = d > 1e-4 ? offset / d : vec2(0.0);
	return screen - away * bulge / vec2(chrono.Rift.w, 1.0) - (screen - chrono.Rift.xy) * 0.035 * inside * chrono.Pull.y;
}

void main()
{
	vec2 screen = inUv;
	if ((pc.Flags & FlagChrono) != 0u)
		screen = ChronoLens(screen);
	bool shade = (pc.Flags & FlagShade) != 0u;
	if (shade)
		screen = ShadeLens(screen, pc.Danger.w);
	vec2 uv = screen * pc.Crop.xy + pc.Crop.zw;
	vec2 bend = vec2(0.0);
	vec3 color = max(textureLod(Scene, uv, 0.0).rgb, vec3(0.0));
	if ((pc.Flags & FlagRaw) != 0u)
	{
		outColor = vec4(clamp(color, 0.0, 1.0), 1.0);
		return;
	}
	vec3 glow;
	if ((pc.Flags & FlagDistort) != 0u)
	{
		vec2 size = vec2(textureSize(Scene, 0));
		vec2 offset = textureLod(Distortion, uv, 0.0).rg;
		bend = offset;
		float split = pc.Distort.z * smoothstep(3.0, 16.0, length(offset * size));
		if (split > 0.0)
		{
			vec2 red = uv + offset * (1.0 + split);
			vec2 green = uv + offset;
			vec2 blue = uv + offset * (1.0 - split);
			color = max(vec3(textureLod(Scene, red, 0.0).r, textureLod(Scene, green, 0.0).g, textureLod(Scene, blue, 0.0).b), vec3(0.0));
			glow = vec3(textureLod(Bloom, red, 0.0).r, textureLod(Bloom, green, 0.0).g, textureLod(Bloom, blue, 0.0).b);
		}
		else
		{
			color = max(textureLod(Scene, uv + offset, 0.0).rgb, vec3(0.0));
			glow = textureLod(Bloom, uv + offset, 0.0).rgb;
		}
		color += glow * pc.BloomStrength;
		uint lenses = uint(pc.Distort.w);
		if (lenses > 0u)
		{
			float near = pc.Distort.x;
			float far = pc.Distort.y;
			float depth = near * far / (far - textureLod(SceneDepth, uv, 0.0).r * (far - near));
			for (uint i = 0u; i < lenses; i++)
			{
				vec4 disk = pc.Lenses[2u * i];
				vec4 ring = pc.Lenses[2u * i + 1u];
				float behind = smoothstep(-0.15, 0.05, depth - ring.w);
				float r = length((uv - disk.xy) * size);
				float band = (r - disk.w) / max(0.07 * disk.w, 1.5);
				color += ring.rgb * (exp(-band * band) * behind);
				color *= 1.0 - (1.0 - smoothstep(disk.z - 1.0, disk.z + 1.0, r)) * behind;
			}
		}
	}
	else
		color += textureLod(Bloom, uv, 0.0).rgb * pc.BloomStrength;
	if ((pc.Flags & FlagChrono) != 0u && chrono.Release.x > 0.0)
	{
		vec2 stride = (uv - (chrono.Rift.xy * pc.Crop.xy + pc.Crop.zw)) * (0.014 * chrono.Release.x);
		vec3 smear = vec3(0.0);
		for (int i = 1; i <= 7; i++)
			smear += max(textureLod(Scene, uv - stride * float(i), 0.0).rgb, vec3(0.0));
		color = mix(color, (color + smear) / 8.0, min(chrono.Release.x * 1.5, 1.0));
	}
	if ((pc.Flags & FlagChrono) != 0u && chrono.Grade.z > 0.0)
	{
		vec2 away = (uv - (chrono.Rift.xy * pc.Crop.xy + pc.Crop.zw)) * chrono.Grade.z;
		color.r = max(textureLod(Scene, uv + away, 0.0).r, 0.0) + textureLod(Bloom, uv + away, 0.0).r * pc.BloomStrength;
		color.b = max(textureLod(Scene, uv - away, 0.0).b, 0.0) + textureLod(Bloom, uv - away, 0.0).b * pc.BloomStrength;
	}
	if (shade && chrono.Shade.w > 0.0)
	{
		vec2 d = inUv - 0.5;
		vec2 away = d * (dot(d, d) * 2.0 * chrono.Shade.w) * pc.Crop.xy;
		color.r = max(textureLod(Scene, uv + bend + away, 0.0).r, 0.0) + textureLod(Bloom, uv + bend + away, 0.0).r * pc.BloomStrength;
		color.b = max(textureLod(Scene, uv + bend - away, 0.0).b, 0.0) + textureLod(Bloom, uv + bend - away, 0.0).b * pc.BloomStrength;
	}
	color *= pc.Exposure;
	vec3 display;
	uint tonemapper = pc.Tonemapper & 0xFFFFu;
	if (tonemapper == TonemapAgX)
		display = AgX(color);
	else if (tonemapper == TonemapAces)
		display = LinearToSrgb(Aces(color));
	else if (tonemapper == TonemapNeutral)
		display = LinearToSrgb(Neutral(color));
	else if (tonemapper == TonemapSoftClip)
		display = pow(SoftClip(color), vec3(1.0 / 2.2));
	else
		display = LinearToSrgb(clamp(color, 0.0, 1.0));
	if ((pc.Flags & FlagGrading) != 0u)
	{
		float size = float(textureSize(Grading, 0).x);
		display = textureLod(Grading, display * ((size - 1.0) / size) + 0.5 / size, 0.0).rgb;
	}
	if ((pc.Flags & FlagChrono) != 0u)
		display = ApplyChrono(display, uv);
	if (pc.Danger.x > 0.0 || pc.Danger.y > 0.0)
	{
		display = mix(display, vec3(dot(display, vec3(0.2126, 0.7152, 0.0722))), pc.Danger.y);
		float edge = smoothstep(0.3, 1.0, length(inUv - 0.5) * 1.41421);
		display = mix(display, DangerEdge, edge * max(pc.Danger.x, 0.0));
	}
	if (pc.Danger.x < 0.0)
	{
		float dark = smoothstep(0.1, 0.32, length((inUv - 0.5) * vec2(1.78, 1.0)));
		display *= 1.0 - dark * 0.94 * -pc.Danger.x;
	}
	if (pc.Danger.z > 0.0)
		display = ApplyShade(display, inUv, pc.Danger.z, pc.Danger.w);
	if (shade && chrono.Shade.z > 0.0)
		display = ShadeRelease(display, chrono.Shade.z);
	float brightness = float(pc.Tonemapper >> 16u) / 1000.0;
	if (brightness > 0.0 && brightness != 1.0)
		display = pow(clamp(display, 0.0, 1.0), vec3(1.0 / brightness));
	outColor = vec4(display, 1.0);
}
