float smin(float a, float b, float k) { float h = clamp(0.5 + 0.5 * (b - a) / k, 0.0, 1.0); return mix(b, a, h) - k * h * (1.0 - h); }
float sdBulb(vec3 p)
{
	vec3 z = p; float dr = 1.0, r = 0.0;
	for (int i = 0; i < 6; i++)
	{
		r = length(z); if (r > 2.0) break;
		float th = acos(clamp(z.y / max(r, 1e-6), -1.0, 1.0)) * 8.0, ph = atan(z.z, z.x) * 8.0;
		dr = pow(r, 7.0) * 8.0 * dr + 1.0;
		z = pow(r, 8.0) * vec3(sin(th) * cos(ph), cos(th), sin(th) * sin(ph)) + p;
	}
	return 0.5 * log(max(r, 1e-6)) * r / dr;
}
float sdBox(vec3 p, vec3 b) { vec3 q = abs(p) - b; return length(max(q, 0.0)) + min(max(q.x, max(q.y, q.z)), 0.0); }
float sdBox2(vec2 p, vec2 b) { vec2 q = abs(p) - b; return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0); }
mat2 rot2(float a) { float c = cos(a), s = sin(a); return mat2(c, s, -s, c); }
float sdBand(vec3 q, vec3 n, float R) { float h = dot(q, n); return sdBox2(vec2(length(q - n * h) - R, h), vec2(0.016, 0.04)); }
float sdArmillary(vec3 p)
{
	vec3 q = p - vec3(0.0, 0.58, 0.0);
	float d = sdBand(q, normalize(vec3(0.0, 1.0, 0.42)), 0.40);
	d = min(d, sdBand(q, vec3(1.0, 0.0, 0.0), 0.36));
	d = min(d, sdBand(q, normalize(vec3(0.3, 0.25, 1.0)), 0.31));
	return min(d, length(q) - 0.085);
}
float sdStrand(vec3 p, float phase)
{
	float t = p.y / 0.42 - (atan(p.z, p.x) + phase) / 6.2831853;
	return length(vec2(length(p.xz) - 0.16, (t - round(t)) * 0.42 * 0.92)) - 0.045;
}
float sdHelix(vec3 p)
{
	float d = max(min(sdStrand(p, 0.0), sdStrand(p, 3.14159265)) * 0.8, max(0.06 - p.y, p.y - 0.95));
	d = smin(d, max(length(p.xz) - 0.26, abs(p.y - 0.03) - 0.03) - 0.006, 0.03);
	return min(d, length(p - vec3(0.0, 1.02, 0.0)) - 0.06);
}
float sdTwist(vec3 p)
{
	vec3 q = p - vec3(0.0, 0.58, 0.0);
	vec2 cs = rot2(atan(q.y, q.x) * 1.5) * vec2(length(q.xy) - 0.34, q.z);
	return (sdBox2(cs, vec2(0.11, 0.028)) - 0.008) * 0.7;
}
float sdBoxFrame(vec3 p, vec3 b, float e)
{
	p = abs(p) - b; vec3 q = abs(p + e) - e;
	return min(min(length(max(vec3(p.x, q.y, q.z), 0.0)) + min(max(p.x, max(q.y, q.z)), 0.0),
	               length(max(vec3(q.x, p.y, q.z), 0.0)) + min(max(q.x, max(p.y, q.z)), 0.0)),
	               length(max(vec3(q.x, q.y, p.z), 0.0)) + min(max(q.x, max(q.y, p.z)), 0.0));
}
vec3 frameSpace(vec3 p) { return mat3(vec3(0.70710678, -0.70710678, 0.0), vec3(0.57735027), vec3(-0.40824829, -0.40824829, 0.81649658)) * (p - vec3(0.0, 0.56, 0.0)); }
float sdFrame(vec3 p)
{
	vec3 u = frameSpace(p), c = u;
	c.xz = rot2(0.785) * c.xz; c.xy = rot2(0.615) * c.xy;
	return min(sdBoxFrame(u, vec3(0.27), 0.035), sdBox(c, vec3(0.1)) - 0.012);
}
float sdGate(vec3 p)
{
	vec3 q = vec3(abs(p.x) - 0.30, p.y, p.z);
	float d = sdBox(q - vec3(0.0, 0.30, 0.0), vec3(0.055, 0.30, 0.06)) - 0.008;
	d = min(d, sdBox(q - vec3(0.0, 0.60, 0.0), vec3(0.075, 0.022, 0.08)));
	vec3 a = p - vec3(0.0, 0.62, 0.0);
	d = min(d, max(sdBox2(vec2(length(a.xy) - 0.30, a.z), vec2(0.05, 0.06)), -a.y));
	d = min(d, sdBox(p - vec3(0.0, 0.93, 0.0), vec3(0.04, 0.05, 0.07)));
	d = min(d, sdBox(p - vec3(0.0, 0.025, 0.0), vec3(0.44, 0.025, 0.13)));
	return min(d, length(p - vec3(0.0, 0.48, 0.0)) - 0.075);
}
float sdCap(vec3 p, vec3 a, vec3 b, float r) { vec3 pa = p - a, ba = b - a; return length(pa - ba * clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0)) - r; }
float seg2(vec2 p, vec2 a, vec2 b) { vec2 pa = p - a, ba = b - a; return length(pa - ba * clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0)); }
float sdHypercube(vec3 p)
{
	vec3 u = p - vec3(0.0, 0.56, 0.0);
	u.xz = rot2(0.45) * u.xz; u.yz = rot2(0.5) * u.yz; u.xy = rot2(0.3) * u.xy;
	float d = min(sdBoxFrame(u, vec3(0.28), 0.024), sdBoxFrame(u, vec3(0.13), 0.018));
	return min(d, sdCap(abs(u), vec3(0.112), vec3(0.256), 0.016));
}
float sdTrefoil(vec3 p)
{
	vec3 q = p - vec3(0.0, 0.55, 0.0);
	q.yz = rot2(0.55) * q.yz; q.xy = rot2(0.25) * q.xy;
	float a = atan(q.z, q.x), d = 1e3;
	vec2 cs = vec2(length(q.xz) - 0.25, q.y);
	for (int k = 0; k < 2; k++) d = min(d, length(rot2((a + 6.2831853 * float(k)) * 1.5) * cs - vec2(0.11, 0.0)) - 0.042);
	return d * 0.6;
}
float sdFlake(vec3 p)
{
	vec3 q = p - vec3(0.0, 0.5, 0.0);
	q.yz = rot2(1.15) * q.yz;
	vec2 u = q.xy / 0.44;
	float r = length(u), an = mod(atan(u.y, u.x) + 0.5235988, 1.0471976) - 0.5235988;
	vec2 s = r * vec2(cos(an), abs(sin(an)));
	const vec2 B1 = vec2(0.5, 0.8660254);
	float d = seg2(s, vec2(0.0), vec2(1.0, 0.0));
	for (int i = 1; i <= 2; i++)
	{
		float t = 0.32 * float(i), L = 0.55 * (1.08 - t), L2 = L * 0.45 + 0.04;
		vec2 o0 = vec2(t, 0.0), o1 = o0 + B1 * L * 0.5;
		d = min(d, seg2(s, o0, o0 + B1 * L));
		d = min(d, seg2(s, o1, o1 + vec2(L2, 0.0)));
		d = min(d, seg2(s, o1, o1 + vec2(-0.5, 0.8660254) * L2));
	}
	return length(vec2(d * 0.44, q.z)) - 0.03;
}
float statSDF(vec3 p, int k)
{
	if (k == 3) return sdFrame(p);
	if (k == 4) return sdArmillary(p);
	if (k == 5) return sdHelix(p);
	if (k == 6) return sdTwist(p);
	if (k == 7) return sdGate(p);
	if (k == 8) return sdHypercube(p);
	if (k == 9) return sdTrefoil(p);
	if (k == 10) return sdFlake(p);
	if (k == 0) { vec3 q = (p - vec3(0.0, 0.6, 0.0)) / 0.42; return sdBulb(q) * 0.42; }
	if (k == 1)
	{
		float y = clamp(p.y, 0.0, 1.0), a = p.y * 2.6, c = cos(a), s = sin(a);
		vec2 xz = vec2(c * p.x - s * p.z, s * p.x + c * p.z);
		float w = 0.15 * (1.0 - 0.65 * y) + 0.01; vec2 dq = abs(xz) - vec2(w);
		float box = length(max(dq, 0.0)) + min(max(dq.x, dq.y), 0.0) - 0.012;
		float d = max(box, max(-p.y, p.y - 1.0)) * 0.7;
		vec2 pq = abs(p.xz) - vec2(0.2); float plinth = max(length(max(pq, 0.0)) + min(max(pq.x, pq.y), 0.0) - 0.015, abs(p.y - 0.03) - 0.03);
		d = smin(d, plinth, 0.03);
		return min(d, length(p - vec3(0.0, 1.12, 0.0)) - 0.065);
	}
	vec3 q = p - vec3(0.0, 0.5, 0.0);
	float sph = abs(length(q) - 0.40) - 0.035;
	vec3 g3 = q * 13.0; float gy = abs(dot(sin(g3), cos(g3.yzx))) / 13.0 - 0.018;
	return max(sph, gy * 0.8);
}
vec3 statGrad(vec3 p, int k)
{
	const vec2 e = vec2(0.0015, 0.0);
	return vec3(statSDF(p + e.xyy, k) - statSDF(p - e.xyy, k), statSDF(p + e.yxy, k) - statSDF(p - e.yxy, k), statSDF(p + e.yyx, k) - statSDF(p - e.yyx, k)) / (2.0 * e.x);
}
float statGlowFlag(vec3 p, int k)
{
	if (k == 1) return length(p - vec3(0.0, 1.12, 0.0)) < 0.08 ? 1.0 : 0.0;
	if (k == 4) return length(p - vec3(0.0, 0.58, 0.0)) < 0.1 ? 1.0 : 0.0;
	if (k == 7) return length(p - vec3(0.0, 0.48, 0.0)) < 0.09 ? 1.0 : 0.0;
	if (k == 3) return length(frameSpace(p)) < 0.22 ? 1.0 : 0.0;
	if (k == 5) return length(p - vec3(0.0, 1.02, 0.0)) < 0.08 ? 1.0 : 0.0;
	return 0.0;
}
vec3 statLocal(vec3 v) { float c = cos(uStatYaw), s = sin(uStatYaw); return vec3(c * v.x - s * v.z, v.y, s * v.x + c * v.z); }
const float StatRevealBand = 0.14;
bool statRevealed(vec3 q)
{
	float hf = (q.y - uYmin) / (uYmax - uYmin);
	float n = 0.65 * vnoise(q * 22.0) + 0.35 * vnoise(q * 61.0 + 4.1);
	return hf + StatRevealBand * n < uBackH;
}
bool statTrace(vec3 lo, vec3 ld, float inset, int steps, out vec3 q)
{
	vec3 oc = lo - vec3(0.0, 0.6, 0.0); float b = dot(oc, ld), cc = dot(oc, oc) - 0.8 * 0.8, h = b * b - cc;
	q = lo;
	if (h < 0.0) return false;
	float t = max(-b - sqrt(h), 0.0), tMax = -b + sqrt(h);
	bool inside = false;
	for (int i = 0; i < steps; i++)
	{
		q = lo + ld * t;
		float d = statSDF(q, uStatKind) + inset;
		if (inside)
		{
			if (d > 0.0) inside = false;
			t += max(abs(d), 0.002); if (t > tMax) return false;
			continue;
		}
		if (d < 0.0006)
		{
			if (statRevealed(q)) return true;
			inside = true; t += 0.002; continue;
		}
		t += d * 0.85; if (t > tMax) return false;
	}
	return false;
}
