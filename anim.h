// Animasi efek buatan sendiri. Semua gerakan dihitung di sini lalu ditulis sebagai file IFP (ANP3).
// Dari ped.ifp hanya dibaca SATU pose berdiri (IDLE_stance, frame pertama) sebagai kerangka acuan
// tulang; tidak ada gerakan bawaan GTA yang dipakai.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>

namespace anim {

struct V3 { float x, y, z; };
static V3 v3(float x, float y, float z) { V3 v = { x, y, z }; return v; }
static V3 operator+(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static V3 operator-(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static V3 operator*(V3 a, float k) { return v3(a.x * k, a.y * k, a.z * k); }
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 cross(V3 a, V3 b) { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static V3 norm(V3 a) { float l = sqrtf(dot(a, a)); return l > 1e-6f ? a * (1 / l) : v3(0, 0, 1); }
static float sat(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static float ease(float x) { x = sat(x); return x * x * (3 - 2 * x); }

struct Q { float x, y, z, w; };
static Q qq(float x, float y, float z, float w) { Q q = { x, y, z, w }; return q; }
static Q mul(Q a, Q b) {
    return qq(a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
              a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z);
}
static Q conj(Q a) { return qq(-a.x, -a.y, -a.z, a.w); }
static Q unit(Q a) { float l = sqrtf(a.x * a.x + a.y * a.y + a.z * a.z + a.w * a.w); return l > 1e-6f ? qq(a.x / l, a.y / l, a.z / l, a.w / l) : qq(0, 0, 0, 1); }
static V3 rot(Q q, V3 v) { Q r = mul(mul(q, qq(v.x, v.y, v.z, 0)), conj(q)); return v3(r.x, r.y, r.z); }
static Q fromTo(V3 a, V3 b) {               // putaran terpendek dari arah a ke arah b
    a = norm(a); b = norm(b);
    float d = dot(a, b);
    if (d < -0.9999f) { V3 ax = norm(cross(a, fabsf(a.x) < 0.9f ? v3(1, 0, 0) : v3(0, 1, 0))); return qq(ax.x, ax.y, ax.z, 0); }
    V3 c = cross(a, b);
    return unit(qq(c.x, c.y, c.z, 1 + d));
}
static Q axis(V3 a, float ang) { a = norm(a); float s = sinf(ang / 2); return qq(a.x * s, a.y * s, a.z * s, cosf(ang / 2)); }

// ------------------------------------------------------------ pose dalam ruang karakter
// x = kanan karakter, y = depan, z = atas
struct Pose {
    V3 spine, chest, head, ru, rf, lu, lf, rt, rc, lt, lc;
    float drop, twist;
};
static Pose Stand() {
    Pose p = { v3(0, 0, 1), v3(0, 0, 1), v3(0, 0, 1),
               v3(0.25f, 0, -1), v3(0.12f, 0.15f, -1), v3(-0.25f, 0, -1), v3(-0.12f, 0.15f, -1),
               v3(0.1f, 0, -1), v3(0.05f, 0, -1), v3(-0.1f, 0, -1), v3(-0.05f, 0, -1), 0, 0 };
    return p;
}
static void Arms(Pose& p, V3 upper, V3 fore) {          // simetris; isi nilai untuk tangan kanan
    p.ru = upper; p.rf = fore;
    p.lu = v3(-upper.x, upper.y, upper.z); p.lf = v3(-fore.x, fore.y, fore.z);
}
static void Leg(Pose& p, bool right, float hip, float knee, float side = 0.1f) {
    const float s = right ? 1.0f : -1.0f;
    V3 t = v3(s * side, sinf(hip), -cosf(hip)), c = v3(s * side * 0.5f, -sinf(knee - hip), -cosf(knee - hip));
    if (right) { p.rt = t; p.rc = c; } else { p.lt = t; p.lc = c; }
}
static void Crouch(Pose& p, float hip, float knee, float side = 0.12f) {
    Leg(p, true, hip, knee, side); Leg(p, false, hip, knee, side);
    p.drop = 0.42f * (1 - cosf(hip)) + 0.42f * (1 - cosf(knee - hip));
}
static Pose Mix(const Pose& a, const Pose& b, float k) {
    k = ease(k);
    Pose r;
    const V3* pa = &a.spine; const V3* pb = &b.spine; V3* pr = &r.spine;
    for (int i = 0; i < 11; i++) pr[i] = norm(norm(pa[i]) * (1 - k) + norm(pb[i]) * k + v3(0, 0.001f, 0));
    r.drop = a.drop + (b.drop - a.drop) * k;
    r.twist = a.twist + (b.twist - a.twist) * k;
    return r;
}
static float rnd1(int a, int b) {
    unsigned n = a * 374761393u + b * 668265263u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return (n & 1023) / 511.5f - 1.0f;
}
static float rnd(float a, int b) {          // derau halus, bukan loncat tiap bingkai
    const int i = (int)floorf(a);
    const float k = ease(a - i);
    return rnd1(i, b) * (1 - k) + rnd1(i + 1, b) * k;
}

// ---------- pose dasar
static Pose Guard(float shake) {            // ketakutan, lengan melindungi kepala
    Pose p = Stand();
    Arms(p, v3(0.45f, 0.65f, 0.45f), v3(-0.45f, 0.1f, 0.9f));
    p.spine = v3(0, -0.08f, 1); p.chest = v3(0, -0.12f, 1); p.head = v3(shake, -0.15f, 1);
    Crouch(p, 0.25f, 0.55f);
    return p;
}
static Pose Spread() {                      // terkapar: tangan dan kaki melebar
    Pose p = Stand();
    Arms(p, v3(1, 0.05f, 0.25f), v3(0.7f, 0.1f, 0.75f));
    Leg(p, true, 0.1f, 0.35f, 0.45f); Leg(p, false, -0.05f, 0.1f, 0.38f);
    p.head = v3(0.45f, 0, 0.9f);
    return p;
}
static Pose Flail(float t, float speed) {   // melayang panik: lengan berputar, kaki mengayuh
    Pose p = Stand();
    const float a = t * speed;
    p.ru = v3(0.75f, sinf(a) * 0.8f, cosf(a) * 0.8f); p.rf = v3(0.35f, sinf(a + 0.9f), cosf(a + 0.9f));
    p.lu = v3(-0.75f, sinf(a + 2.6f) * 0.8f, cosf(a + 2.6f) * 0.8f); p.lf = v3(-0.35f, sinf(a + 3.5f), cosf(a + 3.5f));
    Leg(p, true, 0.6f * sinf(a * 0.8f) + 0.2f, 0.9f + 0.6f * sinf(a * 0.8f + 1.2f), 0.2f);
    Leg(p, false, 0.6f * sinf(a * 0.8f + 3.14f) + 0.2f, 0.9f + 0.6f * sinf(a * 0.8f + 4.3f), 0.2f);
    p.spine = v3(sinf(a * 0.5f) * 0.2f, -0.15f, 1); p.chest = v3(0, -0.25f, 1); p.head = v3(0, -0.3f, 1);
    return p;
}

// ---------- koreografi tiap efek; t = waktu efek (detik)
static Pose Clip(int style, float t) {
    Pose p = Stand();
    switch (style) {
    case 0: {                               // kristal: kaget, mendorong kristal, lalu membeku
        Pose startle = Stand();
        Arms(startle, v3(0.7f, 0.25f, -0.55f), v3(0.5f, 0.6f, 0.1f));
        startle.head = v3(0, 0.55f, 0.85f); startle.chest = v3(0, -0.15f, 1); Crouch(startle, 0.2f, 0.45f, 0.18f);
        const float s = sinf(t * 7) * sat((1.0f - t) * 2.5f);
        Pose push = Stand();                // telapak menekan dinding dari dalam
        push.ru = v3(0.55f, 0.75f, 0.15f + 0.2f * s); push.rf = v3(0.05f, 0.55f, 0.85f);
        push.lu = v3(-0.55f, 0.75f, 0.15f - 0.2f * s); push.lf = v3(-0.05f, 0.55f, 0.85f);
        push.chest = v3(0.12f * s, 0.1f, 1); push.head = v3(0.35f * s, 0.1f, 1); Leg(push, true, 0.25f, 0.4f, 0.16f); Leg(push, false, -0.15f, 0.15f, 0.16f);
        Pose statue = push;                 // membeku sambil mendongak
        statue.ru = v3(0.35f, 0.45f, 0.85f); statue.rf = v3(-0.1f, 0.2f, 1);
        statue.lu = v3(-0.75f, 0.55f, -0.15f); statue.lf = v3(-0.25f, 0.6f, 0.65f);
        statue.chest = v3(0, -0.2f, 1); statue.head = v3(0.15f, -0.55f, 0.85f);
        p = Mix(Stand(), startle, t * 4);
        p = Mix(p, push, (t - 0.3f) * 3);
        p = Mix(p, statue, (t - 0.85f) * 2.2f);
        break; }
    case 1: {                               // petir: kejang kaku, lalu ambruk berkedut
        const float f = t * 7.5f;
        Arms(p, v3(1, 0.1f, 0.1f), v3(0.35f, 0.2f, 1));
        p.ru = p.ru + v3(rnd(f, 1), rnd(f, 2), rnd(f, 3)) * 0.35f; p.lu = p.lu + v3(rnd(f, 4), rnd(f, 5), rnd(f, 6)) * 0.35f;
        p.rf = p.rf + v3(rnd(f, 7), rnd(f, 8), rnd(f, 9)) * 0.35f; p.lf = p.lf + v3(rnd(f, 10), rnd(f, 11), rnd(f, 12)) * 0.35f;
        p.chest = v3(rnd(f, 13) * 0.25f, -0.45f, 1); p.head = v3(rnd(f, 14) * 0.4f, -0.7f, 0.7f); p.twist = rnd(f, 15) * 0.3f;
        Leg(p, true, rnd(f, 16) * 0.15f, 0.1f, 0.35f); Leg(p, false, rnd(f, 17) * 0.15f, 0.1f, 0.35f);
        Pose down = Spread();
        if (t > 1.45f && t < 2.2f && sinf(t * 22) > 0.7f) { down.rf = v3(0.2f, 0.7f, 0.7f); down.lc = v3(-0.1f, -0.7f, -0.7f); }
        p = Mix(p, down, (t - 1.2f) * 5);
        break; }
    case 2: {                               // api: panik menepuk-nepuk, berlutut, meringkuk
        const float a = t * 7.5f;
        Pose panic = Stand();
        panic.ru = v3(0.7f, 0.2f + 0.4f * sinf(a), 0.6f * sinf(a * 0.7f) + 0.2f); panic.rf = v3(-0.5f, 0.6f, 0.6f * cosf(a));
        panic.lu = v3(-0.7f, 0.2f - 0.4f * sinf(a), -0.6f * sinf(a * 0.7f) + 0.2f); panic.lf = v3(0.5f, 0.6f, -0.6f * cosf(a));
        panic.spine = v3(sinf(t * 6) * 0.3f, 0.2f, 1); panic.head = v3(sinf(a * 0.6f) * 0.5f, -0.2f, 1); panic.twist = sinf(t * 7) * 0.5f;
        Leg(panic, true, fabsf(sinf(t * 5.5f)) * 0.8f, fabsf(sinf(t * 5.5f)) * 1.25f); Leg(panic, false, fabsf(cosf(t * 5.5f)) * 0.8f, fabsf(cosf(t * 5.5f)) * 1.25f);
        Pose curl = Stand();
        Arms(curl, v3(0.3f, 0.7f, -0.3f), v3(-0.8f, 0.4f, 0.5f));
        curl.spine = v3(0, 0.55f, 0.8f); curl.chest = v3(0, 0.9f, 0.4f); curl.head = v3(0, 0.9f, 0);
        Crouch(curl, 1.3f, 2.2f, 0.15f);
        p = Mix(panic, curl, (t - 1.45f) * 3);
        break; }
    case 3: {                               // lubang hitam: berusaha kabur, lalu tergulung
        Pose reach = Stand();
        reach.ru = v3(0.2f, 0.9f, 0.5f + 0.2f * sinf(t * 9)); reach.rf = v3(0, 1, 0.4f + 0.4f * sinf(t * 11));
        reach.lu = v3(-0.2f, 0.9f, 0.5f - 0.2f * sinf(t * 9)); reach.lf = v3(0, 1, 0.4f - 0.4f * sinf(t * 11));
        reach.spine = v3(0, -0.2f, 1); reach.chest = v3(0, -0.4f, 1); reach.head = v3(0, 0.3f, 1);
        Leg(reach, true, -0.7f + 0.4f * sinf(t * 14), 0.6f, 0.2f); Leg(reach, false, -0.7f - 0.4f * sinf(t * 14), 0.6f, 0.2f);
        Pose ball = Stand();
        Arms(ball, v3(0.4f, 0.7f, -0.4f), v3(-0.6f, 0.6f, 0.3f));
        ball.spine = v3(0, 0.7f, 0.7f); ball.chest = v3(0, 1, 0); ball.head = v3(0, 0.7f, -0.7f);
        Leg(ball, true, 2.0f, 2.4f); Leg(ball, false, 1.8f, 2.3f);
        p = Mix(Mix(Stand(), reach, t * 3), ball, (t - 1.2f) * 1.1f);
        break; }
    case 4: {                               // malaikat: jongkok, lepas landas, melayang anggun, melesat
        Pose set = Stand();
        Arms(set, v3(0.4f, -0.6f, -0.6f), v3(0.2f, -0.3f, -0.9f));
        set.spine = v3(0, 0.3f, 1); set.head = v3(0, 0.1f, 1); Crouch(set, 0.9f, 1.6f);
        const float w = sinf(t * 10 - 0.5f);
        Pose glide = Stand();
        Arms(glide, v3(1, 0, -0.15f + 0.45f * w), v3(0.9f, 0.15f, 0.1f + 0.7f * w));
        glide.chest = v3(0, -0.3f, 1); glide.head = v3(0, -0.35f, 1);
        Leg(glide, true, -0.15f, 0.25f, 0.04f); Leg(glide, false, 0.45f, 1.3f, 0.04f);
        Pose soar = glide;
        Arms(soar, v3(0.2f, 0, 1), v3(0.05f, 0, 1)); soar.head = v3(0, -0.6f, 0.8f); Leg(soar, false, 0.0f, 0.1f, 0.03f);
        p = Mix(Stand(), set, t * 4);
        p = Mix(p, glide, (t - 0.33f) * 3.5f);
        p = Mix(p, soar, (t - 2.85f) * 3);
        break; }
    case 5: {                               // kembang api: meluncur lurus lalu mekar bentuk bintang
        Pose rocket = Stand();
        Arms(rocket, v3(0.18f, 0, -1), v3(0.05f, 0, -1)); rocket.head = v3(0, -0.5f, 0.85f);
        Leg(rocket, true, 0, 0.05f, 0.02f); Leg(rocket, false, 0, 0.05f, 0.02f);
        Pose star = Stand();
        Arms(star, v3(1, 0, 0.6f), v3(1, 0, 0.6f)); star.chest = v3(0, -0.25f, 1); star.head = v3(0, -0.4f, 0.9f);
        Leg(star, true, 0, 0, 0.65f); Leg(star, false, 0, 0, 0.65f);
        p = Mix(Mix(Stand(), rocket, t * 6), star, (t - 0.6f) * 5);
        p = Mix(p, Flail(t, 8.5f), (t - 1.3f) * 3);
        break; }
    case 6: {                               // pedang: mendongak, dihantam, terpental
        Pose look = Stand();
        Arms(look, v3(0.4f, 0.6f, 0.6f), v3(-0.3f, 0.4f, 0.8f)); look.head = v3(0, -0.8f, 0.6f); look.chest = v3(0, -0.2f, 1);
        Pose hit = Stand();
        Arms(hit, v3(0.9f, 0.6f, 0.2f), v3(0.6f, 0.8f, 0.4f));
        hit.spine = v3(0, -0.2f, 1); hit.chest = v3(0, 0.5f, 0.8f); hit.head = v3(0, 0.8f, 0.5f);
        Leg(hit, true, 1.0f, 0.6f, 0.2f); Leg(hit, false, 0.7f, 0.3f, 0.2f);
        p = Mix(look, hit, (t - 0.14f) * 8);
        p = Mix(p, Spread(), (t - 0.42f) * 5);
        break; }
    case 7: {                               // es: ditusuk bertubi-tubi dan kesakitan
        Pose brace = Guard(0);
        Pose stab1 = Stand();               // tersentak, memegang luka di dada
        stab1.ru = v3(0.45f, 0.25f, -0.8f); stab1.rf = v3(-0.8f, 0.5f, 0.45f);
        stab1.lu = v3(-0.9f, -0.25f, -0.15f); stab1.lf = v3(-0.55f, 0.35f, 0.75f);
        stab1.spine = v3(0.1f, -0.2f, 1); stab1.chest = v3(0.2f, -0.45f, 0.9f); stab1.head = v3(0.2f, -0.65f, 0.75f); stab1.twist = 0.3f;
        Leg(stab1, true, 0.3f, 0.5f, 0.18f); Leg(stab1, false, -0.35f, 0.4f, 0.18f);
        Pose stab2 = Stand();               // membungkuk menahan sakit, lutut goyah
        Arms(stab2, v3(0.35f, 0.45f, -0.8f), v3(-0.75f, 0.55f, -0.15f));
        stab2.spine = v3(-0.1f, 0.4f, 0.9f); stab2.chest = v3(-0.15f, 0.75f, 0.65f); stab2.head = v3(-0.2f, 0.85f, 0.3f); stab2.twist = -0.2f;
        Crouch(stab2, 0.7f, 1.35f, 0.2f);
        Pose stagger = stab2;               // berusaha berdiri, satu tangan menggapai
        stagger.ru = v3(0.3f, 0.9f, 0.1f); stagger.rf = v3(0, 0.85f, 0.5f);
        stagger.spine = v3(0.05f, 0.1f, 1); stagger.chest = v3(0, 0.2f, 1); stagger.head = v3(0, -0.1f, 1); Crouch(stagger, 0.4f, 0.85f, 0.2f);
        Pose arch = Stand();                // tusukan terakhir: badan melengkung
        Arms(arch, v3(0.95f, -0.25f, -0.2f), v3(0.6f, 0.05f, 0.75f));
        arch.spine = v3(0, -0.3f, 0.95f); arch.chest = v3(0, -0.65f, 0.75f); arch.head = v3(0, -0.95f, 0.35f);
        Leg(arch, true, 0.2f, 0.55f, 0.18f); Leg(arch, false, -0.15f, 0.3f, 0.18f);
        p = Mix(Stand(), brace, t * 4);
        p = Mix(p, stab1, (t - 0.45f) * 6);
        p = Mix(p, stab2, (t - 0.95f) * 4.5f);
        p = Mix(p, stagger, (t - 1.24f) * 3.5f);
        p = Mix(p, arch, (t - 1.55f) * 5);
        break; }
    case 8: {                               // iblis: mundur ketakutan, direbut, meronta di cengkeraman
        Pose scared = Stand();
        Arms(scared, v3(0.5f, 0.7f, 0), v3(0.1f, 0.6f, 0.8f));
        scared.spine = v3(0, -0.2f, 1); scared.head = v3(sinf(t * 7) * 0.5f, 0, 1); scared.twist = sinf(t * 4) * 0.4f;
        Crouch(scared, 0.35f, 0.7f, 0.2f);
        const float k = t * 7;
        Pose fight = Stand();
        fight.ru = v3(1, 0.1f, 0.45f + 0.3f * sinf(k)); fight.rf = v3(0.3f + 0.5f * sinf(k * 1.3f), 0.5f, 0.8f);
        fight.lu = v3(-1, 0.1f, 0.45f - 0.3f * sinf(k)); fight.lf = v3(-0.3f - 0.5f * cosf(k * 1.3f), 0.5f, 0.8f);
        fight.chest = v3(sinf(k * 0.5f) * 0.3f, -0.35f, 1); fight.head = v3(sinf(k * 0.7f) * 0.6f, -0.5f, 0.8f); fight.twist = sinf(k * 0.6f) * 0.45f;
        Leg(fight, true, 0.5f + 0.7f * sinf(k), 1.0f + 0.8f * sinf(k + 1), 0.15f); Leg(fight, false, 0.5f - 0.7f * sinf(k), 1.0f - 0.8f * sinf(k + 1), 0.15f);
        Pose sink = fight;
        sink.ru = v3(0.25f, 0.2f, 1); sink.rf = v3(0.1f * sinf(k), 0.1f, 1); sink.lu = v3(-0.5f, 0.3f, 0.8f); sink.head = v3(0, -0.8f, 0.6f);
        p = Mix(scared, fight, (t - 1.05f) * 4);
        p = Mix(p, sink, (t - 3.05f) * 3);
        break; }
    case 9: {                               // UFO: kaget mendongak lalu lemas menggantung
        Pose look = Stand();
        Arms(look, v3(0.6f, 0.3f, -0.5f), v3(0.6f, 0.5f, 0.2f)); look.head = v3(0, -0.8f, 0.6f);
        const float s = sinf(t * 2.2f);
        Pose limp = Stand();
        limp.ru = v3(0.45f, -0.3f + 0.15f * s, -0.85f); limp.rf = v3(0.3f, -0.1f, -1);
        limp.lu = v3(-0.45f, -0.3f - 0.15f * s, -0.85f); limp.lf = v3(-0.3f, -0.1f, -1);
        limp.spine = v3(0.1f * s, -0.2f, 1); limp.chest = v3(0, -0.65f, 0.75f); limp.head = v3(0.25f * s, -1, 0.05f);
        Leg(limp, true, 0.35f + 0.1f * s, 0.7f, 0.1f); Leg(limp, false, 0.05f - 0.1f * s, 0.35f, 0.1f);
        p = Mix(Mix(Stand(), look, t * 3), limp, (t - 0.95f) * 2);
        break; }
    case 10: {                              // meteor: menahan, terhempas, mendarat
        p = Mix(Stand(), Guard(sinf(t * 30) * 0.05f), t * 5);
        p = Mix(p, Flail(t, 8), (t - 0.55f) * 5);
        p = Mix(p, Spread(), (t - 1.5f) * 6);
        break; }
    case 11:                                // tornado
        p = Mix(Stand(), Flail(t, 7.5f), t * 4);
        p.twist = sinf(t * 8) * 0.6f;
        break;
    case 12: {                              // palu: tiga hantaman, tiap kali makin remuk
        Pose guard = Guard(sinf(t * 14) * 0.05f);
        Pose hit1 = Stand();                // pukulan pertama: lutut goyah, kepala tertunduk
        Arms(hit1, v3(0.9f, 0.1f, -0.2f), v3(0.7f, 0.4f, -0.5f));
        hit1.spine = v3(0, 0.35f, 0.9f); hit1.chest = v3(0.1f, 0.6f, 0.8f); hit1.head = v3(0.1f, 0.9f, 0.1f);
        Crouch(hit1, 0.85f, 1.6f, 0.25f);
        Pose dizzy = Stand();               // bangkit sempoyongan sambil pegang kepala
        Arms(dizzy, v3(0.7f, 0.35f, 0.2f), v3(-0.5f, -0.1f, 0.85f));
        dizzy.spine = v3(sinf(t * 9) * 0.3f, 0.05f, 1); dizzy.head = v3(sinf(t * 9 + 1) * 0.55f, 0.1f, 1); dizzy.twist = sinf(t * 5) * 0.3f;
        Crouch(dizzy, 0.3f, 0.65f, 0.22f);
        Pose kneel = Stand();               // pukulan kedua: jatuh berlutut
        Arms(kneel, v3(0.55f, 0.35f, -0.75f), v3(0.15f, 0.55f, -0.8f));
        kneel.spine = v3(0, 0.25f, 1); kneel.chest = v3(0, 0.55f, 0.85f); kneel.head = v3(-0.2f, 0.85f, 0.35f);
        Leg(kneel, true, 0.15f, 1.75f, 0.16f); Leg(kneel, false, 0.15f, 1.75f, 0.16f); kneel.drop = 0.44f;
        Pose beg = kneel;                   // mengangkat satu tangan minta ampun
        beg.ru = v3(0.3f, 0.6f, 0.7f); beg.rf = v3(-0.15f + 0.2f * sinf(t * 8), 0.3f, 1);
        beg.spine = v3(0, -0.05f, 1); beg.chest = v3(0, -0.05f, 1); beg.head = v3(0, -0.65f, 0.75f);
        p = Mix(Stand(), guard, t * 5);
        p = Mix(p, hit1, (t - 0.52f) * 9);
        p = Mix(p, dizzy, (t - 0.82f) * 4);
        p = Mix(p, kneel, (t - 1.32f) * 8);
        p = Mix(p, beg, (t - 1.70f) * 3.5f);
        p = Mix(p, Spread(), (t - 2.30f) * 10);
        break; }
    case 13: {                              // gurita: meronta mendorong belitan, lalu lemas dibanting
        const float k = t * 6.5f;
        Pose grab = Stand();
        grab.ru = v3(0.45f, 0.6f, -0.4f + 0.2f * sinf(k)); grab.rf = v3(-0.7f, 0.5f + 0.3f * sinf(k), 0);
        grab.lu = v3(-0.95f, 0.1f, 0.3f + 0.5f * sinf(k * 0.8f)); grab.lf = v3(-0.4f, 0.3f, 0.9f);
        grab.chest = v3(0.2f * sinf(k * 0.6f), -0.3f, 1); grab.head = v3(0.5f * sinf(k * 0.7f), -0.55f, 0.8f); grab.twist = 0.4f * sinf(k * 0.5f);
        Leg(grab, true, 0.4f + 0.6f * sinf(k * 1.2f), 0.9f + 0.6f * sinf(k * 1.2f + 1), 0.15f);
        Leg(grab, false, 0.4f - 0.6f * sinf(k * 1.2f), 0.9f - 0.6f * sinf(k * 1.2f + 1), 0.15f);
        p = Mix(Stand(), grab, t * 3);
        p = Mix(p, Spread(), (t - 2.92f) * 8);
        break; }
    case 14: {                              // matrix: pose patah-patah, loncat tiap 1/12 detik
        const float f = t * 3.5f;
        if (f > 0) {
            p.ru = v3(0.5f + 0.5f * rnd(f, 1), rnd(f, 2), rnd(f, 3)); p.rf = v3(rnd(f, 4), rnd(f, 5), rnd(f, 6));
            p.lu = v3(-0.5f + 0.5f * rnd(f, 7), rnd(f, 8), rnd(f, 9)); p.lf = v3(rnd(f, 10), rnd(f, 11), rnd(f, 12));
            p.spine = v3(rnd(f, 13) * 0.35f, rnd(f, 14) * 0.35f, 1); p.head = v3(rnd(f, 15), rnd(f, 16) * 0.6f, 0.8f);
            p.twist = rnd(f, 17) * 0.8f;
            Leg(p, true, rnd(f, 18) * 0.6f, 0.5f + 0.5f * rnd(f, 19), 0.3f); Leg(p, false, rnd(f, 20) * 0.6f, 0.5f + 0.5f * rnd(f, 21), 0.3f);
        }
        break; }
    default: {                              // kuburan: memegang dada, lutut lemas, terbaring rapi
        Pose clutch = Stand();
        Arms(clutch, v3(0.4f, 0.45f, -0.75f), v3(-0.95f, 0.35f, 0.2f));
        clutch.spine = v3(0, 0.3f, 1); clutch.chest = v3(0, 0.5f, 0.85f); clutch.head = v3(0, 0.7f, 0.6f);
        Crouch(clutch, 0.6f, 1.2f);
        Pose rest = Stand();
        Arms(rest, v3(0.25f, 0.3f, -0.9f), v3(-0.8f, 0.3f, 0.5f));
        Leg(rest, true, 0, 0, 0.03f); Leg(rest, false, 0, 0, 0.03f);
        p = Mix(Mix(Stand(), clutch, t * 6), rest, (t - 0.45f) * 2.5f);
        break; }
    }
    return p;
}

// ------------------------------------------------------------ kerangka dari ped.ifp
struct Bone { char name[24]; int id; Q q; V3 t; bool hasT; };
static const float CLIP_LEN = 6.0f;
static const int RATE = 30;              // 30 fps = tepat 2 tik per bingkai, tidak tersendat

static uint32_t U32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static int16_t S16(const uint8_t* p) { int16_t v; memcpy(&v, p, 2); return v; }
static bool Same(const char* a, const char* b) {
    for (int i = 0; i < 24; i++) {
        char x = a[i], y = b[i];
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return false;
        if (!x) return true;
    }
    return true;
}
static bool ReadStance(const char* path, std::vector<Bone>& bones) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    std::vector<uint8_t> d;
    uint8_t buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0 && d.size() < 32u * 1024 * 1024) d.insert(d.end(), buf, buf + n);
    fclose(f);
    if (d.size() < 36 || memcmp(&d[0], "ANP3", 4)) return false;
    size_t at = 36;
    const uint32_t anims = U32(&d[32]);
    for (uint32_t a = 0; a < anims && at + 36 <= d.size(); a++) {
        const bool wanted = Same((const char*)&d[at], "IDLE_stance");
        const uint32_t objects = U32(&d[at + 24]);
        at += 36;
        for (uint32_t o = 0; o < objects; o++) {
            if (at + 36 > d.size()) return false;
            const uint32_t type = U32(&d[at + 24]), frames = U32(&d[at + 28]);
            const int id = (int)U32(&d[at + 32]);
            const size_t size = type == 4 ? 16 : type == 3 ? 10 : 0;
            if (!size || frames > 100000 || at + 36 + size * frames > d.size()) return false;
            if (wanted && frames) {
                Bone b;
                memcpy(b.name, &d[at], 24);
                b.id = id;
                const uint8_t* k = &d[at + 36];
                b.q = unit(qq(S16(k) / 4096.0f, S16(k + 2) / 4096.0f, S16(k + 4) / 4096.0f, S16(k + 6) / 4096.0f));
                b.hasT = type == 4;
                b.t = b.hasT ? v3(S16(k + 10) / 1024.0f, S16(k + 12) / 1024.0f, S16(k + 14) / 1024.0f) : v3(0, 0, 0);
                bones.push_back(b);
            }
            at += 36 + size * frames;
        }
        if (wanted) return !bones.empty();
    }
    return false;
}

static int Parent(int id) {
    switch (id) {
    case 0: return -1;
    case 1: return 0;
    case 2: return 1;   case 3: return 2;   case 4: return 3;   case 5: return 4;
    case 6: case 7: case 8: return 5;
    case 21: case 31: return 3;
    case 22: return 21; case 23: return 22; case 24: return 23; case 25: return 24; case 26: return 25;
    case 32: return 31; case 33: return 32; case 34: return 33; case 35: return 34; case 36: return 35;
    case 41: case 51: return 1;
    case 42: return 41; case 43: return 42; case 44: return 43;
    case 52: return 51; case 53: return 52; case 54: return 53;
    case 201: return 1;
    case 301: case 302: return 3;
    default: return 1;
    }
}
static const int ORDER[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 21, 22, 23, 24, 25, 26, 31, 32, 33, 34, 35, 36, 41, 42, 43, 44, 51, 52, 53, 54, 201, 301, 302 };
static const int ORDERS = sizeof(ORDER) / sizeof(ORDER[0]);

struct Rig {
    const Bone* bone[303];
    Q rest[303];                            // orientasi dunia pose acuan
    V3 right, fwd, up;
    bool conjugated;
};
// cari konvensi quaternion dan sumbu karakter dari bentuk kerangka itu sendiri
static bool Calibrate(const std::vector<Bone>& bones, Rig& out) {
    float best = -1e9f;
    for (int mode = 0; mode < 2; mode++) {
        Rig r;
        memset(r.bone, 0, sizeof(r.bone));
        for (size_t i = 0; i < bones.size(); i++)
            if (bones[i].id >= 0 && bones[i].id < 303) r.bone[bones[i].id] = &bones[i];
        static const int NEED[] = { 0, 1, 2, 3, 4, 5, 21, 22, 23, 31, 32, 33, 41, 42, 51, 52 };
        for (int i = 0; i < 16; i++) if (!r.bone[NEED[i]]) return false;
        for (int i = 0; i < ORDERS; i++) {
            const int id = ORDER[i], par = Parent(id);
            Q base = par < 0 ? qq(0, 0, 0, 1) : r.rest[par];
            r.rest[id] = r.bone[id] ? unit(mul(base, mode ? conj(r.bone[id]->q) : r.bone[id]->q)) : base;
        }
        const V3 X = v3(1, 0, 0);
        const V3 up = norm(rot(r.rest[2], X) + rot(r.rest[3], X));
        const V3 lat = rot(r.rest[21], X) - rot(r.rest[31], X);
        const float legs = -dot(rot(r.rest[41], X), up) - dot(rot(r.rest[51], X), up);
        const float arms = -dot(rot(r.rest[22], X), up) - dot(rot(r.rest[32], X), up);
        const float head = dot(rot(r.rest[5], X), up);
        if (legs < 1.5f || arms < 0.6f || head < 0.5f || sqrtf(dot(lat, lat)) < 1.0f) continue;
        r.up = up;
        r.right = norm(lat - up * dot(lat, up));
        r.fwd = cross(r.up, r.right);
        r.conjugated = mode == 1;
        const float score = legs + arms + head + sqrtf(dot(lat, lat));
        if (score > best) { best = score; out = r; }
    }
    return best > -1e8f;
}
// pose -> rotasi lokal tiap tulang
static void Solve(const Rig& r, const Pose& p, Q* local) {
    Q world[303];
    const V3 X = v3(1, 0, 0);
    for (int i = 0; i < ORDERS; i++) {
        const int id = ORDER[i], par = Parent(id);
        const Q base = par < 0 ? qq(0, 0, 0, 1) : world[par];
        Q l = r.bone[id] ? (r.conjugated ? conj(r.bone[id]->q) : r.bone[id]->q) : qq(0, 0, 0, 1);
        Q w = unit(mul(base, l));
        const V3* dir = id == 2 ? &p.spine : id == 3 ? &p.chest : id == 5 ? &p.head : id == 22 ? &p.ru : id == 23 ? &p.rf : id == 32 ? &p.lu
                      : id == 33 ? &p.lf : id == 51 ? &p.rt : id == 52 ? &p.rc : id == 41 ? &p.lt : id == 42 ? &p.lc : NULL;
        if (dir) {
            const V3 to = norm(r.right * dir->x + r.fwd * dir->y + r.up * dir->z);
            w = unit(mul(fromTo(rot(w, X), to), w));
        }
        if (id == 3 && p.twist != 0) w = unit(mul(axis(r.up, p.twist), w));
        world[id] = w;
        local[id] = unit(mul(conj(base), w));
    }
}

static void Put32(std::vector<uint8_t>& o, uint32_t v) { o.insert(o.end(), (uint8_t*)&v, (uint8_t*)&v + 4); }
static void Put16(std::vector<uint8_t>& o, float v) {
    int16_t s = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : floorf(v + 0.5f));
    o.insert(o.end(), (uint8_t*)&s, (uint8_t*)&s + 2);
}
static void PutName(std::vector<uint8_t>& o, const char* s) {
    char n[24] = { 0 };
    memcpy(n, s, strnlen(s, 23));
    o.insert(o.end(), n, n + 24);
}
// gerak susulan: kepala dan lengan bawah sedikit tertinggal dari badan, lalu napas halus
static Pose Animated(int style, float t) {
    Pose p = Clip(style, t);
    const Pose arm = Clip(style, t > 0.07f ? t - 0.07f : 0), head = Clip(style, t > 0.045f ? t - 0.045f : 0);
    p.rf = arm.rf; p.lf = arm.lf; p.head = head.head;
    p.chest.y += 0.025f * sinf(t * 5.5f);
    return p;
}
// tulis 16 klip "k00".."k15" ke dalam blok "kfxfx"
static bool Build(const char* pedIfp, const char* outPath, const char** why) {
    std::vector<Bone> bones;
    if (!ReadStance(pedIfp, bones)) { *why = "anim/ped.ifp tidak terbaca atau IDLE_stance tidak ada"; return false; }
    Rig rig;
    if (!Calibrate(bones, rig)) { *why = "kerangka di ped.ifp tidak cocok (ped.ifp modifikasi?)"; return false; }
    const int frames = (int)(CLIP_LEN * RATE) + 1;
    std::vector<uint8_t> o;
    static const char MAGIC[4] = { 'A', 'N', 'P', '3' };
    o.insert(o.end(), MAGIC, MAGIC + 4);
    Put32(o, 0);
    PutName(o, "kfxfx");
    Put32(o, 16);
    for (int style = 0; style < 16; style++) {
        std::vector<Q> all((size_t)frames * 303);
        std::vector<float> drop(frames);
        for (int f = 0; f < frames; f++) {
            const float time = (float)f / RATE;
            const Pose p = Animated(style, time);
            drop[f] = p.drop;
            Solve(rig, p, &all[(size_t)f * 303]);
        }
        // haluskan sudut tajam (filter 1-2-1, enam kali)
        for (int pass = 0; pass < 6; pass++) {
            for (int b = 0; b < 303; b++) {
                Q last = all[b];
                for (int f = 1; f < frames - 1; f++) {
                    Q& c = all[(size_t)f * 303 + b];
                    Q n = all[(size_t)(f + 1) * 303 + b], p = last;
                    last = c;
                    if (p.x * c.x + p.y * c.y + p.z * c.z + p.w * c.w < 0) p = qq(-p.x, -p.y, -p.z, -p.w);
                    if (n.x * c.x + n.y * c.y + n.z * c.z + n.w * c.w < 0) n = qq(-n.x, -n.y, -n.z, -n.w);
                    c = unit(qq(p.x + 2 * c.x + n.x, p.y + 2 * c.y + n.y, p.z + 2 * c.z + n.z, p.w + 2 * c.w + n.w));
                }
            }
            float last = drop[0];
            for (int f = 1; f < frames - 1; f++) { const float c = drop[f]; drop[f] = (last + 2 * c + drop[f + 1]) / 4; last = c; }
        }
        char name[8];
        snprintf(name, sizeof(name), "k%02d", style);
        PutName(o, name);
        Put32(o, (uint32_t)bones.size());
        uint32_t bytes = 0;
        for (size_t b = 0; b < bones.size(); b++) bytes += frames * (bones[b].hasT ? 16 : 10);
        Put32(o, bytes);
        Put32(o, 1);
        for (size_t b = 0; b < bones.size(); b++) {
            const Bone& bone = bones[b];
            const bool known = bone.id >= 0 && bone.id < 303 && rig.bone[bone.id] == &bone;
            o.insert(o.end(), bone.name, bone.name + 24);
            Put32(o, bone.hasT ? 4 : 3);
            Put32(o, (uint32_t)frames);
            Put32(o, (uint32_t)bone.id);
            Q prev = bone.q;
            for (int f = 0; f < frames; f++) {
                Q q = bone.q;
                bool solved = false;
                for (int i = 0; known && i < ORDERS; i++) if (ORDER[i] == bone.id) solved = true;
                if (solved) { q = all[(size_t)f * 303 + bone.id]; if (rig.conjugated) q = conj(q); }
                if (q.x * prev.x + q.y * prev.y + q.z * prev.z + q.w * prev.w < 0) q = qq(-q.x, -q.y, -q.z, -q.w);
                prev = q;
                Put16(o, q.x * 4096); Put16(o, q.y * 4096); Put16(o, q.z * 4096); Put16(o, q.w * 4096);
                Put16(o, f * 60.0f / RATE);
                if (bone.hasT) {
                    V3 t = bone.t;
                    if (bone.id == 0) t = t - rig.up * drop[f];
                    Put16(o, t.x * 1024); Put16(o, t.y * 1024); Put16(o, t.z * 1024);
                }
            }
        }
    }
    const uint32_t size = (uint32_t)o.size() - 8;
    memcpy(&o[4], &size, 4);
    FILE* f = fopen(outPath, "wb");
    if (!f) { *why = "tidak bisa menulis file animasi"; return false; }
    const bool ok = fwrite(&o[0], 1, o.size(), f) == o.size();
    fclose(f);
    *why = ok ? "OK" : "gagal menulis file animasi";
    return ok;
}

}   // namespace anim
