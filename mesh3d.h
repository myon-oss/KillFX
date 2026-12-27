// Model 3D prosedural: x = kanan layar, y = menjauhi kamera, z = atas (satuan meter)
#pragma once
#include <math.h>
#include <vector>
#include <algorithm>

struct P3 { float x, y, z; };
struct MTri { P3 p[3]; unsigned c[3]; float u[3], v[3]; int mat; };
enum { MAT_NONE, MAT_ROCK, MAT_SKIN, MAT_METAL, MAT_FEATHER, MAT_N };
static int g_mat = MAT_NONE;
struct Mat { int prev; Mat(int m) : prev(g_mat) { g_mat = m; } ~Mat() { g_mat = prev; } };
typedef std::vector<MTri> Mesh;
static float g_detail = 0.7f;              // 1 = paling halus, makin kecil makin ringan

static P3 P(float x, float y, float z) { P3 v = { x, y, z }; return v; }
static P3 operator+(P3 a, P3 b) { return P(a.x + b.x, a.y + b.y, a.z + b.z); }
static P3 operator-(P3 a, P3 b) { return P(a.x - b.x, a.y - b.y, a.z - b.z); }
static P3 operator*(P3 a, float k) { return P(a.x * k, a.y * k, a.z * k); }
static float Dot(P3 a, P3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static P3 Cross(P3 a, P3 b) { return P(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static P3 Norm(P3 a) { float l = sqrtf(Dot(a, a)); return l > 1e-6f ? a * (1 / l) : P(0, 0, 1); }
static P3 Mix(P3 a, P3 b, float t) { return a + (b - a) * t; }
static float Hash(int a, int b) {
    unsigned n = a * 374761393u + b * 668265263u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return (n & 1023) / 1023.0f;
}

static float Tile(float x, float y, int period) {      // noise halus yang bisa diulang tanpa sambungan
    int ix = (int)floorf(x), iy = (int)floorf(y);
    float fx = x - ix, fy = y - iy;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    int x0 = ((ix % period) + period) % period, y0 = ((iy % period) + period) % period, x1 = (x0 + 1) % period, y1 = (y0 + 1) % period;
    float a = Hash(x0, y0) + (Hash(x1, y0) - Hash(x0, y0)) * fx, b = Hash(x0, y1) + (Hash(x1, y1) - Hash(x0, y1)) * fx;
    return a + (b - a) * fy;
}
static float Fbm(float u, float v) {
    float sum = 0, amp = 0.5f;
    for (int p = 4; p <= 64; p *= 2) { sum += Tile(u * p, v * p, p) * amp; amp *= 0.55f; }
    return sum;
}
// tinggi permukaan tiap material (u,v 0..1)
static float Height(int mat, float u, float v) {
    if (mat == MAT_ROCK) { float n = Fbm(u, v), crack = fabsf(Fbm(v + 0.3f, u) - 0.55f); return n - (crack < 0.035f ? 0.25f : 0); }
    if (mat == MAT_SKIN) { float c = fabsf(Tile(u * 24, v * 24, 24) - 0.5f); return c * 0.5f + Fbm(u, v) * 0.5f; }
    if (mat == MAT_METAL) return Tile(u * 4, v * 64, 64) * 0.18f + Fbm(u, v) * 0.22f;
    float rib = fabsf(u - 0.5f), barb = sinf((v * 22 + rib * 14) * 6.2831853f);    // bulu
    return barb * 0.1f + (rib < 0.04f ? 0.4f : 0);
}
// abu-abu 128 = netral (dipakai dengan MODULATE2X); relief sudah diberi cahaya
static unsigned char Detail(int mat, float u, float v) {
    const float d = 1.0f / 128;
    float h = Height(mat, u, v), lit = (h - Height(mat, u + d, v + d)) * (mat == MAT_METAL ? 1.6f : 2.4f);
    float k = 128 + lit * 190 + (h - 0.45f) * (mat == MAT_ROCK ? 90 : 45);
    return (unsigned char)(k < 30 ? 30 : k > 225 ? 225 : k);
}

// warna bercahaya dari lampu utama + pantulan + tepi; glow = tidak terpengaruh bayangan
static unsigned Shade(P3 n, unsigned rgb, float gloss, bool glow, float alpha) {
    const P3 view = P(0, -1, 0), light = Norm(P(-0.45f, -0.65f, 0.62f));
    if (Dot(n, view) < 0) n = n * -1.0f;
    float d = Dot(n, light); if (d < 0) d = 0;
    float s = Dot(n, Norm(light + view)); if (s < 0) s = 0;
    s *= s; s *= s; s *= s; float s8 = s; s = s8 * s8 * s8 * gloss;     // pangkat 24 tanpa powf
    float rim = 1 - fabsf(Dot(n, view)); rim = rim * rim * 0.35f;
    float k = glow ? 1.0f : 0.28f + 0.85f * d;
    float c[3] = { (float)((rgb >> 16) & 255), (float)((rgb >> 8) & 255), (float)(rgb & 255) };
    unsigned out = (unsigned)(alpha * 255) << 24;
    for (int i = 0; i < 3; i++) {
        float v = c[i] * k + (glow ? 0 : s * 255 + rim * c[i]);
        out |= (unsigned)(v > 255 ? 255 : v) << (16 - i * 8);
    }
    return out;
}

// permukaan parametrik: pos(u,v) dan col(u,v), u,v dalam 0..1
template <class F, class C>
static void Surf(Mesh& m, int nu, int nv, F pos, C col, float gloss = 0.25f, bool glow = false, float alpha = 1) {
    if (nu > 8) { nu = (int)(nu * g_detail); if (nu < 8) nu = 8; }
    if (nv > 6) { nv = (int)(nv * g_detail); if (nv < 5) nv = 5; }
    static std::vector<P3> p;               // dipakai ulang agar tidak alokasi terus
    static std::vector<unsigned> c;
    p.resize((nu + 1) * (nv + 1));
    c.resize(p.size());
    for (int j = 0; j <= nv; j++)
        for (int i = 0; i <= nu; i++) p[j * (nu + 1) + i] = pos((float)i / nu, (float)j / nv);
    for (int j = 0; j <= nv; j++)
        for (int i = 0; i <= nu; i++) {
            int a = j * (nu + 1);
            P3 du = p[a + (i < nu ? i + 1 : i)] - p[a + (i > 0 ? i - 1 : i)];
            P3 dv = p[(j < nv ? j + 1 : j) * (nu + 1) + i] - p[(j > 0 ? j - 1 : j) * (nu + 1) + i];
            c[a + i] = Shade(Norm(Cross(du, dv)), col((float)i / nu, (float)j / nv), gloss, glow, alpha);
        }
    for (int j = 0; j < nv; j++)
        for (int i = 0; i < nu; i++) {
            int a = j * (nu + 1) + i, b = a + 1, d = a + nu + 1, e = d + 1;
            MTri t1 = { { p[a], p[b], p[d] }, { c[a], c[b], c[d] } };
            MTri t2 = { { p[b], p[e], p[d] }, { c[b], c[e], c[d] } };
            if (!glow && g_mat) {
                const float u0 = 3.0f * i / nu, u1 = 3.0f * (i + 1) / nu, v0 = 3.0f * j / nv, v1 = 3.0f * (j + 1) / nv;
                t1.u[0] = u0; t1.u[1] = u1; t1.u[2] = u0; t1.v[0] = v0; t1.v[1] = v0; t1.v[2] = v1;
                t2.u[0] = u1; t2.u[1] = u1; t2.u[2] = u0; t2.v[0] = v0; t2.v[1] = v1; t2.v[2] = v1;
                t1.mat = t2.mat = g_mat;
            }
            m.push_back(t1); m.push_back(t2);
        }
}
struct Solid { unsigned rgb; unsigned operator()(float, float) const { return rgb; } };
struct Skin {                               // warna berbintik agar tampak bertekstur
    unsigned rgb; float amount;
    unsigned operator()(float u, float v) const {
        float k = 1 + (Hash((int)(u * 61), (int)(v * 47)) - 0.5f) * amount;
        unsigned o = 0;
        for (int s = 0; s <= 16; s += 8) { float x = ((rgb >> s) & 255) * k; o |= (unsigned)(x > 255 ? 255 : x) << s; }
        return o;
    }
};

static void Ball(Mesh& m, P3 c, float rx, float ry, float rz, unsigned rgb, float gloss = 0.3f, bool glow = false, float bump = 0, int n = 14) {
    Surf(m, n, n * 3 / 4 + 2, [&](float u, float v) {
        float a = u * 6.2831853f, b = (v - 0.5f) * 3.14159265f;
        float k = 1 + (bump > 0 ? (Hash((int)(u * n) % n, (int)(v * n)) - 0.5f) * bump : 0);
        return c + P(cosf(a) * cosf(b) * rx, sinf(a) * cosf(b) * ry, sinf(b) * rz) * k;
    }, Skin{ rgb, 0.18f }, gloss, glow);
}
// tabung sepanjang kurva Bezier, jari-jari mengecil dari r0 ke r1
static P3 Bez(P3 a, P3 b, P3 c, float t) { return Mix(Mix(a, b, t), Mix(b, c, t), t); }
static void Tube(Mesh& m, P3 a, P3 b, P3 c, float r0, float r1, unsigned rgb, float gloss = 0.3f, int seg = 10, int sides = 8) {
    Surf(m, sides, seg, [&](float u, float v) {
        P3 d = Norm(Bez(a, b, c, v < 0.98f ? v + 0.02f : 1) - Bez(a, b, c, v < 0.02f ? 0 : v - 0.02f));
        P3 s = Norm(Cross(d, fabsf(d.z) < 0.9f ? P(0, 0, 1) : P(1, 0, 0))), t = Cross(d, s);
        float r = r0 + (r1 - r0) * v, ang = u * 6.2831853f;
        return Bez(a, b, c, v) + (s * cosf(ang) + t * sinf(ang)) * r;
    }, Skin{ rgb, 0.16f }, gloss);
}

// ------------------------------------------------------------------ model
static void Octopus(Mesh& m, float t, float rise) {
    Mat material(MAT_SKIN);
    const unsigned skin = 0x9A2F6E;
    Ball(m, P(0, 1.6f, -0.9f + rise * 1.7f), 0.85f, 0.8f, 1.05f, skin, 0.6f, false, 0.06f, 18);
    for (int s = -1; s <= 1; s += 2) {
        P3 e = P(s * 0.38f, 0.9f, -0.95f + rise * 1.7f);
        Ball(m, e, 0.2f, 0.16f, 0.2f, 0xF0C830, 0.9f, false, 0, 10);
        Ball(m, e + P(0, -0.15f, 0), 0.13f, 0.04f, 0.035f, 0x100808, 0.9f, false, 0, 8);
    }
    for (int j = 0; j < 7; j++) {
        float a = j * 6.2831853f / 7 + 0.3f, w = sinf(t * 4 + j * 1.7f);
        P3 root = P(cosf(a) * 1.5f, sinf(a) * 1.5f + 0.2f, -0.2f);
        P3 mid = P(cosf(a) * (2.1f + w * 0.3f), sinf(a) * (2.1f + w * 0.3f), 2.1f * rise);
        P3 tip = P(cosf(a + 0.9f + w * 0.3f) * 0.45f, sinf(a + 0.9f + w * 0.3f) * 0.45f, (0.5f + (j % 3) * 0.55f) * rise);
        Tube(m, root, mid, tip, 0.3f, 0.035f, skin, 0.6f, 14, 9);
        for (int k = 2; k < 9; k++) {
            float v = k / 10.0f;
            P3 q = Bez(root, mid, tip, v);
            Ball(m, q + Norm(P(-q.x, -q.y - 1.5f, -0.3f)) * (0.3f - 0.26f * v), 0.07f * (1.2f - v), 0.07f * (1.2f - v), 0.07f * (1.2f - v), 0xF0B8C8, 0.5f, false, 0, 6);
        }
    }
}

static void Meteor(Mesh& m, P3 c, float r, float spin) {
    Mat material(MAT_ROCK);
    const int n = 26;
    Surf(m, n, 20, [&](float u, float v) {
        int i = (int)(u * n + 0.5f) % n, j = (int)(v * 20 + 0.5f);
        float a = u * 6.2831853f + spin, b = (v - 0.5f) * 3.14159265f;
        float k = 0.78f + 0.3f * Hash(i / 2, j / 2) + 0.14f * Hash(i, j);
        return c + P(cosf(a) * cosf(b), sinf(a) * cosf(b), sinf(b)) * (r * k);
    }, [&](float u, float v) -> unsigned {
        int i = (int)(u * n + 0.5f) % n, j = (int)(v * 20 + 0.5f);
        float h = Hash(i + 31, j + 17);
        if (h > 0.82f) return 0xFF9A20;     // retakan membara
        if (h > 0.72f) return 0xB03408;
        return Skin{ 0x4A382E, 0.6f }(u, v);
    }, 0.1f);
}

static void Feather(Mesh& m, P3 root, P3 mid, P3 tip, float w, unsigned rgb) {
    Mat material(MAT_FEATHER);
    Surf(m, 4, 9, [&](float u, float v) {
        P3 q = Bez(root, mid, tip, v), d = Norm(Bez(root, mid, tip, v < 0.95f ? v + 0.05f : 1) - Bez(root, mid, tip, v < 0.05f ? 0 : v - 0.05f));
        P3 side = Norm(Cross(d, P(0, 1, 0)));
        float wide = w * powf(sinf(3.14159265f * (0.1f + 0.86f * v)), 0.7f), x = (u - 0.5f) * 2;
        return q + side * (x * wide) + P(0, -(1 - x * x) * wide * 0.45f, 0);
    }, Skin{ rgb, 0.1f }, 0.35f);
}
static void AngelWings(Mesh& m, P3 c, float open, float flap) {
    Mat material(MAT_FEATHER);
    for (int s = -1; s <= 1; s += 2) {
        P3 sh = c + P(s * 0.18f, 0.3f, 0.25f), elbow = c + P(s * 0.95f * open, 0.45f, 1.05f + flap * 0.3f);
        P3 end = c + P(s * 2.1f * open, 0.4f + flap * 0.2f, 1.45f + flap);
        Tube(m, sh, elbow, end, 0.13f, 0.04f, 0xF4EEDC, 0.4f, 12, 8);
        for (int layer = 0; layer < 3; layer++)
            for (int i = 0; i < 13 - layer * 2; i++) {
                float u = (float)i / (12 - layer * 2);
                P3 r = Bez(sh, elbow, end, 0.08f + u * 0.92f) + P(0, -0.05f * layer, -0.02f);
                float len = (0.75f + 1.15f * u) * (1 - layer * 0.3f);
                P3 tip = r + P(s * len * (0.15f + 0.75f * u * u) * open, 0, -len * (1 - 0.55f * u * u));
                Feather(m, r, Mix(r, tip, 0.5f) + P(s * 0.1f, 0, -0.05f), tip, 0.15f - layer * 0.02f,
                        layer == 0 ? 0xDCE6FA : (layer == 1 ? 0xF4F6FF : 0xFFF2CC));
            }
    }
}

static void Demon(Mesh& m, P3 c, P3 handL, P3 handR, float t) {
    Mat material(MAT_SKIN);
    const unsigned red = 0x8E1710, dark = 0x3A0A08, bone = 0xD8C8A0;
    Ball(m, c + P(0, 0, 0.55f), 0.78f, 0.52f, 0.72f, red, 0.3f, false, 0.08f, 18);      // dada
    Ball(m, c + P(0, 0, -0.3f), 0.45f, 0.38f, 0.7f, red, 0.3f, false, 0.08f);           // perut
    P3 head = c + P(0, -0.15f, 1.55f);
    Ball(m, head, 0.4f, 0.38f, 0.44f, 0xA81E12, 0.35f, false, 0.05f, 16);
    Ball(m, head + P(0, -0.26f, -0.26f), 0.24f, 0.18f, 0.14f, dark, 0.2f);
    for (int s = -1; s <= 1; s += 2) {
        Ball(m, head + P(s * 0.16f, -0.36f, 0.07f), 0.085f, 0.05f, 0.05f, 0xFFE020, 0, true, 0, 8);
        Tube(m, head + P(s * 0.07f, -0.34f, 0.2f), head + P(s * 0.2f, -0.4f, 0.19f), head + P(s * 0.34f, -0.3f, 0.26f), 0.06f, 0.03f, dark);
        Tube(m, head + P(s * 0.25f, 0, 0.28f), head + P(s * 0.85f, 0, 0.45f), head + P(s * 0.6f, -0.1f, 1.15f), 0.16f, 0.01f, bone, 0.6f);
        Tube(m, head + P(s * 0.1f, -0.4f, -0.2f), head + P(s * 0.1f, -0.43f, -0.27f), head + P(s * 0.1f, -0.41f, -0.36f), 0.035f, 0.005f, 0xF0EAD8, 0.6f, 4, 6);
        P3 sh = c + P(s * 0.7f, 0, 0.9f), hand = s < 0 ? handL : handR, el = Mix(sh, hand, 0.5f) + P(s * 0.65f, -0.1f, -0.25f);
        Ball(m, sh, 0.3f, 0.28f, 0.28f, red);
        Tube(m, sh, Mix(sh, el, 0.5f) + P(s * 0.1f, 0, 0), el, 0.24f, 0.17f, red);
        Tube(m, el, Mix(el, hand, 0.5f), hand, 0.19f, 0.11f, red);
        Ball(m, hand, 0.17f, 0.14f, 0.17f, dark);
        for (int f = -1; f <= 1; f++)
            Tube(m, hand, hand + P(-s * 0.2f, -0.12f, f * 0.2f), hand + P(-s * 0.36f, 0, f * 0.14f), 0.07f, 0.006f, dark, 0.5f, 7, 6);
        float flap = sinf(t * 4) * 0.3f;
        P3 root = c + P(s * 0.3f, 0.4f, 0.9f), joint = c + P(s * 1.6f, 0.55f + flap * 0.3f, 2.1f + flap);
        Tube(m, root, Mix(root, joint, 0.5f) + P(0, 0, 0.35f), joint, 0.13f, 0.08f, dark);
        P3 tips[4] = { c + P(s * 3.1f, 0.6f + flap, 1.7f + flap), c + P(s * 2.7f, 0.6f, 0.4f + flap * 0.5f), c + P(s * 1.7f, 0.55f, -0.2f), c + P(s * 0.5f, 0.45f, -0.1f) };
        for (int i = 0; i < 3; i++) Tube(m, joint, Mix(joint, tips[i], 0.5f) + P(0, 0, 0.2f), tips[i], 0.07f, 0.008f, dark);
        for (int i = 0; i < 3; i++)
            Surf(m, 6, 6, [&](float u, float v) {
                P3 a = Mix(joint, tips[i], v), b = Mix(i == 2 ? root : joint, tips[i + 1], v), q = Mix(a, b, u);
                return q + (joint - q) * (sinf(u * 3.14159f) * 0.22f * v * v) + P(0, sinf(u * 3.14159f) * 0.18f, 0);
            }, Skin{ 0x6A100C, 0.25f }, 0.15f);
    }
    Tube(m, c + P(0.1f, 0.2f, -0.8f), c + P(1.5f, 0.3f, -1.7f), c + P(1.3f, -0.1f, -0.3f), 0.16f, 0.025f, red, 0.3f, 16);
}

static void Ufo(Mesh& m, P3 c, float t) {
    Mat material(MAT_METAL);
    static const float R[7] = { 0.02f, 0.75f, 1.75f, 2.0f, 1.6f, 0.75f, 0.55f }, Z[7] = { -0.55f, -0.45f, -0.12f, 0, 0.16f, 0.42f, 0.45f };
    Surf(m, 36, 6, [&](float u, float v) {
        int j = (int)(v * 6 + 0.5f); float a = u * 6.2831853f + t * 2;
        return c + P(cosf(a) * R[j], sinf(a) * R[j], Z[j]);
    }, [](float u, float v) -> unsigned { int k = (int)(u * 36); return v > 0.4f && v < 0.6f ? 0x606878 : (k % 3 ? 0xAAB2C2 : 0x8A92A4); }, 0.9f);
    Surf(m, 22, 8, [&](float u, float v) {
        float a = u * 6.2831853f, b = v * 1.5707963f;
        return c + P(cosf(a) * cosf(b) * 0.65f, sinf(a) * cosf(b) * 0.65f, 0.43f + sinf(b) * 0.55f);
    }, Solid{ 0x50D8E8 }, 1.0f);
    for (int i = 0; i < 14; i++) {
        float a = i * 6.2831853f / 14 + t * 2;
        Ball(m, c + P(cosf(a) * 1.9f, sinf(a) * 1.9f, 0.05f), 0.11f, 0.11f, 0.11f,
             (i + (int)(t * 8)) % 2 ? 0xFFF040 : 0xFF50D0, 0, true, 0, 6);
    }
}

static void Hammer(Mesh& m, P3 head, P3 pivot) {
    Mat material(MAT_METAL);
    P3 h = Norm(head - pivot), axis = Norm(Cross(h, P(0, 1, 0)));
    Tube(m, pivot, Mix(pivot, head, 0.5f), head, 0.14f, 0.14f, 0x7A4A22, 0.3f, 8, 10);
    for (int k = 1; k < 7; k++) {
        P3 q = Mix(pivot, head, k * 0.06f);
        Tube(m, q, q + h * 0.04f, q + h * 0.08f, 0.165f, 0.165f, 0x3A2012, 0.2f, 2, 10);
    }
    struct Drum {                           // kepala palu: silinder bersegi dengan tutup
        static void Add(Mesh& m, P3 c, P3 ax, float half, float r, unsigned rgb) {
            P3 s = Norm(Cross(ax, P(0, 1, 0))), t = Cross(ax, s);
            static const float Rr[6] = { 0.01f, 0.85f, 1, 1, 0.85f, 0.01f }, Zz[6] = { -1, -1, -0.82f, 0.82f, 1, 1 };
            Surf(m, 8, 5, [&](float u, float v) {
                int j = (int)(v * 5 + 0.5f); float a = u * 6.2831853f + 0.3927f;
                return c + ax * (Zz[j] * half) + (s * cosf(a) + t * sinf(a)) * (r * Rr[j]);
            }, Skin{ rgb, 0.14f }, 0.8f);
        }
    };
    Drum::Add(m, head, axis, 0.95f, 0.55f, 0x8890A0);
    Drum::Add(m, head + axis * 0.95f, axis, 0.14f, 0.66f, 0xD8A830);
    Drum::Add(m, head - axis * 0.95f, axis, 0.14f, 0.66f, 0xD8A830);
    Drum::Add(m, head, axis, 0.2f, 0.6f, 0xD8A830);
}

static void Sword(Mesh& m, P3 tip) {
    Mat material(MAT_METAL);
    static const float W[5] = { 0, 0.2f, 0.2f, 0.17f, 0.17f }, Z[5] = { 0, 0.45f, 1.2f, 2.1f, 2.2f };
    Surf(m, 4, 4, [&](float u, float v) {
        int j = (int)(v * 4 + 0.5f), i = (int)(u * 4 + 0.5f) % 4;
        static const float X[4] = { 1, 0, -1, 0 }, Y[4] = { 0, 1, 0, -1 };
        return tip + P(X[i] * W[j] * 1.5f, Y[i] * W[j] * 0.4f, Z[j]);
    }, Solid{ 0xD8E4F8 }, 1.0f);
    Tube(m, tip + P(-0.75f, 0, 2.4f), tip + P(0, 0, 2.1f), tip + P(0.75f, 0, 2.4f), 0.11f, 0.11f, 0xD8A830, 0.8f, 12, 10);
    Tube(m, tip + P(0, 0, 2.2f), tip + P(0, 0, 2.5f), tip + P(0, 0, 2.85f), 0.09f, 0.09f, 0x582818, 0.3f);
    Ball(m, tip + P(0, 0, 2.98f), 0.17f, 0.17f, 0.17f, 0xD8A830, 0.9f);
    Ball(m, tip + P(0, -0.13f, 2.18f), 0.1f, 0.08f, 0.1f, 0x40C0FF, 1.0f, true);
}

static void Crystal(Mesh& m, P3 base, P3 top, float r, unsigned rgb) {
    P3 ax = top - base, s = Norm(Cross(ax, P(0, 1, 0.2f))), t = Norm(Cross(ax, s));
    for (int i = 0; i < 6; i++) {
        float a = i * 1.0472f, b = a + 1.0472f;
        P3 p = base + ax * 0.6f + (s * cosf(a) + t * sinf(a)) * r, q = base + ax * 0.6f + (s * cosf(b) + t * sinf(b)) * r;
        P3 ends[2] = { base, top };
        for (int e = 0; e < 2; e++) {
            unsigned c = Shade(Norm(Cross(p - ends[e], q - ends[e])), rgb, 1.0f, false, 0.9f);
            MTri tri = { { p, q, ends[e] }, { c, c, e ? 0xF0FFFFFF : c } };
            m.push_back(tri);
        }
    }
}

static float VNoise(float x, float y) {     // noise halus (tidak kotak-kotak)
    int ix = (int)floorf(x), iy = (int)floorf(y);
    float fx = x - ix, fy = y - iy;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    float a = Hash(ix, iy) + (Hash(ix + 1, iy) - Hash(ix, iy)) * fx;
    float b = Hash(ix, iy + 1) + (Hash(ix + 1, iy + 1) - Hash(ix, iy + 1)) * fx;
    return a + (b - a) * fy;
}
static unsigned Ramp(unsigned a, unsigned b, float t) {
    if (t < 0) t = 0; if (t > 1) t = 1;
    unsigned o = 0;
    for (int s = 0; s <= 16; s += 8) o |= (unsigned)(((a >> s) & 255) + ((float)((b >> s) & 255) - ((a >> s) & 255)) * t) << s;
    return o;
}
// piringan cairan dengan warna per titik
template <class F>
static void Disk(Mesh& m, float r, int na, int nr, F vert) {
    na = (int)(na * (0.4f + 0.6f * g_detail)); nr = (int)(nr * (0.4f + 0.6f * g_detail));
    static std::vector<P3> p; static std::vector<unsigned> c;
    p.resize((na + 1) * (nr + 1)); c.resize(p.size());
    for (int j = 0; j <= nr; j++)
        for (int i = 0; i <= na; i++) {
            float a = i * 6.2831853f / na, d = (float)j / nr;
            p[j * (na + 1) + i] = vert(a, d, r, c[j * (na + 1) + i]);
        }
    for (int j = 0; j < nr; j++)
        for (int i = 0; i < na; i++) {
            int a = j * (na + 1) + i, b = a + 1, d = a + na + 1, e = d + 1;
            MTri t1 = { { p[a], p[b], p[d] }, { c[a], c[b], c[d] } }, t2 = { { p[b], p[e], p[d] }, { c[b], c[e], c[d] } };
            m.push_back(t1); m.push_back(t2);
        }
}
// air berpusar: buih spiral, kilau matahari, tepi memudar
static void Water(Mesh& m, float r, float t) {
    Disk(m, r, 48, 14, [t](float a, float d, float r, unsigned& col) {
        float swirl = a * 3 + d * 9 - t * 5;
        float wave = sinf(swirl) * 0.055f * d + sinf(d * 17 - t * 8) * 0.025f;
        unsigned rgb = Ramp(0x021428, 0x1C9CC8, d * 0.9f + sinf(swirl) * 0.25f);
        float foam = sinf(swirl + sinf(a * 5 + t * 2) * 0.6f); foam = foam > 0.55f ? (foam - 0.55f) * 2.2f : 0;
        rgb = Ramp(rgb, 0xD8F8FF, foam * d + (d > 0.88f ? (d - 0.88f) * 7 : 0));
        float spark = VNoise(cosf(a) * d * 9 + t * 1.7f, sinf(a) * d * 9 - t);
        if (spark > 0.78f) rgb = Ramp(rgb, 0xFFFFFF, (spark - 0.78f) * 4.5f);
        float alpha = d > 0.9f ? (1 - d) * 9 : 0.94f;
        col = ((unsigned)(alpha * 255) << 24) | rgb;
        return P(cosf(a) * d * r, sinf(a) * d * r, 0.09f + wave - (1 - d) * (1 - d) * 0.05f);
    });
}
static void LavaPool(Mesh& m, float r, float t) {
    Disk(m, r, 44, 12, [t](float a, float d, float r, unsigned& col) {
        float x = cosf(a) * d * 4, y = sinf(a) * d * 4;
        float n = VNoise(x + t * 0.5f, y - t * 0.35f) * 0.65f + VNoise(x * 2.3f - t * 0.8f, y * 2.3f) * 0.35f;
        unsigned rgb = n < 0.45f ? Ramp(0x3A0600, 0xC02800, (n - 0.2f) * 4) : n < 0.62f ? Ramp(0xC02800, 0xFF8A00, (n - 0.45f) * 6)
                                                                                 : Ramp(0xFF8A00, 0xFFF4A0, (n - 0.62f) * 5);
        col = 0xFF000000u | rgb;
        return P(cosf(a) * d * r, sinf(a) * d * r, 0.07f + (n - 0.5f) * 0.14f);
    });
    Mat material(MAT_ROCK);
    for (int i = 0; i < 14; i++) {
        float a = i * 6.2831853f / 14;
        Ball(m, P(cosf(a) * r, sinf(a) * r, 0.05f), 0.32f, 0.32f, 0.18f + Hash(i, 3) * 0.25f, 0x3A2620, 0.1f, false, 0.7f, 8);
    }
}
// rantai: mata rantai berbentuk cincin, selang-seling tegak dan datar
static void Chain(Mesh& m, P3 a, P3 b, float sag, unsigned rgb) {
    Mat material(MAT_METAL);
    P3 d = b - a;
    int n = (int)(sqrtf(Dot(d, d)) / 0.19f);
    if (n < 2) return;
    if (n > 18) n = 18;
    float len = sqrtf(Dot(d, d)) / n;
    for (int i = 0; i < n; i++) {
        float u = (i + 0.5f) / n;
        P3 c = a + d * u + P(0, 0, -sag * sinf(3.14159265f * u));
        P3 dir = Norm(d + P(0, 0, -sag * 3.14159265f * cosf(3.14159265f * u)));
        P3 s = Norm(Cross(dir, fabsf(dir.z) < 0.9f ? P(0, 0, 1) : P(1, 0, 0))), w = Cross(dir, s);
        if (i & 1) s = w;
        P3 up = Norm(Cross(dir, s));
        Surf(m, 8, 4, [&](float uu, float vv) {
            float t1 = uu * 6.2831853f, t2 = vv * 6.2831853f;
            P3 ring = dir * (cosf(t1) * len * 0.66f) + s * (sinf(t1) * len * 0.42f);
            P3 out = Norm(dir * cosf(t1) + s * sinf(t1));
            return c + ring + (out * cosf(t2) + up * sinf(t2)) * 0.028f;
        }, Solid{ rgb }, 0.9f);
    }
}
static void Spike(Mesh& m, P3 base, P3 tip, float r, unsigned rgb, float gloss = 0.5f) {
    Tube(m, base, Mix(base, tip, 0.5f), tip, r, 0.005f, rgb, gloss, 4, 6);
}

static void Tombstone(Mesh& m, float up) {
    Mat material(MAT_ROCK);
    Surf(m, 16, 8, [&](float u, float v) {
        float a = u * 3.14159265f, x = -cosf(a) * 0.65f, top = (1.15f + sinf(a) * 0.5f) * up;
        return P(x, 0.6f, top * v);
    }, Skin{ 0x8A929C, 0.4f }, 0.15f);
    Surf(m, 16, 2, [&](float u, float v) {
        float a = u * 3.14159265f;
        return P(-cosf(a) * 0.65f, 0.6f + v * 0.3f, (1.15f + sinf(a) * 0.5f) * up);
    }, Skin{ 0x6A727C, 0.4f }, 0.15f);
    Tube(m, P(0, 0.57f, 0.45f * up), P(0, 0.57f, 0.85f * up), P(0, 0.57f, 1.3f * up), 0.055f, 0.055f, 0x30343C);
    Tube(m, P(-0.28f, 0.57f, 1.05f * up), P(0, 0.57f, 1.05f * up), P(0.28f, 0.57f, 1.05f * up), 0.055f, 0.055f, 0x30343C);
    Ball(m, P(0, 0.2f, 0), 0.95f, 0.6f, 0.2f * up, 0x4A3424, 0, false, 0.4f);
}
