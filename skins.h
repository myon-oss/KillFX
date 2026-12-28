// Tekstur skin senjata dibuat lewat kode (tanpa sambungan). base = warna bahan, glow = bagian yang menyala
#pragma once
#include "mesh3d.h"

static const int SKIN_SIZE = 256;
static float Frac(float x) { return x - floorf(x); }
static float Soft(float d, float w) { float k = 1 - d / w; return k < 0 ? 0 : k > 1 ? 1 : k; }
static unsigned Rgb(float r, float g, float b) {
    const float c[3] = { r, g, b };
    unsigned o = 0xFF000000u;
    for (int i = 0; i < 3; i++) o |= (unsigned)(c[i] < 0 ? 0 : c[i] > 255 ? 255 : c[i]) << (16 - i * 8);
    return o;
}
static unsigned Lerp(unsigned a, unsigned b, float t) {
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return Rgb(((a >> 16) & 255) * (1 - t) + ((b >> 16) & 255) * t, ((a >> 8) & 255) * (1 - t) + ((b >> 8) & 255) * t, (a & 255) * (1 - t) + (b & 255) * t);
}
// skin 0..5
static void SkinPixel(int skin, float u, float v, unsigned& base, unsigned& glow) {
    const float tau = 6.2831853f, n = Fbm(u, v), n2 = Fbm(v + 0.37f, u + 0.61f);
    base = 0xFF202024; glow = 0xFF000000;
    if (skin == 0) {                        // damaskus: baja berlapis
        const float s = 0.5f + 0.5f * sinf((v * 11 + (n - 0.5f) * 5 + sinf(u * tau * 2) * 0.35f) * tau);
        base = Lerp(0x2A2E36, 0xC4CCD8, s * s * 0.85f + (n2 - 0.5f) * 0.3f);
    } else if (skin == 1) {                 // emas hitam: ukiran sulur
        const float a = fabsf(sinf((v * 3 + sinf(u * tau * 2) * 0.28f) * tau)), b = fabsf(sinf((u * 4 + sinf(v * tau * 3) * 0.3f) * tau));
        const float line = Soft(a, 0.17f) + Soft(b, 0.12f) * Soft(fabsf(Frac(v * 3) - 0.5f), 0.3f);
        const float shine = 0.6f + 0.4f * sinf((u + v) * tau * 3);
        base = Lerp(Lerp(0x0C0C10, 0x24222A, n), Lerp(0x8A6018, 0xFFE290, shine), line);
        glow = Lerp(0x000000, 0x503808, line);
    } else if (skin == 2) {                 // karbon neon
        const int cx = (int)(u * 32), cy = (int)(v * 32);
        const bool over = ((cx + cy) & 3) < 2;
        const float fiber = sinf((over ? Frac(u * 32) : Frac(v * 32)) * 3.14159f);
        base = Lerp(0x08090C, over ? 0x3A404C : 0x262B34, fiber);
        const float seam = fabsf(Frac(v * 2 + fabsf(Frac(u * 2) - 0.5f) * 0.6f) - 0.5f);
        const float line = Soft(seam, 0.035f), halo = Soft(seam, 0.11f);
        base = Lerp(base, 0x60F0FF, line);
        glow = Lerp(Lerp(0x000000, 0x0A3848, halo), 0x40E8FF, line);
    } else if (skin == 3) {                 // sisik naga
        float best = 9, edge = 0;
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                const float row = floorf(v * 14) + dy, off = ((int)row & 1) * 0.5f, col = floorf(u * 10 - off) + dx;
                const float x = u * 10 - off - col - 0.5f, y = v * 14 - row - 0.5f, d = sqrtf(x * x * 2.2f + (y - 0.25f) * (y - 0.25f));
                if (d < 0.92f && -row < best) { best = -row; edge = d; }
            }
        const float rim = Soft(fabsf(edge - 0.82f), 0.14f);
        base = Lerp(Lerp(0x8A1018, 0x1C0406, edge), 0xE0A838, rim);
        base = Lerp(base, 0x000000, (n - 0.5f) * 0.6f);
        glow = Lerp(0x000000, 0x702008, rim);
    } else if (skin == 4) {                 // obsidian retak ungu
        const float ridge = fabsf(n - 0.5f), line = Soft(ridge, 0.028f), halo = Soft(ridge, 0.1f);
        base = Lerp(0x07050C, 0x2A2038, n2 * n2);
        base = Lerp(base, 0xD8A8FF, line);
        glow = Lerp(Lerp(0x000000, 0x301060, halo), 0xB060FF, line);
    } else {                                // mutiara emas
        const float a = sinf((u * 2 + n * 1.5f) * tau), b = sinf((v * 3 + n2 * 1.5f) * tau);
        base = Rgb(226 + a * 18, 228 + b * 14, 236 + (a - b) * 10);
        const float band = fabsf(Frac(v * 2) - 0.5f), line = Soft(fabsf(band - 0.12f), 0.02f) + Soft(band, 0.035f);
        base = Lerp(base, Lerp(0x9A7020, 0xFFE8A0, 0.5f + 0.5f * sinf(u * tau * 4)), line);
        glow = Lerp(0x000000, 0x403010, line);
    }
}
