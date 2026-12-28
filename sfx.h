// Suara kill berlapis (klik tajam + dentum + material + serpihan + gema), dibuat lewat kode
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <vector>

static const float TAU = 6.2831853f;
static const int SOUNDS = 21;

// momen hantaman tiap efek (detik, kekuatan). Dipakai BERSAMA oleh suara, kilatan, gelombang, dan getar layar
struct HitAt { float t, p; };
static const HitAt HITS[16][3] = {
    { {0.30f, 0.4f}, {1.30f, 0.5f}, {2.40f, 1.0f} },   // kristal
    { {0.02f, 1.0f}, {0.35f, 0.4f}, {1.20f, 0.5f} },   // petir
    { {0.02f, 0.8f}, {1.60f, 0.5f}, {0, 0} },          // api
    { {0.05f, 0.3f}, {2.35f, 0.5f}, {2.55f, 1.0f} },   // lubang hitam
    { {0.35f, 0.3f}, {2.90f, 0.4f}, {0, 0} },          // malaikat
    { {0.05f, 0.5f}, {0.35f, 0.5f}, {0.65f, 0.6f} },   // kembang api
    { {0.18f, 1.0f}, {0, 0}, {0, 0} },                 // pedang
    { {0.45f, 0.6f}, {0.95f, 0.7f}, {2.40f, 1.0f} },   // es
    { {0.40f, 0.6f}, {1.10f, 0.6f}, {3.50f, 1.0f} },   // iblis
    { {0.70f, 0.3f}, {3.50f, 0.6f}, {0, 0} },          // ufo
    { {0.60f, 1.0f}, {0, 0}, {0, 0} },                 // meteor
    { {0.05f, 0.4f}, {0, 0}, {0, 0} },                 // tornado
    { {0.55f, 0.65f}, {1.35f, 0.8f}, {2.35f, 1.0f} },  // palu 3x
    { {0.35f, 0.4f}, {2.95f, 0.9f}, {0, 0} },          // gurita
    { {0.02f, 0.4f}, {1.20f, 0.5f}, {0, 0} },          // matrix
    { {0.35f, 0.7f}, {1.00f, 0.4f}, {0, 0} },          // kuburan
};

struct Synth {
    static const int SR = 44100;
    std::vector<float> b;
    unsigned seed;
    Synth(float seconds) : b((size_t)(seconds * SR), 0.0f), seed(22222u) {}
    float Rnd() { seed = seed * 1664525u + 1013904223u; return (int)(seed >> 8 & 0xFFFF) / 32768.0f - 1.0f; }

    // derau tersaring: kind 0 low, 1 band, 2 high. f0 -> f1 = sapuan frekuensi
    void Noise(float at, float dur, float amp, float f0, float f1, int kind, float attack, float decay, float q = 0.9f) {
        size_t s = (size_t)((at < 0 ? 0 : at) * SR), n = (size_t)(dur * SR);
        float lo = 0, bd = 0;
        for (size_t i = 0; i < n && s + i < b.size(); i++) {
            float t = (float)i / SR, f = f0 + (f1 - f0) * (t / dur);
            float k = 2 * sinf(3.14159265f * (f > 7000 ? 7000 : f) / SR), hi = 0;
            hi = Rnd() - lo - bd / q; bd += k * hi; lo += k * bd;
            float env = (t < attack ? t / attack : expf(-(t - attack) / decay));
            if (dur - t < 0.01f) env *= (dur - t) / 0.01f;
            b[s + i] += (kind == 0 ? lo : kind == 1 ? bd : hi) * env * amp;
        }
    }
    // nada sinus dengan frekuensi meluncur f0 -> f1
    void Tone(float at, float dur, float amp, float f0, float f1, float decay, float attack = 0.002f, float vib = 0) {
        size_t s = (size_t)((at < 0 ? 0 : at) * SR), n = (size_t)(dur * SR);
        float ph = 0;
        for (size_t i = 0; i < n && s + i < b.size(); i++) {
            float t = (float)i / SR, f = f1 + (f0 - f1) * expf(-t * 14);
            if (vib != 0) f *= 1 + vib * sinf(TAU * 6 * t);
            ph += TAU * f / SR;
            float env = (t < attack ? t / attack : expf(-(t - attack) / decay));
            if (dur - t < 0.02f) env *= (dur - t) / 0.02f;
            b[s + i] += sinf(ph) * env * amp;
        }
    }
    // benda bergetar (logam/kaca/lonceng): beberapa parsial tak harmonis
    void Modes(float at, float amp, float base, const float* ratio, int count, float decay) {
        for (int i = 0; i < count; i++)
            Tone(at, decay * 4, amp / (1 + i * 0.55f), base * ratio[i], base * ratio[i], decay / (1 + i * 0.35f), 0.001f);
    }
    void Crackle(float at, float dur, float amp, float rate, float freq) {
        int n = (int)(dur * rate);
        for (int i = 0; i < n; i++) {
            float u = (Rnd() + 1) * 0.5f;
            Noise(at + u * dur, 0.02f, amp * (1 - u * 0.7f), freq * (1 + Rnd() * 0.6f), freq * 0.6f, 1, 0.0005f, 0.004f, 2.0f);
        }
    }
    void Boom(float at, float p) {          // dentuman utama: klik, badan, sub
        Noise(at, 0.02f, 1.1f * p, 6000, 3000, 2, 0.0005f, 0.004f);
        Tone(at, 0.9f, 1.25f * p, 165, 42, 0.16f + 0.14f * p);
        Tone(at, 1.3f, 0.7f * p, 70, 30, 0.35f * p + 0.05f);
        Noise(at, 0.7f, 0.9f * p, 1800, 160, 0, 0.001f, 0.09f + 0.06f * p);
    }
    void Whoosh(float end, float len, float amp) {
        float start = end - len;
        if (start < 0) { len = end; start = 0; }
        if (len > 0.05f) Noise(start, len, amp, 250, 2200, 1, len * 0.95f, 0.01f, 1.6f);
    }
    // nada kartun: gelombang gigi gergaji/kotak lewat saringan
    void Buzz(float at, float dur, float amp, float f0, float f1, float cut, float vib = 0, float vibHz = 7) {
        size_t s = (size_t)((at < 0 ? 0 : at) * SR), n = (size_t)(dur * SR);
        float ph = 0, lp = 0, bd = 0;
        for (size_t i = 0; i < n && s + i < b.size(); i++) {
            float t = (float)i / SR, f = (f0 + (f1 - f0) * (t / dur)) * (1 + vib * sinf(TAU * vibHz * t));
            ph += f / SR; ph -= floorf(ph);
            const float k = 2 * sinf(3.14159265f * cut / SR), hi = (ph * 2 - 1) - lp - bd;
            bd += k * hi; lp += k * bd;
            float env = t < 0.012f ? t / 0.012f : 1;
            if (dur - t < 0.05f) env *= (dur - t) / 0.05f;
            b[s + i] += (bd * 0.8f + lp * 0.4f) * env * amp;
        }
    }
    void Boing(float at, float amp, float base) {            // per melenting
        size_t s = (size_t)((at < 0 ? 0 : at) * SR);
        float ph = 0;
        for (size_t i = 0; i < (size_t)(0.6f * SR) && s + i < b.size(); i++) {
            const float t = (float)i / SR, f = base * (1 + 0.55f * sinf(TAU * (13 - t * 9) * t) * expf(-t * 4) + t * 0.5f);
            ph += TAU * f / SR;
            b[s + i] += (sinf(ph) + 0.35f * sinf(ph * 2)) * expf(-t * 6) * amp * (t < 0.004f ? t / 0.004f : 1);
        }
    }
    void Bonk(float at, float amp, float base) {             // pentungan kartun yang berat
        Tone(at, 0.25f, amp, base * 2.2f, base, 0.07f, 0.001f);
        Tone(at, 0.18f, amp * 0.6f, base * 2.76f, base * 2.6f, 0.035f, 0.001f);
        Noise(at, 0.015f, amp * 0.8f, 2600, 1800, 1, 0.0005f, 0.004f, 3);
    }
    void Squeak(float at, float amp) {                      // mainan karet "ngiik"
        Buzz(at, 0.09f, amp, 850, 1500, 2600); Buzz(at + 0.11f, 0.15f, amp * 0.8f, 1350, 700, 2200);
    }
    void Slide(float at, float dur, float amp, float f0, float f1) {   // peluit geser
        Tone(at, dur, amp, f0, f0, 99, 0.03f, 0.015f);
        size_t s = (size_t)((at < 0 ? 0 : at) * SR), n = (size_t)(dur * SR);
        float ph = 0;
        for (size_t i = 0; i < n && s + i < b.size(); i++) {
            const float u = (float)i / n;
            ph += TAU * (f0 * powf(f1 / f0, u)) * (1 + 0.02f * sinf(TAU * 8 * u * dur)) / SR;
            b[s + i] += sinf(ph) * amp * 1.4f * (u < 0.08f ? u / 0.08f : u > 0.9f ? (1 - u) * 10 : 1);
        }
    }
    void Birds(float at, float amp) {                       // pusing: burung berputar
        for (int i = 0; i < 7; i++) {
            Tone(at + i * 0.11f, 0.05f, amp, 2300 + (i % 3) * 250.0f, 3100 + (i % 2) * 300.0f, 0.03f, 0.008f);
            Tone(at + i * 0.11f + 0.055f, 0.04f, amp * 0.7f, 3000, 2500, 0.02f, 0.006f);
        }
    }
    void Laugh(float at, float amp, float pitch, int count) {   // tawa jahat "ha ha ha"
        for (int i = 0; i < count; i++) {
            const float a = at + i * 0.17f, f = pitch * (1 - i * 0.045f);
            Buzz(a, 0.12f, amp, f * 1.12f, f * 0.86f, 750);
            Buzz(a, 0.12f, amp * 0.45f, f * 1.12f, f * 0.86f, 1250);
        }
    }
    void Trombone(float at, float amp) {                    // "wah wah waaah"
        static const float F[4] = { 233, 220, 207, 175 };
        for (int i = 0; i < 4; i++) Buzz(at + i * 0.27f, i == 3 ? 0.75f : 0.22f, amp, F[i], F[i] * 0.97f, 900, i == 3 ? 0.035f : 0.008f, 5.5f);
    }
    void Reverb(float wet, float room) {
        static const int D[4] = { 1557, 1617, 1491, 1422 };
        std::vector<float> out(b.size(), 0.0f);
        for (int c = 0; c < 4; c++) {
            std::vector<float> d(D[c], 0.0f);
            float damp = 0;
            for (size_t i = 0, p = 0; i < b.size(); i++, p = (p + 1) % D[c]) {
                float y = d[p];
                damp = y * 0.6f + damp * 0.4f;
                d[p] = b[i] + damp * room;
                out[i] += y * 0.25f;
            }
        }
        for (int a = 0; a < 2; a++) {
            const int len = a ? 556 : 225;
            std::vector<float> d(len, 0.0f);
            for (size_t i = 0, p = 0; i < out.size(); i++, p = (p + 1) % len) {
                float y = d[p], x = out[i];
                d[p] = x + y * 0.5f;
                out[i] = y - x * 0.5f;
            }
        }
        for (size_t i = 0; i < b.size(); i++) b[i] += out[i] * wet;
    }
};

// stretch = pengaturan DURASI/100, supaya bunyi tetap pas dengan gambarnya
static std::vector<uint8_t> MakeKillWav(int id, int level, int volume, float stretch, bool funny) {
    static const float METAL[6] = { 1.0f, 2.32f, 3.19f, 4.61f, 6.07f, 7.93f };
    static const float BELL[6] = { 1.0f, 2.0f, 2.4f, 3.0f, 4.5f, 5.33f };
    static const float GLASS[6] = { 1.0f, 1.59f, 2.14f, 2.65f, 3.16f, 4.05f };
    const int style = id < 10 ? id : id >= 15 ? id - 5 : -1;
    float last = 0;
    HitAt h[3];
    for (int i = 0; i < 3; i++) {
        h[i].t = style >= 0 ? HITS[style][i].t * stretch : 0;
        h[i].p = style >= 0 ? HITS[style][i].p : 0;
        if (h[i].p > 0 && h[i].t > last) last = h[i].t;
    }
    Synth s(last + 2.4f);
    const float H = h[0].t, H2 = h[1].t, H3 = h[2].t;
    switch (id) {
    case 0:                                             // kristal tumbuh, mengunci, pecah
        s.Tone(H, H2 - H, 0.22f, 330, 1320, 6, 0.4f, 0.01f); s.Tone(H, H2 - H, 0.14f, 495, 1980, 6, 0.5f, 0.014f);
        for (int i = 0; i < 9; i++) s.Modes(H + i * 0.11f * stretch, 0.07f, 1500 + i * 190.0f, GLASS, 3, 0.07f);
        s.Modes(H2, 0.4f, 620, GLASS, 6, 0.45f); s.Boom(H2, 0.4f);
        for (int i = 0; i < 5; i++) s.Noise(H2 + (0.45f + i * 0.13f) * stretch, 0.03f, 0.5f + i * 0.1f, 5200, 3000, 2, 0.0005f, 0.008f);
        s.Boom(H3, 1.15f); s.Crackle(H3, 0.8f, 1.3f, 170, 5800); s.Modes(H3, 0.42f, 1180, GLASS, 6, 0.3f);
        s.Modes(H3 + 0.04f, 0.3f, 2100, GLASS, 5, 0.22f); break;
    case 1:                                             // petir
        s.Noise(H, 0.06f, 1.6f, 7000, 2500, 2, 0.0005f, 0.02f); s.Boom(H + 0.015f, 0.95f);
        s.Noise(H + 0.05f, 1.6f, 1.1f, 700, 80, 0, 0.02f, 0.45f); s.Crackle(H, 1.2f * stretch, 0.9f, 80, 3800);
        s.Boom(H3, 0.55f); break;
    case 2:                                             // api
        s.Whoosh(H + 0.25f, 0.25f, 0.9f); s.Boom(H, 0.7f);
        s.Noise(H, 1.8f * stretch, 0.55f, 500, 900, 0, 0.15f, 0.9f); s.Crackle(H, 1.7f * stretch, 0.6f, 55, 2600);
        s.Boom(H2, 0.45f); break;
    case 3:                                             // lubang hitam
        s.Tone(H, H2 - H, 0.55f, 40, 150, 9, (H2 - H) * 0.8f, 0.06f); s.Whoosh(H2, H2 - H, 0.75f);
        s.Tone(H2, H3 - H2, 0.8f, 900, 60, 0.08f); s.Boom(H3, 1.15f); s.Noise(H3, 1.4f, 0.6f, 3000, 100, 0, 0.001f, 0.4f); break;
    case 4:                                             // malaikat: paduan suara + kepak
        for (int i = 0; i < 4; i++) {
            static const float F[4] = { 392, 493.9f, 587.3f, 784 };
            s.Tone(H + i * 0.09f, 2.4f * stretch, 0.2f, F[i], F[i], 1.4f, 0.25f, 0.008f);
        }
        for (int i = 0; i < 4; i++) s.Noise(H + i * 0.55f * stretch, 0.28f, 0.55f, 900, 250, 0, 0.09f, 0.07f);
        s.Modes(H2, 0.3f, 1046, BELL, 5, 0.5f); break;
    case 5:                                             // petasan
        for (int i = 0; i < 3; i++) {
            float at = h[i].t;
            s.Tone(at - 0.25f, 0.25f, 0.12f, 700, 1900, 1, 0.1f);
            s.Boom(at, 0.5f + i * 0.08f); s.Crackle(at + 0.08f, 0.6f, 0.65f, 90, 4200);
        }
        break;
    case 6:                                             // pedang raksasa
        s.Whoosh(H, H > 0.12f ? H : 0.18f, 1.0f); s.Boom(H, 1.0f);
        s.Modes(H, 0.5f, 520, METAL, 6, 0.55f); s.Noise(H, 0.18f, 0.8f, 6500, 2500, 1, 0.001f, 0.04f); break;
    case 7:                                             // es: tombak menancap, lalu pecah
        for (int i = 0; i < 6; i++) {
            static const float AT[6] = { 0.45f, 0.52f, 0.95f, 1.00f, 1.06f, 1.55f };
            const float at = AT[i] * stretch, p = i == 5 ? 1.0f : 0.65f;
            s.Whoosh(at, 0.13f, 0.4f * p);
            s.Noise(at, 0.09f, 1.1f * p, 2600, 700, 1, 0.0005f, 0.022f); s.Boom(at, 0.42f * p);
            s.Modes(at, 0.13f * p, 1250 + i * 130.0f, GLASS, 4, 0.09f);
        }
        s.Crackle(H2 + 0.6f * stretch, 0.8f * stretch, 0.55f, 60, 3400);
        s.Boom(H3, 1.1f); s.Crackle(H3, 0.7f, 1.25f, 160, 5200); s.Modes(H3, 0.38f, 1500, GLASS, 6, 0.22f); break;
    case 8:                                             // iblis: geraman, rantai, lava
        s.Boom(H, 0.7f);
        for (int i = 0; i < 3; i++) s.Tone(H + 0.15f * stretch, 1.5f * stretch, 0.3f, 58 + i * 23.0f, 46 + i * 19.0f, 1.2f, 0.2f, 0.12f);
        s.Noise(H, 2.2f * stretch, 0.6f, 380, 210, 1, 0.3f, 0.9f, 2.5f);
        for (int i = 0; i < 6; i++) s.Modes(H2 + i * 0.07f, 0.16f, 690 + i * 61.0f, METAL, 4, 0.08f);
        s.Boom(H2, 0.6f); s.Boom(H3, 1.1f); s.Noise(H3, 1.4f, 0.7f, 2400, 600, 0, 0.05f, 0.5f); break;
    case 9:                                             // ufo
        s.Tone(H, (H2 - H), 0.35f, 220, 620, 6, 0.4f, 0.09f); s.Tone(H, (H2 - H), 0.2f, 447, 1250, 6, 0.6f, 0.14f);
        s.Noise(H, H2 - H, 0.2f, 900, 3000, 1, 0.5f, 3, 3); s.Whoosh(H2, 0.3f, 0.8f); s.Boom(H2, 0.6f); break;
    case 10:                                            // koin
        s.Modes(0, 0.45f, 1568, BELL, 3, 0.12f); s.Modes(0.09f, 0.55f, 2093, BELL, 4, 0.3f); break;
    case 11:                                            // headshot
        s.Noise(0, 0.03f, 1.5f, 5000, 1500, 2, 0.0005f, 0.008f); s.Boom(0.005f, 0.55f);
        s.Modes(0.04f, 0.5f, 1320, METAL, 5, 0.25f); break;
    case 12:                                            // kaca pecah
        s.Boom(0, 0.35f); s.Crackle(0, 0.7f, 1.2f, 140, 5500); s.Modes(0, 0.3f, 2100, GLASS, 6, 0.15f); break;
    case 13:                                            // gong
        s.Boom(0, 0.5f); s.Modes(0, 0.6f, 110, BELL, 6, 0.9f); s.Modes(0, 0.3f, 112.5f, METAL, 5, 0.8f); break;
    case 14:                                            // arcade
        for (int i = 0; i < 5; i++) s.Tone(i * 0.07f, 0.09f, 0.6f, 440.0f * (1 + i * 0.26f), 440.0f * (1 + i * 0.26f), 0.06f);
        s.Modes(0.36f, 0.4f, 880, BELL, 4, 0.2f); break;
    case 15:                                            // meteor
        s.Tone(0, H, 0.45f, 1500, 260, 9, H * 0.9f); s.Whoosh(H, H, 1.3f);
        s.Boom(H, 1.3f); s.Noise(H, 1.7f, 1.0f, 900, 70, 0, 0.005f, 0.55f); s.Crackle(H + 0.1f, 1.1f, 0.6f, 40, 1600); break;
    case 16:                                            // tornado
        s.Noise(H, 2.6f * stretch, 0.8f, 300, 1100, 1, 0.5f, 2, 3); s.Noise(H, 2.6f * stretch, 0.6f, 180, 420, 0, 0.3f, 2);
        for (int i = 0; i < 6; i++) s.Whoosh(0.4f + i * 0.4f * stretch, 0.3f, 0.45f);
        s.Boom(H, 0.35f); break;
    case 17:                                            // palu: tiga ketukan makin keras
        for (int i = 0; i < 3; i++) {
            const float at = h[i].t, p = h[i].p;
            s.Whoosh(at, 0.28f + i * 0.14f, 0.55f + i * 0.2f);
            s.Boom(at, p * 1.15f);
            s.Modes(at, 0.34f * p, 205 - i * 24.0f, METAL, 6, 0.22f + i * 0.1f);
            s.Noise(at, 0.3f, 1.0f * p, 900, 300, 1, 0.001f, 0.06f);        // tulang/batu retak
            s.Crackle(at + 0.03f, 0.35f + i * 0.2f, 0.55f * p, 45, 2300);
        }
        s.Tone(H3, 1.6f, 0.9f, 55, 26, 0.6f);
        break;
    case 18:                                            // gurita: bumi retak dan lilitan karet
        s.Boom(H, 0.6f); s.Noise(H, 1.6f * stretch, 0.8f, 160, 90, 0, 0.2f, 1.2f); s.Crackle(H, 0.9f, 0.7f, 45, 1500);
        for (int i = 0; i < 5; i++) s.Buzz(H + (0.25f + i * 0.45f) * stretch, 0.18f, 0.22f, 130 + i * 18.0f, 260 + i * 22.0f, 700, 0.12f, 19);
        s.Whoosh(H2, 0.4f, 0.9f); s.Boom(H2, 1.0f); s.Crackle(H2, 0.6f, 0.9f, 80, 2600); break;
    case 19:                                            // digital
        for (int i = 0; i < 22; i++) {
            float f = 180.0f + ((i * 977) % 2300);
            s.Tone(i * 0.055f * stretch, 0.04f, 0.4f, f, f, 0.03f);
        }
        s.Noise(H2, 0.2f, 0.9f, 4000, 800, 1, 0.001f, 0.05f); s.Tone(H2, 0.6f, 0.7f, 1600, 45, 0.2f); break;
    default:                                            // lonceng duka + tanah
        s.Modes(H, 0.55f, 196, BELL, 6, 0.8f); s.Boom(H, 0.5f); s.Noise(H2, 0.6f, 0.7f, 600, 200, 0, 0.05f, 0.18f);
        s.Modes(H2 + 0.55f, 0.35f, 196, BELL, 6, 0.8f); break;
    }
    if (funny) switch (id) {                            // lapisan jenaka di atas dentuman
    case 0:  s.Squeak(H2 + 0.1f, 0.2f); s.Bonk(H3 + 0.4f, 0.55f, 520); break;
    case 1:  for (int i = 0; i < 9; i++) s.Buzz(H + 0.1f + i * 0.1f * stretch, 0.05f, 0.25f, i % 2 ? 620.0f : 940.0f, i % 2 ? 580.0f : 990.0f, 3000);
             s.Boing(H3, 0.35f, 170); break;
    case 2:  s.Slide(H + 0.15f, 0.5f, 0.2f, 500, 1500); s.Slide(H + 0.7f, 0.5f, 0.18f, 700, 1800); s.Squeak(H2, 0.22f); break;
    case 3:  s.Slide(H2 - 0.6f * stretch, 0.6f * stretch, 0.3f, 1700, 180); s.Bonk(H3 + 0.25f, 0.6f, 520); break;
    case 5:  s.Slide(H3 + 0.2f, 0.5f, 0.2f, 1500, 400); break;
    case 6:  s.Bonk(H + 0.02f, 0.7f, 330); s.Boing(H + 0.1f, 0.4f, 150); s.Birds(H + 0.6f, 0.14f); break;
    case 7:  s.Squeak(H + 0.12f, 0.24f); s.Squeak(H2 + 0.14f, 0.2f); s.Bonk(H3 + 0.35f, 0.55f, 700); break;
    case 8:  s.Laugh(H2 + 0.3f, 0.5f, 140, 5); s.Laugh(H3 + 0.35f, 0.4f, 105, 4); break;
    case 9:  s.Slide(H + 0.3f, 1.0f * stretch, 0.18f, 300, 1500); s.Squeak(H2 + 0.15f, 0.25f); break;
    case 15: s.Boing(H + 0.15f, 0.45f, 120); s.Birds(H + 0.7f, 0.14f); break;
    case 16: s.Slide(H + 0.2f, 0.7f, 0.2f, 350, 1300); s.Slide(H + 0.95f, 0.7f, 0.2f, 1300, 350); break;
    case 17:
        s.Bonk(H, 0.9f, 430); s.Boing(H + 0.06f, 0.42f, 230); s.Squeak(H + 0.32f, 0.16f);
        s.Bonk(H2, 1.0f, 330); s.Boing(H2 + 0.06f, 0.48f, 180); s.Squeak(H2 + 0.3f, 0.2f);
        s.Slide(H3 - 0.55f, 0.5f, 0.3f, 350, 1600);
        s.Bonk(H3, 1.3f, 210); s.Boing(H3 + 0.12f, 0.55f, 95); s.Birds(H3 + 0.65f, 0.16f); break;
    case 18: s.Squeak(H + 0.3f, 0.22f); s.Squeak(H + 1.2f * stretch, 0.22f); s.Boing(H2 + 0.08f, 0.45f, 130); break;
    case 19: s.Buzz(H2 + 0.1f, 0.3f, 0.3f, 440, 110, 1800); break;
    case 20: s.Trombone(H2 + 0.15f, 0.42f); break;
    default: s.Boing(H + 0.08f, 0.3f, 250); break;
    }
    for (int i = 0; i < level; i++)                     // double/triple/rampage: denting naik
        s.Modes(0.12f + i * 0.09f, 0.14f, 660.0f * (1 + i * 0.26f), BELL, 3, 0.16f);
    s.Reverb(id == 13 || id == 4 || id == 20 ? 0.45f : 0.22f, 0.76f);

    // normalisasi + kompresi lembut supaya padat dan keras tanpa pecah
    float peak = 0.001f;
    for (size_t i = 0; i < s.b.size(); i++) if (fabsf(s.b[i]) > peak) peak = fabsf(s.b[i]);
    const float drive = 2.2f, gain = 31000.0f * volume / 100.0f / tanhf(drive);
    const uint32_t data = (uint32_t)s.b.size() * 2;
    std::vector<uint8_t> w(44 + data);
    uint8_t* p = &w[0];
    auto u32 = [&](int at, uint32_t v) { memcpy(p + at, &v, 4); };
    auto u16 = [&](int at, uint16_t v) { memcpy(p + at, &v, 2); };
    memcpy(p, "RIFF", 4); u32(4, 36 + data); memcpy(p + 8, "WAVEfmt ", 8); u32(16, 16);
    u16(20, 1); u16(22, 1); u32(24, Synth::SR); u32(28, Synth::SR * 2); u16(32, 2); u16(34, 16);
    memcpy(p + 36, "data", 4); u32(40, data);
    const size_t fade = Synth::SR / 8;
    for (size_t i = 0; i < s.b.size(); i++) {
        float x = tanhf(s.b[i] / peak * drive);
        if (s.b.size() - i < fade) x *= (float)(s.b.size() - i) / fade;
        int16_t v = (int16_t)(x * gain);
        memcpy(p + 44 + i * 2, &v, 2);
    }
    return w;
}
