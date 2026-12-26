// KillFX.asi - efek kill 3D untuk GTA SA 1.0 US + SA-MP 0.3.7 R1
// Author: viella from Yogyakarta
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <d3d9.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "synth.h"
#include "mesh3d.h"

#include <vector>
#include <algorithm>
#ifdef _MSC_VER
#pragma comment(lib, "gdi32.lib")           // font menu; MinGW: tambahkan -lgdi32
#endif
struct Vec3 { float x, y, z; };
static Vec3 V(float x, float y, float z) { Vec3 v = { x, y, z }; return v; }

// ---------------------------------------------------------------- memori
static bool Readable(const void* p, size_t len) {
    MEMORY_BASIC_INFORMATION m;
    if (!p || !VirtualQuery(p, &m, sizeof(m))) return false;
    if (m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    return (const char*)p + len <= (const char*)m.BaseAddress + m.RegionSize;
}
template <class T> static T Read(uintptr_t a, T def = T()) {
    return Readable((void*)a, sizeof(T)) ? *(T*)a : def;
}

// ---------------------------------------------------------------- pengaturan
static HMODULE g_self;
static uintptr_t g_samp;
// catatan diagnosa: KillFX.log di folder yang sama dengan KillFX.asi
static void Log(const char* text, unsigned value = 0) {
    char path[MAX_PATH + 8];
    DWORD n = GetModuleFileNameA(g_self, path, MAX_PATH);
    char* slash = n ? strrchr(path, '\\') : NULL;
    strcpy(slash ? slash + 1 : path, "KillFX.log");
    FILE* f = fopen(path, "a");
    if (f) { fprintf(f, "%s 0x%X\n", text, value); fclose(f); }
}
static char g_dir[MAX_PATH], g_nick[25];
static int g_testKey = VK_END, g_menuKey = VK_INSERT;
static const int STYLES = 16;
static std::vector<uint8_t> g_wav[SOUNDS][4];
static const int SOUND_MAX = SOUNDS + 3;       // OFF, OTOMATIS, ACAK, daftar, FILE
enum { O_ON, O_STYLE, O_COLOR, O_SIZE, O_TIME, O_COUNT, O_SOUND, O_VOL, O_FLASH, O_TEXT, O_FAST, O_REAL, O_CLONE, O_HUE, O_BRIGHT, O_AURA, O_N };
static int g_opt[O_N] = { 1, STYLES, 0, 100, 100, 100, 1, 80, 1, 1, 1, 1, 1, 30, 100, 0 };
static const int OPT_MIN[O_N] = { 0, 0, 0, 50, 50, 50, 0, 0, 0, 0, 0, 0, 0, 0, 50, 0 };
static const int OPT_MAX[O_N] = { 1, STYLES, 2, 200, 200, 200, SOUND_MAX, 100, 1, 1, 1, 1, 1, 359, 150, 6 };
static const int OPT_STEP[O_N] = { 1, 1, 1, 10, 10, 10, 1, 10, 1, 1, 1, 1, 1, 10, 10, 1 };
static const char* OPT_NAME[O_N] = { "PLUGIN", "EFEK", "WARNA", "UKURAN", "DURASI", "PARTIKEL", "SUARA", "VOLUME", "KILATAN", "TEKS", "DETEKSI CEPAT", "EFEK ASLI GTA", "DUPLIKAT KORBAN", "HUE", "KECERAHAN", "AURA" };
static const char* STYLE_NAME[STYLES + 1] = { "KRISTAL", "PETIR", "API NERAKA", "LUBANG HITAM", "SAYAP MALAIKAT", "KEMBANG API", "PEDANG LANGIT", "BADAI ES", "IBLIS LAVA", "UFO CULIK",
    "METEOR", "TORNADO", "PALU RAKSASA", "GURITA LAUT", "MATRIX", "KUBURAN", "ACAK" };
static const char* SOUND_NAME[SOUND_MAX + 1] = { "OFF", "OTOMATIS", "ACAK", "KRISTAL", "PETIR", "API", "SEDOTAN VOID", "MALAIKAT",
    "PETASAN", "PEDANG", "ES", "IBLIS", "UFO", "KOIN", "HEADSHOT", "KACA PECAH", "GONG", "ARCADE", "METEOR", "ANGIN", "PALU", "GELEMBUNG", "DIGITAL", "LONCENG", "FILE SENDIRI" };
static const char* COLOR_NAME[7] = { "OTOMATIS", "BIRU", "HIJAU", "EMAS", "MERAH", "UNGU", "PUTIH" };
static const DWORD COLOR_VAL[7] = { 0, 0x00D8FF, 0x55FF66, 0xFFB000, 0xFF2244, 0xB050FF, 0xE0E8FF };
static const DWORD STYLE_COLOR[STYLES] = { 0x00D8FF, 0x7090FF, 0xFF6010, 0xA040FF, 0xFFD860, 0xFF40A0, 0xFFC830, 0x90E8FF, 0xFF5008, 0x60FF90, 0xFF7820, 0xB8C8D8, 0xFFD040, 0x30C0A0, 0x20FF40, 0x90A8FF };
static char g_ini[MAX_PATH + 16];

static void ClearSounds() {
    PlaySoundA(NULL, NULL, 0);              // hentikan dulu sebelum buffer dibuang
    for (int a = 0; a < SOUNDS; a++)
        for (int l = 0; l < 4; l++) g_wav[a][l].clear();
}
static void SaveConfig() {
    for (int i = 0; i < O_N; i++) {
        char v[16];
        snprintf(v, sizeof(v), "%d", g_opt[i]);
        WritePrivateProfileStringA("KillFX", OPT_NAME[i], v, g_ini);
    }
}

static void LoadConfig() {
    GetModuleFileNameA(g_self, g_dir, MAX_PATH);
    char* slash = strrchr(g_dir, '\\');
    if (slash) slash[1] = 0;
    snprintf(g_ini, sizeof(g_ini), "%sKillFX.ini", g_dir);
    const char* ini = g_ini;
    for (int i = 0; i < O_N; i++) {
        int v = GetPrivateProfileIntA("KillFX", OPT_NAME[i], g_opt[i], ini);
        g_opt[i] = v < OPT_MIN[i] ? OPT_MIN[i] : (v > OPT_MAX[i] ? OPT_MAX[i] : v);
    }
    g_menuKey = GetPrivateProfileIntA("KillFX", "MenuKey", VK_INSERT, ini);
    g_testKey = GetPrivateProfileIntA("KillFX", "TestKey", VK_END, ini);
    GetPrivateProfileStringA("KillFX", "Nick", "", g_nick, sizeof(g_nick), ini);
    if (!g_nick[0]) {                       // dari parameter launcher: -n Nama
        const char* p = strstr(GetCommandLineA(), " -n ");
        if (p) sscanf(p + 4, "%24s", g_nick);
    }
    if (!g_nick[0]) {                       // cadangan: registry SA-MP
        DWORD size = sizeof(g_nick) - 1;
        HKEY key;
        if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\SAMP", 0, KEY_READ, &key) == ERROR_SUCCESS) {
            RegQueryValueExA(key, "PlayerName", NULL, NULL, (BYTE*)g_nick, &size);
            RegCloseKey(key);
        }
    }
}

// ---------------------------------------------------------------- posisi korban
static uintptr_t LocalPed() { return Read<uintptr_t>(0xB7CD98); }
static bool EntityPos(uintptr_t e, Vec3& out) {
    if (!e) return false;
    uintptr_t m = Read<uintptr_t>(e + 0x14);
    uintptr_t a = m ? m + 0x30 : e + 0x4;
    if (!Readable((void*)a, sizeof(Vec3))) return false;
    out = *(Vec3*)a;
    return true;
}

typedef bool(__cdecl* CalcScreen_t)(const Vec3&, Vec3*, float*, float*, bool, bool);
static bool Project(const Vec3& world, Vec3& scr, float& ppu) {
    float w = 0, h = 0;
    if (!((CalcScreen_t)0x70CE30)(world, &scr, &w, &h, false, false) || scr.z < 0.5f) return false;
    ppu = w;                                // piksel per satu meter di kedalaman ini
    return true;
}

static int g_spawnPed = -1, g_aimPed = -1, g_hitPed = -1;
static Vec3 g_aimPos, g_hitPos;
static Vec3 g_seen[1000], g_before[1000];
static DWORD g_jumpTime[1000];
static int g_source;                        // 0 tebakan, 1 nama, 2 bidikan, 3 peluru
static DWORD g_aimTime, g_hitTime;

static Vec3 VictimPos() {
    DWORD now = GetTickCount();
    g_spawnPed = -1;
    g_source = 3;
    if (g_hitTime && now - g_hitTime < 1500) { g_spawnPed = g_hitPed; return g_hitPos; }
    g_source = 2;
    if (g_aimTime && now - g_aimTime < 4000) { g_spawnPed = g_aimPed; return g_aimPos; }
    g_source = 3;
    if (g_hitTime && now - g_hitTime < 4000) { g_spawnPed = g_hitPed; return g_hitPos; }
    g_source = 0;
    Vec3 p = V(0, 0, 0);                    // cadangan: di depan kamera
    EntityPos(LocalPed(), p);
    uintptr_t cam = Read<uintptr_t>(0xB6F028 + 0x14);
    if (Readable((void*)cam, 0x40)) {
        Vec3 f = *(Vec3*)(cam + 0x10);
        p.x += f.x * 8; p.y += f.y * 8;
    }
    return p;
}

// ---------------------------------------------------------------- efek
struct Effect { bool on, needName; float age; Vec3 pos; int level, style; char victim[25]; unsigned fired;
                int ped; uintptr_t clone; BYTE cloneFlag; };
static Effect g_fx[6];
static int g_next, g_streak;
static DWORD g_lastKill;

// ambil acak satu .wav dari folder KillFX_suara
static bool PlayOwnFile() {
    char pat[MAX_PATH + 32], file[MAX_PATH * 2];
    snprintf(pat, sizeof(pat), "%sKillFX_suara\\*.wav", g_dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return false;
    int count = 0;
    DWORD r = GetTickCount() / 13;
    do {
        if (++count == 1 || (r = r * 1103515245u + 12345u, (r >> 16) % count == 0))
            snprintf(file, sizeof(file), "%sKillFX_suara\\%s", g_dir, fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    PlaySoundA(file, NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
    return true;
}
static void PlayKillSound(int style, int level) {
    int mode = g_opt[O_SOUND];
    if (!mode) return;
    if (mode == SOUND_MAX && PlayOwnFile()) return;
    int id = style < 10 ? style : style + 5;  // OTOMATIS: sesuai efek
    if (mode == 2) id = (int)((GetTickCount() / 11) % SOUNDS);
    else if (mode >= 3 && mode < SOUND_MAX) id = mode - 3;
    std::vector<uint8_t>& w = g_wav[id][level];
    if (w.empty()) { PlaySoundA(NULL, NULL, 0); w = MakeKillWav(id, level, g_opt[O_VOL]); }
    PlaySoundA((LPCSTR)&w[0], NULL, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

static float Life(int style) { return style >= 10 ? 3.0f : style == 8 ? 4.4f : style == 9 ? 4.2f : style == 3 ? 3.8f : 2.5f; }

static int PedByName(const char* name) {
    size_t n = strlen(name);
    uintptr_t info = Read<uintptr_t>(g_samp + 0x21A0F8), pools = Read<uintptr_t>(info + 0x3CD);
    uintptr_t players = Read<uintptr_t>(pools + 0x18), pool = Read<uintptr_t>(0xB74490);
    if (!n || n > 24 || !info || !pools || !players || !pool) return -1;
    uintptr_t objs = Read<uintptr_t>(pool);
    int size = Read<int>(pool + 8);
    for (int id = 0; id < 1004; id++) {
        uintptr_t rp = Read<uintptr_t>(players + 0x2E + id * 4);
        if (!rp) continue;
        for (int off = 0x10; off >= 0x0C; off -= 4) {   // std::string nama
            uintptr_t str = rp + off;
            if (Read<DWORD>(str + 0x10) != n) continue;
            uintptr_t text = Read<DWORD>(str + 0x14) > 15 ? Read<uintptr_t>(str) : str;
            if (!Readable((void*)text, n) || memcmp((void*)text, name, n)) continue;
            uintptr_t actor = Read<uintptr_t>(Read<uintptr_t>(rp));
            uintptr_t ped = Read<uintptr_t>(actor + 0x2A4);
            if (ped < objs || (ped - objs) % 0x7C4 || (int)((ped - objs) / 0x7C4) >= size) return -1;
            return (int)((ped - objs) / 0x7C4);
        }
    }
    return -1;
}

// ---------------------------------------------------------------- duplikat karakter korban
typedef void*(__cdecl* PedNew_t)(unsigned);
typedef void(__thiscall* PedCtor_t)(void*, int, unsigned);
typedef void(__cdecl* World_t)(void*);
typedef void(__thiscall* Method_t)(void*);
typedef void(__thiscall* Delete_t)(void*, int);

static int PoolIndex(uintptr_t ped) {
    uintptr_t pool = Read<uintptr_t>(0xB74490), objs = Read<uintptr_t>(pool);
    if (!objs || ped < objs || (ped - objs) % 0x7C4) return -1;
    int i = (int)((ped - objs) / 0x7C4);
    return i < Read<int>(pool + 8) ? i : -1;
}
static BYTE PoolFlag(int i) { return Read<BYTE>(Read<uintptr_t>(Read<uintptr_t>(0xB74490) + 4) + i, 0x80); }

static void Place(uintptr_t ped, const Vec3& p) {
    uintptr_t m = Read<uintptr_t>(ped + 0x14);
    uintptr_t a = m ? m + 0x30 : ped + 0x4;
    if (!Readable((void*)a, sizeof(Vec3))) return;
    *(Vec3*)a = p;
    if (Readable((void*)(ped + 0x44), sizeof(Vec3))) *(Vec3*)(ped + 0x44) = V(0, 0, 0);   // tanpa gravitasi
    if (m && Read<uintptr_t>(ped + 0x18)) {
        ((Method_t)0x446F90)((void*)ped);       // CEntity::UpdateRwMatrix
        ((Method_t)0x532B00)((void*)ped);       // CEntity::UpdateRwFrame
    }
}
static void* g_cloneVt[64];
static void** g_pedVt;
static void __fastcall Idle(void*, void*) {}
static void Freeze(uintptr_t ped) {
    void** vt = *(void***)ped;
    if (vt == g_cloneVt || !Readable(vt, sizeof(g_cloneVt))) return;
    g_pedVt = vt;
    memcpy(g_cloneVt, vt, sizeof(g_cloneVt));
    g_cloneVt[10] = (void*)Idle;            // ProcessControl: tanpa AI, jalan, dan gravitasi
    g_cloneVt[11] = (void*)Idle;            // ProcessCollision
    g_cloneVt[12] = (void*)Idle;            // ProcessShift
    *(void***)ped = g_cloneVt;
}
static uintptr_t MakeClone(int source, const Vec3& pos, BYTE& flag) {
    if (!g_opt[O_CLONE] || source < 0) return 0;
    uintptr_t src = Read<uintptr_t>(Read<uintptr_t>(0xB74490)) + (uintptr_t)source * 0x7C4;
    unsigned model = Read<WORD>(src + 0x22);
    if (!model || model >= 20000 || Read<BYTE>(0x8E4CC0 + model * 20 + 0x10) != 1) return 0;   // skin belum dimuat
    void* mem = ((PedNew_t)0x5E4720)(0x79C);
    if (!mem) return 0;
    ((PedCtor_t)0x5DDB70)(mem, 4, model);       // CCivilianPed
    uintptr_t ped = (uintptr_t)mem;
    *(BYTE*)(ped + 0x484) = 2;                  // milik skrip: tidak dihapus otomatis oleh game
    *(DWORD*)(ped + 0x1C) &= ~1u;               // tanpa tabrakan
    Place(ped, pos);
    ((World_t)0x563220)(mem);                   // CWorld::Add
    Freeze(ped);
    int i = PoolIndex(ped);
    flag = i >= 0 ? PoolFlag(i) : 0x80;
    return ped;
}
static bool CloneAlive(const Effect& e) {
    int i = e.clone ? PoolIndex(e.clone) : -1;
    return i >= 0 && PoolFlag(i) == e.cloneFlag;
}
static void Release(Effect& e) {
    if (CloneAlive(e)) {
        if (*(void***)e.clone == g_cloneVt) *(void***)e.clone = g_pedVt;
        ((World_t)0x563280)((void*)e.clone);    // CWorld::Remove
        ((Delete_t)(*(void***)e.clone)[0])((void*)e.clone, 1);
    }
    e.clone = 0;
}
static bool IsClone(uintptr_t ped) {
    for (int i = 0; i < 6; i++)
        if (g_fx[i].clone == ped) return true;
    return false;
}
static bool Lifts(int style) { return style >= 0; }      // semua efek punya gerakan

// tempelkan pusat efek ke tanah (pusat badan = 1 m di atas tanah)
static float GroundZ(const Vec3& p) {
    bool found = false;
    float z = ((float(__cdecl*)(float, float, float, bool*, void**))0x5696C0)(p.x, p.y, p.z + 0.5f, &found, NULL);
    return found ? z + 1.0f : p.z;
}

// posisi tempat ped itu mati (bukan tempat dia respawn)
static bool DeathPos(int i, Vec3& out) {
    if (i < 0 || i >= 1000 || !EntityPos(Read<uintptr_t>(Read<uintptr_t>(0xB74490)) + i * 0x7C4, out)) return false;
    if (g_jumpTime[i] && GetTickCount() - g_jumpTime[i] < 8000) out = g_before[i];
    return true;
}

static void Spawn(const char* victim, const Vec3& pos, bool needName) {
    if (!g_opt[O_ON]) return;
    DWORD now = GetTickCount();
    g_streak = (g_lastKill && now - g_lastKill < 8000) ? g_streak + 1 : 1;
    g_lastKill = now;
    Effect& e = g_fx[g_next++ % 6];
    Release(e);
    e.on = true; e.fired = 0;
    { int named = PedByName(victim); e.ped = named >= 0 ? named : g_spawnPed; }
    g_spawnPed = -1;
     e.needName = needName; e.age = 0; e.pos = pos;
    e.level = g_streak > 4 ? 3 : g_streak - 1;
    e.style = g_opt[O_STYLE] >= STYLES ? (int)((now / 7) % STYLES) : g_opt[O_STYLE];
    snprintf(e.victim, sizeof(e.victim), "%s", victim);
    int named = PedByName(victim);
    if (named >= 0) { Vec3 real; if (DeathPos(named, real)) { e.pos = real; g_source = 1; } }
    e.pos.z = GroundZ(e.pos);
    if (Lifts(e.style)) e.clone = MakeClone(e.ped, e.pos, e.cloneFlag);
    PlayKillSound(e.style, e.level);
}

static DWORD g_touched[1000];
static BYTE g_life[1000];                   // 0 tidak dikenal, 1 hidup, 2 mati

// Lacak target yang ditembak/dipukul; picu efek begitu animasi matinya mulai
static void TrackTargets(float sw, float sh) {
    uintptr_t me = LocalPed(), pool = Read<uintptr_t>(0xB74490);
    Vec3 mine;
    if (!EntityPos(me, mine) || !pool) return;
    uintptr_t objs = Read<uintptr_t>(pool), flags = Read<uintptr_t>(pool + 4);
    int size = Read<int>(pool + 8);
    if (size <= 0 || size > 1000 || !Readable((void*)flags, size)) return;
    DWORD now = GetTickCount();
    bool attacking = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    float best = sh * 0.18f, nearest = 1e9f;
    int aimed = -1;
    for (int i = 0; i < size; i++) {
        uintptr_t ped = objs + (uintptr_t)i * 0x7C4;
        Vec3 p, s; float ppu;
        if ((*(uint8_t*)(flags + i) & 0x80) || ped == me || IsClone(ped) || !EntityPos(ped, p)) { g_life[i] = 0; g_touched[i] = 0; continue; }
        int st = Read<int>(ped + 0x530);
        bool dead = st == 54 || st == 55 || Read<float>(ped + 0x540, 100.0f) <= 0.0f;
        bool justDied = dead && g_life[i] == 1;
        g_life[i] = dead ? 2 : 1;
        float mx = p.x - g_seen[i].x, my = p.y - g_seen[i].y, mz = p.z - g_seen[i].z;
        if (mx * mx + my * my + mz * mz > 15 * 15) { g_before[i] = g_seen[i]; g_jumpTime[i] = now; }    // respawn / teleport
        g_seen[i] = p;
        float dx = p.x - mine.x, dy = p.y - mine.y, dz = p.z - mine.z;
        float dist = dx * dx + dy * dy + dz * dz;
        if (dist > 200.0f * 200.0f) continue;
        if (justDied && g_opt[O_FAST] && g_touched[i] && now - g_touched[i] < 2000) {
            g_touched[i] = 0;
            g_spawnPed = i; Spawn("", p, true);   // nama menyusul dari killfeed
        }
        if (dead) continue;
        if (Read<uintptr_t>(ped + 0x764) == me && dist < nearest) {
            nearest = dist; g_hitPos = p; g_hitTime = now; g_hitPed = i;
        }
        if (attacking && Project(p, s, ppu)) {
            float chx = Read<float>(0xB6EC14, 0.53f), chy = Read<float>(0xB6EC10, 0.4f);
            if (!(chx > 0.3f && chx < 0.7f)) chx = 0.53f;
            if (!(chy > 0.3f && chy < 0.7f)) chy = 0.4f;
            float d = sqrtf((s.x - sw * chx) * (s.x - sw * chx) + (s.y - sh * chy) * (s.y - sh * chy));
            if (d < best) { best = d; aimed = i; g_aimPos = p; g_aimTime = now; g_aimPed = i; }
        }
    }
    if (aimed >= 0) g_touched[aimed] = now;
}

// ---------------------------------------------------------------- partikel asli GTA SA 1.0 US
// Hanya visual: tidak ada damage. Sumber nama: effects.fxp
struct FxEvent { int style; float at; const char* name; float dx, dz, life; };
static const FxEvent EVENTS[] = {
    { 0, 0, "camflash", 0, 0, 1 }, { 0, 0, "explosion_small", 0, -0.8f, 2 },
    { 1, 0, "explosion_small", 0, -0.8f, 2 }, { 1, 0, "shootlight", 0, 1, 1 }, { 1, 0.3f, "camflash", 0, 0, 1 },
    { 2, 0, "explosion_molotov", 0, -0.9f, 3 }, { 2, 0, "fire_large", 0, -0.9f, 2.3f },
    { 3, 0, "riot_smoke", 0, -0.5f, 2 }, { 3, 2.55f, "explosion_large", 0, 0.8f, 3 },
    { 4, 0, "camflash", 0, 0.5f, 1 }, { 4, 0, "smoke_flare", 0, -0.9f, 2 },
    { 5, 0, "explosion_small", 0, 1.8f, 2 }, { 5, 0.3f, "explosion_small", 1.2f, 2.8f, 2 }, { 5, 0.6f, "explosion_small", -1.2f, 3.4f, 2 },
    { 6, 0.18f, "explosion_medium", 0, -0.8f, 2.5f },
    { 7, 0, "extinguisher", 0, 0, 1.5f }, { 7, 0, "water_splash_big", 0, -0.8f, 2 },
    { 8, 0, "fire_large", 1.4f, -0.9f, 4 }, { 8, 0, "fire_large", -1.4f, -0.9f, 4 },
    { 8, 1.0f, "explosion_molotov", 0, -0.9f, 3 }, { 8, 3.5f, "explosion_fuel_car", 0, -0.9f, 3 },
    { 9, 0.7f, "camflash", 0, 0, 1 }, { 9, 0.9f, "heli_dust", 0, -0.9f, 2 }, { 9, 3.5f, "explosion_small", 0, 4.2f, 2 },
    { 10, 0.6f, "explosion_fuel_car", 0, -0.9f, 4 }, { 10, 0.6f, "fire_med", 0, -0.9f, 2.2f },
    { 11, 0, "heli_dust", 0, -0.9f, 2.8f }, { 11, 0.2f, "riot_smoke", 0, -0.9f, 2.5f },
    { 12, 0.45f, "explosion_medium", 0, -0.9f, 2.5f },
    { 13, 0, "water_splash_big", 0, -0.9f, 2.5f }, { 13, 1.9f, "water_splash_big", 0, -0.9f, 1 },
    { 14, 0, "camflash", 0, 0, 1 }, { 14, 0, "shootlight", 0, 0.5f, 1 },
    { 15, 0, "smoke_flare", 0, -0.9f, 2.8f }, { 15, 0, "explosion_small", 0, -0.9f, 2 },
};
struct LiveFx { void* sys; DWORD until; };
static LiveFx g_live[48];
typedef void*(__thiscall* CreateFx_t)(void*, const char*, Vec3*, void*, unsigned char);
typedef void(__thiscall* FxCall_t)(void*);

static void UpdateNative() {
    DWORD now = GetTickCount();
    for (int i = 0; i < 48; i++)
        if (g_live[i].sys && (int)(now - g_live[i].until) >= 0) {
            ((FxCall_t)0x4AA3F0)(g_live[i].sys);        // FxSystem_c::Kill
            g_live[i].sys = NULL;
        }
    if (!g_opt[O_REAL]) return;
    for (int i = 0; i < 6; i++) {
        Effect& e = g_fx[i];
        if (!e.on) continue;
        int n = 0;
        for (int k = 0; k < (int)(sizeof(EVENTS) / sizeof(EVENTS[0])); k++) {
            const FxEvent& ev = EVENTS[k];
            if (ev.style != e.style) continue;
            unsigned bit = 1u << n++;
            if ((e.fired & bit) || e.age < ev.at * g_opt[O_TIME] / 100.0f) continue;
            e.fired |= bit;
            int slot = 0;
            while (slot < 48 && g_live[slot].sys) slot++;
            if (slot == 48) continue;
            Vec3 p = V(e.pos.x + ev.dx, e.pos.y, e.pos.z + ev.dz);
            void* sys = ((CreateFx_t)0x4A9BE0)((void*)0xA9AE80, ev.name, &p, NULL, 1);
            if (!sys) continue;
            ((FxCall_t)0x4AA2F0)(sys);                  // FxSystem_c::Play
            g_live[slot].sys = sys;
            g_live[slot].until = now + (DWORD)(ev.life * 1000);
        }
    }
}

// ---------------------------------------------------------------- deteksi kill
#pragma pack(push, 1)
struct KillEntry { char killer[25], victim[25]; DWORD cKiller, cVictim; BYTE weapon; };
#pragma pack(pop)
static KillEntry g_prev[5];
static bool g_havePrev;

static void CheckKills() {
    uintptr_t info = Read<uintptr_t>(g_samp + 0x21A0EC);
    if (!info || !Readable((void*)(info + 4), sizeof(g_prev))) { g_havePrev = false; return; }
    KillEntry cur[5];
    memcpy(cur, (void*)(info + 4), sizeof(cur));
    if (g_havePrev) {
        int shift = 0;                      // entri baru masuk dari bawah, yang lama naik
        while (shift < 5 && memcmp(cur, g_prev + shift, (5 - shift) * sizeof(KillEntry))) shift++;
        for (int i = 5 - shift; i < 5; i++) {
            char killer[25] = {0}, victim[25] = {0};
            memcpy(killer, cur[i].killer, 24);
            memcpy(victim, cur[i].victim, 24);
            if (!victim[0] || cur[i].weapon >= 200) continue;   // 200/201 = join/leave
            if (!strcmp(victim, g_nick)) { g_streak = 0; g_lastKill = 0; }
            else if (!strcmp(killer, g_nick)) {
                Effect* wait = NULL;        // sudah muncul lewat deteksi cepat?
                for (int k = 0; k < 6; k++)
                    if (g_fx[k].on && g_fx[k].needName && g_fx[k].age < 3 && (!wait || g_fx[k].age > wait->age))
                        wait = &g_fx[k];
                if (wait) {
                    snprintf(wait->victim, sizeof(wait->victim), "%s", victim); wait->needName = false;
                    int named = PedByName(victim);
                    if (named >= 0 && named != wait->ped) {
                        wait->ped = named;
                        Vec3 at; if (DeathPos(named, at)) { wait->pos = at; wait->pos.z = GroundZ(at); g_source = 1; }
                        Release(*wait);
                        if (Lifts(wait->style)) wait->clone = MakeClone(named, wait->pos, wait->cloneFlag);
                    }
                }
                else { Vec3 at = VictimPos(); Spawn(victim, at, false); }
            }
        }
    }
    memcpy(g_prev, cur, sizeof(cur));
    g_havePrev = true;
}

// ---------------------------------------------------------------- menggambar
struct Vtx { float x, y, z, rhw; DWORD c; float u, v; };
static IDirect3DDevice9* g_dev;
static float g_sh = 720;
enum { TX_WHITE, TX_GLOW, TX_SMOKE, TX_STAR, TX_SHAPES, TX_FONT = TX_SHAPES, TX_N };
static IDirect3DTexture9* g_tex[TX_N];
static std::vector<Vtx> g_batch;

static int g_cur = TX_WHITE;
static float g_z = 0;                       // kedalaman 0..1 untuk z-buffer
static float g_near = 0.3f, g_far = 800.0f;
static float ZOf(float depth) { return depth > g_near ? g_far / (g_far - g_near) * (1 - g_near / depth) : 0; }

static float Clamp1(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static float Noise(int x, int y) {
    unsigned n = x * 374761393u + y * 668265263u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return (n & 0xFFFF) / 65535.0f;
}
static float Smooth(float x, float y) {
    int ix = (int)x, iy = (int)y;
    float fx = x - ix, fy = y - iy;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    float a = Noise(ix, iy) + (Noise(ix + 1, iy) - Noise(ix, iy)) * fx;
    float b = Noise(ix, iy + 1) + (Noise(ix + 1, iy + 1) - Noise(ix, iy + 1)) * fx;
    return a + (b - a) * fy;
}
// tekstur dibuat lewat kode; pool MANAGED aman saat alt-tab
static bool MakeTextures(IDirect3DDevice9* dev) {
    static IDirect3DDevice9* owner;
    if (owner == dev) return true;
    for (int k = 0; k < TX_SHAPES; k++) {
        if (FAILED(dev->CreateTexture(64, 64, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &g_tex[k], NULL))) return false;
        D3DLOCKED_RECT lr;
        if (FAILED(g_tex[k]->LockRect(0, &lr, NULL, 0))) return false;
        for (int y = 0; y < 64; y++) {
            DWORD* row = (DWORD*)((BYTE*)lr.pBits + y * lr.Pitch);
            for (int x = 0; x < 64; x++) {
                float dx = (x - 31.5f) / 31.5f, dy = (y - 31.5f) / 31.5f;
                float d = sqrtf(dx * dx + dy * dy), a = 1;
                float soft = Clamp1(1 - d);
                if (k == TX_GLOW) a = Clamp1(soft * soft * 1.3f + Clamp1((0.35f - d) * 3));
                if (k == TX_SMOKE) a = Clamp1(soft * 1.8f) * Clamp1(Smooth(x / 9.0f, y / 9.0f) * 0.8f + Smooth(x / 4.0f, y / 4.0f) * 0.5f);
                if (k == TX_STAR) a = Clamp1(soft * soft * soft + Clamp1(1 - fabsf(dx) * 14) * soft + Clamp1(1 - fabsf(dy) * 14) * soft);
                row[x] = ((DWORD)(a * 255) << 24) | 0xFFFFFF;
            }
        }
        g_tex[k]->UnlockRect(0);
    }
    owner = dev;
    return true;
}
static void Flush() {
    if (g_batch.empty()) return;
    g_dev->SetTexture(0, g_tex[g_cur]);
    g_dev->DrawPrimitiveUP(D3DPT_TRIANGLELIST, (UINT)(g_batch.size() / 3), &g_batch[0], sizeof(Vtx));
    g_batch.clear();
}
static void Use(int tex) {
    if (tex != g_cur || g_batch.size() > 9000) { Flush(); g_cur = tex; }
}
static float g_bright = 1;                  // pengali alfa untuk lapisan cahaya
static void Put(float x, float y, DWORD c, float u, float v) {
    if (g_bright != 1) {
        float a = (c >> 24) * g_bright;
        c = (c & 0xFFFFFF) | ((DWORD)(a > 255 ? 255 : a) << 24);
    }
    Vtx p = { x, y, g_z, 1, c, u, v };
    g_batch.push_back(p);
}

static DWORD Col(DWORD rgb, float a) {
    return ((DWORD)(Clamp1(a) * 255) << 24) | rgb;
}
static void Tri(float x1, float y1, float x2, float y2, float x3, float y3, DWORD a, DWORD b, DWORD c) {
    Use(TX_GLOW);                           // tengah glow = solid
    Put(x1, y1, a, 0.5f, 0.5f); Put(x2, y2, b, 0.5f, 0.5f); Put(x3, y3, c, 0.5f, 0.5f);
}
static void Rect(float x, float y, float w, float h, DWORD top, DWORD bottom) {
    Tri(x, y, x + w, y, x, y + h, top, top, bottom);
    Tri(x + w, y, x + w, y + h, x, y + h, top, bottom, bottom);
}
// empat titik: urutan kiri-atas, kanan-atas, kiri-bawah, kanan-bawah
static void Quad(int tex, const float* p, DWORD c, float u0, float u1) {
    Use(tex);
    Put(p[0], p[1], c, u0, 0); Put(p[2], p[3], c, u1, 0); Put(p[4], p[5], c, u0, 1);
    Put(p[2], p[3], c, u1, 0); Put(p[6], p[7], c, u1, 1); Put(p[4], p[5], c, u0, 1);
}
// garis lembut berujung bulat
static void Line2D(float x1, float y1, float x2, float y2, float t, DWORD c) {
    float dx = x2 - x1, dy = y2 - y1, len = sqrtf(dx * dx + dy * dy);
    if (len < 0.01f) { dx = 1; dy = 0; len = 1; }
    float r = t * 1.5f, ex = dx / len * r, ey = dy / len * r, nx = -ey, ny = ex;
    float a[8] = { x1 - ex + nx, y1 - ey + ny, x1 + nx, y1 + ny, x1 - ex - nx, y1 - ey - ny, x1 - nx, y1 - ny };
    float m[8] = { x1 + nx, y1 + ny, x2 + nx, y2 + ny, x1 - nx, y1 - ny, x2 - nx, y2 - ny };
    float b[8] = { x2 + nx, y2 + ny, x2 + ex + nx, y2 + ey + ny, x2 - nx, y2 - ny, x2 + ex - nx, y2 + ey - ny };
    Quad(TX_GLOW, a, c, 0, 0.5f);
    Quad(TX_GLOW, m, c, 0.5f, 0.5f);
    Quad(TX_GLOW, b, c, 0.5f, 1);
}

static Vec3 g_origin;
static float g_scale = 1;
static bool g_preview;                      // true = gambar ke kotak preview menu
static float g_pvSpin, g_fxTime;
static float g_pvX, g_pvY, g_pvS;
static bool ProjectFx(const Vec3& p, Vec3& out, float& ppu) {
    Vec3 q = V(g_origin.x + (p.x - g_origin.x) * g_scale, g_origin.y + (p.y - g_origin.y) * g_scale,
               g_origin.z - 0.95f + (p.z - g_origin.z + 0.95f) * g_scale);
    if (g_preview) {                        // kamera virtual
        float x = q.x * cosf(g_pvSpin) - q.y * sinf(g_pvSpin), y = q.x * sinf(g_pvSpin) + q.y * cosf(g_pvSpin);
        float f = 12.0f / (12.0f + y);
        out = V(g_pvX + x * g_pvS * f, g_pvY - (q.z - 0.55f + y * 0.22f) * g_pvS * f, 12.0f + y);
        ppu = g_pvS * f;
        return true;
    }
    return Project(q, out, ppu);
}
// gambar partikel yang selalu menghadap kamera
static void Sprite(const Vec3& pos, float size, DWORD c, int tex, float rot) {
    Vec3 s; float ppu;
    if (!ProjectFx(pos, s, ppu)) return;
    g_z = ZOf(s.z);
    float r = size * g_scale * ppu;
    if (r > g_sh * 0.45f) r = g_sh * 0.45f;
    float cs = cosf(rot) * r, sn = sinf(rot) * r;
    float p[8] = { s.x - cs + sn, s.y - sn - cs, s.x + cs + sn, s.y + sn - cs,
                   s.x - cs - sn, s.y - sn + cs, s.x + cs - sn, s.y + sn + cs };
    Quad(tex, p, c, 0, 1);
}
static void Line3D(const Vec3& a, const Vec3& b, float width, DWORD c) {
    Vec3 sa, sb; float pa, pb;
    if (!ProjectFx(a, sa, pa) || !ProjectFx(b, sb, pb)) return;
    float t = width * g_scale * (pa + pb) * 0.5f;
    if (t < 1.0f) t = 1.0f;
    if (t > 40.0f) t = 40.0f;
    g_z = ZOf((sa.z + sb.z) * 0.5f);
    Line2D(sa.x, sa.y, sb.x, sb.y, t, c);
}
static Vec3 Around(const Vec3& o, float r, float ang, float z) {
    return V(o.x + cosf(ang) * r, o.y + sinf(ang) * r, o.z + z);
}

static void Tri3D(const Vec3& a, const Vec3& b, const Vec3& c, DWORD ca, DWORD cb, DWORD cc) {
    Vec3 x, y, z; float p;
    if (ProjectFx(a, x, p) && ProjectFx(b, y, p) && ProjectFx(c, z, p)) g_z = ZOf((x.z + y.z + z.z) / 3), Tri(x.x, x.y, y.x, y.y, z.x, z.y, ca, cb, cc);
}
static void Blend(bool glow) {
    Flush();
    g_bright = glow ? g_opt[O_BRIGHT] / 100.0f : 1;
    g_dev->SetRenderState(D3DRS_DESTBLEND, glow ? D3DBLEND_ONE : D3DBLEND_INVSRCALPHA);
}
static void Ring(const Vec3& c, float rad, float w, DWORD col) {
    float inner = rad - w * 2, outer = rad + w * 2;
    if (inner < 0) inner = 0;
    for (int i = 0; i < 48; i++) {
        float a1 = i * 6.2831853f / 48, a2 = (i + 1) * 6.2831853f / 48, p[8], ppu;
        Vec3 v[4] = { Around(c, outer, a1, 0), Around(c, outer, a2, 0), Around(c, inner, a1, 0), Around(c, inner, a2, 0) };
        int k = 0;
        float s0 = 0;
        for (; k < 4; k++) {
            Vec3 s;
            if (!ProjectFx(v[k], s, ppu)) break;
            p[k * 2] = s.x; p[k * 2 + 1] = s.y; s0 += s.z / 4;
        }
        if (k == 4) { g_z = ZOf(s0); Quad(TX_GLOW, p, col, 0.5f, 0.5f); }
    }
}
static void Shards(const Vec3& o, float t, int n, float power, float grav, float size, DWORD col, float a) {
    for (int i = 0; i < n; i++) {
        float ang = i * 2.39996f, sp = power * (0.5f + (i % 7) * 0.13f), up = power * (0.5f + (i % 5) * 0.3f);
        Vec3 p[2];
        for (int k = 0; k < 2; k++) {
            float u = t - (1 - k) * 0.06f;
            if (u < 0) u = 0;
            float z = up * u - grav * u * u;
            if (z < -0.9f) z = -0.9f;
            p[k] = Around(o, sp * (1 - expf(-u * 1.8f)), ang, z);
        }
        Line3D(p[0], p[1], size * 0.35f, Col(col, a));
        Sprite(p[1], size * 1.6f, Col(col, a), TX_GLOW, 0);
        if (i % 3 == 0) Sprite(p[1], size * 2.8f, Col(0xFFFFFF, a * (0.5f + 0.5f * sinf(t * 20 + i))), TX_STAR, t * 3 + i);
    }
}
// lapisan dasar semua efek: kilatan, asap, bara, cahaya tanah
static void Burst(const Vec3& o, float t, int n, DWORD col, float fade) {
    Vec3 c = o; c.z += 0.2f;
    Blend(false);
    for (int i = 0; i < 14; i++) {
        float ang = i * 2.39996f, r = (0.3f + (i % 5) * 0.28f) * (1 - expf(-t * 3));
        Vec3 p = Around(o, r, ang, -0.6f + (i % 3) * 0.25f + t * (0.25f + (i % 4) * 0.12f));
        Sprite(p, 0.4f + t * 0.45f, Col(i % 2 ? 0x25222A : 0x3A3238, 0.55f * fade * Clamp1(t * 8)), TX_SMOKE, i + t * (i % 2 ? 0.7f : -0.5f));
    }
    Blend(true);
    if (t < 0.35f) {
        float k = 1 - t / 0.35f;
        Sprite(c, 1.0f + t * 7, Col(0xFFFFFF, k), TX_GLOW, 0);
        Sprite(c, 3.5f, Col(col, k), TX_STAR, t * 2);
    }
    Sprite(c, 2.2f, Col(col, 0.55f * fade), TX_GLOW, 0);
    Sprite(V(o.x, o.y, o.z - 0.8f), 1.8f, Col(col, 0.5f * fade), TX_GLOW, 0);
    Shards(o, t, n, 3.2f, 3.5f, 0.07f, col, fade * Clamp1((2.0f - t) * 1.5f));
    for (int i = 0; i < n; i++) {           // bara melayang naik
        float k = fmodf(t * 0.5f + i * 0.0917f, 1.0f);
        Vec3 p = Around(o, 0.3f + (i % 9) * 0.16f, i * 2.4f + t, -0.9f + k * 3.0f);
        Sprite(p, 0.06f * (1 - k), Col(col, (1 - k) * fade), TX_GLOW, 0);
    }
}

static float Sat(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static Vec3 g_right;                        // arah kanan layar, agar figur menghadap kamera
static void FaceCamera(const Vec3& o) {
    g_right = V(1, 0, 0);
    uintptr_t cam = Read<uintptr_t>(0xB6F028 + 0x14);
    if (!Readable((void*)cam, 0x40)) return;
    Vec3 c = *(Vec3*)(cam + 0x30);
    float dx = o.x - c.x, dy = o.y - c.y, len = sqrtf(dx * dx + dy * dy);
    if (len > 0.01f) g_right = V(dy / len, -dx / len, 0);
}
static Vec3 At(const Vec3& c, float x, float z) { return V(c.x + g_right.x * x, c.y + g_right.y * x, c.z + z); }
static void Limb(const Vec3& c, float x1, float z1, float x2, float z2, float w, DWORD col) {
    Line3D(At(c, x1, z1), At(c, x2, z2), w, col);
}
// siluet jiwa korban; k = ukuran, kick = gerakan meronta
static void Disc(const Vec3& c, float r, DWORD in, DWORD out) {
    for (int i = 0; i < 32; i++)
        Tri3D(c, Around(c, r, i * TAU / 32, 0), Around(c, r, (i + 1) * TAU / 32, 0), in, out, out);
}

// ---------------------------------------------------------------- perender model 3D
struct STri { float x[3], y[3], z[3], d; DWORD c[3]; };
static std::vector<STri> g_tris;
static Mesh g_mesh;
static bool Farther(const STri& a, const STri& b) { return a.d > b.d; }
static void Shift(size_t from, float x, float y, float z) {
    for (size_t i = from; i < g_mesh.size(); i++)
        for (int k = 0; k < 3; k++) g_mesh[i].p[k] = g_mesh[i].p[k] + P(x, y, z);
}
// o = pusat model, ground = batas bawah (benda muncul dari tanah), ped = korban agar tidak tertutup
static void DrawMesh(const Vec3& o, float ground, float alpha) {

    g_tris.clear();
    for (size_t i = 0; i < g_mesh.size(); i++) {
        const MTri& t = g_mesh[i];
        STri out; out.d = 0;
        int k = 0, below = 0;
        float cx = 0, cy = 0;
        for (; k < 3; k++) {
            Vec3 w = V(o.x + g_right.x * t.p[k].x - g_right.y * t.p[k].y,
                       o.y + g_right.y * t.p[k].x + g_right.x * t.p[k].y, o.z + t.p[k].z), s;
            float u;
            if (w.z < ground) below++;
            if (!ProjectFx(w, s, u)) break;
            out.x[k] = s.x; out.y[k] = s.y; out.z[k] = ZOf(s.z); out.d += s.z / 3; cx += s.x / 3; cy += s.y / 3;
            out.c[k] = Col(t.c[k] & 0xFFFFFF, (t.c[k] >> 24) / 255.0f * alpha);
        }
        if (k < 3 || below == 3) continue;
        g_tris.push_back(out);
    }
    std::sort(g_tris.begin(), g_tris.end(), Farther);
    Blend(false);
    g_dev->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    for (size_t i = 0; i < g_tris.size(); i++) {
        const STri& t = g_tris[i];
        Use(TX_WHITE);
        for (int k = 0; k < 3; k++) { g_z = t.z[k]; Put(t.x[k], t.y[k], t.c[k], 0.5f, 0.5f); }
    }
    Flush();
    g_dev->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    Blend(true);
}

static void Rocks(float t, int n, float radius, float height, float size) {
    for (int i = 0; i < n; i++) {
        float a = i * 2.4f + t * 4, r = radius * (0.5f + (i % 5) * 0.2f);
        Meteor(g_mesh, P(cosf(a) * r, sinf(a) * r, -0.6f + fmodf(i * 0.37f + t * 0.8f, height)), size * (0.6f + (i % 3) * 0.3f), t * 5 + i);
    }
}

// membangun model 3D untuk gaya efek; dipanggil tiap frame
static void Models(const Effect& e, float t) {
    const Vec3 o = e.pos;
    const float g = -0.98f, fade = t < 2.6f ? 1 : Sat((3.0f - t) * 2.5f);
    float ground = o.z + g, alpha = fade;
    g_mesh.clear();
    switch (e.style) {
    case 0:                                 // kristal
    case 7:                                 // es
        for (int i = 0; i < 10; i++) {
            float a = i * 0.628f, up = Sat(t * 5 - i * 0.1f), h = 0.9f + (i % 3) * 0.6f;
            Crystal(g_mesh, P(cosf(a) * 0.9f, sinf(a) * 0.9f, g), P(cosf(a) * 1.6f, sinf(a) * 1.6f, g + h * up), 0.26f * up + 0.01f,
                    e.style == 7 ? 0x80D8FF : 0xD060FF);
        }
        alpha = t < 1.9f ? 1 : Sat((2.5f - t) * 1.7f);
        break;
    case 3: {                               // lubang hitam
        float grow = Sat(t * 1.5f) * (1 - Sat((t - 2.35f) * 6));
        if (grow > 0.02f) Ball(g_mesh, P(0, 0, 1.4f), 0.65f * grow, 0.65f * grow, 0.65f * grow, 0x000000, 0, true, 0, 20);
        if (t < 2.4f) Rocks(t * (1 + t * 0.4f), 9, 2.6f * (1 - t / 3), 2.6f, 0.16f);
        alpha = 1; ground = o.z - 30;
        break; }
    case 4: {                               // sayap malaikat
        float rise = t * 0.8f;
        AngelWings(g_mesh, P(0, 0, rise), 0.25f + 0.75f * Sat(t * 2), sinf(t * 7) * 0.25f);
        Tube(g_mesh, P(-0.4f, 0, 1.3f + rise), P(0, -0.55f, 1.3f + rise), P(0.4f, 0, 1.3f + rise), 0.05f, 0.05f, 0xFFD850, 1.0f, 14, 8);
        Tube(g_mesh, P(-0.4f, 0, 1.3f + rise), P(0, 0.55f, 1.3f + rise), P(0.4f, 0, 1.3f + rise), 0.05f, 0.05f, 0xFFD850, 1.0f, 14, 8);
        alpha = t < 1.9f ? 1 : Sat((2.5f - t) * 1.7f); ground = o.z - 30;
        break; }
    case 6:                                 // pedang
        Sword(g_mesh, P(0, 0.15f, g - 0.2f + (t < 0.18f ? 7 * (1 - t / 0.18f) : 0)));
        alpha = t < 1.9f ? 1 : Sat((2.5f - t) * 1.7f);
        break;
    case 8: {                               // iblis dan lava
        float open = Sat(t * 2.5f) * Sat((4.4f - t) * 2), rise = Sat((t - 0.9f) / 1.0f), drag = Sat((t - 2.7f) / 0.9f);
        LavaPool(g_mesh, 2.4f * open + 0.01f, t);
        Shift(0, 0, 0, g);
        if (rise > 0 && t < 3.9f) {
            P3 c = P(0, 1.1f, -3.6f + rise * 3.9f - drag * 3.8f);
            float grab = Sat((t - 1.8f) / 0.65f), hz = 0.75f - drag * 2.3f;
            Demon(g_mesh, c, Mix(c + P(-1.5f, -0.6f, 0.2f), P(-0.3f, 0.1f, hz), grab), Mix(c + P(1.5f, -0.6f, 0.2f), P(0.3f, 0.1f, hz), grab), t);
        }
        ground = o.z + g - 0.05f; alpha = Sat((4.4f - t) * 3);
        break; }
    case 9: {                               // UFO
        float in = Sat(t / 0.7f), out = Sat((t - 3.3f) / 0.5f);
        Ufo(g_mesh, P((1 - in) * 6, 0.2f, 4.2f + sinf(t * 4) * 0.12f + out * out * 14), t);
        alpha = 1 - Sat((t - 3.8f) * 3); ground = o.z - 30;
        break; }
    case 10:                                // meteor
        if (t < 0.6f) { float k = 1 - t / 0.6f; Meteor(g_mesh, P(6 * k, 0, 12 * k - 0.2f), 1.25f, t * 9); alpha = 1; ground = o.z - 30; }
        else {
            float k = t - 0.6f;
            Meteor(g_mesh, P(0, 0.9f, g + 0.1f), 0.7f, 1);
            for (int i = 0; i < 12; i++) {
                float a = i * 0.5236f, r = 0.8f + k * (2 + i % 3), z = g + k * (3 + i % 4) - 4.9f * k * k;
                if (z > g - 0.2f) Meteor(g_mesh, P(cosf(a) * r, sinf(a) * r, z), 0.12f + (i % 3) * 0.06f, k * 8 + i);
            }
        }
        break;
    case 11: Rocks(t, 14, 1.6f, 4.5f, 0.17f); break;
    case 12: {                              // palu
        float k = Sat(t / 0.45f), ang = (1 - k * k) * 1.5708f, len = 3.6f;
        P3 pivot = P(-len, -0.2f, g + 0.55f);
        Hammer(g_mesh, pivot + P(cosf(ang) * len, 0, sinf(ang) * len), pivot);
        ground = o.z - 30;
        break; }
    case 13: {                              // gurita
        float rise = Sat(t * 1.6f) * (1 - Sat((t - 2.2f) * 1.6f));
        Surf(g_mesh, 30, 5, [&](float u, float v) {
            float a = u * 6.2831853f, d = v * 2.5f * Sat(t * 3);
            return P(cosf(a) * d, sinf(a) * d, g + 0.04f + 0.08f * sinf(d * 6 - t * 7));
        }, Skin{ 0x14607C, 0.35f }, 0.9f, false, 0.92f);
        size_t from = g_mesh.size();
        Octopus(g_mesh, t, rise);
        Shift(from, 0, 0, g - (1 - rise) * 1.2f);
        ground = o.z + g - 0.05f;
        break; }
    case 14:                                // matrix: blok data 3D
        for (int i = 0; i < 40; i++) {
            float a = i * 2.4f, r = 0.5f + (i % 6) * 0.25f, z = 3.5f - fmodf(t * (2 + i % 3) + i * 0.37f, 4.4f);
            Crystal(g_mesh, P(cosf(a) * r, sinf(a) * r, z), P(cosf(a) * r, sinf(a) * r, z + 0.3f), 0.08f, 0x20FF50);
        }
        break;
    case 15: {                              // kuburan dan hantu
        Tombstone(g_mesh, Sat(t * 3));
        Shift(0, 0, 0, g);
        if (t > 0.6f) {
            float k = t - 0.6f, z = 0.5f + k * 1.1f, x = sinf(k * 5) * 0.35f;
            Ball(g_mesh, P(x, -0.2f, z + 0.55f), 0.34f, 0.32f, 0.36f, 0xD8E4FF, 0.6f);
            Tube(g_mesh, P(x, -0.2f, z + 0.45f), P(x, -0.2f, z), P(x + sinf(t * 6) * 0.35f, -0.2f, z - 0.7f), 0.36f, 0.02f, 0xD8E4FF);
            for (int s2 = -1; s2 <= 1; s2 += 2) {
                Ball(g_mesh, P(x + s2 * 0.12f, -0.52f, z + 0.6f), 0.06f, 0.04f, 0.09f, 0x101020, 0, true, 0, 8);
                Tube(g_mesh, P(x + s2 * 0.25f, -0.2f, z + 0.3f), P(x + s2 * 0.6f, -0.3f, z + 0.25f), P(x + s2 * 0.8f, -0.4f, z + 0.5f), 0.12f, 0.03f, 0xD8E4FF);
            }
        }
        break; }
    default: return;
    }
    DrawMesh(o, ground, alpha);
}

static uintptr_t PedAt(int i) { return Read<uintptr_t>(Read<uintptr_t>(0xB74490)) + (uintptr_t)i * 0x7C4; }
// Duplikat hanya ada di layar Anda; server dan pemain lain tidak terpengaruh
// animasi bawaan ped.ifp
static void Animate(uintptr_t ped, const char* name) {
    uintptr_t clump = Read<uintptr_t>(ped + 0x18);
    void* block = ((void*(__cdecl*)(const char*))0x4D3940)("ped");
    if (!clump || !block) return;
    void* anim = ((void*(__cdecl*)(const char*, void*))0x4D42F0)(name, block);
    if (anim) ((void*(__cdecl*)(uintptr_t, void*, int, float))0x4D4410)(clump, anim, 2, 8.0f);
}
// putar badan: roll (miring), pitch (jungkir), yaw (putar)
static Vec3 Turn(Vec3 v, float yaw, float pitch, float roll) {
    Vec3 a = V(v.x * cosf(roll) + v.z * sinf(roll), v.y, v.z * cosf(roll) - v.x * sinf(roll));
    Vec3 b = V(a.x, a.y * cosf(pitch) - a.z * sinf(pitch), a.z * cosf(pitch) + a.y * sinf(pitch));
    return V(b.x * cosf(yaw) - b.y * sinf(yaw), b.y * cosf(yaw) + b.x * sinf(yaw), b.z);
}
static void Pose(uintptr_t ped, const Vec3& p, float yaw, float pitch, float roll) {
    uintptr_t m = Read<uintptr_t>(ped + 0x14);
    if (m && Readable((void*)m, 0x40)) {
        *(Vec3*)m = Turn(V(1, 0, 0), yaw, pitch, roll);
        *(Vec3*)(m + 0x10) = Turn(V(0, 1, 0), yaw, pitch, roll);
        *(Vec3*)(m + 0x20) = Turn(V(0, 0, 1), yaw, pitch, roll);
    }
    Place(ped, p);
}

// Duplikat hanya ada di layar Anda; server dan pemain lain tidak terpengaruh
static void Carry(Effect& e) {
    if (!CloneAlive(e)) return;
    const float t = e.age * 100.0f / g_opt[O_TIME];
    const Vec3 o = e.pos, g = V(o.x, o.y, o.z - 0.98f), hidden = V(o.x, o.y, o.z - 25);
    const float flat = -1.5708f;
    FaceCamera(o);
    float yaw = atan2f(-g_right.y, -g_right.x), pitch = 0, roll = 0;    // menghadap kamera
    float z = 0, side = 0;
    const char* anim = "FALL_fall";
    bool gone = false;
    Vec3 p = o;

    switch (e.style) {
    case 0: {                               // kristal: terlontar lalu jatuh telentang
        z = 7 * t - 4.9f * t * t;
        if (z > -0.7f) { pitch = -t * 4; }
        else { z = -0.83f; pitch = flat; anim = "KO_shot_front"; }
        break; }
    case 1:                                 // petir: kejang
        anim = "handsup";
        if (t < 1.2f) { side = sinf(t * 90) * 0.09f; z = 0.35f + sinf(t * 70) * 0.08f; roll = sinf(t * 55) * 0.25f; yaw += sinf(t * 40) * 0.4f; }
        else { z = -0.83f; pitch = flat; anim = "KO_shot_front"; }
        break;
    case 2:                                 // api: meronta berputar lalu roboh
        if (t < 1.6f) { yaw += sinf(t * 9) * 2.2f; side = sinf(t * 7) * 0.35f; roll = sinf(t * 13) * 0.2f; }
        else { z = -0.83f; pitch = flat; anim = "KO_shot_front"; }
        break;
    case 3: {                               // lubang hitam: tersedot berputar
        float suck = Sat((t - 0.5f) / 1.8f);
        p = Around(V(o.x, o.y, o.z + 1.4f), 1.6f * (1 - suck), t * 2 + suck * suck * 14, -1.4f * (1 - suck));
        pitch = -suck * 9; roll = suck * suck * 11; yaw += suck * 8;
        gone = suck >= 1;
        break; }
    case 4:                                 // malaikat: melayang tenang
        anim = "FALL_glide"; z = t * 0.8f; roll = sinf(t * 2.5f) * 0.12f; pitch = -0.15f; yaw += sinf(t * 1.5f) * 0.4f;
        break;
    case 5:                                 // kembang api: meluncur ke langit
        anim = "handsup"; z = 1.6f * t * t; yaw += t * 9; gone = t > 2.1f;
        break;
    case 6:                                 // pedang: terhempas telentang
        if (t < 0.18f) anim = "handsup";
        else { float k = Sat((t - 0.18f) * 4); pitch = flat * k; z = -0.83f * k; anim = "KO_shot_front"; }
        break;
    case 7:                                 // es: membeku, sedikit terangkat
        anim = "handsup"; z = Sat(t * 1.5f) * 0.45f; side = t < 0.5f ? sinf(t * 60) * 0.04f : 0;
        break;
    case 8: {                               // iblis: tergantung lalu diseret ke lava
        float drag = Sat((t - 2.7f) / 0.9f);
        z = 0.8f - drag * 2.5f;
        if (t < 2.45f) { anim = "handsup"; side = sinf(t * 5) * 0.2f; roll = sinf(t * 5) * 0.22f; }
        else { pitch = -0.3f - drag * 1.1f; side = sinf(t * 17) * 0.12f; roll = sinf(t * 14) * 0.35f; yaw += sinf(t * 11) * 0.6f; }
        gone = drag >= 1;
        break; }
    case 9: {                               // UFO: terangkat berputar pelan
        float lift = Sat((t - 1.0f) / 1.9f);
        z = lift * 4; yaw += lift * 7; pitch = -0.5f * sinf(lift * 3.14159f); roll = sinf(t * 3) * 0.3f * lift;
        if (t < 1.0f) anim = "handsup";
        gone = lift >= 1;
        break; }
    case 10:                                // meteor: terpental jauh
        if (t < 0.6f) anim = "handsup";
        else {
            float k = t - 0.6f;
            side = k * 3.5f; z = 5 * k - 4.9f * k * k;
            if (z > -0.7f) { roll = k * 9; pitch = -k * 6; }
            else { z = -0.83f; side = 3.2f; pitch = flat; anim = "KO_shot_front"; }
        }
        break;
    case 11:                                // tornado: diputar naik
        p = Around(V(g.x, g.y, g.z + 1 + t), 0.9f, t * 7, 0);
        yaw += t * 12; roll = 1.1f; pitch = sinf(t * 5) * 0.8f;
        break;
    case 12:                                // palu: dihantam rata
        if (t < 0.45f) anim = "cower";
        else { pitch = flat; z = -0.88f; anim = "KO_shot_front"; }
        break;
    case 13: {                              // gurita: dililit lalu ditarik tenggelam
        float sink = Sat((t - 1.8f) * 1.3f);
        anim = "drown"; z = 0.2f - sink * 2; side = sinf(t * 4) * 0.25f; roll = sinf(t * 6) * 0.35f; pitch = -0.25f - sink * 0.6f;
        gone = sink >= 1;
        break; }
    case 14:                                // matrix: glitch lalu hilang
        anim = "handsup"; z = t * 0.35f; side = sinf(floorf(t * 14) * 9.7f) * 0.25f; yaw += floorf(t * 8) * 1.3f;
        gone = t > 2.0f || (t > 1.2f && sinf(t * 40) > 0);
        break;
    default:                                // kuburan: roboh lalu tenggelam ke makam
        pitch = flat * Sat(t * 3); z = -0.83f * Sat(t * 3) - Sat((t - 1.0f) * 0.8f) * 1.2f; anim = "KO_shot_front";
        gone = t > 2.3f;
        break;
    }
    if (e.style != 3 && e.style != 11) p = At(o, side, z);
    // samakan dengan skala model efek agar pas di tangan/tentakel
    float sc = g_opt[O_SIZE] / 100.0f * (1 + e.level * 0.08f);
    p = V(o.x + (p.x - o.x) * sc, o.y + (p.y - o.y) * sc, g.z + (p.z - g.z) * sc);
    Animate(e.clone, anim);
    Pose(e.clone, gone ? hidden : p, yaw, pitch, roll);
}

// arah tiap anggota badan: x = kanan, y = depan, z = atas
struct Body { Vec3 torso, uaR, faR, uaL, faL, thR, caR, thL, caL; };
static Body Stand() {
    Body b = { V(0, 0, 1), V(0.25f, 0, -1), V(0.1f, 0.15f, -1), V(-0.25f, 0, -1), V(-0.1f, 0.15f, -1),
               V(0.1f, 0, -1), V(0.05f, -0.05f, -1), V(-0.1f, 0, -1), V(-0.05f, -0.05f, -1) };
    return b;
}
static void Arms(Body& b, Vec3 upper, Vec3 fore) { b.uaR = upper; b.faR = fore; b.uaL = V(-upper.x, upper.y, upper.z); b.faL = V(-fore.x, fore.y, fore.z); }
static void Legs(Body& b, Vec3 thigh, Vec3 calf) { b.thR = thigh; b.caR = calf; b.thL = V(-thigh.x, thigh.y, thigh.z); b.caL = V(-calf.x, calf.y, calf.z); }
static void Kick(Body& b, float t, float speed, float amp) {   // kaki meronta bergantian
    float a = sinf(t * speed) * amp;
    b.thR = V(0.15f, a, -1); b.caR = V(0.1f, a - 0.6f * amp, -1);
    b.thL = V(-0.15f, -a, -1); b.caL = V(-0.1f, -a - 0.6f * amp, -1);
}
static void Flail(Body& b, float t, float speed) {              // tangan mengayuh panik
    float a = t * speed;
    b.uaR = V(0.8f, cosf(a), sinf(a)); b.faR = V(0.5f, cosf(a + 1), sinf(a + 1));
    b.uaL = V(-0.8f, cosf(a + 3.1f), sinf(a + 3.1f)); b.faL = V(-0.5f, cosf(a + 4.1f), sinf(a + 4.1f));
}

// koreografi korban untuk tiap efek
static Body KillPose(int style, float t) {
    Body b = Stand();
    switch (style) {
    case 1:                                 // kesetrum
        Arms(b, V(1, sinf(t * 47) * 0.4f, sinf(t * 39) * 0.6f), V(sinf(t * 53), 0.3f, sinf(t * 61)));
        Legs(b, V(0.35f, sinf(t * 43) * 0.3f, -1), V(0.1f, sinf(t * 57) * 0.4f, -1));
        b.torso = V(sinf(t * 45) * 0.2f, -0.35f, 1); break;
    case 2: Flail(b, t, 17); Kick(b, t, 13, 0.6f); b.torso = V(sinf(t * 8) * 0.35f, 0.3f, 1); break;
    case 3:                                 // tertarik memanjang ke pusaran
        Arms(b, V(0.2f, 0.2f, 1), V(0.05f, 0.1f, 1)); Legs(b, V(0.05f, -0.15f, -1), V(0, -0.1f, -1)); b.torso = V(0, -0.2f, 1); break;
    case 4:                                 // pasrah melayang, tangan terbentang
        Arms(b, V(1, 0.1f, 0.05f + sinf(t * 2) * 0.15f), V(1, 0.15f, 0.2f)); Legs(b, V(0.03f, 0.12f, -1), V(0.02f, -0.25f, -1));
        b.torso = V(0, -0.15f, 1); break;
    case 8:
        if (t < 1.8f) {                     // tergantung, meronta
            Arms(b, V(0.55f, 0, 1), V(0.25f, 0.05f, 1)); Kick(b, t, 9, 0.55f); b.torso = V(sinf(t * 5) * 0.15f, 0, 1);
        } else if (t < 2.7f) {              // dicengkeram: kejang, lutut tertekuk
            Arms(b, V(0.9f, 0.4f, 0.5f + sinf(t * 25) * 0.3f), V(0.2f, 0.8f, 0.6f)); Legs(b, V(0.2f, 0.8f, -0.5f), V(0.1f, -0.6f, -0.8f));
            b.torso = V(0, -0.4f, 1);
        } else {                            // diseret: menggapai minta tolong
            float r = sinf(t * 15) * 0.35f;
            b.uaR = V(0.3f, 0.4f, 1 + r); b.faR = V(0.1f, 0.5f, 1); b.uaL = V(-0.3f, 0.4f, 1 - r); b.faL = V(-0.1f, 0.5f, 1);
            Kick(b, t, 18, 0.8f); b.torso = V(0, 0.4f, 1);
        }
        break;
    case 9: {                               // lemas diangkat sinar
        float d = sinf(t * 2.2f) * 0.15f;
        Arms(b, V(0.8f, d, -0.5f), V(0.3f, d + 0.1f, -1)); Legs(b, V(0.15f, d, -1), V(0.05f, -0.45f + d, -1)); b.torso = V(0, -0.55f, 1); break; }
    case 10: Flail(b, t, 11); Kick(b, t, 8, 0.9f); b.torso = V(0, -0.5f, 1); break;
    case 11: Flail(b, t, 14); Legs(b, V(0.6f, sinf(t * 7), -0.8f), V(0.2f, cosf(t * 9), -0.8f)); b.torso = V(sinf(t * 6) * 0.5f, 0, 1); break;
    case 12:
        if (t < 0.45f) { Arms(b, V(0.4f, 0.6f, 0.6f), V(-0.4f, 0.4f, 1)); Legs(b, V(0.25f, 0.6f, -0.8f), V(0.05f, -0.6f, -0.8f)); b.torso = V(0, 0.45f, 1); }
        else { Arms(b, V(1, 0, 0.2f), V(0.6f, 0, 0.8f)); Legs(b, V(0.6f, 0, -0.8f), V(0.3f, 0, -1)); }
        break;
    case 13:                                // dililit: tangan menggapai, kaki menendang
        b.uaR = V(0.4f, sinf(t * 7) * 0.5f, 1); b.faR = V(sinf(t * 9) * 0.6f, 0.3f, 1);
        b.uaL = V(-0.7f, 0.5f, sinf(t * 8) * 0.6f); b.faL = V(-0.3f, 0.8f, sinf(t * 11) * 0.5f);
        Kick(b, t, 12, 0.75f); b.torso = V(sinf(t * 6) * 0.3f, -0.25f, 1); break;
    case 15: Arms(b, V(0.3f, 0.3f, -0.8f), V(-0.9f, 0.4f, 0.35f)); break;    // tangan bersedekap
    case 14: Arms(b, V(1, 0, floorf(sinf(t * 9) * 3) * 0.33f), V(0, floorf(cosf(t * 7) * 2) * 0.5f, 1)); break;
    default: Flail(b, t, 9); Kick(b, t, 7, 0.5f); b.torso = V(0, -0.25f, 1); break;
    }
    return b;
}

static const int EMOTES = 6;
static const char* EMOTE_NAME[EMOTES] = { "GOYANG ASIK", "HORMAT", "SANG JUARA", "DAB", "DADAH", "KEPAK GARUDA" };
static int g_emote = -1;
static DWORD g_emoteStart;
static Body EmotePose(int e, float t) {
    Body b = Stand();
    float s = sinf(t * 6.2f), c = cosf(t * 6.2f);
    switch (e) {
    case 0:                                 // goyang: pinggul dan tangan bergantian
        b.torso = V(s * 0.25f, 0.05f, 1);
        b.uaR = V(0.7f, 0.5f, -0.3f + s * 0.6f); b.faR = V(-0.1f, 0.7f, 0.6f + s * 0.4f);
        b.uaL = V(-0.7f, 0.5f, -0.3f - s * 0.6f); b.faL = V(0.1f, 0.7f, 0.6f - s * 0.4f);
        b.thR = V(0.15f, s > 0 ? s * 0.35f : 0, -1); b.caR = V(0.05f, s > 0 ? -s * 0.35f : 0, -1);
        b.thL = V(-0.15f, s < 0 ? -s * 0.35f : 0, -1); b.caL = V(-0.05f, s < 0 ? s * 0.35f : 0, -1);
        break;
    case 1: b.uaR = V(1, 0.25f, 0.05f); b.faR = V(-0.85f, 0.15f, 0.55f); b.torso = V(0, -0.05f, 1); break;
    case 2:                                 // dua tangan ke atas sambil memompa
        Arms(b, V(0.6f, 0.1f, 0.8f + s * 0.2f), V(0.15f, 0.1f, 1)); b.torso = V(0, -0.15f, 1); break;
    case 3:
        b.uaR = V(1, 0.1f, 0.45f); b.faR = V(1, 0.1f, 0.5f); b.uaL = V(0.55f, 0.75f, 0.2f); b.faL = V(1, 0.15f, 0.45f);
        b.torso = V(-0.15f, 0.25f, 1); Legs(b, V(0.3f, 0, -1), V(0.15f, 0, -1)); break;
    case 4: b.uaR = V(1, 0.2f, 0.35f); b.faR = V(s * 0.55f, 0.15f, 1); b.torso = V(0.05f, 0, 1); break;
    default:                                // kepak sayap
        Arms(b, V(1, -0.15f, s * 0.75f), V(1, 0.1f, sinf(t * 6.2f - 0.7f) * 0.9f));
        Legs(b, V(0.1f, 0.15f + c * 0.1f, -1), V(0.05f, -0.2f, -1)); b.torso = V(0, 0.2f + c * 0.08f, 1); break;
    }
    return b;
}

// ---- menggerakkan tulang: putar quaternion lokal agar anggota badan menghadap arah target
static Vec3 Unit(Vec3 v) { float l = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z); return l > 1e-5f ? V(v.x / l, v.y / l, v.z / l) : V(0, 0, 1); }
static float Dot3(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static int g_quatMode;                      // 1 atau 2, dikenali otomatis saat pertama dipakai

static uintptr_t BoneMatrix(uintptr_t hier, int id) {
    int n = Read<int>(hier + 4);
    uintptr_t mats = Read<uintptr_t>(hier + 8), info = Read<uintptr_t>(hier + 0x10);
    for (int i = 0; i < n && n < 100 && mats && info; i++)
        if (Read<int>(info + i * 16) == id) return Readable((void*)(mats + i * 0x40), 0x40) ? mats + i * 0x40 : 0;
    return 0;
}
static float* BoneQuat(uintptr_t ped, int id) {
    for (int i = 0; i < 19; i++) {
        uintptr_t frame = Read<uintptr_t>(ped + 0x490 + i * 4);
        if (!frame || Read<int>(frame + 0x14, -1) != id) continue;
        uintptr_t key = Read<uintptr_t>(frame + 0x10);
        for (int off = 8; off >= 0; off -= 8) {
            if (!key || !Readable((void*)(key + off), 16)) continue;
            float* q = (float*)(key + off);
            float len = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
            if (len > 0.9f && len < 1.1f) return q;          // pastikan benar-benar quaternion
        }
    }
    return NULL;
}
static void Rotate(float* q, Vec3 axis, float angle, int mode) {
    float s = sinf(angle / 2) * (mode == 2 ? -1 : 1), w = cosf(angle / 2);
    float ax = axis.x * s, ay = axis.y * s, az = axis.z * s, x = q[0], y = q[1], z = q[2], r = q[3];
    if (mode == 2) {                        // q * delta konjugat
        q[0] = r * ax + x * w + y * az - z * ay; q[1] = r * ay - x * az + y * w + z * ax; q[2] = r * az + x * ay - y * ax + z * w;
    } else {                                // delta * q
        q[0] = w * x + ax * r + ay * z - az * y; q[1] = w * y - ax * z + ay * r + az * x; q[2] = w * z + ax * y - ay * x + az * r;
    }
    q[3] = w * r - ax * x - ay * y - az * z;
}
static void Update(uintptr_t ped) { ((void(__thiscall*)(void*))0x532B20)((void*)ped); }   // CEntity::UpdateRpHAnim

static void Aim(uintptr_t ped, uintptr_t hier, int bone, int parent, int child, Vec3 want, float blend) {
    float* q = BoneQuat(ped, bone);
    uintptr_t mb = BoneMatrix(hier, bone), mc = BoneMatrix(hier, child), mp = BoneMatrix(hier, parent);
    if (!q || !mb || !mc || !mp) return;
    Vec3 a = *(Vec3*)(mb + 0x30), c = *(Vec3*)(mc + 0x30);
    Vec3 cur = Unit(V(c.x - a.x, c.y - a.y, c.z - a.z));
    want = Unit(want);
    float d = Dot3(cur, want);
    if (d > 0.999f || d != d) return;
    float angle = acosf(d < -1 ? -1 : d) * blend;
    Vec3 axis = Unit(V(cur.y * want.z - cur.z * want.y, cur.z * want.x - cur.x * want.z, cur.x * want.y - cur.y * want.x));
    Vec3 local = V(Dot3(axis, *(Vec3*)mp), Dot3(axis, *(Vec3*)(mp + 0x10)), Dot3(axis, *(Vec3*)(mp + 0x20)));
    local = Unit(local);
    float old[4];
    memcpy(old, q, 16);
    Rotate(q, local, angle, g_quatMode ? g_quatMode : 1);
    if (!g_quatMode && angle > 0.3f) {      // kalibrasi: apakah hasilnya mendekati target?
        Update(ped);
        a = *(Vec3*)(mb + 0x30); c = *(Vec3*)(mc + 0x30);
        if (Dot3(Unit(V(c.x - a.x, c.y - a.y, c.z - a.z)), want) > d + 0.02f) g_quatMode = 1;
        else { memcpy(q, old, 16); Rotate(q, local, angle, 2); g_quatMode = 2; }
    }
}
static void ApplyBody(uintptr_t ped, const Body& b, float blend) {
    uintptr_t clump = Read<uintptr_t>(ped + 0x18), mat = Read<uintptr_t>(ped + 0x14);
    if (!clump || !mat || !Readable((void*)mat, 0x40)) return;
    uintptr_t hier = ((uintptr_t(__cdecl*)(uintptr_t))0x734A40)(clump);
    if (!hier) return;
    const Vec3 r = *(Vec3*)mat, f = *(Vec3*)(mat + 0x10), u = *(Vec3*)(mat + 0x20);
    #define W(v) V(r.x * (v).x + f.x * (v).y + u.x * (v).z, r.y * (v).x + f.y * (v).y + u.y * (v).z, r.z * (v).x + f.z * (v).y + u.z * (v).z)
    Aim(ped, hier, 2, 1, 5, W(b.torso), blend);
    Update(ped);
    Aim(ped, hier, 22, 21, 23, W(b.uaR), blend);
    Aim(ped, hier, 32, 31, 33, W(b.uaL), blend);
    Aim(ped, hier, 41, 1, 42, W(b.thL), blend);
    Aim(ped, hier, 51, 1, 52, W(b.thR), blend);
    Update(ped);
    Aim(ped, hier, 23, 22, 24, W(b.faR), blend);
    Aim(ped, hier, 33, 32, 34, W(b.faL), blend);
    Aim(ped, hier, 42, 41, 43, W(b.caL), blend);
    Aim(ped, hier, 52, 51, 53, W(b.caR), blend);
    Update(ped);
    #undef W
}
// dipanggil setiap frame tepat sebelum game menggambar dunia
static void ApplyPoses() {
    if (Read<BYTE>(0xBA67A4)) return;
    for (int i = 0; i < 6; i++) {
        const Effect& e = g_fx[i];
        if (!e.on || !CloneAlive(e)) continue;
        float t = e.age * 100.0f / g_opt[O_TIME];
        ApplyBody(e.clone, KillPose(e.style, t), Sat(t * 6));
    }
    if (g_emote >= 0 && LocalPed()) {
        float t = (GetTickCount() - g_emoteStart) / 1000.0f;
        ApplyBody(LocalPed(), EmotePose(g_emote, t), Sat(t * 3));
    }
}
static void StartEmote(int e) {
    g_emote = e;
    g_emoteStart = GetTickCount();
    if (LocalPed()) Animate(LocalPed(), "IDLE_stance");
}
static float Out3(float x) { x = 1 - Sat(x); return 1 - x * x * x; }
// ---------------------------------------------------------------- hiasan tambahan di atas efek asli
static float Rnd(int i, int salt) { return Noise(i * 7 + salt, salt * 13 + i); }
static void Glow3D(const Vec3& a, const Vec3& b, float w, DWORD col, float al) {   // garis menyala
    if (al <= 0.01f) return;
    Line3D(a, b, w * 3.0f, Col(col, al * 0.25f));
    Line3D(a, b, w, Col(col, al));
}
static void Glint(const Vec3& p, float size, DWORD col, float al, float rot) {
    if (al <= 0.01f) return;
    Sprite(p, size * 2.2f, Col(col, al * 0.4f), TX_GLOW, 0);
    Sprite(p, size, Col(0xFFFFFF, al), TX_STAR, rot);
}
// rantai besi membara: mata rantai selang-seling dari a ke b
static void Chain(const Vec3& a, const Vec3& b, float sag, float al) {
    float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z, len = sqrtf(dx * dx + dy * dy + dz * dz);
    int links = (int)(len / 0.13f);
    if (links < 1 || al <= 0.01f) return;
    if (links > 30) links = 30;
    for (int i = 0; i < links; i++) {
        float u0 = (float)i / links, u1 = (float)(i + 1) / links, um = (u0 + u1) / 2;
        Vec3 p0 = V(a.x + dx * u0, a.y + dy * u0, a.z + dz * u0 - sag * sinf(u0 * 3.14159f));
        Vec3 p1 = V(a.x + dx * u1, a.y + dy * u1, a.z + dz * u1 - sag * sinf(u1 * 3.14159f));
        Vec3 m = V((p0.x + p1.x) / 2, (p0.y + p1.y) / 2, (p0.z + p1.z) / 2);
        Vec3 h = V((p1.x - p0.x) * 0.72f, (p1.y - p0.y) * 0.72f, (p1.z - p0.z) * 0.72f);   // sumbu panjang
        float hl = sqrtf(h.x * h.x + h.y * h.y + h.z * h.z), w = i % 2 ? 0.018f : 0.062f;   // tipis = tampak samping
        Vec3 s = V(-h.y, h.x, 0);
        float sl = sqrtf(s.x * s.x + s.y * s.y);
        s = sl > 0.001f ? V(s.x / sl * w, s.y / sl * w, 0) : V(g_right.x * w, g_right.y * w, 0);
        if (hl < 0.001f) continue;
        Vec3 ring[6] = { V(m.x - h.x, m.y - h.y, m.z - h.z), V(m.x - h.x / 2 + s.x, m.y - h.y / 2 + s.y, m.z - h.z / 2),
            V(m.x + h.x / 2 + s.x, m.y + h.y / 2 + s.y, m.z + h.z / 2), V(m.x + h.x, m.y + h.y, m.z + h.z),
            V(m.x + h.x / 2 - s.x, m.y + h.y / 2 - s.y, m.z + h.z / 2), V(m.x - h.x / 2 - s.x, m.y - h.y / 2 - s.y, m.z - h.z / 2) };
        Blend(false);
        for (int k = 0; k < 6; k++) Line3D(ring[k], ring[(k + 1) % 6], 0.026f, Col(0x4A4248, al));
        Blend(true);
        float heat = 0.45f + 0.55f * sinf(um * 9 - g_fxTime * 10);      // bara menjalar
        Line3D(ring[1], ring[2], 0.009f, Col(0xC8B8B0, al * 0.8f));
        Line3D(ring[4], ring[5], 0.014f, Col(0xFF5010, al * Sat(heat)));
    }
}
// retakan menyala menjalar di tanah
static void Cracks(const Vec3& g, float grow, float radius, DWORD col, float al) {
    for (int b = 0; b < 8; b++) {
        Vec3 prev = g;
        float a = b * TAU / 8 + Rnd(b, 3);
        for (int i = 1; i <= (int)(Sat(grow) * 6); i++) {
            Vec3 next = Around(g, radius * i / 6, a + (Rnd(b * 7 + i, 4) - 0.5f) * 0.55f, 0);
            Glow3D(prev, next, 0.045f * (1 - i / 8.0f), col, al);
            prev = next;
        }
    }
}
// bintang segi-n di tanah (lingkaran ritual)
static void Sigil(const Vec3& g, float r, int points, int step, float spin, DWORD col, float al) {
    for (int i = 0; i < points; i++)
        Glow3D(Around(g, r, spin + i * TAU / points, 0), Around(g, r, spin + (i + step) * TAU / points, 0), 0.022f, col, al);
    Ring(g, r * 1.08f, 0.035f, Col(col, al));
}
// butiran yang berputar naik (bisa juga turun bila speed negatif)
static void Motes(const Vec3& g, float t, int n, float radius, float height, float speed, DWORD col, float al, int tex, float size) {
    for (int i = 0; i < n; i++) {
        float k = fmodf(t * speed * (0.6f + Rnd(i, 1)) + Rnd(i, 2) + 100.0f, 1.0f);
        Sprite(Around(g, radius * (0.25f + Rnd(i, 3) * 0.75f), Rnd(i, 4) * TAU + t * 0.8f, k * height),
               size * (0.6f + Rnd(i, 5)), Col(col, al * sinf(k * 3.14159f)), tex, t + i);
    }
}
// paku kristal/es: piramida ramping
static void Spike(const Vec3& base, const Vec3& tip, float w, DWORD col, float al) {
    Vec3 c[4];
    for (int i = 0; i < 4; i++) c[i] = Around(base, w, i * TAU / 4 + 0.4f, 0);
    for (int i = 0; i < 4; i++) {
        Tri3D(c[i], c[(i + 1) % 4], tip, Col(col, al * (0.15f + i * 0.08f)), Col(col, al * 0.1f), Col(0xFFFFFF, al * 0.7f));
        Glow3D(c[i], tip, 0.007f, col, al * 0.8f);
    }
}
static void Bolt(Vec3 a, const Vec3& b, int seg, float jitter, int seed, DWORD col, float al) {
    Vec3 prev = a;
    for (int i = 1; i <= seg; i++) {
        float u = (float)i / seg, j = i < seg ? jitter : 0;
        Vec3 next = V(a.x + (b.x - a.x) * u + (Rnd(i + seed, 8) - 0.5f) * j, a.y + (b.y - a.y) * u + (Rnd(i + seed, 9) - 0.5f) * j,
                      a.z + (b.z - a.z) * u + (Rnd(i + seed, 10) - 0.5f) * j);
        Glow3D(prev, next, 0.028f, col, al);
        Line3D(prev, next, 0.009f, Col(0xFFFFFF, al));
        prev = next;
    }
}

// iblis: rantai keluar dari lava, melilit korban, lalu menyeretnya turun
static void DemonChains(const Vec3& o, const Vec3& g, float t) {
    float drag = Sat((t - 2.7f) / 0.9f), al = Sat((4.4f - t) * 2);
    float z = 0.8f * Sat(t / 0.3f) - drag * 2.5f, side = t < 2.45f ? sinf(t * 5) * 0.2f : sinf(t * 17) * 0.12f;
    float shoot = Sat((t - 0.25f) / 0.55f), open = Sat(t * 2.5f) * al;
    Sigil(V(g.x, g.y, g.z + 0.09f), 2.55f * open, 5, 2, t * 0.35f, 0xFF2808, open);
    static const float LIMB[4][2] = { {-0.55f, 0.6f}, {0.55f, 0.6f}, {-0.18f, -0.65f}, {0.18f, -0.65f} };
    for (int i = 0; i < 4; i++) {
        Vec3 from = Around(V(g.x, g.y, g.z + 0.05f), 2.2f, i * TAU / 4 + TAU / 8, 0);
        Vec3 wrist = At(o, side + LIMB[i][0], z + LIMB[i][1]);
        Vec3 tip = V(from.x + (wrist.x - from.x) * shoot, from.y + (wrist.y - from.y) * shoot, from.z + (wrist.z - from.z) * shoot);
        if (shoot > 0) Chain(from, tip, (1 - Sat((t - 0.8f) * 1.5f)) * 0.35f + 0.04f, al * (z + LIMB[i][1] > -1.0f ? 1 : 0.3f));
        Glint(from, 0.2f, 0xFF6010, open * (0.6f + 0.4f * sinf(t * 9 + i)), t);
        if (shoot >= 1 && t < 1.1f) Glint(wrist, 0.45f * (1.1f - t) * 3, 0xFFB040, 1.1f - t, 0);
    }
    float wrap = Sat((t - 0.85f) / 0.6f);   // lilitan di badan
    Vec3 prev = o;
    for (int i = 0; i <= (int)(wrap * 26); i++) {
        float u = i / 26.0f, a = u * TAU * 2.5f, zz = z - 0.45f + u * 0.85f;
        if (zz < -0.95f) continue;
        Vec3 p = Around(At(o, side, zz), 0.3f, a, 0);
        if (i && prev.z > o.z - 0.95f) Chain(prev, p, 0, al);
        prev = p;
    }
    Motes(g, t, 40, 2.3f, 3.0f, 0.7f, 0xFF7818, open, TX_GLOW, 0.05f);
}

static void Extras(int style, const Vec3& o, float t, DWORD col, float fade) {
    const Vec3 g = V(o.x, o.y, o.z - 0.93f);
    const float in = Sat(t * 3) * fade;
    g_fxTime = t;
    switch (style) {
    case 0:                                 // kristal: serpihan mengorbit dan retakan cahaya
        Cracks(g, t * 2.5f, 2.2f, col, in);
        for (int i = 0; i < 10; i++) {
            Vec3 c = Around(o, 1.25f, i * TAU / 10 + t * 1.6f, 0.2f + sinf(t * 3 + i) * 0.35f);
            Spike(c, V(c.x, c.y, c.z + 0.28f), 0.07f, col, in);
            Spike(c, V(c.x, c.y, c.z - 0.18f), 0.07f, col, in);
            Glint(V(c.x, c.y, c.z + 0.3f), 0.12f, col, in * (0.5f + 0.5f * sinf(t * 8 + i * 2)), t);
        }
        break;
    case 1: {                               // petir: sangkar listrik dan sambaran menyebar
        int f = (int)(t * 18);
        float al = t < 1.6f ? 1 : Sat((2.0f - t) * 2.5f);
        for (int i = 0; i < 6; i++) {
            Vec3 foot = Around(g, 1.5f, i * TAU / 6 + t, 0), head = V(o.x, o.y, o.z + 1.5f);
            Bolt(foot, head, 7, 0.35f, f * 11 + i * 17, col, al * 0.8f);
            Bolt(g, Around(g, 2.6f, i * TAU / 6 + 0.5f, 0), 6, 0.4f, f * 5 + i * 31, col, al * 0.6f);
        }
        Ring(V(o.x, o.y, o.z + sinf(t * 6) * 0.7f), 0.75f, 0.03f, Col(col, al));
        break; }
    case 2:                                 // api: dua naga api berpilin dan lidah api di lingkar
        for (int s = 0; s < 2; s++)
            for (int i = 0; i < 34; i++) {
                float u = i / 34.0f, a = u * 8 - t * 6 + s * 3.14159f;
                Vec3 p = Around(g, 0.95f - u * 0.35f, a, u * 2.9f * Sat(t * 1.5f));
                Sprite(p, 0.06f + u * 0.13f, Col(i > 27 ? 0xFFF0A0 : col, fade * u), TX_GLOW, 0);
            }
        for (int i = 0; i < 20; i++) {
            float a = i * TAU / 20, h = (0.45f + 0.3f * sinf(t * 13 + i * 2.3f)) * Sat(t * 4);
            Spike(Around(g, 1.6f, a, 0), Around(g, 1.6f + sinf(t * 9 + i) * 0.12f, a, h), 0.12f, 0xFF7010, fade);
        }
        break;
    case 3: {                               // lubang hitam: lengan akresi dan garis tersedot
        Vec3 c = V(o.x, o.y, o.z + 1.4f);
        float al = Sat(t * 2) * (1 - Sat((t - 2.35f) * 5));
        for (int arm = 0; arm < 4; arm++) {
            Vec3 prev = c;
            for (int i = 0; i <= 22; i++) {
                float u = i / 22.0f;
                Vec3 p = Around(c, 0.7f + u * 2.1f, arm * TAU / 4 + u * 3.6f - t * 5, -u * 0.25f);
                if (i) Glow3D(prev, p, 0.05f * (1 - u), col, al * (1 - u));
                prev = p;
            }
        }
        for (int i = 0; i < 30; i++) {
            float k = fmodf(t * 0.9f + Rnd(i, 12), 1.0f), r = 3.0f * (1 - k) + 0.65f, a = Rnd(i, 13) * TAU + k * 3;
            Glow3D(Around(c, r, a, (Rnd(i, 14) - 0.5f) * 2 * (1 - k)), Around(c, r + 0.3f, a - 0.15f, (Rnd(i, 14) - 0.5f) * 2.2f * (1 - k)), 0.012f, 0xE8D0FF, al * k);
        }
        break; }
    case 4:                                 // sayap malaikat: bulu berguguran dan berkas langit
        for (int i = 0; i < 9; i++) {
            Vec3 top = Around(V(o.x, o.y, o.z + 5), 0.35f, i * TAU / 9 + t * 0.4f, 0);
            Line3D(top, Around(g, 1.35f, i * TAU / 9 + t * 0.4f, 0), 0.11f, Col(col, in * (0.12f + 0.06f * sinf(t * 4 + i))));
        }
        for (int i = 0; i < 22; i++) {
            float k = fmodf(t * 0.28f + Rnd(i, 15), 1.0f), sway = sinf(t * 2.4f + i);
            Vec3 p = Around(g, 0.5f + Rnd(i, 16) * 1.5f, Rnd(i, 17) * TAU + sway * 0.3f, 3.4f * (1 - k));
            Vec3 q = At(p, sway * 0.22f, 0.08f), l = At(p, sway * 0.09f, 0.1f), r = At(p, sway * 0.13f, -0.02f);
            DWORD c = Col(0xFFFDF0, in * sinf(k * 3.14159f));
            Tri3D(p, l, q, c, c, c); Tri3D(p, r, q, c, c, c);
        }
        break;
    case 5:                                 // kembang api: jejak roket dan hujan emas menjuntai
        for (int b = 0; b < 3; b++) {
            float k = t - b * 0.3f;
            Vec3 c = V(o.x + (b - 1) * 1.2f, o.y, o.z + 1.8f + b * 0.6f);
            if (k > -0.35f && k < 0) {
                float u = 1 + k / 0.35f;
                Vec3 head = V(o.x + (c.x - o.x) * u, c.y, g.z + (c.z - g.z) * u);
                Glow3D(V(head.x, head.y, head.z - 0.7f), head, 0.03f, 0xFFD070, 1);
                Glint(head, 0.2f, 0xFFD070, 1, t * 8);
            }
            if (k < 0.25f || k > 1.9f) continue;
            float al = Sat((1.9f - k) * 1.3f);
            for (int i = 0; i < 18; i++) {
                float a = i * TAU / 18 + b, d = 1.9f * (1 - expf(-k * 3));
                Vec3 p = Around(c, d, a, 0.5f - k * k * 0.7f), q = Around(c, d * 0.88f, a, 0.75f - k * k * 0.5f);
                Glow3D(q, p, 0.012f, 0xFFC850, al);
                if (((int)(t * 20) + i) % 4 == 0) Glint(p, 0.1f, 0xFFE8A0, al, 0);
            }
        }
        break;
    case 6: {                               // pedang: pedang roh menghujam di sekeliling
        for (int i = 0; i < 7; i++) {
            float k = Sat((t - 0.25f - i * 0.07f) * 5), a = i * TAU / 7 + 0.3f;
            if (k <= 0) continue;
            Vec3 tip = Around(g, 1.55f, a, 6 * (1 - k * k)), hilt = V(tip.x, tip.y, tip.z + 1.15f);
            Spike(V(tip.x, tip.y, tip.z + 0.85f), tip, 0.09f, col, fade);
            Glow3D(At(hilt, -0.24f, -0.28f), At(hilt, 0.24f, -0.28f), 0.035f, col, fade);
            Glow3D(V(tip.x, tip.y, tip.z + 0.85f), hilt, 0.025f, col, fade);
            if (k >= 1) Ring(V(tip.x, tip.y, g.z), 0.15f + (t - 0.45f - i * 0.07f) * 1.2f, 0.02f, Col(col, fade * Sat(1.3f - t)));
        }
        if (t > 0.18f) Cracks(g, (t - 0.18f) * 4, 2.4f, col, fade);
        break; }
    case 7:                                 // es: hutan paku es dan salju
        for (int i = 0; i < 18; i++) {
            float a = i * 2.39996f, r = 1.7f + (i % 3) * 0.3f, up = Out3((t - 0.1f - r * 0.12f) * 3);
            if (up > 0) Spike(Around(g, r, a, 0), Around(g, r + 0.25f, a, (0.35f + Rnd(i, 18) * 0.7f) * up), 0.14f, 0x90E0FF, fade);
        }
        Motes(g, t, 46, 2.4f, 3.4f, -0.35f, 0xFFFFFF, in, TX_STAR, 0.07f);
        Sigil(V(g.x, g.y, g.z + 0.04f), 1.5f * Sat(t * 2), 6, 2, -t * 0.4f, 0xB0F0FF, in);
        break;
    case 8: DemonChains(o, g, t); break;
    case 9: {                               // UFO: cincin pemindai dan lampu pendaratan
        float al = Sat((t - 0.7f) * 3) * (1 - Sat((t - 3.0f) * 4));
        for (int i = 0; i < 4; i++) {
            float k = fmodf(t * 0.7f + i * 0.25f, 1.0f);
            Ring(V(o.x, o.y, g.z + k * 4.4f), 1.3f - k * 0.8f, 0.03f, Col(col, al * sinf(k * 3.14159f)));
        }
        for (int i = 0; i < 12; i++)
            Glint(Around(g, 1.55f, i * TAU / 12, 0.05f), 0.12f, i % 2 ? 0x60FFFF : col, al * (((int)(t * 8) + i) % 3 ? 0.35f : 1), 0);
        Motes(g, t, 26, 1.1f, 4.0f, 0.6f, 0xC0FFE0, al, TX_GLOW, 0.05f);
        break; }
    case 10:                                // meteor: kawah membara
        if (t > 0.6f) {
            float k = t - 0.6f;
            Cracks(g, k * 4, 3.0f, 0xFF6010, fade);
            Sprite(g, 1.9f, Col(0xFF5000, fade * Sat(1.2f - k * 0.4f)), TX_GLOW, 0);
            Motes(g, t, 30, 2.0f, 2.4f, 0.8f, 0xFFB040, fade, TX_GLOW, 0.05f);
        } else {
            float k = 1 - t / 0.6f;
            for (int i = 0; i < 14; i++)
                Glint(At(g, 6 * k + i * 0.28f * (0.5f + k), 12 * k + 0.8f + i * 0.5f), 0.34f - i * 0.02f, i < 4 ? 0xFFE080 : col, 1 - i / 15.0f, t * 5);
        }
        break;
    case 11: {                              // tornado: kilat di dalam pusaran dan debu melingkar
        if (((int)(t * 9)) % 3 == 0)
            Bolt(V(g.x, g.y, g.z + 4.6f), Around(g, 0.5f, t * 5, 0.3f), 9, 0.7f, (int)(t * 9) * 13, 0xB0D0FF, in);
        for (int i = 0; i < 3; i++) Ring(V(g.x, g.y, g.z + 0.08f), 0.8f + fmodf(t * 1.4f + i * 0.33f, 1.0f) * 1.8f, 0.03f,
                                         Col(col, in * (1 - fmodf(t * 1.4f + i * 0.33f, 1.0f))));
        Motes(g, t * 2.5f, 40, 2.0f, 4.6f, 0.3f, 0xE0D0B0, in, TX_SMOKE, 0.09f);
        break; }
    case 12:                                // palu: retakan dan segel emas
        if (t > 0.45f) {
            float k = t - 0.45f;
            Cracks(g, k * 5, 3.2f, col, fade);
            Sigil(V(g.x, g.y, g.z + 0.04f), 1.9f * Out3(k * 2), 8, 3, k, col, fade * Sat(1.8f - k));
            for (int i = 0; i < 8; i++) Bolt(g, Around(g, 2.2f, i * TAU / 8, 0.9f), 6, 0.4f, i * 19 + (int)(t * 16), col, Sat(1 - k * 1.6f));
        }
        break;
    case 13:                                // gurita: riak air dan cipratan
        for (int i = 0; i < 4; i++) {
            float k = fmodf(t * 0.7f + i * 0.25f, 1.0f);
            Ring(V(g.x, g.y, g.z + 0.1f), 0.5f + k * 2.6f, 0.04f, Col(0x80E8FF, in * (1 - k)));
        }
        for (int i = 0; i < 28; i++) {
            float k = fmodf(t * 1.1f + Rnd(i, 19), 1.0f), r = 1.1f + k * (0.5f + Rnd(i, 20));
            Sprite(Around(g, r, i * 2.4f, 4 * k * (1 - k) * (0.5f + Rnd(i, 21))), 0.055f, Col(0xC0F4FF, in * (1 - k)), TX_GLOW, 0);
        }
        break;
    case 14:                                // matrix: hujan kode dan kurungan digital
        for (int i = 0; i < 26; i++) {
            float a = i * TAU / 26, r = 1.4f + (i % 3) * 0.3f, head = 3.6f - fmodf(t * (1.6f + Rnd(i, 22)) + Rnd(i, 23) * 4, 4.0f);
            for (int k = 0; k < 7; k++)
                Sprite(Around(g, r, a, head + k * 0.17f), 0.045f, Col(k ? col : 0xE0FFE0, in * (1 - k / 7.0f)), TX_STAR, 0);
        }
        for (int i = 0; i < 4; i++) {
            float a = i * TAU / 4 + t * 1.2f;
            for (int l = 0; l < 2; l++) Glow3D(Around(g, 0.95f, a, l * 2.1f), Around(g, 0.95f, a + TAU / 4, l * 2.1f), 0.014f, col, in);
            Glow3D(Around(g, 0.95f, a, 0), Around(g, 0.95f, a, 2.1f), 0.014f, col, in);
        }
        Ring(V(g.x, g.y, g.z + fmodf(t * 1.5f, 1.0f) * 2.1f), 0.95f, 0.03f, Col(col, in));
        break;
    default:                                // kuburan: lilin arwah dan kabut
        Sigil(V(g.x, g.y, g.z + 0.04f), 1.7f * Sat(t * 2), 7, 3, -t * 0.3f, 0x8060FF, in * 0.8f);
        for (int i = 0; i < 7; i++) {
            Vec3 p = Around(g, 1.7f, i * TAU / 7 - t * 0.3f, 0);
            Glow3D(p, V(p.x, p.y, p.z + 0.28f), 0.045f, 0xE8E0D0, in);
            Glint(V(p.x, p.y, p.z + 0.38f + sinf(t * 17 + i) * 0.03f), 0.13f, 0x70C0FF, in * Sat(t * 4 - i * 0.3f), 0);
        }
        for (int i = 0; i < 3; i++) {
            float a = t * 2.2f + i * TAU / 3;
            for (int k = 0; k < 10; k++)
                Sprite(Around(o, 1.0f, a - k * 0.11f, sinf(a * 2 - k * 0.2f) * 0.5f + 0.4f), 0.14f * (1 - k / 11.0f), Col(0x90B0FF, in * (1 - k / 10.0f)), TX_GLOW, 0);
        }
        break;
    }
}

static void DrawWorld(const Effect& e, DWORD col) {
    const float t = e.age * 100.0f / g_opt[O_TIME];
    const float fade = t < 1.6f ? 1 : Sat(1 - (t - 1.6f) / 0.9f);
    const int n = (20 + e.level * 8) * g_opt[O_COUNT] / 100;
    const Vec3 o = e.pos, g = V(o.x, o.y, o.z - 0.98f);
    g_origin = o;
    if (!g_preview) FaceCamera(o);
    g_scale = g_preview ? 1.0f : g_opt[O_SIZE] / 100.0f * (1 + e.level * 0.08f);
    if (t < 0.6f) Ring(V(g.x, g.y, g.z + 0.05f), 0.6f + t * 6, 0.1f, Col(col, 1 - t / 0.6f));
    if (t < 2.2f) {                         // lingkaran sihir berputar di tanah
        float in = Sat(t * 5) * Sat((2.2f - t) * 2), rad = 1.7f * (1 - (1 - Sat(t * 3)) * (1 - Sat(t * 3)));
        const Vec3 f = V(g.x, g.y, g.z + 0.06f);
        Ring(f, rad, 0.05f, Col(col, in));
        Ring(f, rad * 0.72f, 0.025f, Col(0xFFFFFF, in * 0.8f));
        for (int i = 0; i < 6; i++)
            Line3D(Around(f, rad, t * 1.5f + i * TAU / 6, 0), Around(f, rad, t * 1.5f + (i + 2) * TAU / 6, 0), 0.02f, Col(col, in * 0.7f));
        for (int i = 0; i < 12; i++) {
            Vec3 q = Around(f, rad * 0.86f, -t * 2 + i * TAU / 12, 0);
            Sprite(q, 0.09f, Col(0xFFFFFF, in), TX_STAR, t * 3);
        }
        if (t < 0.5f) Line3D(f, V(f.x, f.y, f.z + 8), 0.45f * (1 - t * 2), Col(col, 1 - t * 2));
    }
    if (!g_opt[O_REAL] || g_preview) Burst(o, t, n, col, fade);

    if (e.style == 9) {                     // sinar penculik
        float beam = Sat((t - 0.7f) * 3) * (1 - Sat((t - 3.0f) * 4));
        Vec3 u = V(o.x, o.y, o.z + 3.8f);
        for (int i = 0; i < 20; i++) {
            float a1 = i * TAU / 20, a2 = (i + 1) * TAU / 20;
            DWORD c1 = Col(col, beam * 0.25f), c0 = Col(col, beam * 0.03f);
            Tri3D(Around(u, 0.5f, a1, 0), Around(g, 1.3f, a1, 0), Around(g, 1.3f, a2, 0), c1, c0, c0);
        }
    }
    Models(e, t);

    switch (e.style) {
    case 1:                                 // petir
        for (int b = 0; b < 3 + e.level; b++) {
            Vec3 prev = Around(g, b * 0.4f, b * 2.4f, 0);
            int frame = (int)(t * 14);
            for (int i = 1; i <= 12; i++) {
                float j = sinf((i + b * 13 + frame * 7) * 12.9898f) * 0.55f, k = sinf((i * 3 + b + frame * 5) * 78.233f) * 0.55f;
                Vec3 next = V(g.x + j, g.y + k, g.z + i * 0.9f);
                float a = t < 1.2f ? (frame % 3 ? 1.0f : 0.35f) : 0;
                Line3D(prev, next, 0.13f, Col(col, a));
                Line3D(prev, next, 0.035f, Col(0xFFFFFF, a));
                prev = next;
            }
        }
        Shards(o, t, n / 2, 3.0f, 4.9f, 0.05f, col, fade);
        break;
    case 2:                                 // api
        for (int i = 0; i < n * 2; i++) {
            float k = fmodf(t * 1.6f + i * 0.137f, 1.0f), r = (0.2f + (i % 9) * 0.11f) * (1 - k * 0.6f);
            Sprite(Around(g, r, i * 2.4f + k, k * 2.8f), 0.45f * (1 - k * 0.6f), Col(k < 0.25f ? 0xFFE060 : col, (1 - k) * fade * 0.8f), TX_SMOKE, i + t * 3);
        }
        break;
    case 3:                                 // cakram akresi
        for (int r = 0; r < 4; r++)
            Ring(V(o.x, o.y, o.z + 1.4f), (0.85f + r * 0.22f) * Sat(t * 1.5f) * (1 - Sat((t - 2.35f) * 6)), 0.08f, Col(r ? col : 0xFFFFFF, 1 - r * 0.2f));
        if (t > 2.55f) {
            Vec3 c = V(o.x, o.y, o.z + 1.4f);
            Ring(c, (t - 2.55f) * 7, 0.2f, Col(col, Sat(3.55f - t)));
            Shards(c, t - 2.55f, n * 2, 4.5f, 2.0f, 0.12f, col, Sat(3.55f - t));
        }
        break;
    case 5:                                 // kembang api
        for (int b = 0; b < 3; b++) {
            float k = t - b * 0.3f;
            if (k < 0 || k > 1.3f) continue;
            Vec3 c = V(o.x + (b - 1) * 1.2f, o.y, o.z + 1.8f + b * 0.6f);
            DWORD bc = b == 0 ? col : (b == 1 ? 0x40E0FF : 0xFFE040);
            for (int i = 0; i < n + 16; i++) {
                float u = 1 - 2 * (i + 0.5f) / (n + 16), r = sqrtf(1 - u * u), ang = i * 2.39996f;
                float d = 2.0f * (1 - expf(-k * 4));
                Vec3 p = V(c.x + r * cosf(ang) * d, c.y + r * sinf(ang) * d, c.z + u * d - k * k);
                Sprite(p, 0.1f, Col(bc, 1 - k / 1.3f), TX_GLOW, 0);
            }
        }
        break;
    case 8: case 13:                        // bara / gelembung
        for (int i = 0; i < 26; i++) {
            float k = fmodf(t * 0.8f + i * 0.173f, 1.0f);
            Sprite(Around(g, 2.2f * fmodf(i * 0.618f, 1.0f), i * 2.4f, k * 2.4f), 0.07f * (1 - k),
                   Col(e.style == 8 ? 0xFFA000 : 0xA0F0FF, (1 - k) * fade), TX_GLOW, 0);
        }
        break;
    case 11:                                // tornado: pita angin
        for (int i = 0; i < 24; i++) {
            float z = i * 0.2f, r = (0.25f + z * 0.33f) * Sat(t * 2), sp = t * 9 + i * 0.8f;
            for (int j = 0; j < 3; j++)
                Line3D(Around(V(g.x, g.y, g.z + z), r, sp + j * TAU / 3, 0), Around(V(g.x, g.y, g.z + z), r, sp + j * TAU / 3 + 1.3f, 0.12f),
                       0.09f, Col(col, fade * 0.5f));
        }
        break;
    case 10: case 12: {                     // hantaman
        float hit = e.style == 10 ? 0.6f : 0.45f;
        if (t > hit) Ring(g, (t - hit) * 7, 0.2f, Col(col, Sat(1 - (t - hit))));
        else if (e.style == 10) { float k = 1 - t / 0.6f; Line3D(At(g, 6 * k + 0.8f, 12 * k + 2.2f), At(g, 9 * k + 2, 18 * k + 4), 0.45f, Col(col, 0.7f)); }
        break; }
    }
    Blend(true);
    Extras(e.style, o, t, col, 1 - Sat((t - Life(e.style) + 0.8f) / 0.7f));
}

// ---------------------------------------------------------------- teks (font Windows dijadikan tekstur)
enum { F_UI, F_TITLE, F_N };
static const int CELL_W = 32, CELL_H = 42, EM = 28;
static float g_adv[F_N][96];

static bool MakeFont(IDirect3DDevice9* dev) {
    static IDirect3DDevice9* owner;
    if (owner == dev) return true;
    if (FAILED(dev->CreateTexture(512, 512, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &g_tex[TX_FONT], NULL))) return false;
    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = 512; bi.bmiHeader.biHeight = -512;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    void* bits = NULL;
    HDC dc = CreateCompatibleDC(NULL);
    HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!dc || !bmp || !bits) return false;
    HGDIOBJ oldBmp = SelectObject(dc, bmp);
    memset(bits, 0, 512 * 512 * 4);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    for (int f = 0; f < F_N; f++) {
        HFONT font = CreateFontA(-EM, 0, 0, 0, f == F_UI ? FW_SEMIBOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
            OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, f == F_UI ? "Segoe UI" : "Georgia");
        HGDIOBJ oldFont = SelectObject(dc, font);
        for (int i = 0; i < 95; i++) {
            char ch = (char)(32 + i);
            SIZE sz = { 0, 0 };
            GetTextExtentPoint32A(dc, &ch, 1, &sz);
            g_adv[f][i] = (float)(sz.cx < CELL_W - 3 ? sz.cx : CELL_W - 3);
            TextOutA(dc, (i % 16) * CELL_W + 1, f * 256 + (i / 16) * CELL_H + 1, &ch, 1);
        }
        SelectObject(dc, oldFont);
        DeleteObject(font);
    }
    GdiFlush();
    D3DLOCKED_RECT lr;
    bool ok = SUCCEEDED(g_tex[TX_FONT]->LockRect(0, &lr, NULL, 0));
    if (ok) {
        for (int y = 0; y < 512; y++) {
            DWORD* dst = (DWORD*)((BYTE*)lr.pBits + y * lr.Pitch);
            const DWORD* src = (const DWORD*)bits + y * 512;
            for (int x = 0; x < 512; x++) dst[x] = ((src[x] & 0xFF00) << 16) | 0xFFFFFF;    // hijau -> alfa
        }
        g_tex[TX_FONT]->UnlockRect(0);
        owner = dev;
    }
    SelectObject(dc, oldBmp);
    DeleteObject(bmp);
    DeleteDC(dc);
    return ok;
}

// size = tinggi huruf dalam piksel; track = jarak tambahan antar huruf
static float TextW(const char* s, float size, int font, float track) {
    float w = 0, k = size / EM;
    for (const char* p = s; *p; p++) {
        int c = (unsigned char)*p - 32;
        if (c < 0 || c >= 95) c = '?' - 32;
        w += g_adv[font][c] * k + track;
    }
    return *s ? w - track : 0;
}
static void Text(const char* s, float x, float y, float size, DWORD col, int font = F_UI, float track = 0) {
    float k = size / EM;
    Use(TX_FONT);
    for (; *s; s++) {
        int c = (unsigned char)*s - 32;
        if (c < 0 || c >= 95) c = '?' - 32;
        float u = (c % 16) * CELL_W / 512.0f, v = (font * 256 + (c / 16) * CELL_H) / 512.0f;
        float gw = g_adv[font][c] + 2, x0 = x - k, y0 = y - k, x1 = x0 + gw * k, y1 = y0 + (CELL_H - 2) * k;
        float u1 = u + gw / 512.0f, v1 = v + (CELL_H - 2) / 512.0f;
        Put(x0, y0, col, u, v); Put(x1, y0, col, u1, v); Put(x0, y1, col, u, v1);
        Put(x1, y0, col, u1, v); Put(x1, y1, col, u1, v1); Put(x0, y1, col, u, v1);
        x += g_adv[font][c] * k + track;
    }
}
static void TextC(const char* s, float cx, float y, float size, DWORD col, int font = F_UI, float track = 0) {
    Text(s, cx - TextW(s, size, font, track) / 2, y, size, col, font, track);
}

static const char* TITLES[4] = { "ELIMINATED", "DOUBLE KILL", "TRIPLE KILL", "RAMPAGE" };
static bool g_menu;
static bool g_worldHook;
static int g_sel;

static DWORD Hue(float h) {
    h = fmodf(h, 360.0f) / 60;
    float c[3];
    static const float off[3] = { 0, 4, 2 };
    for (int i = 0; i < 3; i++) c[i] = Clamp1(fabsf(fmodf(h + off[i], 6.0f) - 3) - 1);
    return ((DWORD)(60 + c[0] * 195) << 16) | ((DWORD)(60 + c[1] * 195) << 8) | (DWORD)(60 + c[2] * 195);
}
static DWORD Tint(DWORD original) {
    if (g_opt[O_COLOR] == 1) return Hue((float)g_opt[O_HUE]);
    if (g_opt[O_COLOR] == 2) return Hue(GetTickCount() % 3600 / 10.0f);
    return original;
}
static DWORD FxColor(const Effect& e) { return Tint(STYLE_COLOR[e.style]); }

static void DrawHud(const Effect& e, float sw, float sh) {
    const float t = e.age * 100.0f / g_opt[O_TIME];
    const DWORD color = FxColor(e);
    float flash = 1 - t / 0.45f;
    if (g_opt[O_FLASH] && flash > 0) {
        DWORD on = Col(color, flash * 0.55f), off = Col(color, 0);
        Rect(0, 0, sw, sh * 0.2f, on, off);
        Rect(0, sh * 0.8f, sw, sh * 0.2f, off, on);
    }
    if (!g_opt[O_TEXT] || t >= 2.5f) return;
    float a = t > 1.9f ? (2.5f - t) / 0.6f : 1;
    float pop = t < 0.2f ? 1 + (0.2f - t) * 4 : 1;
    float px = sh / 170.0f * pop, y = sh * 0.68f, cx = sw / 2;
    Line2D(cx - sw * 0.2f * a, y - px * 3, cx + sw * 0.2f * a, y - px * 3, sh / 250, Col(color, a));
    TextC(TITLES[e.level], cx + px * 0.6f, y + px * 0.6f, px * 9.5f, Col(color, a * 0.7f), F_UI, px);
    TextC(TITLES[e.level], cx, y, px * 9.5f, Col(0xFFFFFF, a), F_UI, px);
    TextC(e.victim, cx, y + px * 11, sh / 34.0f, Col(color, a), F_UI, sh / 600);
}

static bool Pressed(int key, bool focus) {
    static bool was[256];
    bool down = focus && (GetAsyncKeyState(key & 255) & 0x8000);
    bool hit = down && !was[key & 255];
    was[key & 255] = down;
    return hit;
}
static void Test() {
    Vec3 p = V(0, 0, 0);
    EntityPos(LocalPed(), p);
    uintptr_t cam = Read<uintptr_t>(0xB6F028 + 0x14);
    if (Readable((void*)cam, 0x40)) { Vec3 f = *(Vec3*)(cam + 0x10); p.x += f.x * 6; p.y += f.y * 6; }
    uintptr_t pool = Read<uintptr_t>(0xB74490), flags = Read<uintptr_t>(pool + 4);
    int size = Read<int>(pool + 8);
    Vec3 me = p, q;
    EntityPos(LocalPed(), me);
    float best = 30.0f * 30.0f;
    for (int i = 0; i < size && size <= 1000; i++) {
        if ((Read<uint8_t>(flags + i) & 0x80) || PedAt(i) == LocalPed() || IsClone(PedAt(i)) || !EntityPos(PedAt(i), q)) continue;
        float d = (q.x - me.x) * (q.x - me.x) + (q.y - me.y) * (q.y - me.y);
        if (d < best) { best = d; p = q; g_spawnPed = i; }
    }
    if (g_spawnPed < 0) g_spawnPed = PoolIndex(LocalPed());   // tidak ada orang: pakai skin sendiri
    Spawn("PLAYER TEST", p, false);
}
// ---------------------------------------------------------------- aura senjata
static const char* AURA_NAME[7] = { "MATI", "BARA API", "ALIRAN PETIR", "KABUT ES", "PRISMA", "SERBUK EMAS", "ORBIT VOID" };
static const DWORD AURA_COL[7] = { 0, 0xFF7018, 0x60A0FF, 0xA0F0FF, 0xFF40FF, 0xFFC830, 0x9040FF };

// titik di sepanjang a -> b, dipakai di tangan (dunia) dan di preview (layar)
static void AuraShape(int kind, float t, DWORD col, void (*dot)(float, float, float, float, DWORD, int)) {
    for (int i = 0; i < 26; i++) {
        float k = fmodf(t * 0.9f + i * 0.137f, 1.0f), u = (i % 13) / 12.0f, a = i * 2.4f + t * 5;
        float x = u, y = 0, z = 0, size = 0.05f, al = 1 - k;
        DWORD c = col;
        int tex = TX_GLOW;
        if (kind == 1) { z = k * 0.22f; y = sinf(a) * 0.04f; size = 0.085f * (1 - k); tex = TX_SMOKE; if (k < 0.3f) c = 0xFFE070; }
        else if (kind == 2) { y = sinf(floorf(t * 18) * 7 + i * 13) * 0.07f; z = cosf(floorf(t * 18) * 5 + i * 9) * 0.07f; size = 0.035f; al = 0.9f; tex = TX_STAR; }
        else if (kind == 3) { z = -k * 0.18f + 0.04f; y = sinf(a) * 0.06f; size = 0.06f; if (i % 3 == 0) { c = 0xFFFFFF; tex = TX_STAR; } }
        else if (kind == 4) { y = cosf(u * 9 - t * 7) * 0.09f; z = sinf(u * 9 - t * 7) * 0.09f; c = Hue(u * 300 + t * 200); size = 0.06f; al = 0.9f; }
        else if (kind == 5) { y = sinf(a) * 0.1f * k; z = cosf(a * 1.7f) * 0.1f * k; size = 0.045f * (1 - k) + 0.01f; tex = i % 2 ? TX_STAR : TX_GLOW; }
        else { x = 0.5f + cosf(a * 0.6f) * 0.55f; y = sinf(a * 0.6f) * 0.13f; z = sinf(a * 1.3f) * 0.09f; size = 0.05f; al = 0.85f; if (i % 4 == 0) c = 0xFFFFFF; }
        dot(x, y, z, size, Col(c, al), tex);
    }
}
static Vec3 g_gunA, g_gunDir, g_gunSide;
static void WorldDot(float x, float y, float z, float size, DWORD c, int tex) {
    Sprite(V(g_gunA.x + g_gunDir.x * x * 0.42f + g_gunSide.x * y, g_gunA.y + g_gunDir.y * x * 0.42f + g_gunSide.y * y,
             g_gunA.z + g_gunDir.z * x * 0.42f + z), size, c, tex, 0);
}
static bool AuraReady() {
    uintptr_t me = LocalPed();
    if (!g_opt[O_AURA] || !me || !g_opt[O_ON]) return false;
    int slot = Read<BYTE>(me + 0x718);
    return slot >= 0 && slot < 13 && Read<int>(me + 0x5A0 + slot * 0x1C) > 0;    // memegang senjata
}
static void DrawAura() {
    if (!AuraReady()) return;
    uintptr_t me = LocalPed();
    Vec3 wrist, elbow, root;
    ((void(__thiscall*)(void*, Vec3&, unsigned, bool))0x5E4280)((void*)me, wrist, 24, false);
    ((void(__thiscall*)(void*, Vec3&, unsigned, bool))0x5E4280)((void*)me, elbow, 23, false);
    if (!EntityPos(me, root) || fabsf(wrist.x - root.x) > 3 || fabsf(wrist.y - root.y) > 3) return;
    float dx = wrist.x - elbow.x, dy = wrist.y - elbow.y, dz = wrist.z - elbow.z, len = sqrtf(dx * dx + dy * dy + dz * dz);
    if (len < 0.01f) return;
    g_gunDir = V(dx / len, dy / len, dz / len);
    g_gunSide = V(-g_gunDir.y, g_gunDir.x, 0);
    g_gunA = V(wrist.x + g_gunDir.x * 0.08f, wrist.y + g_gunDir.y * 0.08f, wrist.z + g_gunDir.z * 0.08f + 0.04f);
    g_scale = 1;
    g_origin = g_gunA;
    g_origin.z += 0.98f;                                                        // agar skala tidak menggeser titik
    AuraShape(g_opt[O_AURA], GetTickCount() % 100000 / 1000.0f, Tint(AURA_COL[g_opt[O_AURA]]), WorldDot);
}

// ---------------------------------------------------------------- menu (mouse)
static float g_mx, g_my, g_u = 1;           // posisi kursor dan satuan ukuran
static bool g_click, g_held;
static int g_tab;

static void ShowMenu(bool on) {
    g_menu = on;
    uintptr_t misc = Read<uintptr_t>(g_samp + 0x21A10C);
    if (misc) {                             // kursor SA-MP: kamera dan tembakan ikut terkunci
        ((void(__thiscall*)(void*, int, BOOL))(g_samp + 0x9BD30))((void*)misc, on ? 3 : 0, FALSE);
        if (!on) ((void(__thiscall*)(void*))(g_samp + 0x9BC10))((void*)misc);
    }
    if (!on) SaveConfig();
}
static void HandleKeys(bool focus) {
    bool m = Pressed('M', focus);
    if (m && (GetAsyncKeyState(VK_CONTROL) & 0x8000)) { ShowMenu(!g_menu); Log("5. Ctrl+M terbaca, menu =", g_menu); }
    if (Pressed(g_testKey, focus)) Test();
}
// Ctrl + 1..6 memulai emote; bergerak atau menembak membatalkannya
static void EmoteKeys(bool focus) {
    bool ctrl = focus && (GetAsyncKeyState(VK_CONTROL) & 0x8000);
    for (int i = 0; i < EMOTES; i++)
        if (Pressed('1' + i, focus) && ctrl) StartEmote(i);
    if (g_emote < 0 || g_menu || !focus || GetTickCount() - g_emoteStart < 300) return;
    static const int STOP[] = { 'W', 'A', 'S', 'D', VK_SPACE, VK_LBUTTON, VK_RBUTTON, 'F' };
    for (int i = 0; i < 8; i++)
        if (GetAsyncKeyState(STOP[i]) & 0x8000) g_emote = -1;
}

static void Mouse(float sw, float sh, bool focus) {
    HWND wnd = GetForegroundWindow();
    POINT p = { 0, 0 };
    RECT r = { 0, 0, 0, 0 };
    if (focus && GetCursorPos(&p) && ScreenToClient(wnd, &p) && GetClientRect(wnd, &r) && r.right > 0 && r.bottom > 0) {
        g_mx = p.x * sw / r.right;
        g_my = p.y * sh / r.bottom;
    }
    bool down = focus && (GetAsyncKeyState(VK_LBUTTON) & 0x8000);
    g_click = down && !g_held;
    g_held = down;
}

static bool Over(float x, float y, float w, float h) { return g_mx >= x && g_mx < x + w && g_my >= y && g_my < y + h; }
static DWORD Blend2(DWORD a, DWORD b, float k) {
    DWORD out = 0;
    for (int s = 0; s < 32; s += 8) {
        int x = (a >> s) & 255, y = (b >> s) & 255;
        out |= (DWORD)(x + (int)((y - x) * Clamp1(k))) << s;
    }
    return out;
}
// kotak bersudut bulat dengan gradasi atas ke bawah yang mulus
static void Round(float x, float y, float w, float h, float r, DWORD top, DWORD bottom) {
    if (h < 1) return;
    float px[24], py[24];
    int n = 0;
    for (int c = 0; c < 4; c++) {
        float cx = c == 0 || c == 3 ? x + r : x + w - r, cy = c < 2 ? y + r : y + h - r;
        float base = c == 0 ? 3.14159f : c == 1 ? 4.71239f : c == 2 ? 0 : 1.5708f;
        for (int i = 0; i < 6; i++, n++) {
            px[n] = cx + cosf(base + i * 0.31416f) * r;
            py[n] = cy + sinf(base + i * 0.31416f) * r;
        }
    }
    float mx = x + w / 2, my = y + h / 2;
    DWORD mid = Blend2(top, bottom, 0.5f);
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        Tri(mx, my, px[i], py[i], px[j], py[j], mid, Blend2(top, bottom, (py[i] - y) / h), Blend2(top, bottom, (py[j] - y) / h));
    }
}
static const DWORD BG = 0x17132A, CARD = 0x241E3D, HOVER = 0x302852, PINK = 0xFF5C93, ORANGE = 0xFFA24C, WHITE = 0xF7F3FF, MUTED = 0xA399C4;

static void Box(float x, float y, float w, float h, float r, DWORD c) { Round(x, y, w, h, r, c, c); }
// tombol pil; aktif = gradasi pink ke oranye
static bool Button(const char* label, float x, float y, float w, float h, bool active) {
    bool hover = Over(x, y, w, h);
    if (active) Round(x, y, w, h, h / 2, Col(ORANGE, 1), Col(PINK, 1));
    else Box(x, y, w, h, h / 2, Col(hover ? HOVER : CARD, 1));
    float size = g_u * 10, tw = TextW(label, size, F_UI, 0);
    if (tw > w - g_u * 8) { size *= (w - g_u * 8) / tw; tw = w - g_u * 8; }
    Text(label, x + (w - tw) / 2, y + h / 2 - size * 0.68f, size, Col(active || hover ? 0xFFFFFF : MUTED, 1));
    return hover && g_click;
}
// kartu pilihan dengan titik warna
static bool Card(const char* name, float x, float y, float w, float h, bool active, DWORD dot) {
    bool hover = Over(x, y, w, h);
    float r = g_u * 8, lift = hover && !active ? g_u : 0;
    if (active) Box(x - g_u * 1.5f, y - g_u * 1.5f, w + g_u * 3, h + g_u * 3, r + g_u, Col(PINK, 0.95f));
    Box(x, y - lift, w, h, r, Col(active || hover ? HOVER : CARD, 1));
    float tx = x + g_u * 9;
    if (dot) {
        float cy = y + h / 2 - lift, d = g_u * 3.6f;
        Box(x + g_u * 9 - g_u, cy - d - g_u, d * 2 + g_u * 2, d * 2 + g_u * 2, d + g_u, Col(dot, 0.25f));
        Box(x + g_u * 9, cy - d, d * 2, d * 2, d, Col(dot, 1));
        tx = x + g_u * 22;
    }
    float size = g_u * 9.5f, tw = TextW(name, size, F_UI, 0), room = x + w - tx - g_u * 5;
    if (tw > room) size *= room / tw;
    Text(name, tx, y + h / 2 - size * 0.68f - lift, size, Col(active || hover ? WHITE : 0xCFC7E8, 1));
    return hover && g_click;
}
static void Toggle(const char* label, int opt, float x, float y, float w) {
    float h = g_u * 14, bw = g_u * 28, bx = x + w - bw, k = h - g_u * 4;
    bool on = g_opt[opt] != 0;
    Text(label, x, y, g_u * 10, Col(WHITE, 1));
    Round(bx, y, bw, h, h / 2, Col(on ? ORANGE : 0x3A3357, 1), Col(on ? PINK : 0x322B4C, 1));
    Box(bx + (on ? bw - k - g_u * 2 : g_u * 2), y + g_u * 2, k, k, k / 2, Col(0xFFFFFF, 1));
    if (Over(x, y - g_u * 3, w, h + g_u * 6) && g_click) g_opt[opt] = !g_opt[opt];
}
static void Slider(const char* label, int opt, float x, float y, float w, bool rainbow) {
    float ky = y + g_u * 15, h = g_u * 4;
    char val[16];
    snprintf(val, sizeof(val), "%d", g_opt[opt]);
    Text(label, x, y, g_u * 9, Col(MUTED, 1));
    Text(val, x + w - TextW(val, g_u * 9, F_UI, 0), y, g_u * 9, Col(WHITE, 1));
    float k = (float)(g_opt[opt] - OPT_MIN[opt]) / (OPT_MAX[opt] - OPT_MIN[opt]);
    if (rainbow)
        for (int i = 0; i < 36; i++) Rect(x + w * i / 36, ky, w / 36 + 1, h, Col(Hue(i * 10.0f), 1), Col(Hue(i * 10.0f), 1));
    else {
        Box(x, ky, w, h, h / 2, Col(0x3A3357, 1));
        Round(x, ky, w * k < h ? h : w * k, h, h / 2, Col(ORANGE, 1), Col(PINK, 1));
    }
    Box(x + w * k - g_u * 5, ky - g_u * 3, g_u * 10, g_u * 10, g_u * 5, Col(0xFFFFFF, 1));
    if (g_held && Over(x - g_u * 6, ky - g_u * 6, w + g_u * 12, h + g_u * 12))
        g_opt[opt] = OPT_MIN[opt] + (int)(Clamp1((g_mx - x) / w) * (OPT_MAX[opt] - OPT_MIN[opt]) + 0.5f);
}

// preview: efek yang sama dengan di game, lewat kamera virtual
static void PreviewDot(float x, float y, float z, float size, DWORD c, int tex) {
    float r = size * g_pvS * 1.2f, cx = g_pvX + (x - 0.5f) * g_pvS * 0.62f + y * g_pvS * 0.3f, cy = g_pvY - z * g_pvS * 0.9f;
    float q[8] = { cx - r, cy - r, cx + r, cy - r, cx - r, cy + r, cx + r, cy + r };
    Quad(tex, q, c, 0, 1);
}
static void Preview(float x, float y, float w, float h) {
    const float t = GetTickCount() % 360000 / 1000.0f;
    Round(x, y, w, h, g_u * 10, Col(0x0C0A18, 1), Col(0x241736, 1));
    Flush();
    RECT clip = { (LONG)(x + g_u * 3), (LONG)(y + g_u * 3), (LONG)(x + w - g_u * 3), (LONG)(y + h - g_u * 3) };
    g_dev->SetScissorRect(&clip);
    g_dev->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);
    if (g_tab == 1) {                       // aura: pistol sederhana
        int a = g_opt[O_AURA];
        float cx = x + w / 2, cy = y + h / 2;
        g_pvX = cx; g_pvY = cy; g_pvS = w * 0.8f;
        Box(cx - w * 0.26f, cy - h * 0.06f, w * 0.52f, h * 0.10f, g_u * 3, Col(0x6C648C, 1));
        Tri(cx - w * 0.24f, cy + h * 0.04f, cx - w * 0.09f, cy + h * 0.04f, cx - w * 0.29f, cy + h * 0.3f, Col(0x4A4268, 1), Col(0x4A4268, 1), Col(0x2C2644, 1));
        Tri(cx - w * 0.09f, cy + h * 0.04f, cx - w * 0.15f, cy + h * 0.32f, cx - w * 0.29f, cy + h * 0.3f, Col(0x4A4268, 1), Col(0x2C2644, 1), Col(0x2C2644, 1));
        if (a) { Blend(true); AuraShape(a, t, Tint(AURA_COL[a]), PreviewDot); Blend(false); }
    } else {
        Effect e;
        memset(&e, 0, sizeof(e));
        e.style = g_opt[O_STYLE] >= STYLES ? (int)(t / 3.0f) % STYLES : g_opt[O_STYLE];
        e.pos = V(0, 0, 0);
        e.age = fmodf(t, Life(e.style)) * g_opt[O_TIME] / 100.0f;
        g_preview = true;
        g_pvX = x + w / 2; g_pvY = y + h * 0.57f; g_pvS = h / (e.style == 9 ? 7.0f : 5.6f);
        g_pvSpin = sinf(t * 0.5f) * 0.4f;
        g_right = V(1, 0, 0);
        DrawWorld(e, FxColor(e));
        Blend(false);
        g_preview = false;
        g_z = 0; g_scale = 1;
        TextC(STYLE_NAME[e.style], x + w / 2, y + g_u * 7, g_u * 9, Col(WHITE, 0.85f), F_UI, g_u);
    }
    Flush();
    g_dev->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
}

static void DrawMenu(float sw, float sh, bool focus) {
    Mouse(sw, sh, focus);
    g_u = sh / 480.0f;
    if (g_u * 596 > sw) g_u = sw / 596.0f;
    const float u = g_u, W = u * 572, H = u * 372;
    const float X = u * 24 + W < sw ? u * 24 : (sw - W) / 2, Y = (sh - H) / 2;
    for (int i = 4; i > 0; i--)             // bayangan
        Box(X - u * i * 2, Y - u * i * 2 + u * 3, W + u * i * 4, H + u * i * 4, u * (14 + i * 2), Col(0x000000, 0.1f));
    Round(X - u * 1.5f, Y - u * 1.5f, W + u * 3, H + u * 3, u * 17, Col(ORANGE, 0.9f), Col(PINK, 0.9f));
    Round(X, Y, W, H, u * 16, Col(0x1D1834, 0.99f), Col(BG, 0.99f));

    Text("Kill", X + u * 18, Y + u * 9, u * 23, Col(WHITE, 1));
    Text("FX", X + u * 18 + TextW("Kill", u * 23, F_UI, 0), Y + u * 9, u * 23, Col(PINK, 1));
    Text("by viella from yogyakarta", X + u * 19, Y + u * 38, u * 8.5f, Col(ORANGE, 1));
    static const char* TABS[4] = { "Efek", "Aura", "Setelan", "Emote" };
    for (int i = 0; i < 4; i++)
        if (Button(TABS[i], X + u * (180 + i * 80), Y + u * 17, u * 74, u * 24, g_tab == i)) g_tab = i;
    if (Button("X", X + W - u * 38, Y + u * 17, u * 24, u * 24, false)) { ShowMenu(false); return; }

    const float lx = X + u * 18, ly = Y + u * 62, lw = u * 320;
    if (g_tab == 0) {
        for (int i = 0; i <= STYLES; i++)
            if (Card(STYLE_NAME[i], lx + (i % 2) * u * 163, ly + (i / 2) * u * 31, i == STYLES ? lw : u * 157, u * 26, g_opt[O_STYLE] == i,
                     i < STYLES ? STYLE_COLOR[i] : 0xFFFFFF)) g_opt[O_STYLE] = i;
    } else if (g_tab == 1) {
        for (int i = 0; i < 7; i++)
            if (Card(AURA_NAME[i], lx, ly + i * u * 33, lw, u * 28, g_opt[O_AURA] == i, AURA_COL[i])) g_opt[O_AURA] = i;
        Text("Nyala pas lagi pegang senjata", lx, ly + u * 238, u * 9, Col(MUTED, 1));
    } else if (g_tab == 3) {
        for (int i = 0; i < EMOTES; i++)
            if (Card(EMOTE_NAME[i], lx + (i % 2) * u * 163, ly + (i / 2) * u * 44, u * 157, u * 38, g_emote == i, 0)) { ShowMenu(false); StartEmote(i); return; }
        if (Button("Berhenti", lx, ly + u * 140, lw, u * 26, false)) g_emote = -1;
        Text("Cepetan: Ctrl + 1 sampai 6", lx, ly + u * 180, u * 9.5f, Col(WHITE, 1));
        Text("Cuma keliatan di layar kamu", lx, ly + u * 196, u * 9, Col(MUTED, 1));
    } else {
        static const int TOG[6] = { O_ON, O_FLASH, O_TEXT, O_FAST, O_REAL, O_CLONE };
        static const char* TOGN[6] = { "Plugin nyala", "Kilatan layar", "Teks kill", "Deteksi cepat", "Efek asli GTA", "Duplikat korban" };
        for (int i = 0; i < 6; i++) Toggle(TOGN[i], TOG[i], lx, ly + i * u * 22, lw);
        if (Button("<", lx, ly + u * 136, u * 24, u * 22, false)) g_opt[O_SOUND] = (g_opt[O_SOUND] + SOUND_MAX) % (SOUND_MAX + 1);
        char name[48];
        snprintf(name, sizeof(name), "Suara: %s", SOUND_NAME[g_opt[O_SOUND]]);
        Button(name, lx + u * 28, ly + u * 136, lw - u * 56, u * 22, false);
        if (Button(">", lx + lw - u * 24, ly + u * 136, u * 24, u * 22, false)) g_opt[O_SOUND] = (g_opt[O_SOUND] + 1) % (SOUND_MAX + 1);
        int vol = g_opt[O_VOL];
        Slider("Volume", O_VOL, lx, ly + u * 164, lw, false);
        if (vol != g_opt[O_VOL]) ClearSounds();
        Slider("Ukuran", O_SIZE, lx, ly + u * 193, lw, false);
        Slider("Durasi", O_TIME, lx, ly + u * 222, lw, false);
        Slider("Partikel", O_COUNT, lx, ly + u * 251, lw, false);
    }

    const float rx = X + u * 352, rw = u * 202;
    Preview(rx, ly, rw, u * 172);
    static const char* MODE[3] = { "Asli", "Warnaku", "Pelangi" };
    for (int i = 0; i < 3; i++)
        if (Button(MODE[i], rx + i * (rw / 3), ly + u * 180, rw / 3 - u * 3, u * 21, g_opt[O_COLOR] == i)) g_opt[O_COLOR] = i;
    int hue = g_opt[O_HUE];
    Slider("Warna", O_HUE, rx, ly + u * 210, rw, true);
    if (hue != g_opt[O_HUE]) g_opt[O_COLOR] = 1;
    Slider("Kecerahan", O_BRIGHT, rx, ly + u * 239, rw, false);
    if (Button("Gas, tes sekarang!", rx, ly + u * 270, rw, u * 28, true)) { ShowMenu(false); Test(); return; }
    static const char* SRC[4] = { "Posisi: tebakan", "Posisi: nama", "Posisi: bidikan", "Posisi: peluru" };
    char foot[96];
    snprintf(foot, sizeof(foot), "Ctrl+M buka/tutup  |  %s  |  %s", SRC[g_source], g_worldHook ? "3D dunia" : "mode layar");
    Text(foot, lx, Y + H - u * 15, u * 8, Col(MUTED, 1));
    // kursor
    Tri(g_mx, g_my, g_mx + u * 11, g_my + u * 9, g_mx + u * 3, g_my + u * 14, Col(0xFFFFFF, 1), Col(PINK, 1), Col(ORANGE, 1));
}

static void SetStates(IDirect3DDevice9* dev) {
    dev->SetPixelShader(NULL);
    dev->SetVertexShader(NULL);
    dev->SetTexture(0, NULL);
    dev->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
    dev->SetRenderState(D3DRS_ZENABLE, FALSE);
    dev->SetRenderState(D3DRS_LIGHTING, FALSE);
    dev->SetRenderState(D3DRS_FOGENABLE, FALSE);
    dev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    dev->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    dev->SetRenderState(D3DRS_STENCILENABLE, FALSE);
    dev->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
    dev->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    dev->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    dev->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
    dev->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
    dev->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, FALSE);
    dev->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
    dev->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    dev->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    dev->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    dev->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    dev->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    dev->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    dev->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
    dev->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
    dev->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    dev->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    dev->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    dev->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    dev->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, FALSE);
    dev->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);

}

static IDirect3DDevice9* g_mainDev;

static void DrawEffects() {
    Blend(true);
    for (int i = 0; i < 6; i++) if (g_fx[i].on) DrawWorld(g_fx[i], FxColor(g_fx[i]));
    Blend(true);
    DrawAura();
    Flush();
}
// dipanggil setelah game menggambar dunia: depth buffer asli membuat orang dan tembok menutupi efek
static void RenderWorld() {
    IDirect3DDevice9* dev = g_mainDev;
    if (!dev || Read<BYTE>(0xBA67A4)) return;
    bool any = false;
    for (int i = 0; i < 6; i++) any = any || g_fx[i].on;
    float sh = (float)Read<int>(0xC17048);
    if ((!any && !AuraReady()) || sh <= 0 || !MakeTextures(dev)) return;
    uintptr_t cam = Read<uintptr_t>(0xC1703C);          // Scene.m_pRwCamera
    float n = Read<float>(cam + 0x80), f = Read<float>(cam + 0x84);
    if (n > 0.01f && n < 10 && f > n + 10) { g_near = n; g_far = f; }
    IDirect3DStateBlock9* state = NULL;
    if (FAILED(dev->CreateStateBlock(D3DSBT_ALL, &state))) return;
    g_dev = dev; g_sh = sh; g_batch.clear(); g_cur = TX_WHITE;
    SetStates(dev);
    dev->SetRenderState(D3DRS_ZENABLE, TRUE);
    dev->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
    dev->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    DrawEffects();
    state->Apply();
    state->Release();
}

typedef void(__cdecl* Scene_t)();
static Scene_t g_scene;
static void __cdecl HookScene() {
    ApplyPoses();
    g_scene();
    RenderWorld();
}
// pasang di panggilan RenderScene dalam Idle (GTA SA 1.0 US); hook mod lain tetap diteruskan
static void HookWorld() {
    BYTE* call = (BYTE*)0x53EABF;
    DWORD old;
    if (Read<BYTE>(0x53EABF) != 0xE8 || !VirtualProtect(call, 5, PAGE_EXECUTE_READWRITE, &old)) return;
    g_scene = (Scene_t)(0x53EABF + 5 + *(int*)(call + 1));
    *(int*)(call + 1) = (int)((uintptr_t)&HookScene - (0x53EABF + 5));
    VirtualProtect(call, 5, old, &old);
    g_worldHook = true;
}

static void Render(IDirect3DDevice9* dev) {
    g_mainDev = dev;
    static bool logged;
    if (!logged) { logged = true; Log("4. frame pertama digambar"); }
    static DWORD last = GetTickCount();
    DWORD now = GetTickCount();
    float dt = (now - last) / 1000.0f;
    last = now;
    if (dt > 0.1f) dt = 0.1f;
    if (Read<BYTE>(0xBA67A4)) return;       // menu pause terbuka
    float sw = (float)Read<int>(0xC17044), sh = (float)Read<int>(0xC17048);
    if (sw <= 0 || sh <= 0) return;

    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    bool focus = pid == GetCurrentProcessId();
    if (focus && !g_menu) TrackTargets(sw, sh);
    CheckKills();
    HandleKeys(focus);
    EmoteKeys(focus);

    bool any = false;
    for (int i = 0; i < 6; i++) {
        if (!g_fx[i].on) continue;
        g_fx[i].age += dt;
        if (g_fx[i].age > Life(g_fx[i].style) * g_opt[O_TIME] / 100.0f) { Release(g_fx[i]); g_fx[i].on = false; } else any = true;
    }
    UpdateNative();
    if (!any && !g_menu && !(AuraReady() && !g_worldHook)) return;

    if (!MakeTextures(dev) || !MakeFont(dev)) {
        static bool failed;
        if (!failed) { failed = true; Log("GAGAL: tekstur atau font tidak bisa dibuat"); }
        return;
    }
    IDirect3DStateBlock9* state = NULL;
    if (FAILED(dev->CreateStateBlock(D3DSBT_ALL, &state))) return;
    IDirect3DSurface9 *oldRt = NULL, *back = NULL;
    dev->GetRenderTarget(0, &oldRt);
    dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back);
    if (back) dev->SetRenderTarget(0, back);
    bool began = SUCCEEDED(dev->BeginScene());
    g_dev = dev;
    g_sh = sh;
    g_batch.clear();
    g_cur = TX_WHITE;
    SetStates(dev);
    Blend(true);                                                 // cahaya menyala
    if (!g_worldHook) DrawEffects();                             // cadangan bila hook gagal
    Blend(false);                                                // HUD
    dev->SetRenderState(D3DRS_ZENABLE, FALSE);
    g_z = 0;
    Effect* newest = &g_fx[(g_next + 5) % 6];
    if (newest->on) DrawHud(*newest, sw, sh);
    if (g_menu) DrawMenu(sw, sh, focus);

    Flush();
    if (began) dev->EndScene();
    if (oldRt) { dev->SetRenderTarget(0, oldRt); oldRt->Release(); }
    if (back) back->Release();
    state->Apply();
    state->Release();
    // posisi duplikat diubah setelah efek digambar, supaya cocok dengan yang tampil di layar
    for (int i = 0; i < 6; i++) if (g_fx[i].on) Carry(g_fx[i]);                       // tidak menahan resource, aman saat alt-tab
}

// ---------------------------------------------------------------- hook
typedef HRESULT(STDMETHODCALLTYPE* Present_t)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
static Present_t g_present;

static HRESULT STDMETHODCALLTYPE HookPresent(IDirect3DDevice9* d, const RECT* a, const RECT* b, HWND c, const RGNDATA* r) {
    Render(d);
    return g_present(d, a, b, c, r);
}
static void Patch(void** slot, void* fn) {
    DWORD old;
    if (VirtualProtect(slot, sizeof(void*), PAGE_EXECUTE_READWRITE, &old)) {
        *slot = fn;
        VirtualProtect(slot, sizeof(void*), old, &old);
    }
}

static DWORD WINAPI Init(LPVOID) {
    Log("1. KillFX.asi termuat");
    while (!(g_samp = (uintptr_t)GetModuleHandleA("samp.dll"))) Sleep(200);
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(g_samp + ((IMAGE_DOS_HEADER*)g_samp)->e_lfanew);
    Log("2. samp.dll ditemukan, entry point", nt->OptionalHeader.AddressOfEntryPoint);
    if (nt->OptionalHeader.AddressOfEntryPoint != 0x31DF13) { Log("BERHENTI: bukan SA-MP 0.3.7 R1"); return 0; }
    while (!Read<uintptr_t>(g_samp + 0x21A0EC) || !Read<uintptr_t>(0xC97C28)) Sleep(200);
    Sleep(1000);
    LoadConfig();
    HookWorld();
    void** slot = *(void***)Read<uintptr_t>(0xC97C28) + 17;            // Present
    g_present = (Present_t)*slot;
    Patch(slot, (void*)HookPresent);
    Log("3. hook tampilan terpasang");
    for (;;) {                              // pasang lagi jika D3D mengembalikan vtable
        Sleep(1000);
        if (*slot == (void*)g_present) Patch(slot, (void*)HookPresent);
    }
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = module;
        DisableThreadLibraryCalls(module);
        HANDLE t = CreateThread(NULL, 0, Init, NULL, 0, NULL);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
