// Efek KRISTAL (dibekukan lalu pecah bersama) dan ES (ditusuk tombak es lalu pecah)
#pragma once
#include "mesh3d.h"
#include "anim.h"

static float Ease(float x) { x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
static const float BREAK_AT = 2.40f;        // saat tubuh pecah (sama dengan HITS)

struct BodySeg { P3 a, b; float r; };
// bentuk tubuh korban dari pose animasinya sendiri; korban menghadap kamera
static void BodyShape(int style, float t, BodySeg* s) {
    const anim::Pose p = anim::Clip(style, t);
    auto dir = [](anim::V3 v) { const P3 d = Norm(P(v.x, v.y, v.z)); return P(-d.x, -d.y, d.z); };
    const P3 hip = P(0, 0, 0.02f - p.drop), mid = hip + dir(p.spine) * 0.2f, top = mid + dir(p.chest) * 0.3f;
    const P3 neck = top + dir(p.chest) * 0.09f, head = neck + dir(p.head) * 0.2f;
    int n = 0;
    auto add = [&](P3 a, P3 b, float r) { s[n].a = a; s[n].b = b; s[n].r = r; n++; };
    add(hip, mid, 0.14f); add(mid, top, 0.17f); add(neck, head, 0.11f);
    for (int k = -1; k <= 1; k += 2) {
        const P3 sh = top + P((float)-k * 0.19f, 0, -0.02f);
        const P3 el = sh + dir(k > 0 ? p.ru : p.lu) * 0.3f, hand = el + dir(k > 0 ? p.rf : p.lf) * 0.3f;
        const P3 thigh = hip + P((float)-k * 0.11f, 0, -0.03f);
        const P3 knee = thigh + dir(k > 0 ? p.rt : p.lt) * 0.43f, foot = knee + dir(k > 0 ? p.rc : p.lc) * 0.44f;
        add(sh, el, 0.065f); add(el, hand, 0.05f); add(thigh, knee, 0.095f); add(knee, foot, 0.07f);
    }
}
static const int SEGS = 11;
// ukuran tubuh asli -> ruang model efek (skala berporos di tanah)
static P3 Fit(P3 p, float inv) { return P(p.x * inv, p.y * inv, -0.98f + (p.z + 0.98f) * inv); }

// serpihan jatuh bebas, memantul sekali, lalu diam di tanah
static P3 Fall(P3 from, P3 vel, float u, float ground) {
    const float g = 7.5f;
    const float disc = vel.z * vel.z + 2 * g * (from.z - ground), hit = (vel.z + sqrtf(disc > 0 ? disc : 0)) / g;
    if (u < hit) return from + vel * u + P(0, 0, -0.5f * g * u * u);
    const P3 at = from + vel * hit;
    const float v2 = fabsf(vel.z - g * hit) * 0.22f, w = u - hit, dur = 2 * v2 / g;
    const float k = w < dur ? w : dur;
    P3 q = at + P(vel.x, vel.y, 0) * (0.3f * (1 - expf(-w * 4)) / 4 * 3);
    q.z = ground + v2 * k - 0.5f * g * k * k;
    return q;
}
static void Shard(Mesh& m, P3 c, float size, float spin, int seed, unsigned rgb) {
    const float a = spin + Hash(seed, 1) * 6.28f, b = spin * 0.7f + Hash(seed, 2) * 6.28f;
    const P3 ax = P(cosf(a) * cosf(b), sinf(a) * cosf(b), sinf(b)) * (size * (1.1f + Hash(seed, 3)));
    Crystal(m, c - ax * 0.6f, c + ax * 0.4f, size * 0.62f, rgb);
}
// tubuh pecah jadi bongkahan beku, mengikuti pose terakhirnya. inv = 1/skala efek
static void BodyBurst(Mesh& m, int style, float u, float ground, float inv, unsigned frost, unsigned tint) {
    BodySeg s[SEGS];
    BodyShape(style, BREAK_AT, s);
    const P3 core = Fit(P(0, 0, 0.15f), inv);
    int seed = style * 97;
    for (int i = 0; i < SEGS; i++) {
        const P3 d = s[i].b - s[i].a;
        const int n = 6 + (int)(sqrtf(Dot(d, d)) * 14) + (i < 3 ? 8 : 0);
        for (int k = 0; k < n; k++, seed++) {
            const float a = Hash(seed, 7) * 6.2831853f, rr = s[i].r * (0.3f + Hash(seed, 8) * 0.7f);
            const P3 from = Fit(Mix(s[i].a, s[i].b, (k + Hash(seed, 4)) / n) + P(cosf(a) * rr, sinf(a) * rr, (Hash(seed, 5) - 0.5f) * rr), inv);
            const P3 vel = Norm(from - core + P(0, 0, 0.25f)) * (1.0f + Hash(seed, 9) * 2.6f) + P(0, 0, Hash(seed, 10) * 1.8f);
            const float settle = u < 0.9f ? u : 0.9f + (1 - expf(-(u - 0.9f) * 3)) / 3;
            const float size = s[i].r * (0.45f + Hash(seed, 11) * 0.45f) * (1 - Ease((u - 1.1f) / 0.7f) * 0.6f) * inv;
            Shard(m, Fall(from, vel, u, ground), size, settle * (3 + Hash(seed, 12) * 7), seed, k % 4 ? frost : tint);
        }
    }
}
// embun beku yang menjalar di permukaan tubuh
static void Frost(Mesh& m, int style, float t, float amount, float inv, unsigned rgb) {
    BodySeg s[SEGS];
    BodyShape(style, t, s);
    int seed = 500;
    for (int i = 0; i < SEGS; i++)
        for (int k = 0; k < 5; k++, seed++) {
            const float grow = Ease((amount - Hash(seed, 1) * 0.6f) * 2.5f);
            if (grow <= 0) continue;
            const float a = Hash(seed, 2) * 6.2831853f;
            const P3 n = P(cosf(a), sinf(a), Hash(seed, 3) - 0.3f);
            const P3 base = Mix(s[i].a, s[i].b, (k + 0.5f) / 5) + n * (s[i].r * 0.75f);
            Crystal(m, Fit(base, inv), Fit(base + n * (0.09f * grow) + P(0, 0, 0.03f * grow), inv), 0.022f * grow * inv, rgb);
        }
}
static void GemShell(Mesh& m, P3 base, float height, float radius, float twist, unsigned rgb) {     // prisma segi enam bening
    const P3 top = base + P(0, 0, height);
    for (int i = 0; i < 6; i++) {
        const float a = i * 1.0472f + twist, b = a + 1.0472f;
        const P3 p0 = base + P(cosf(a) * radius * 0.82f, sinf(a) * radius * 0.82f, 0), p1 = base + P(cosf(b) * radius * 0.82f, sinf(b) * radius * 0.82f, 0);
        const P3 q0 = base + P(cosf(a) * radius, sinf(a) * radius, height * 0.74f), q1 = base + P(cosf(b) * radius, sinf(b) * radius, height * 0.74f);
        const P3 nrm = P(cosf(a + 0.52f), sinf(a + 0.52f), 0);
        const unsigned side = Shade(nrm, rgb, 1.0f, false, 0.26f), low = Shade(nrm, rgb, 0.6f, false, 0.4f), cap = Shade(Norm(nrm + P(0, 0, 0.8f)), rgb, 1.0f, false, 0.34f);
        const MTri x = { { p0, p1, q0 }, { low, low, side } }, y = { { p1, q1, q0 }, { low, side, side } }, z = { { q0, q1, top }, { cap, cap, 0x90FFFFFF } };
        m.push_back(x); m.push_back(y); m.push_back(z);
        Tube(m, p0, Mix(p0, q0, 0.5f), q0, 0.011f, 0.011f, 0xF4D8FF, 1.0f, 2, 4);
        Tube(m, q0, Mix(q0, top, 0.5f), top, 0.011f, 0.006f, 0xFFF0FF, 1.0f, 2, 4);
        Tube(m, q0, Mix(q0, q1, 0.5f), q1, 0.008f, 0.008f, 0xF4D8FF, 1.0f, 2, 4);
    }
}

// t = waktu efek, ground = tinggi tanah, inv = 1/skala
static void CrystalScene(Mesh& m, float t, float ground, float inv) {
    const unsigned gem = 0xB060FF, lite = 0xE4C0FF;
    if (t < BREAK_AT) {
        const float grow = Ease((t - 0.28f) / 1.05f), crack = Ease((t - 1.75f) / 0.65f);
        const float shiver = crack * 0.012f * sinf(t * 46);
        for (int i = 0; i < 9; i++) {                       // rumpun kristal di kaki
            const float a = i * 0.698f + 0.3f, k = Ease((t - 0.05f - i * 0.035f) / 0.45f), h = 0.35f + (i % 3) * 0.22f;
            if (k > 0.01f)
                Crystal(m, P(cosf(a) * 0.52f, sinf(a) * 0.52f, ground), P(cosf(a) * (0.62f + h * 0.4f), sinf(a) * (0.62f + h * 0.4f), ground + h * k), 0.11f * k, i % 2 ? gem : lite);
        }
        if (grow > 0.02f) GemShell(m, P(shiver, 0, ground), 2.55f * grow * inv + 0.05f, (0.34f + 0.28f * grow) * inv, 0.35f, gem);
        for (int c = 0; c < 7 && crack > 0; c++) {          // retakan menjalar di permukaan
            const float a = -1.5708f + (c - 3) * 0.42f;
            P3 prev = P(cosf(a) * 0.6f, sinf(a) * 0.6f, ground + (0.5f + (c * 37 % 11) * 0.13f)) * 1.0f;
            const float dz = c % 2 ? 0.14f : -0.14f;
            for (int i = 1; i <= 5; i++) {
                if (crack * 5 < i - 1) break;
                const float aa = a + (Hash(c, i) - 0.5f) * 0.7f;
                const P3 next = P(cosf(aa) * 0.62f, sinf(aa) * 0.62f, prev.z + dz + (Hash(i, c) - 0.5f) * 0.2f);
                Tube(m, prev * 1.0f, Mix(prev, next, 0.5f), next, 0.011f * (1 - i / 7.0f), 0.009f * (1 - i / 7.0f), 0xFFFFFF, 1.0f, 2, 4);
                prev = next;
            }
        }
    } else {
        const float u = t - BREAK_AT;
        for (int i = 0; i < 80; i++) {                      // cangkang pecah
            const float a = i * 2.39996f, z = ground + 0.15f + Hash(i, 21) * 2.2f * inv;
            const P3 from = P(cosf(a) * 0.56f * inv, sinf(a) * 0.56f * inv, z);
            const P3 vel = P(cosf(a), sinf(a), 0) * (1.6f + Hash(i, 22) * 2.8f) + P(0, 0, 0.6f + Hash(i, 23) * 2.6f);
            const float size = (0.05f + Hash(i, 24) * 0.09f) * (1 - Ease((u - 1.0f) / 0.8f) * 0.7f);
            Shard(m, Fall(from, vel, u, ground + 0.03f), size, (u < 1 ? u : 1) * (4 + Hash(i, 25) * 6), i + 900, i % 3 ? gem : lite);
        }
        BodyBurst(m, 0, u, ground + 0.03f, inv, lite, gem);
    }
}
// enam tombak es: waktu kena, sasaran di tubuh (ruas, posisi), arah datang
struct SpearDef { float at; int seg; float along; float ang, rise, thick; };
static const SpearDef SPEARS[6] = {
    { 0.45f, 1, 0.45f, 3.5f, 0.45f, 0.075f }, { 0.52f, 5, 0.55f, 6.0f, 0.65f, 0.055f },
    { 0.95f, 0, 0.6f, 5.3f, 0.3f, 0.07f },    { 1.00f, 1, 0.8f, 2.5f, 0.55f, 0.06f },
    { 1.06f, 9, 0.4f, 4.0f, 0.9f, 0.055f },   { 1.55f, 1, 0.6f, 4.7f, 0.12f, 0.11f } };
static void IceScene(Mesh& m, float t, float ground, float inv) {
    const unsigned ice = 0x78CCFF, white = 0xE8FAFF;
    if (t < BREAK_AT) {
        BodySeg now[SEGS];
        BodyShape(7, t, now);
        for (int i = 0; i < 6; i++) {
            const SpearDef& d = SPEARS[i];
            const float born = d.at - 0.34f;
            if (t < born) continue;
            const float form = Ease((t - born) / 0.2f), rush = Ease((t - (d.at - 0.13f)) / 0.13f);
            const P3 target = Fit(Mix(now[d.seg].a, now[d.seg].b, d.along), inv);
            const P3 from = Norm(P(cosf(d.ang), sinf(d.ang), d.rise));         // arah asal tombak
            const float dist = 0.05f + 1.9f * (1 - rush * rush);
            const float quake = t > d.at ? sinf((t - d.at) * 55) * expf(-(t - d.at) * 9) * 0.05f : 0;
            const P3 tip = target + from * dist + P(0, 0, quake), tail = tip + from * (1.05f * form);
            Crystal(m, tail, tip - from * 0.08f, d.thick * form, ice);
            for (int f = 0; f < 3; f++) {                    // sirip es di pangkal
                const P3 c = Mix(tip, tail, 0.55f + f * 0.12f), o = Norm(Cross(from, P(cosf(f * 2.1f), sinf(f * 2.1f), 0.3f)));
                Crystal(m, c, c + (o + from * 0.8f) * (0.14f * form), 0.025f * form, white);
            }
            const float u = t - d.at;                        // percikan es saat menancap
            if (u > 0 && u < 0.5f)
                for (int k = 0; k < 9; k++) {
                    const float a = k * 2.4f + i;
                    const P3 vel = from * 1.4f + P(cosf(a) * 1.6f, sinf(a) * 1.6f, 1.0f + (k % 3) * 0.6f);
                    Shard(m, Fall(target, vel, u, ground + 0.02f), 0.045f * (1 - u * 2), u * 9, k + i * 31, white);
                }
        }
        const float spread = (t - 0.6f) / 1.7f;
        if (spread > 0) Frost(m, 7, t, spread, inv, white);
        const float pool = Ease((t - 0.9f) / 1.2f);
        for (int i = 0; i < 11 && pool > 0.01f; i++) {       // es merambat di tanah
            const float a = i * 0.571f, h = (0.14f + (i % 3) * 0.1f) * pool;
            Crystal(m, P(cosf(a) * 0.38f, sinf(a) * 0.38f, ground), P(cosf(a) * (0.55f + h), sinf(a) * (0.55f + h), ground + h), 0.07f * pool, i % 2 ? ice : white);
        }
    } else {
        const float u = t - BREAK_AT;
        BodyBurst(m, 7, u, ground + 0.03f, inv, white, ice);
        for (int i = 0; i < 60; i++) {                      // tombak dan es tanah ikut hancur
            const float a = i * 2.39996f;
            const P3 from = P(cosf(a) * (0.2f + Hash(i, 31) * 0.5f), sinf(a) * (0.2f + Hash(i, 31) * 0.5f), ground + 0.1f + Hash(i, 32) * 1.7f);
            const P3 vel = P(cosf(a), sinf(a), 0) * (1.2f + Hash(i, 33) * 3.0f) + P(0, 0, 0.5f + Hash(i, 34) * 2.4f);
            Shard(m, Fall(from, vel, u, ground + 0.03f), (0.035f + Hash(i, 35) * 0.07f) * (1 - Ease((u - 1.0f) / 0.8f) * 0.7f), (u < 1 ? u : 1) * 7, i + 1500, i % 2 ? ice : white);
        }
    }
}
