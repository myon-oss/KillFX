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
    float rim = 1 - fabsf(Dot(n, view)); rim = rim * rim * rim;
    const float back[3] = { 70, 95, 140 };       // cahaya tepi kebiruan seperti film
    float k = glow ? 1.0f : 0.14f + 0.92f * d;
    float c[3] = { (float)((rgb >> 16) & 255), (float)((rgb >> 8) & 255), (float)(rgb & 255) };
    unsigned out = (unsigned)(alpha * 255) << 24;
    for (int i = 0; i < 3; i++) {
        float v = c[i] * k + (glow ? 0 : s * 230 + rim * back[i]);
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
    if (g_detail < 0.99f) {                 // tabung ikut disederhanakan agar ringan
        const float k = 0.25f + g_detail * 0.7f;
        seg = (int)(seg * k + 0.5f); if (seg < 3) seg = 3;
        sides = (int)(sides * k + 0.5f); if (sides < 4) sides = 4;
    }
    Surf(m, sides, seg, [&](float u, float v) {
        P3 d = Norm(Bez(a, b, c, v < 0.98f ? v + 0.02f : 1) - Bez(a, b, c, v < 0.02f ? 0 : v - 0.02f));
        P3 s = Norm(Cross(d, fabsf(d.z) < 0.9f ? P(0, 0, 1) : P(1, 0, 0))), t = Cross(d, s);
        float r = r0 + (r1 - r0) * v, ang = u * 6.2831853f;
        return Bez(a, b, c, v) + (s * cosf(ang) + t * sinf(ang)) * r;
    }, Skin{ rgb, 0.16f }, gloss);
}

// ------------------------------------------------------------------ model
static void Spike(Mesh& m, P3 base, P3 tip, float r, unsigned rgb, float gloss = 0.5f) {
    Tube(m, base, Mix(base, tip, 0.5f), tip, r, 0.005f, rgb, gloss, 4, 6);
}
static void Glow(Mesh& m, P3 a, P3 b, P3 c, float r, unsigned rgb) {       // urat menyala
    Surf(m, 5, 6, [&](float u, float v) {
        P3 d = Norm(c - a), s = Norm(Cross(d, P(0, 1, 0))), t = Cross(d, s);
        return Bez(a, b, c, v) + (s * cosf(u * 6.2831853f) + t * sinf(u * 6.2831853f)) * (r * sinf(3.14159f * (0.05f + 0.9f * v)));
    }, Solid{ rgb }, 0, true);
}
static void Octopus(Mesh& m, float t, float rise) {
    Mat material(MAT_SKIN);
    const unsigned skin = 0x2C2440, belly = 0x8A6A74;
    P3 head = P(0, 1.7f, -0.9f + rise * 1.9f);
    Surf(m, 22, 18, [&](float u, float v) {                                     // mantel memanjang berkerut
        float a = u * 6.2831853f, b = (v - 0.5f) * 3.14159265f, wr = 1 + 0.07f * sinf(a * 9) * cosf(b) + 0.04f * sinf(b * 14);
        float up = sinf(b) > 0 ? sinf(b) : 0;
        return head + P(cosf(a) * cosf(b) * 0.82f * wr * (1 - up * 0.25f), sinf(a) * cosf(b) * 0.78f * wr + up * up * 0.85f, sinf(b) * 1.25f);
    }, Skin{ skin, 0.55f }, 0.7f);
    for (int s = -1; s <= 1; s += 2) {
        P3 e = head + P(s * 0.4f, -0.66f, -0.1f);
        Ball(m, e, 0.2f, 0.12f, 0.15f, 0x0C0610, 0.9f, false, 0, 10);
        Ball(m, e + P(0, -0.1f, 0), 0.12f, 0.04f, 0.085f, 0xE8A010, 0, true, 0, 10);
        Ball(m, e + P(0, -0.14f, 0), 0.022f, 0.012f, 0.075f, 0x000000, 0, true, 0, 6);
        Tube(m, e + P(-s * 0.2f, -0.06f, 0.08f), e + P(s * 0.02f, -0.18f, 0.2f), e + P(s * 0.3f, 0.02f, 0.27f), 0.085f, 0.04f, skin, 0.5f, 7, 7);    // kelopak garang
    }
    for (int j = 0; j < 8; j++) {
        float a = j * 6.2831853f / 8 + 0.3f, w = sinf(t * 3.6f + j * 1.7f);
        P3 root = P(cosf(a) * 1.45f, sinf(a) * 1.45f + 0.2f, -0.25f);
        P3 mid = P(cosf(a + w * 0.2f) * (2.35f + w * 0.3f), sinf(a + w * 0.2f) * (2.35f + w * 0.3f), (2.3f + (j % 3) * 0.3f) * rise);
        P3 tip = P(cosf(a + 1.1f + w * 0.4f) * 0.75f, sinf(a + 1.1f + w * 0.4f) * 0.75f, (0.4f + (j % 3) * 0.75f) * rise);
        Tube(m, root, mid, tip, 0.3f, 0.012f, skin, 0.75f, 18, 9);
        for (int k = 1; k < 9; k++) {                                          // penghisap
            float v = k / 9.5f, r = 0.085f * (1.05f - v);
            P3 q = Bez(root, mid, tip, v);
            Ball(m, q + Norm(P(-q.x, -q.y - 1.5f, -0.4f)) * (0.3f * (1 - v) + 0.02f), r, r * 0.6f, r, belly, 0.6f, false, 0, 6);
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
    const unsigned hide = 0x3A1512, deep = 0x1C0A09, horn = 0x4A4038, claw = 0x151010, ember = 0xFF5A08, bone = 0xB8AC8C;
    const float breathe = 1 + 0.04f * sinf(t * 5);
    // inti membara di balik tulang rusuk
    Ball(m, c + P(0, 0.02f, 0.62f), 0.26f, 0.18f, 0.36f, 0xC02800, 0, true, 0.25f, 12);
    Tube(m, c + P(0, 0.22f, -0.45f), c + P(0, 0.42f, 0.5f), c + P(0, 0.12f, 1.28f), 0.14f, 0.12f, deep, 0.3f, 10, 8);    // tulang belakang
    for (int i = 0; i < 6; i++) {                                              // duri punggung
        P3 q = Bez(c + P(0, 0.22f, -0.45f), c + P(0, 0.42f, 0.5f), c + P(0, 0.12f, 1.28f), 0.2f + i * 0.14f);
        Spike(m, q, q + P(0, 0.34f, 0.2f), 0.07f, horn, 0.6f);
    }
    for (int s = -1; s <= 1; s += 2) {
        for (int i = 0; i < 5; i++) {                                          // rusuk
            float z = 0.98f - i * 0.17f, w = (0.52f - i * i * 0.012f) * breathe;
            Tube(m, c + P(s * 0.06f, 0.24f, z + 0.1f), c + P(s * w * 1.25f, -0.02f, z), c + P(s * 0.04f, -0.29f, z - 0.12f), 0.062f, 0.038f, hide, 0.45f, 9, 6);
        }
        Tube(m, c + P(s * 0.05f, -0.24f, 1.12f), c + P(s * 0.38f, -0.36f, 1.12f), c + P(s * 0.66f, -0.05f, 1.0f), 0.17f, 0.13f, hide, 0.35f, 7, 8);   // dada/bahu
        Tube(m, c + P(s * 0.1f, 0.1f, 1.48f), c + P(s * 0.34f, 0.14f, 1.2f), c + P(s * 0.72f, 0.04f, 1.04f), 0.12f, 0.11f, deep, 0.3f, 7, 8);          // trapezius
        Tube(m, c + P(s * 0.16f, -0.1f, 0.35f), c + P(s * 0.3f, -0.12f, -0.05f), c + P(s * 0.12f, -0.05f, -0.45f), 0.085f, 0.07f, hide, 0.35f, 6, 7);  // otot perut
        // kaki bersendi terbalik
        P3 hip = c + P(s * 0.22f, 0.05f, -0.5f), knee = hip + P(s * 0.3f, -0.55f, -0.55f), hock = knee + P(s * 0.05f, 0.55f, -0.45f), toe = hock + P(0, -0.2f, -0.65f);
        Tube(m, hip, Mix(hip, knee, 0.4f) + P(s * 0.12f, -0.05f, 0), knee, 0.24f, 0.11f, hide, 0.3f, 8, 8);
        Tube(m, knee, Mix(knee, hock, 0.5f) + P(0, 0.1f, 0), hock, 0.12f, 0.07f, deep, 0.3f, 6, 7);
        Tube(m, hock, Mix(hock, toe, 0.5f), toe, 0.08f, 0.05f, deep, 0.3f, 5, 6);
        for (int f = -1; f <= 1; f++) Spike(m, toe, toe + P(f * 0.14f, -0.28f, -0.12f), 0.05f, claw, 0.8f);
        Glow(m, c + P(s * 0.52f, -0.28f, 1.08f), c + P(s * 0.25f, -0.4f, 0.9f), c + P(s * 0.06f, -0.32f, 0.72f), 0.018f, ember);
    }
    Tube(m, c + P(0, -0.2f, -0.35f), c + P(0, -0.05f, -0.55f), c + P(0, 0.15f, -0.6f), 0.2f, 0.2f, deep, 0.2f, 5, 9);     // panggul

    // kepala tengkorak
    P3 head = c + P(sinf(t * 2.3f) * 0.04f, -0.3f, 1.62f);
    Tube(m, c + P(0, 0.05f, 1.2f), c + P(0, -0.02f, 1.5f), head + P(0, 0.06f, -0.02f), 0.17f, 0.13f, deep, 0.3f, 6, 8);
    Ball(m, head + P(0, 0.05f, 0.08f), 0.23f, 0.27f, 0.24f, hide, 0.45f, false, 0.05f, 16);
    Tube(m, head + P(0, -0.1f, 0.02f), head + P(0, -0.3f, -0.03f), head + P(0, -0.37f, -0.13f), 0.13f, 0.065f, hide, 0.4f, 5, 8);   // moncong
    float jaw = 0.12f + 0.1f * fabsf(sinf(t * 3.4f));
    for (int s = -1; s <= 1; s += 2) {
        Tube(m, head + P(s * 0.01f, -0.3f, 0.08f), head + P(s * 0.16f, -0.3f, 0.09f), head + P(s * 0.27f, -0.1f, 0.2f), 0.058f, 0.035f, deep, 0.5f, 7, 6);   // alis menukik
        Ball(m, head + P(s * 0.11f, -0.2f, 0.035f), 0.078f, 0.05f, 0.052f, 0x050000, 0, true, 0, 9);                           // rongga mata
        Ball(m, head + P(s * 0.105f, -0.262f, 0.028f), 0.034f, 0.016f, 0.02f, 0xFFC020, 0, true, 0, 8);                        // pupil
        Tube(m, head + P(s * 0.2f, -0.12f, -0.03f), head + P(s * 0.2f, -0.2f, -0.12f), head + P(s * 0.08f, -0.3f, -0.17f), 0.05f, 0.03f, hide, 0.4f, 5, 6);  // tulang pipi
        Tube(m, head + P(s * 0.17f, 0.02f, -0.1f), head + P(s * 0.17f, -0.14f, -0.28f - jaw), head + P(s * 0.01f, -0.34f, -0.24f - jaw), 0.06f, 0.04f, deep, 0.3f, 7, 6);   // rahang bawah
        for (int f = 0; f < 4; f++) {                                          // taring
            float x = s * (0.02f + f * 0.036f), len = f == 2 ? 0.16f : 0.07f;
            Spike(m, head + P(x, -0.36f + f * 0.025f, -0.15f), head + P(x, -0.37f + f * 0.025f, -0.15f - len), 0.018f, bone, 0.8f);
            Spike(m, head + P(x, -0.33f + f * 0.03f, -0.26f - jaw), head + P(x, -0.34f + f * 0.03f, -0.26f - jaw + len * 0.8f), 0.016f, bone, 0.8f);
        }
        // tanduk melengkung berbuku-buku
        P3 h0 = head + P(s * 0.15f, 0.06f, 0.24f), h1 = head + P(s * 0.72f, 0.22f, 0.5f), h2 = head + P(s * 0.66f, -0.3f, 1.02f);
        Tube(m, h0, h1, h2, 0.125f, 0.008f, horn, 0.7f, 14, 8);
        for (int i = 1; i < 7; i++) {
            P3 q = Bez(h0, h1, h2, i * 0.11f);
            Tube(m, q, Bez(h0, h1, h2, i * 0.11f + 0.012f), Bez(h0, h1, h2, i * 0.11f + 0.025f), 0.14f - i * 0.016f, 0.135f - i * 0.016f, deep, 0.5f, 2, 8);
        }
        Spike(m, head + P(s * 0.2f, 0.12f, 0.08f), head + P(s * 0.52f, 0.34f, 0.12f), 0.055f, horn, 0.6f);
        // lengan panjang berotot kurus
        P3 sh = c + P(s * 0.72f, 0.02f, 0.98f), hand = s < 0 ? handL : handR, el = Mix(sh, hand, 0.45f) + P(s * 0.75f, 0.05f, -0.2f);
        Ball(m, sh, 0.21f, 0.2f, 0.22f, hide, 0.35f, false, 0.12f, 12);
        Tube(m, sh, Mix(sh, el, 0.45f) + P(s * 0.14f, -0.05f, 0.06f), el, 0.13f, 0.075f, hide, 0.35f, 9, 8);
        Tube(m, el, Mix(el, hand, 0.35f) + P(s * 0.1f, -0.08f, 0), hand, 0.14f, 0.06f, hide, 0.35f, 9, 8);
        Spike(m, el, el + P(s * 0.34f, 0.18f, -0.1f), 0.075f, horn, 0.6f);
        Glow(m, el + P(0, -0.1f, 0.02f), Mix(el, hand, 0.45f) + P(s * 0.08f, -0.21f, 0), hand + P(0, -0.08f, 0), 0.016f, ember);
        Ball(m, hand, 0.1f, 0.09f, 0.11f, deep, 0.4f, false, 0.1f, 9);
        for (int f = 0; f < 4; f++) {                                          // jari bercakar
            P3 base = hand + P(-s * 0.04f, -0.03f, 0.12f - f * 0.08f), mid = base + P(-s * 0.2f, -0.13f, (1.5f - f) * 0.06f), tip = mid + P(-s * 0.14f, 0.06f, -0.03f);
            Tube(m, base, Mix(base, mid, 0.5f) + P(0, -0.04f, 0), mid, 0.045f, 0.028f, deep, 0.4f, 4, 6);
            Spike(m, mid, tip + P(-s * 0.08f, 0.1f, -0.06f), 0.032f, claw, 0.9f);
        }
        // sayap koyak
        float flap = sinf(t * 4.2f) * 0.35f;
        P3 root = c + P(s * 0.22f, 0.34f, 0.95f), elb = c + P(s * 1.25f, 0.55f, 2.0f + flap * 0.5f), wr = c + P(s * 2.2f, 0.62f + flap * 0.25f, 2.55f + flap);
        Tube(m, root, Mix(root, elb, 0.5f) + P(0, 0, 0.3f), elb, 0.12f, 0.075f, deep, 0.3f, 8, 7);
        Tube(m, elb, Mix(elb, wr, 0.5f) + P(0, 0, 0.2f), wr, 0.075f, 0.055f, deep, 0.3f, 7, 7);
        Spike(m, wr, wr + P(s * 0.12f, -0.1f, 0.5f), 0.06f, horn, 0.8f);
        P3 tips[5] = { c + P(s * 3.9f, 0.7f + flap, 2.0f + flap * 1.3f), c + P(s * 3.35f, 0.66f, 0.85f + flap), c + P(s * 2.45f, 0.6f, 0.1f + flap * 0.6f),
                       c + P(s * 1.4f, 0.52f, -0.15f), c + P(s * 0.3f, 0.36f, -0.05f) };
        for (int i = 0; i < 4; i++) Tube(m, wr, Mix(wr, tips[i], 0.5f) + P(0, 0, 0.28f), tips[i], 0.045f, 0.006f, deep, 0.3f, 8, 5);
        for (int i = 0; i < 4; i++) {
            size_t from = m.size();
            Surf(m, g_detail < 0.99f ? 6 : 8, g_detail < 0.99f ? 6 : 8, [&](float u, float v) {
                P3 a = Mix(wr, tips[i], v), b = Mix(i == 3 ? root : wr, tips[i + 1], v), q = Mix(a, b, u);
                float hang = sinf(u * 3.14159f);
                return q + (wr - q) * (hang * 0.34f * v * v * v) + P(0, hang * 0.16f, 0);
            }, Skin{ 0x3E0E0C, 0.45f }, 0.12f);
            for (size_t k = from + 9; k < m.size(); k++)                        // lubang robek
                if (Hash((int)(k - from) / 3, i * 7 + 3) > 0.93f) { m[k] = m.back(); m.pop_back(); }
        }
    }
    P3 t0 = c + P(0, 0.2f, -0.6f), t1 = c + P(1.7f, 0.5f, -1.8f), t2 = c + P(1.6f + sinf(t * 3) * 0.3f, -0.2f, -0.2f);
    Tube(m, t0, t1, t2, 0.13f, 0.025f, hide, 0.3f, 16, 8);
    Spike(m, t2, t2 + Norm(t2 - t1) * 0.35f, 0.09f, horn, 0.8f);
}

static void Ufo(Mesh& m, P3 c, float t) {
    Mat material(MAT_METAL);
    static const float R[7] = { 0.02f, 0.75f, 1.75f, 2.0f, 1.6f, 0.75f, 0.55f }, Z[7] = { -0.55f, -0.45f, -0.12f, 0, 0.16f, 0.42f, 0.45f };
    Surf(m, 36, 6, [&](float u, float v) {
        int j = (int)(v * 6 + 0.5f); float a = u * 6.2831853f + t * 2;
        return c + P(cosf(a) * R[j], sinf(a) * R[j], Z[j]);
    }, [](float u, float v) -> unsigned { int k = (int)(u * 36); return v > 0.4f && v < 0.6f ? 0x606878 : (k % 3 ? 0x70788A : 0x4C5466); }, 0.9f);
    Surf(m, 22, 8, [&](float u, float v) {
        float a = u * 6.2831853f, b = v * 1.5707963f;
        return c + P(cosf(a) * cosf(b) * 0.65f, sinf(a) * cosf(b) * 0.65f, 0.43f + sinf(b) * 0.55f);
    }, Solid{ 0x2A7A90 }, 1.0f);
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
    Drum::Add(m, head, axis, 0.95f, 0.55f, 0x454B58);
    Drum::Add(m, head + axis * 0.95f, axis, 0.14f, 0.66f, 0x8A6C2C);
    Drum::Add(m, head - axis * 0.95f, axis, 0.14f, 0.66f, 0x8A6C2C);
    Drum::Add(m, head, axis, 0.2f, 0.6f, 0x8A6C2C);
    for (int k = -2; k <= 2; k++) {                                             // rune menyala
        P3 q = head + axis * (k * 0.3f) + P(0, -0.56f, 0);
        Glow(m, q + h * 0.22f, q + axis * 0.1f, q - h * 0.22f, 0.028f, 0x40C8FF);
    }
}

static void Sword(Mesh& m, P3 tip) {
    Mat material(MAT_METAL);
    static const float W[6] = { 0, 0.17f, 0.24f, 0.15f, 0.22f, 0.13f }, Z[6] = { 0, 0.55f, 0.95f, 1.45f, 1.95f, 2.3f };
    Surf(m, 4, 5, [&](float u, float v) {                                       // bilah bergerigi hitam
        int j = (int)(v * 5 + 0.5f), i = (int)(u * 4 + 0.5f) % 4;
        static const float X[4] = { 1, 0, -1, 0 }, Y[4] = { 0, 1, 0, -1 };
        return tip + P(X[i] * W[j] * 1.4f, Y[i] * W[j] * 0.35f, Z[j]);
    }, Solid{ 0x39404E }, 1.0f);
    Glow(m, tip + P(0, -0.09f, 0.25f), tip + P(0, -0.11f, 1.2f), tip + P(0, -0.08f, 2.2f), 0.035f, 0xFF3020);
    for (int s = -1; s <= 1; s += 2) {
        Tube(m, tip + P(0, 0, 2.35f), tip + P(s * 0.6f, 0, 2.2f), tip + P(s * 0.95f, 0, 2.7f), 0.13f, 0.01f, 0x6A5830, 0.9f, 10, 8);
        Spike(m, tip + P(s * 0.45f, 0, 2.3f), tip + P(s * 0.62f, 0, 1.9f), 0.07f, 0x2A2830, 0.9f);
    }
    Tube(m, tip + P(0, 0, 2.35f), tip + P(0, 0, 2.7f), tip + P(0, 0, 3.1f), 0.085f, 0.085f, 0x241410, 0.2f, 6, 8);
    Ball(m, tip + P(0, 0, 3.22f), 0.15f, 0.13f, 0.17f, 0x6A5830, 0.9f);
    Ball(m, tip + P(0, -0.14f, 2.33f), 0.09f, 0.06f, 0.09f, 0xFF2818, 0, true);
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
// retakan bumi: jurang gelap, celah menyala berdenyut, dan lempengan batu terangkat
static void Quad3(Mesh& m, P3 a, P3 b, P3 c, P3 d, unsigned ca, unsigned cb) {
    MTri x = { { a, b, c }, { ca, ca, cb } }, y = { { b, d, c }, { ca, cb, cb } };
    m.push_back(x); m.push_back(y);
}
static void Rift(Mesh& m, float r, float open, float t, unsigned glow) {
    const unsigned dark = 0xFF07040A, rim = 0xFF000000u | glow;
    const int arms = 9;
    for (int a = 0; a < arms; a++) {
        const float base = a * 6.2831853f / arms + (Hash(a, 2) - 0.5f) * 0.4f, reach = r * (0.7f + Hash(a, 5) * 0.6f) * open;
        P3 prev = P(cosf(base), sinf(base), 0) * (r * 0.4f * open);      // mulai dari tepi jurang
        float pw = 0.3f * open;
        for (int i = 1; i <= 7; i++) {
            const float u = i / 7.0f, ang = base + (Hash(a, i * 13) - 0.5f) * 0.55f, w = 0.3f * open * (1 - u);
            const float far_ = r * 0.4f * open + reach * 0.75f * u;
            const P3 q = P(cosf(ang) * far_, sinf(ang) * far_, 0);
            const P3 s = Norm(P(-(q.y - prev.y), q.x - prev.x, 0));
            const float pulse = 0.55f + 0.45f * sinf(t * 6 - u * 7 + a);
            const unsigned hot = 0xFF000000u | (Skin{ glow, 0 }(0, 0) & (pulse > 0.55f ? 0xFFFFFF : 0xBFBFBF));
            const P3 up1 = P(0, 0, 0.03f), up2 = P(0, 0, 0.05f), up3 = P(0, 0, 0.07f);
            Quad3(m, prev + s * (pw * 1.5f + 0.03f) + up1, q + s * (w * 1.5f + 0.02f) + up1, prev - s * (pw * 1.5f + 0.03f) + up1, q - s * (w * 1.5f + 0.02f) + up1, hot, hot);
            Quad3(m, prev + s * pw + up2, q + s * w + up2, prev - s * pw + up2, q - s * w + up2, dark, dark);
            Quad3(m, prev + s * (pw * 0.22f) + up3, q + s * (w * 0.22f) + up3, prev - s * (pw * 0.22f) + up3, q - s * (w * 0.22f) + up3, hot, 0xFFFFFFFF & rim);
            if (i == 4) {                               // cabang kecil
                const P3 e = q + P(cosf(ang + 1.0f), sinf(ang + 1.0f), 0) * (reach * 0.22f);
                const P3 bs = Norm(P(-(e.y - q.y), e.x - q.x, 0)) * (w * 0.6f);
                MTri br = { { q + bs + up2, q - bs + up2, e + up2 }, { rim, rim, dark } };
                m.push_back(br);
            }
            prev = q; pw = w;
        }
    }
    for (int i = 0; i < 12; i++) {                          // mulut jurang
        const float a = i * 0.5236f, b = a + 0.5236f, ra = r * 0.42f * open * (0.75f + Hash(i, 9) * 0.45f), rb = r * 0.42f * open * (0.75f + Hash((i + 1) % 12, 9) * 0.45f);
        const P3 p = P(cosf(a) * ra, sinf(a) * ra, 0.085f), q = P(cosf(b) * rb, sinf(b) * rb, 0.085f);
        MTri hole = { { P(0, 0, 0.085f), p, q }, { dark, dark, dark } };
        m.push_back(hole);
        Quad3(m, p, q, p * 1.16f + P(0, 0, -0.01f), q * 1.16f + P(0, 0, -0.01f), rim, 0x00000000u | glow);
    }
    Mat material(MAT_ROCK);
    for (int i = 0; i < 11; i++) {                          // lempengan batu mencuat miring
        const float a = i * 0.5712f + 0.25f, d = r * (0.55f + (i % 3) * 0.09f) * open, h = (0.12f + Hash(i, 4) * 0.3f) * open;
        const P3 c = P(cosf(a) * d, sinf(a) * d, 0), o = P(cosf(a), sinf(a), 0), s = P(-sinf(a), cosf(a), 0);
        const float w = 0.14f + Hash(i, 6) * 0.16f;
        const P3 v0 = c - s * w, v1 = c + s * w, v2 = c - s * (w * 0.6f) - o * 0.22f + P(0, 0, h), v3 = c + s * (w * 0.7f) - o * 0.18f + P(0, 0, h * 0.75f);
        const P3 back = c + o * 0.2f;
        const unsigned top = Shade(Norm(Cross(v1 - v0, v2 - v0)), 0x5A4C48, 0.1f, false, 1), side = Shade(o, 0x2C2224, 0.05f, false, 1);
        Quad3(m, v0, v1, v2, v3, side, rim);
        Quad3(m, v2, v3, back - s * (w * 0.5f), back + s * (w * 0.5f), top, top);
        MTri l = { { v0, v2, back - s * (w * 0.5f) }, { side, top, side } }, rr = { { v1, back + s * (w * 0.5f), v3 }, { side, side, top } };
        m.push_back(l); m.push_back(rr);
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
