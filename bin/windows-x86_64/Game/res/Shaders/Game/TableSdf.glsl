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
float statSDF(vec3 p, int k)
{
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
float statGlowFlag(vec3 p, int k) { return k == 1 && length(p - vec3(0.0, 1.12, 0.0)) < 0.08 ? 1.0 : 0.0; }
