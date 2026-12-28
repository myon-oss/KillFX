// Hiasan 3D senjata. Semua dibangun di ruang senjata (x = laras, z = atas) mengikuti bentuk model aslinya,
// jadi menempel di permukaan dan ikut bergerak persis seperti senjatanya.
#pragma once
#include "mesh3d.h"

struct GunShape { float x0, x1; float lo[32], hi[32], left[32], right[32]; };
struct GVert { P3 p, n; unsigned c; };
typedef std::vector<GVert> GunMesh;

// bentuk senjata dibagi 32 irisan sepanjang laras; idx = segitiga (4 angka 16-bit per segitiga)
static bool GunFromMesh(const float* v, int nv, const unsigned short* idx, int nt, GunShape& s) {
    float x0 = 1e9f, x1 = -1e9f;
    for (int i = 0; i < nv; i++) { if (v[i * 3] < x0) x0 = v[i * 3]; if (v[i * 3] > x1) x1 = v[i * 3]; }
    if (!(x1 - x0 > 0.05f && x1 - x0 < 4)) return false;
    s.x0 = x0; s.x1 = x1;
    for (int i = 0; i < 32; i++) { s.lo[i] = s.left[i] = 1e9f; s.hi[i] = s.right[i] = -1e9f; }
    auto add = [&](float x, float y, float z) {
        int i = (int)((x - x0) / (x1 - x0) * 31.0f + 0.5f);
        i = i < 0 ? 0 : i > 31 ? 31 : i;
        if (z < s.lo[i]) s.lo[i] = z;
        if (z > s.hi[i]) s.hi[i] = z;
        if (y < s.left[i]) s.left[i] = y;
        if (y > s.right[i]) s.right[i] = y;
    };
    for (int i = 0; i < nv; i++) add(v[i * 3], v[i * 3 + 1], v[i * 3 + 2]);
    for (int t = 0; idx && t < nt; t++)                     // model low-poly: telusuri juga sisi segitiganya
        for (int e = 0; e < 3; e++) {
            const int a = idx[t * 4 + e], b = idx[t * 4 + (e + 1) % 3];
            if (a >= nv || b >= nv) continue;
            for (int k = 1; k < 48; k++) {
                const float f = k / 48.0f;
                add(v[a * 3] + (v[b * 3] - v[a * 3]) * f, v[a * 3 + 1] + (v[b * 3 + 1] - v[a * 3 + 1]) * f, v[a * 3 + 2] + (v[b * 3 + 2] - v[a * 3 + 2]) * f);
            }
        }
    for (int i = 0; i < 32; i++) {                          // irisan kosong meniru tetangganya
        if (s.hi[i] >= s.lo[i]) continue;
        for (int d = 1; d < 32; d++) {
            const int j = i - d >= 0 && s.hi[i - d] >= s.lo[i - d] ? i - d : i + d < 32 && s.hi[i + d] >= s.lo[i + d] ? i + d : -1;
            if (j >= 0) { s.lo[i] = s.lo[j]; s.hi[i] = s.hi[j]; s.left[i] = s.left[j]; s.right[i] = s.right[j]; break; }
        }
    }
    return true;
}
static void DefaultGun(GunShape& s) {                        // pistol, dipakai pratinjau sebelum pegang senjata
    s.x0 = -0.06f; s.x1 = 0.26f;
    for (int i = 0; i < 32; i++) {
        const bool grip = i < 10;
        s.hi[i] = 0.09f; s.lo[i] = grip ? -0.07f : 0.035f; s.left[i] = -0.022f; s.right[i] = 0.022f;
    }
}

struct Cut { float cy, cz, ry, rz; };
// penampang bagian atas (slide / laras) di posisi x, dihaluskan antar irisan
static Cut Section(const GunShape& s, float x) {
    float f = (x - s.x0) / (s.x1 - s.x0) * 31.0f;
    f = f < 0 ? 0 : f > 31 ? 31 : f;
    Cut out = { 0, 0, 0, 0 };
    float weight = 0;
    for (int i = (int)f - 2; i <= (int)f + 3; i++) {
        const float w = 1 - fabsf(i - f) / 3;
        if (w <= 0 || i < 0 || i > 31) continue;
        float tall = s.hi[i] - s.lo[i], wide = (s.right[i] - s.left[i]) * 0.5f;
        if (tall > 0.075f) tall = 0.075f;
        if (tall < 0.02f) tall = 0.02f;
        if (wide > 0.06f) wide = 0.06f;
        if (wide < 0.01f) wide = 0.01f;
        out.cy += (s.left[i] + s.right[i]) * 0.5f * w; out.cz += (s.hi[i] - tall * 0.5f) * w;
        out.ry += wide * w; out.rz += tall * 0.5f * w; weight += w;
    }
    if (weight > 0) { out.cy /= weight; out.cz /= weight; out.ry /= weight; out.rz /= weight; }
    return out;
}
// titik di permukaan: ang 0 = sisi kanan, 1.57 = atas, 3.14 = sisi kiri
static P3 Hug(const GunShape& s, float x, float ang, float lift) {
    const Cut c = Section(s, x);
    const float a = cosf(ang), b = sinf(ang);
    return P(x, c.cy + (a < 0 ? -1.0f : 1.0f) * powf(fabsf(a), 0.6f) * (c.ry + lift), c.cz + (b < 0 ? -1.0f : 1.0f) * powf(fabsf(b), 0.6f) * (c.rz + lift));
}

static void GTri(GunMesh& m, const GVert& a, const GVert& b, const GVert& c) { m.push_back(a); m.push_back(b); m.push_back(c); }
// pipa halus lewat deretan titik (normal per titik supaya mengkilap mulus); warna bisa beda tiap ruas
static void Rod(GunMesh& m, const P3* p, const float* r, const unsigned* c, int n, int sides) {
    std::vector<GVert> prev, ring;
    P3 side = P(0, 0, 1);
    for (int i = 0; i < n; i++) {
        const P3 d = Norm(p[i < n - 1 ? i + 1 : i] - p[i > 0 ? i - 1 : i]);
        side = side - d * Dot(side, d);
        if (Dot(side, side) < 1e-4f) side = Cross(d, P(0, 1, 0));
        side = Norm(side);
        const P3 other = Cross(d, side);
        ring.clear();
        for (int k = 0; k <= sides; k++) {
            const float a = k * 6.2831853f / sides;
            const P3 nr = side * cosf(a) + other * sinf(a);
            const GVert v = { p[i] + nr * r[i], nr, c[i] };
            ring.push_back(v);
        }
        for (int k = 0; i && k < sides; k++) { GTri(m, prev[k], prev[k + 1], ring[k]); GTri(m, prev[k + 1], ring[k + 1], ring[k]); }
        prev = ring;
    }
}
static void Horn(GunMesh& m, P3 a, P3 mid, P3 tip, float r, unsigned c) {   // tanduk / bulu / cakar melengkung
    P3 p[7]; float rr[7]; unsigned cc[7];
    for (int i = 0; i < 7; i++) {
        const float f = i / 6.0f;
        p[i] = Mix(Mix(a, mid, f), Mix(mid, tip, f), f); rr[i] = r * (1 - f * 0.93f); cc[i] = c;
    }
    Rod(m, p, rr, cc, 7, 6);
}
static void Orb(GunMesh& m, P3 c, float rx, float ry, float rz, unsigned col) {
    for (int i = 0; i < 6; i++)
        for (int k = 0; k < 10; k++) {
            GVert q[4];
            for (int j = 0; j < 4; j++) {
                const float a = (i + j / 2) * 3.14159f / 6 - 1.5708f, b = (k + j % 2) * 6.2831853f / 10;
                const P3 n = P(cosf(a) * cosf(b), cosf(a) * sinf(b), sinf(a));
                q[j].p = c + P(n.x * rx, n.y * ry, n.z * rz); q[j].n = Norm(P(n.x / rx, n.y / ry, n.z / rz)); q[j].c = col;
            }
            GTri(m, q[0], q[1], q[2]); GTri(m, q[1], q[3], q[2]);
        }
}
static void Gem(GunMesh& m, P3 base, P3 top, float r, unsigned col) {       // kristal bersegi
    const P3 axis = Norm(top - base), s = Norm(Cross(axis, fabsf(axis.x) < 0.9f ? P(1, 0, 0) : P(0, 1, 0))), o = Cross(axis, s), mid = Mix(base, top, 0.4f);
    for (int i = 0; i < 5; i++) {
        const float a = i * 1.2566f, b = a + 1.2566f;
        const P3 p = mid + (s * cosf(a) + o * sinf(a)) * r, q = mid + (s * cosf(b) + o * sinf(b)) * r;
        const P3 ends[2] = { top, base };
        for (int e = 0; e < 2; e++) {
            P3 n = Norm(Cross(p - ends[e], q - ends[e]));
            if (Dot(n, p - mid) < 0) n = n * -1.0f;
            const GVert x = { ends[e], n, col }, y = { p, n, col }, z = { q, n, col };
            GTri(m, x, y, z);
        }
    }
}
static unsigned Dim(unsigned rgb, float k) {
    k = k < 0 ? 0 : k > 1 ? 1 : k;
    return 0xFF000000u | ((unsigned)(((rgb >> 16) & 255) * k) << 16) | ((unsigned)(((rgb >> 8) & 255) * k) << 8) | (unsigned)((rgb & 255) * k);
}
// garis menempel di permukaan, dari x0 ke x1, sudut berombak
static void Line(GunMesh& m, const GunShape& s, float x0, float x1, float ang, float wave, float waves, float lift, float r, unsigned col,
                 float pulse = 0, float t = 0) {
    P3 p[33]; float rr[33]; unsigned c[33];
    for (int i = 0; i <= 32; i++) {
        const float f = i / 32.0f;
        p[i] = Hug(s, x0 + (x1 - x0) * f, ang + sinf(f * waves * 6.2831853f) * wave, lift);
        rr[i] = r * (0.35f + 0.65f * sinf(3.14159f * (0.04f + 0.92f * f)));
        float light = 1;
        if (pulse > 0) { const float k = 0.5f + 0.5f * sinf((f * 1.6f - t * 1.1f) * 6.2831853f); light = 1 - pulse + pulse * k * k * k; }
        c[i] = Dim(col, light);
    }
    Rod(m, p, rr, c, 33, 5);
}

// skin 0..5; metal = bagian yang disinari, glow = bagian yang menyala
static void GunArt(GunMesh& metal, GunMesh& glow, int skin, const GunShape& s, float t) {
    const float L = s.x1 - s.x0, breathe = 0.5f + 0.5f * sinf(t * 2.2f);
    const float back = s.x0 + L * 0.12f, mid = s.x0 + L * 0.5f, front = s.x1 - L * 0.04f;
    if (skin == 0) {                        // damaskus: ukiran perak bersulur
        for (int side = 0; side < 2; side++) {
            const float a = side ? 3.14159f : 0;
            Line(metal, s, back, front, a, 0.55f, 2.5f, 0.001f, 0.0042f, 0xC8D0DC);
            Line(metal, s, back, front, a, -0.55f, 2.5f, 0.001f, 0.0030f, 0xC8A050);
            for (int i = 0; i < 6; i++) Orb(metal, Hug(s, back + (front - back) * i / 5.0f, a, 0.003f), 0.005f, 0.004f, 0.005f, 0xFFE8EEF8u);
        }
        Line(metal, s, back, front, 1.5708f, 0, 0, 0.002f, 0.005f, 0x9AA4B4);
    } else if (skin == 1) {                 // naga emas melilit laras, kepalanya di moncong
        const float a0 = s.x0 + L * 0.36f, a1 = s.x1 - L * 0.05f;
        P3 p[65]; float r[65]; unsigned c[65];
        for (int i = 0; i <= 64; i++) {
            const float f = i / 64.0f, ang = 1.5708f - (1 - f) * 12.566f;
            const float shine = 0.5f + 0.5f * sinf(f * 38 - t * 3);
            p[i] = Hug(s, a0 + (a1 - a0) * f, ang, 0.005f);
            r[i] = 0.0025f + 0.0085f * sinf(f * 1.5708f);
            c[i] = Dim(0xFFD870, 0.72f + 0.28f * shine);
        }
        Rod(metal, p, r, c, 65, 8);
        for (int i = 6; i < 62; i += 4) {                   // sirip punggung mengikuti gerak napas
            const Cut cut = Section(s, p[i].x);
            const P3 out = Norm(P(0, p[i].y - cut.cy, p[i].z - cut.cz));
            Horn(metal, p[i] + out * (r[i] * 0.6f), p[i] + out * (r[i] * 1.7f) - P(0.006f, 0, 0), p[i] + out * (r[i] * 2.1f) - P(0.016f, 0, 0), r[i] * 0.45f, 0xFFC04020u);
        }
        const P3 head = p[64] + P(0.012f, 0, 0.004f);
        const float jaw = 0.004f + 0.004f * breathe;
        Orb(metal, head, 0.022f, 0.015f, 0.013f, 0xFFF0C050u);
        Horn(metal, head + P(0.008f, 0, 0.002f), head + P(0.03f, 0, 0.004f), head + P(0.046f, 0, 0.001f), 0.009f, 0xFFF0C050u);
        Horn(metal, head + P(0.006f, 0, -0.007f), head + P(0.026f, 0, -0.01f - jaw), head + P(0.04f, 0, -0.008f - jaw), 0.006f, 0xFFD8A840u);
        for (int k = -1; k <= 1; k += 2) {
            Horn(metal, head + P(-0.008f, k * 0.009f, 0.008f), head + P(-0.03f, k * 0.016f, 0.026f), head + P(-0.054f, k * 0.02f, 0.026f), 0.0055f, 0xFFF4EAD0u);
            Horn(metal, head + P(0.034f, k * 0.008f, 0.001f), head + P(0.044f, k * 0.02f, 0.006f), head + P(0.028f, k * 0.032f, 0.016f), 0.0016f, 0xFFFFE090u);
            Orb(glow, head + P(0.01f, k * 0.0125f, 0.006f), 0.0042f, 0.0032f, 0.0036f, Dim(0xFF3818, 0.7f + 0.3f * breathe));
        }
    } else if (skin == 2) {                 // rel neon dengan denyut cahaya berjalan ke depan
        for (int k = 0; k < 3; k++) {
            const float a = k == 0 ? 0.25f : k == 1 ? 2.89f : 1.5708f;
            Line(metal, s, back, front, a, 0, 0, 0.001f, 0.0065f, 0x303846);
            Line(glow, s, back, front, a, 0, 0, 0.0065f, 0.0028f, 0x40E8FF, 0.75f, t);
        }
        for (int i = 0; i < 3; i++) {                        // cincin peredam di depan
            const float x = front - L * 0.035f - i * L * 0.065f;
            P3 p[25]; float r[25]; unsigned c[25];
            for (int k = 0; k <= 24; k++) { p[k] = Hug(s, x, k * 6.2831853f / 24, 0.006f); r[k] = 0.0038f; c[k] = 0xFF586478u; }
            Rod(metal, p, r, c, 25, 6);
            for (int k = 0; k <= 24; k++) { r[k] = 0.0016f; p[k] = Hug(s, x, k * 6.2831853f / 24, 0.0098f); c[k] = Dim(0x40E8FF, 0.35f + 0.65f * (0.5f + 0.5f * sinf(t * 7 + i * 2.1f))); }
            Rod(glow, p, r, c, 25, 4);
        }
    } else if (skin == 3) {                 // sisik naga bertumpuk dan sepasang tanduk
        for (int i = 0; i < 11; i++) {
            const float x = back + (front - back) * i / 11.0f, len = L * 0.11f;
            for (int k = -1; k <= 1; k++) {
                const float a = 1.5708f + k * 0.85f;
                const float big = k ? 0.75f : 1.0f;
                Horn(metal, Hug(s, x + len * 0.55f, a, 0.001f), Hug(s, x + len * 0.1f, a, 0.012f * big), Hug(s, x - len * 0.6f, a, 0.016f * big), 0.01f * big, i % 2 ? 0xFFB01820u : 0xFF801018u);
            }
            Orb(glow, Hug(s, x + len * 0.5f, 1.5708f, 0.006f), 0.0032f, 0.0032f, 0.0032f, Dim(0xFF7020, 0.4f + 0.6f * (0.5f + 0.5f * sinf(t * 3 - i * 0.6f))));
        }
        for (int k = -1; k <= 1; k += 2) {
            const float a = 1.5708f - k * 1.0f, x = front - L * 0.08f;
            Horn(metal, Hug(s, x, a, 0.0f), Hug(s, x + L * 0.02f, a, 0.045f), Hug(s, x - L * 0.2f, a, 0.05f), 0.01f, 0xFFF0C060u);
            Line(glow, s, back, front, k > 0 ? -0.25f : 3.39f, 0.18f, 3, 0.002f, 0.0022f, 0xFF5010, 0.6f, t);
        }
    } else if (skin == 4) {                 // obsidian: rumpun kristal tumbuh dari badan senjata
        for (int i = 0; i < 16; i++) {
            const float f = (i * 7 % 16) / 16.0f, x = back + (front - back) * f;
            const float a = 1.5708f + ((i % 3) - 1) * 0.75f, len = 0.018f + Hash(i, 41) * 0.032f;
            const P3 base = Hug(s, x, a, -0.002f), out = Norm(Hug(s, x, a, 0.05f) - base);
            const P3 tip = base + out * len - P(len * (0.55f + Hash(i, 42) * 0.4f), 0, 0);
            Gem(metal, base, tip, len * 0.2f, i % 3 ? 0xFF6A34B0u : 0xFF2C1848u);
            Orb(glow, Mix(base, tip, 0.97f), 0.0026f, 0.0026f, 0.0026f, Dim(0xC080FF, 0.3f + 0.7f * (0.5f + 0.5f * sinf(t * 2.4f + i))));
        }
        for (int k = 0; k < 2; k++) Line(glow, s, back, front, k ? 3.14159f : 0, 0.5f, 3.5f, 0.0015f, 0.0024f, 0xA850FF, 0.65f, t);
    } else {                                // sayap malaikat terlipat di kedua sisi
        for (int k = -1; k <= 1; k += 2) {
            const float a = k > 0 ? 0.15f : 2.99f;
            const P3 root = Hug(s, mid + L * 0.17f, a, 0.004f);
            for (int i = 0; i < 7; i++) {
                const float f = i / 6.0f, flex = sinf(t * 2.2f - f * 1.2f) * 0.006f;
                const float len = L * (0.6f - f * 0.3f);
                const P3 start = root - P(L * 0.04f * f, 0, 0.004f * i);
                const P3 tip = start + P(-len, k * (0.028f - f * 0.012f + flex), 0.055f - f * 0.075f + flex);
                Horn(metal, start, Mix(start, tip, 0.5f) + P(0, k * 0.012f, 0.028f - f * 0.01f), tip, 0.0095f - f * 0.003f, i % 2 ? 0xFFFFF4DCu : 0xFFF0F4FFu);
            }
            Orb(metal, root, 0.014f, 0.007f, 0.014f, 0xFFF0C050u);
            Orb(glow, root + P(0, k * 0.0065f, 0), 0.0065f, 0.0035f, 0.0065f, Dim(0x60C8FF, 0.6f + 0.4f * breathe));
            Line(metal, s, back, front, a, 0, 0, 0.001f, 0.0032f, 0xF0C050);
        }
    }
}
// cahaya logam: matahari + kilap + pinggiran terang, dihitung dalam ruang senjata
static unsigned GunLit(const GVert& v, P3 light, P3 eye) {
    const P3 view = Norm(eye - v.p);
    P3 n = v.n;
    if (Dot(n, view) < 0) n = n * -1.0f;
    const float d = Dot(n, light), diff = 0.42f + 0.58f * (d > 0 ? d : 0);
    float h = Dot(n, Norm(light + view));
    h = h > 0 ? h : 0;
    const float h2 = h * h, h4 = h2 * h2, h8 = h4 * h4, spec = h8 * h8 * h4 * 210;
    float rim = 1 - Dot(n, view);
    rim = rim * rim * rim * 0.45f;
    unsigned o = 0xFF000000u;
    for (int sh = 0; sh < 24; sh += 8) {
        float c = ((v.c >> sh) & 255) * (diff + rim) + spec;
        o |= (unsigned)(c > 255 ? 255 : c) << sh;
    }
    return o;
}
