#version 450
#include "Void.glsl"

layout(std430, set = 0, binding = 0) readonly buffer QuadBuffer { VoidQuad Quads[]; };
layout(set = 0, binding = 1) uniform sampler2D SceneDepth;

layout(location = 0) in vec2 inUv;
layout(location = 1) flat in uint inIndex;
layout(location = 2) in vec3 inWorld;
layout(location = 3) flat in float inCenterDepth;
layout(location = 4) flat in vec3 inRight;
layout(location = 5) flat in vec3 inUp;

layout(location = 0) out vec4 outScene;
layout(location = 1) out vec4 outEmission;

float Ridge(float n, float sharpness)
{
	return pow(1.0 - abs(2.0 * n - 1.0), sharpness);
}

vec4 Singularity(VoidQuad quad, vec2 uv, float pixelUv)
{
	float radius = quad.A.x;
	float extent = quad.CenterSize.w / radius;
	vec2 p = uv * extent;
	float px = max(pixelUv * extent, 1e-4);
	float r = length(p);
	float open = quad.A.y;
	float seam = quad.A.z;
	float pupil = quad.A.w;
	float pull = quad.B.x;
	float flash = quad.B.y;
	float glow = quad.B.z;
	float point = quad.B.w;
	float tilt = quad.C.z;
	float time = pc.Eye.w;
	float seed = float(quad.Info.z % 113u);
	float angle = atan(p.y, p.x);

	float core = 1.0 - smoothstep(1.0 - px, 1.0 + px, r);
	vec3 inside = vec3(0.0);
	if (core > 0.0)
	{
		float twist = angle + 1.7 / (r + 0.35) - time * 1.4;
		inside = vec3(0.022, 0.004, 0.05) * VoidFbm(vec2(cos(twist), sin(twist)) * (1.4 + 2.2 * r) + seed) * smoothstep(0.15, 1.0, r);
		inside += vec3(0.05, 0.01, 0.13) * pow(smoothstep(0.8, 1.0, r), 3.0) * (0.5 + 0.5 * glow);

		float c = cos(tilt);
		float s = sin(tilt);
		vec2 e = mat2(c, s, -s, c) * p / 0.66;
		float pxe = px / 0.66;
		float ax = abs(e.x);
		float shape = mix(pow(max(1.0 - pow(ax, 1.7), 0.0), 0.72), max(1.0 - ax, 0.0), 0.28);
		float seamY = 0.05 * (1.0 - e.x * e.x) - 0.025 * e.x;
		float upper = seamY + 0.52 * open * shape * (1.0 + 0.14 * e.x);
		float lower = seamY - 0.4 * open * shape * (1.0 - 0.12 * e.x);
		float dUp = upper - e.y;
		float dLo = e.y - lower;
		float d = min(dUp, dLo);
		float aperture = smoothstep(-pxe, pxe, d) * (1.0 - smoothstep(1.0 - pxe, 1.0, ax)) * step(0.002, open);
		float embed = 1.0 - smoothstep(0.8, 0.95, r);

		if (aperture * embed > 0.001)
		{
			vec2 wander = 0.035 * vec2(sin(time * 1.7 + seed), cos(time * 1.3 + 2.0 * seed));
			vec2 center = quad.C.xy * vec2(0.3, 0.1) + wander * (1.0 - pull);
			float iris = 0.4 * (1.0 - 0.24 * pull);
			vec2 ip = e - center;
			float rho = length(ip);
			float phi = atan(ip.y, ip.x);
			float cells = phi / VoidTau;

			vec3 sclera = vec3(0.52, 0.47, 0.9);
			float lidShade = smoothstep(0.0, 0.17, d);
			sclera *= (0.25 + 0.75 * lidShade) * (0.35 + 0.65 * (1.0 - ax * ax));
			float wobble = VoidLoopNoise(vec2(cells * 6.0, rho * 3.0 + seed), 6.0) * 2.0;
			float vein = Ridge(VoidLoopNoise(vec2(cells * 14.0 + wobble, rho * 2.6 - seed), 14.0), 9.0);
			float twig = Ridge(VoidLoopNoise(vec2(cells * 31.0 + wobble * 1.7, rho * 6.5 + 3.0), 31.0), 13.0);
			float veins = (vein + 0.6 * twig) * smoothstep(iris, iris + 0.32, rho) * smoothstep(0.02, 0.12, d);
			float crack = Ridge(VoidNoise(e * 8.5 + 4.0 + seed), 24.0) * smoothstep(0.35, 0.85, ax);
			sclera = mix(sclera, vec3(0.09, 0.0, 0.17), clamp(veins + crack * 0.7, 0.0, 0.85));

			float t = clamp(rho / iris, 0.0, 1.0);
			float fibers = VoidLoopNoise(vec2(cells * 56.0, rho * 10.0 - time * (1.5 + 6.0 * pull)), 56.0);
			float bundles = VoidLoopNoise(vec2(cells * 23.0, rho * 4.0 + 2.0 + seed), 23.0);
			float crypts = smoothstep(0.58, 0.82, VoidLoopNoise(vec2(cells * 11.0, rho * 7.0 + 9.0), 11.0));
			vec3 irisColor = mix(vec3(0.9, 0.68, 1.7), vec3(0.34, 0.06, 1.1), smoothstep(0.12, 0.72, t));
			irisColor *= (0.55 + 0.8 * fibers * (0.55 + 0.45 * bundles)) * (1.0 - 0.45 * crypts);
			irisColor += vec3(0.9, 0.55, 1.5) * 0.6 * exp(-pow((t - 0.5 - 0.08 * (bundles - 0.5)) / 0.06, 2.0));
			irisColor = mix(irisColor, vec3(0.05, 0.0, 0.13), smoothstep(0.8, 1.0, t));
			irisColor *= 1.0 + 1.6 * flash + 0.9 * pull;
			float irisMask = 1.0 - smoothstep(iris - pxe, iris + pxe, rho);
			float corona = exp(-pow((rho - iris * 1.06) / (0.018 + pxe), 2.0)) * (0.5 + 0.5 * fibers);

			float halfHeight = iris * 0.94;
			float yy = clamp(ip.y / halfHeight, -1.0, 1.0);
			float halfWidth = iris * mix(0.05, 0.34, pupil) * pow(max(1.0 - yy * yy, 0.0), 0.62);
			float slit = abs(ip.x) - halfWidth;
			float tall = 1.0 - smoothstep(halfHeight - pxe, halfHeight + pxe, abs(ip.y));
			float slitMask = (1.0 - smoothstep(-pxe, pxe, slit)) * tall;
			float slitRim = exp(-pow(slit / (0.03 * iris + pxe), 2.0)) * tall;

			vec2 glint = e - (vec2(-0.13, 0.13) + center * 0.6);
			float spec = exp(-dot(glint, glint) / 0.0018) + 0.35 * exp(-dot(glint + vec2(-0.22, 0.2), glint + vec2(-0.22, 0.2)) / 0.0006);

			vec3 eye = sclera * (1.0 + 0.9 * flash);
			eye = mix(eye, irisColor, irisMask);
			eye += vec3(0.7, 0.45, 1.3) * corona * (1.0 - irisMask) * 0.8;
			eye *= 1.0 - slitMask * irisMask;
			eye += vec3(1.1, 0.45, 1.8) * slitRim * irisMask * (0.75 + 1.2 * flash + 0.5 * pull);
			eye += vec3(1.15, 1.05, 1.5) * spec * (1.0 - flash) * smoothstep(0.3, 0.8, open);
			eye += vec3(0.9, 0.72, 1.5) * flash * 0.55 * (1.0 - slitMask * irisMask);
			inside = mix(inside, eye, aperture * embed);
		}

		float lidGlow = clamp(open * 4.0, 0.0, 1.0) * (0.55 + 0.9 * flash + 0.6 * pull);
		float lidLine = exp(-pow(dUp / (0.028 + pxe), 2.0)) + exp(-pow(dLo / (0.028 + pxe), 2.0));
		inside += vec3(0.55, 0.15, 1.15) * lidLine * lidGlow * (1.0 - smoothstep(0.8, 1.02, ax)) * embed;
		float seamLine = exp(-pow((e.y - seamY) / (0.02 + pxe), 2.0)) * (1.0 - smoothstep(seam * 0.8, seam + 1e-3, ax));
		inside += vec3(0.85, 0.5, 1.6) * seamLine * min(seam * 4.0, 1.0) * (1.0 + flash) * embed;

		float beyond = max(-d, 0.0);
		float curl = sin(atan(e.y - seamY, e.x) * 5.0 + beyond * 24.0 - time * (3.0 + 5.0 * pull) + 3.0 * VoidNoise(e * 4.0 + seed));
		float tendril = pow(max(curl, 0.0), 10.0) * exp(-beyond * 8.0) * step(0.0, -d) * clamp(open * 2.5 + seam, 0.0, 1.0);
		inside += vec3(0.42, 0.1, 0.95) * tendril * embed * (0.45 + 0.4 * glow + 0.8 * pull);
	}

	float cosmos = quad.C.w;
	if (cosmos > 0.0 && core > 0.0)
	{
		float dome = sqrt(max(1.0 - r * r, 0.0));
		vec2 sky = p / (0.55 + 0.45 * dome) + vec2(time * 0.22, seed);
		float cloud = VoidFbm(sky * 2.1 + 1.7);
		vec3 deep = mix(vec3(0.012, 0.003, 0.04), vec3(0.085, 0.016, 0.24), smoothstep(0.45, 0.8, cloud));
		deep = mix(deep, vec3(0.2, 0.03, 0.27), 0.6 * smoothstep(0.55, 0.85, VoidFbm(sky * 3.3 + 9.0)));
		for (int i = 0; i < 2; i++)
		{
			vec2 cells = sky * (i == 0 ? 2.6 : 5.2) + 13.0 * float(i);
			vec2 cell = floor(cells);
			vec2 jitter = vec2(VoidHash(cell + 3.1), VoidHash(cell + 7.7)) * 0.5 + 0.25;
			vec2 away = fract(cells) - jitter;
			float twinkle = 0.55 + 0.45 * sin(time * 6.0 + 40.0 * VoidHash(cell + 1.3));
			float star = exp(-dot(away, away) * 170.0) + 0.5 * exp(-abs(away.x * away.y) * 900.0 - dot(away, away) * 26.0);
			deep += vec3(1.1, 0.85, 1.5) * star * twinkle * step(0.45, VoidHash(cell + 11.0)) * (i == 0 ? 1.8 : 0.9);
		}
		deep += vec3(0.4, 0.07, 1.0) * pow(r, 8.0) * 0.6;
		inside = mix(inside, deep, cosmos);
	}

	float rimLine = exp(-pow((r - 1.0) / (0.035 + px), 2.0));
	vec3 rimColor = mix(vec3(0.3, 0.07, 0.78), vec3(1.25, 1.05, 1.75), point);
	vec3 halo = rimColor * rimLine * (0.6 + 3.5 * point) * glow;
	float lensed = 0.5 + 0.5 * smoothstep(-0.35, 0.9, p.y / max(r, 1e-3));
	float flicker = 0.5 + 0.9 * VoidLoopNoise(vec2(angle / VoidTau * 18.0 - time * 5.0, seed), 18.0);
	float photon = exp(-pow((r - 1.07 - 0.05 * lensed) / (0.02 + 0.035 * lensed + px), 2.0)) * lensed * flicker;
	halo += vec3(0.62, 0.48, 1.4) * photon * glow * (0.55 + 2.5 * point);
	halo += vec3(0.2, 0.04, 0.62) * exp(-max(r - 1.0, 0.0) * 2.6) * smoothstep(0.9, 1.05, r) * 0.16 * glow;
	halo *= (1.0 + 1.1 * cosmos) * (1.0 - smoothstep(0.72 * extent, extent, r));
	float shadow = smoothstep(1.0 - px, 1.0 + px, r) * exp(-max(r - 1.0, 0.0) * 3.2) * 0.7 * (1.0 - point);
	return vec4(inside * core + halo, core + shadow * (1.0 - core));
}

vec4 Disk(VoidQuad quad, vec2 uv, vec3 world, float pixelUv)
{
	float radius = quad.A.x;
	float scale = quad.CenterSize.w / radius;
	vec2 p = uv * scale;
	float px = pixelUv * scale;
	float r = length(p);
	float inner = quad.A.y / radius;
	float thin = quad.B.z;
	float outer = mix(quad.A.z / radius, inner * 1.3, thin);
	if (r < inner * 0.85 || r > outer * 1.3)
		return vec4(0.0);
	float x = (r - inner) / max(outer - inner, 1e-3);
	float theta = atan(p.y, p.x);
	float spin = quad.A.w;
	float kepler = pow(max(r / inner, 0.6), -1.5);
	float seed = float(quad.Info.z % 97u);

	const vec4 centers = vec4(0.05, 0.27, 0.5, 0.76);
	const vec4 widths = vec4(0.07, 0.1, 0.12, 0.15);
	const vec4 speeds = vec4(1.0, 0.8, 1.2, 0.55);
	const vec4 gains = vec4(1.0, 0.8, 0.65, 0.45);
	float energy = 0.0;
	for (int i = 0; i < 4; i++)
	{
		float cells = 6.0 + 3.0 * float(i);
		float u = (theta + spin * speeds[i] * kepler) / VoidTau * cells;
		float arcs = smoothstep(0.4, 0.8, VoidLoopNoise(vec2(u, seed + 7.3 * float(i) + x * 1.5), cells));
		float shift = 0.06 * (VoidLoopNoise(vec2(u * 2.0, 3.0 + float(i)), cells * 2.0) - 0.5);
		energy += arcs * gains[i] * exp(-pow((x - centers[i] - shift) / widths[i], 2.0));
	}
	float streak = pow(VoidLoopNoise(vec2((theta + spin * kepler * 1.05) / VoidTau * 48.0, x * 26.0 + seed), 48.0), 5.0) * 2.2;
	float lane = smoothstep(0.5, 0.76, VoidLoopNoise(vec2((theta + spin * kepler * 0.9) / VoidTau * 9.0, x * 5.0 + seed + 11.0), 9.0)) * quad.B.y;
	float edge = VoidLoopNoise(vec2((theta + spin * kepler * 0.7) / VoidTau * 12.0, 5.0 + seed), 12.0);
	float body = smoothstep(-0.03, 0.06, x) * (1.0 - smoothstep(0.55 + 0.3 * edge, 1.0 + 0.2 * edge, x));
	float rim = exp(-pow((r - inner) / (0.035 + px), 2.0)) * (0.55 + 0.7 * VoidLoopNoise(vec2((theta + spin * 1.1) / VoidTau * 30.0, seed), 30.0));
	float ignite = VoidLoopNoise(vec2((theta + spin * kepler) / VoidTau * 5.0, 17.0 + seed), 5.0);
	float shown = smoothstep(ignite, ignite + 0.2, quad.B.w * 1.2);

	vec3 tangent = inRight * -sin(theta) + inUp * cos(theta);
	float approach = dot(-tangent, normalize(pc.Eye.xyz - world));
	float doppler = 1.0 + 0.6 * approach;

	float e = energy * body * shown;
	vec3 color = mix(vec3(0.07, 0.01, 0.24), vec3(0.4, 0.1, 1.2), smoothstep(0.05, 0.55, e));
	color = mix(color, vec3(0.8, 0.68, 1.55), smoothstep(0.7, 1.3, e + streak * 0.4 * body));
	vec3 radiance = color * (e * 0.55 + streak * body * shown * 0.6) * doppler;
	radiance += vec3(0.75, 0.62, 1.5) * rim * shown * 0.55;
	radiance *= quad.B.x * (1.0 + 1.3 * thin) * (1.0 - 0.85 * lane);
	float alpha = clamp(lane * body * shown * 0.9 + body * shown * 0.25, 0.0, 0.94);
	return vec4(radiance + vec3(0.02, 0.0, 0.05) * alpha, alpha);
}

vec4 Shock(VoidQuad quad, vec2 uv, float pixelUv)
{
	float size = quad.CenterSize.w;
	vec2 p = uv * size;
	float px = pixelUv * size;
	float r = length(p);
	float theta = atan(p.y, p.x);
	float radius = quad.A.x;
	float width = quad.A.y;
	float intensity = quad.A.z;
	float dark = quad.A.w;
	float seed = float(quad.Info.z % 89u);
	float u = (theta + quad.B.x) / VoidTau;
	float jag = (VoidLoopNoise(vec2(u * 28.0, seed), 28.0) - 0.5) * 0.7 + (VoidLoopNoise(vec2(u * 9.0, seed + 3.0), 9.0) - 0.5) * 1.3;
	float broken = smoothstep(0.28, 0.5, VoidLoopNoise(vec2(u * 11.0, seed + 17.0), 11.0));
	float d = radius + jag * width * 0.6 - r;
	float front = exp(-pow(d / (0.05 * width + px), 2.0));
	float band = smoothstep(-0.02 * width, 0.1 * width, d) * (1.0 - smoothstep(0.15 * width, 0.6 * width, d));
	float turbulence = VoidLoopNoise(vec2(u * 36.0, d / width * 3.0 + seed), 36.0);
	float shards = smoothstep(0.86, 0.95, VoidLoopNoise(vec2(u * 90.0, d / width * 7.0 + seed * 2.0), 90.0)) * band;
	vec3 radiance = vec3(0.85, 0.7, 1.6) * front * 0.75 * broken + vec3(0.38, 0.09, 1.0) * band * turbulence * turbulence * 0.35 + vec3(1.1, 0.85, 1.7) * shards * 1.2;
	float alpha = band * dark * (0.45 + 0.55 * turbulence);
	float window = 1.0 - smoothstep(0.85 * size, size, r);
	return vec4(radiance + vec3(0.04, 0.0, 0.09) * alpha, alpha) * (intensity * window);
}

const int OrbitStrands = 3;

vec4 Orbit(VoidQuad quad, vec2 uv, float pixelUv)
{
	float scale = quad.CenterSize.w / quad.A.x;
	vec2 p = uv * scale;
	float px = pixelUv * scale;
	float r = length(p);
	float window = 1.0 - smoothstep(scale - 0.12, scale, r);
	if (window <= 0.0)
		return vec4(0.0);
	vec2 front = vec2(cos(quad.A.y), sin(quad.A.y));
	vec2 across = vec2(-front.y, front.x);
	float core = quad.A.z;
	float flow = quad.A.w;
	float gone = quad.B.y;
	float seed = float(quad.Info.z % 101u);
	vec2 f = vec2(dot(p, front), dot(p, across));
	float turn = atan(p.y, p.x) / VoidTau;
	float behind = abs(atan(f.y, f.x)) / VoidPi;
	float side = f.y < 0.0 ? 31.0 : 0.0;
	float tail = exp(-behind * 2.3);
	float heat = exp(-behind * behind * 30.0);
	float rear = smoothstep(0.36, 0.78, behind);
	float rim = 1.0 - 0.97 * rear;

	float brush = VoidLoopNoise(vec2(turn * 13.0, seed), 13.0);
	float bristle = VoidLoopNoise(vec2(turn * 41.0, r * 30.0 + seed), 41.0);
	float offset = r - 1.0;
	float width = mix(0.013, 0.034, tail * tail) * (0.75 + 0.5 * brush);
	float line = exp(-pow(offset / (width + px), 2.0)) * rim;
	float inner = exp(-pow((offset + 0.055 + 0.03 * sin((turn + seed) * VoidTau)) / (0.011 + px), 2.0)) * smoothstep(0.35, 0.7, brush + 0.35 * tail) * rim;
	float inside = smoothstep(0.02, -0.02, offset);
	float depth = clamp(-offset, 0.0, 1.0);
	float wash = exp(-depth * 9.0) * inside * rim;
	float bloom = exp(-abs(offset) * 22.0) * rim;
	float shade = inside * mix(1.0, smoothstep(0.0, 0.75, depth), rear);

	float lane = depth / (0.05 + 0.62 * pow(behind, 0.75));
	vec2 stream = vec2(lane * 7.5 + side + seed + 0.5 * sin(behind * 7.0 - flow * 0.8 + side), behind * 2.4 - flow * 0.5);
	float flame = 0.58 * VoidNoise(stream) + 0.42 * VoidNoise(stream * vec2(2.9, 1.7) + 5.1);
	float lick = smoothstep(0.53, 0.74, flame) * inside * smoothstep(0.0, 0.03, depth) * smoothstep(1.35, 0.6, lane) * smoothstep(0.015, 0.1, behind) * (1.0 - smoothstep(0.35, 0.8, behind));
	float hotLick = pow(lick, 3.0) * exp(-behind * 2.5);

	vec2 g = f - vec2(dot(quad.C.xy, front), dot(quad.C.xy, across));
	float away = dot(g, g);
	float psi = g.y * (1.0 - 1.25 * core * core / max(away, 1.25 * core * core));
	float drift = 0.65 * VoidNoise(vec2(psi * 8.0 + seed, g.x * 1.5 + flow)) + 0.35 * VoidNoise(vec2(psi * 19.0 - seed, g.x * 2.4 + flow * 1.5));
	float wake = mix(1.0, 0.4, smoothstep(-0.4, 0.5, g.x));
	float wisp = smoothstep(0.48, 0.76, drift) * smoothstep(0.0, 0.16, depth) * smoothstep(core * core, 1.9 * core * core, away) * wake;
	float murk = smoothstep(0.5, 0.2, drift) * inside * smoothstep(0.02, 0.2, depth);

	float wing = abs(f.y);
	float grown = smoothstep(0.0, 1.6, flow) * (1.0 - gone);
	float strands = 0.0;
	float hot = 0.0;
	for (int i = 0; i < OrbitStrands; i++)
	{
		float k = float(i);
		float leave = 1.08 + 0.27 * k;
		float back = cos(leave) - f.x;
		float reach = (1.15 - 0.17 * k) * (0.85 + 0.3 * VoidHash(vec2(side + k, seed))) * grown;
		float along = back / max(reach, 0.01);
		if (along <= 0.0 || along >= 1.0)
			continue;
		float slope = cos(leave) / sin(leave);
		float ease = exp(-back / 0.32);
		float sway = 0.035 * back * sin(back * 5.0 - flow * 1.7 + k * 2.1 + side);
		float gap = (wing - sin(leave) - slope * 0.32 * (1.0 - ease) - sway) / sqrt(1.0 + slope * slope * ease * ease);
		float thick = (0.024 - 0.004 * k) * (1.0 - 0.75 * along);
		float pulse = 0.55 + 0.75 * VoidNoise(vec2(back * 3.2 - flow * 1.6, seed + k * 7.0 + side));
		float strand = exp(-pow(gap / (thick + px), 2.0)) * smoothstep(0.0, 0.12, along) * (1.0 - along) * pulse;
		strands += strand * (1.0 - 0.18 * k);
		hot += strand * exp(-along * 4.0);
	}
	float lag = -f.x / max(1.08 * grown, 0.01);
	float band = smoothstep(0.5, 0.86, wing) * smoothstep(1.2, 0.98, wing);
	float comb = 0.6 * VoidNoise(vec2(wing * 17.0 + side + seed, f.x * 1.3 + flow * 0.9)) + 0.4 * VoidNoise(vec2(wing * 39.0 - seed, f.x * 2.1 + flow * 1.5 + side));
	float veil = band * smoothstep(0.42, 0.78, comb) * smoothstep(-0.25, 0.2, lag) * smoothstep(1.0, 0.25, lag);

	vec3 violet = vec3(0.4, 0.11, 1.15);
	vec3 pale = vec3(1.05, 0.8, 1.75);
	vec3 color = mix(violet, pale, 0.22 + 0.2 * tail + 0.5 * heat) * line * (0.8 + 0.35 * bristle + 0.35 * tail + 0.45 * heat);
	color += mix(violet, pale, 0.35) * inner * (0.28 + 0.4 * tail);
	color += violet * (bloom * (0.1 + 0.25 * tail) + wash * (0.08 + 0.14 * tail) + lick * 0.8) + pale * hotLick * 0.7;
	color += violet * wisp * 0.42 + pale * pow(wisp, 4.0) * 0.2;

	color += mix(violet, pale, 0.25) * strands * 0.85 + pale * hot * 0.25 + violet * veil * 0.38;

	vec2 spark = vec2(f.x - 1.0, f.y);
	spark.x *= spark.x < 0.0 ? 0.42 : 1.5;
	float reach = dot(spark, spark);
	float flare = exp(-abs(spark.x * spark.y) * 1300.0 - reach * 30.0) + exp(-reach * 420.0);
	color += mix(violet, pale, clamp(flare * 1.6, 0.0, 1.0)) * flare * 1.25;

	float ray = clamp((1.0 - f.x) / 0.62, 0.0, 1.0);
	float beam = step(f.x, 1.0) * (1.0 - ray) * (1.0 - ray) * exp(-pow(f.y / (0.006 + 0.028 * ray * (1.0 - ray) * 4.0 + px), 2.0));
	color += mix(violet, pale, 0.75 - 0.5 * ray) * beam * 0.9;

	float alpha = shade * (0.2 + 0.16 * wash) + veil * 0.12 + strands * 0.2 + murk * 0.22 + line * 0.45 * smoothstep(0.0, 0.2, 1.0 - tail);
	float worn = VoidLoopNoise(vec2(turn * 17.0, seed + 3.0), 17.0) * 0.6 + VoidNoise(p * 4.0 + seed) * 0.4;
	float fade = gone > 0.0 ? (1.0 - gone) * (1.0 - gone) * mix(1.0, smoothstep(0.2, 0.75, worn), gone) : 1.0;
	return vec4(color + vec3(0.02, 0.004, 0.05) * alpha, clamp(alpha, 0.0, 0.7)) * (quad.B.x * window * fade);
}

void main()
{
	VoidQuad quad = Quads[inIndex];
	float pixelUv = max(length(dFdx(inUv)), length(dFdy(inUv)));
	float selfZ = VoidLinearDepth(gl_FragCoord.z);
	vec4 result;
	if (quad.Info.x == VoidSingularity)
		result = Singularity(quad, inUv, pixelUv);
	else if (quad.Info.x == VoidDisk)
	{
		bool behind = selfZ > inCenterDepth;
		if (behind != (quad.Info.y == 1u))
			discard;
		result = Disk(quad, inUv, inWorld, pixelUv);
	}
	else if (quad.Info.x == VoidOrbit)
		result = Orbit(quad, inUv, pixelUv);
	else
		result = Shock(quad, inUv, pixelUv);
	vec2 screen = gl_FragCoord.xy / pc.Screen.xy;
	float sceneZ = VoidLinearDepth(textureLod(SceneDepth, screen, 0.0).r);
	result *= clamp((sceneZ - selfZ) / pc.Screen.w, 0.0, 1.0);
	outScene = result;
	outEmission = vec4(result.rgb * pc.Camera.w, result.a);
}
