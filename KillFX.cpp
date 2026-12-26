// KillFX.asi - efek kill 3D untuk GTA SA 1.0 US + SA-MP 0.3.7 R1
// Author: viella from Yogyakarta
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <d3d9.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <vector>
#include "synth.h"
#ifdef _MSC_VER
#pragma comment(lib, "gdi32.lib")           // font menu; MinGW: tambahkan -lgdi32
#endif

struct Vec3 { float x, y, z; };
static Vec3 V(float x, float y, float z) { Vec3 v = { x, y, z }; return v; }
static const float KTAU = 6.2831853f;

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
static const int STYLES = 8;
static std::vector<uint8_t> g_wav[SOUNDS][4];
static const int SOUND_MAX = SOUNDS + 3;       // OFF, OTOMATIS, ACAK, daftar, FILE
enum { O_ON, O_STYLE, O_COLOR, O_SIZE, O_TIME, O_COUNT, O_SOUND, O_VOL, O_FLASH, O_TEXT, O_FAST, O_CLONE, O_HUE, O_BRIGHT, O_AURA, O_N };
static int g_opt[O_N] = { 1, STYLES, 0, 100, 100, 100, 1, 80, 1, 1, 1, 1, 42, 100, 0 };
static const int OPT_MIN[O_N] = { 0, 0, 0, 50, 50, 50, 0, 0, 0, 0, 0, 0, 0, 50, 0 };
static const int OPT_MAX[O_N] = { 1, STYLES, 2, 200, 200, 200, SOUND_MAX, 100, 1, 1, 1, 1, 359, 150, 6 };
static const int OPT_STEP[O_N] = { 1, 1, 1, 10, 10, 10, 1, 10, 1, 1, 1, 1, 10, 10, 1 };
static const char* OPT_NAME[O_N] = { "PLUGIN", "EFEK", "WARNA", "UKURAN", "DURASI", "PARTIKEL", "SUARA", "VOLUME", "KILATAN", "TEKS", "DETEKSI CEPAT", "DUPLIKAT KORBAN", "HUE", "KECERAHAN", "AURA" };
static const char* STYLE_NAME[STYLES + 1] = { "Mahkota Aurum", "Gerhana", "Gunungan", "Teratai Cahaya", "Sutra Aurora",
    "Kupu Porselen", "Rasi Bintang", "Kintsugi", "Acak" };
static const char* SOUND_NAME[SOUND_MAX + 1] = { "OFF", "OTOMATIS", "ACAK", "KRISTAL", "PETIR", "API", "SEDOTAN VOID", "MALAIKAT",
    "PETASAN", "PEDANG", "ES", "IBLIS", "UFO", "KOIN", "HEADSHOT", "KACA PECAH", "GONG", "ARCADE", "METEOR", "ANGIN", "PALU", "GELEMBUNG", "DIGITAL", "LONCENG", "FILE SENDIRI" };
static const DWORD STYLE_COLOR[STYLES] = { 0xE8BE6C, 0xFFA860, 0xDFA94A, 0xF29AC0, 0x58E0C8, 0xA8C0FF, 0x90ACFF, 0xF4B84C };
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
    static const int AUTO_SOUND[STYLES] = { 20, 3, 13, 4, 16, 4, 0, 12 };
    int id = AUTO_SOUND[style];                // OTOMATIS: sesuai efek
    if (mode == 2) id = (int)((GetTickCount() / 11) % SOUNDS);
    else if (mode >= 3 && mode < SOUND_MAX) id = mode - 3;
    std::vector<uint8_t>& w = g_wav[id][level];
    if (w.empty()) { PlaySoundA(NULL, NULL, 0); w = MakeKillWav(id, level, g_opt[O_VOL]); }
    PlaySoundA((LPCSTR)&w[0], NULL, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

static float Life(int) { return 3.6f; }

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
    Use(TX_GLOW);                           // tengah glow = solid; hemat ganti tekstur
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
static bool g_preview;                      // true = proyeksikan ke kotak preview menu
static float g_pvX, g_pvY, g_pvS, g_pvSpin;
static bool ProjectFx(const Vec3& p, Vec3& out, float& ppu) {
    Vec3 q = V(g_origin.x + (p.x - g_origin.x) * g_scale, g_origin.y + (p.y - g_origin.y) * g_scale,
               g_origin.z - 0.95f + (p.z - g_origin.z + 0.95f) * g_scale);
    if (g_preview) {                        // kamera virtual
        float x = q.x * cosf(g_pvSpin) - q.y * sinf(g_pvSpin), y = q.x * sinf(g_pvSpin) + q.y * cosf(g_pvSpin);
        float f = 12.0f / (12.0f + y);
        out = V(g_pvX + x * g_pvS * f, g_pvY - (q.z - 0.55f + y * 0.22f) * g_pvS * f, 0);
        ppu = g_pvS * f;
        return true;
    }
    return Project(q, out, ppu);
}
// gambar partikel yang selalu menghadap kamera
static void Sprite(const Vec3& pos, float size, DWORD c, int tex, float rot) {
    Vec3 s; float ppu;
    if (!ProjectFx(pos, s, ppu)) return;
    g_z = g_preview ? 0 : ZOf(s.z);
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
    if (t < 0.7f) t = 0.7f;
    if (t > 40.0f) t = 40.0f;
    g_z = g_preview ? 0 : ZOf((sa.z + sb.z) * 0.5f);
    Line2D(sa.x, sa.y, sb.x, sb.y, t, c);
}
static Vec3 Around(const Vec3& o, float r, float ang, float z) {
    return V(o.x + cosf(ang) * r, o.y + sinf(ang) * r, o.z + z);
}

static void Tri3D(const Vec3& a, const Vec3& b, const Vec3& c, DWORD ca, DWORD cb, DWORD cc) {
    Vec3 x, y, z; float p;
    if (ProjectFx(a, x, p) && ProjectFx(b, y, p) && ProjectFx(c, z, p)) g_z = g_preview ? 0 : ZOf((x.z + y.z + z.z) / 3), Tri(x.x, x.y, y.x, y.y, z.x, z.y, ca, cb, cc);
}
static void Blend(bool glow) {
    Flush();
    g_bright = glow ? g_opt[O_BRIGHT] / 100.0f : 1;
    g_dev->SetRenderState(D3DRS_DESTBLEND, glow ? D3DBLEND_ONE : D3DBLEND_INVSRCALPHA);
}
// ---------------------------------------------------------------- alat gambar efek
static float Sat(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static float Out3(float x) { x = 1 - Sat(x); return 1 - x * x * x; }          // cepat lalu melambat
static float InOut(float x) { x = Sat(x); return x * x * (3 - 2 * x); }
static float Rnd(int i, int salt) { return Noise(i * 7 + salt, salt * 13 + i); }

static Vec3 g_right = { 1, 0, 0 };          // arah kanan layar, agar figur menghadap kamera
static void FaceCamera(const Vec3& o) {
    g_right = V(1, 0, 0);
    uintptr_t cam = Read<uintptr_t>(0xB6F028 + 0x14);
    if (!Readable((void*)cam, 0x40)) return;
    Vec3 c = *(Vec3*)(cam + 0x30);
    float dx = o.x - c.x, dy = o.y - c.y, len = sqrtf(dx * dx + dy * dy);
    if (len > 0.01f) g_right = V(dy / len, -dx / len, 0);
}
static Vec3 At(const Vec3& c, float x, float z) { return V(c.x + g_right.x * x, c.y + g_right.y * x, c.z + z); }

// garis bercahaya: halo lebar yang tipis + inti halus yang nyaris putih
static DWORD Lighten(DWORD c, float k) {
    int r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
    r += (int)((255 - r) * k); g += (int)((255 - g) * k); b += (int)((255 - b) * k);
    return (r << 16) | (g << 8) | b;
}
static void Stroke(const Vec3& a, const Vec3& b, float w, DWORD col, float al) {
    if (al <= 0.01f) return;
    Line3D(a, b, w * 3.2f, Col(col, al * 0.20f));
    Line3D(a, b, w, Col(Lighten(col, 0.45f), al));
}
static void Spark(const Vec3& p, float size, DWORD col, float al, float rot) {
    if (al <= 0.01f) return;
    Sprite(p, size * 2.6f, Col(col, al * 0.35f), TX_GLOW, 0);
    Sprite(p, size, Col(Lighten(col, 0.7f), al), TX_STAR, rot);
}
// busur lingkaran miring; tilt = kemiringan, yaw = arah kemiringan
static Vec3 OrbitPt(const Vec3& c, float r, float tilt, float yaw, float a) {
    float x = cosf(a) * r, y = sinf(a) * r * cosf(tilt), z = sinf(a) * r * sinf(tilt);
    return V(c.x + x * cosf(yaw) - y * sinf(yaw), c.y + x * sinf(yaw) + y * cosf(yaw), c.z + z);
}
static void Orbit(const Vec3& c, float r, float tilt, float yaw, float from, float sweep, float w, DWORD col, float al) {
    const int N = 56;
    for (int i = 0; i < N; i++) {
        float a1 = from + sweep * i / N, a2 = from + sweep * (i + 1) / N;
        Stroke(OrbitPt(c, r, tilt, yaw, a1), OrbitPt(c, r, tilt, yaw, a2), w, col, al);
    }
}
// berlian kecil menghadap kamera
static void Gem(const Vec3& c, float w, float h, DWORD col, float al) {
    Vec3 t = At(c, 0, h), b = At(c, 0, -h), l = At(c, -w, 0), r = At(c, w, 0);
    Tri3D(t, l, r, Col(Lighten(col, 0.8f), al), Col(col, al * 0.7f), Col(col, al * 0.7f));
    Tri3D(b, l, r, Col(col, al * 0.25f), Col(col, al * 0.7f), Col(col, al * 0.7f));
    Stroke(t, r, 0.008f, col, al); Stroke(r, b, 0.008f, col, al);
    Stroke(b, l, 0.008f, col, al); Stroke(l, t, 0.008f, col, al);
}

// lapisan dasar semua efek: kilau pembuka, cincin halus, debu cahaya
static void Stage(const Vec3& o, float t, int n, DWORD col, float fade) {
    const Vec3 g = V(o.x, o.y, o.z - 0.93f);
    if (t < 0.5f) {
        float k = 1 - t * 2;
        Sprite(o, 0.6f + t * 2.4f, Col(Lighten(col, 0.8f), k * k * 0.8f), TX_GLOW, 0);
        Stroke(V(o.x, o.y, g.z), V(o.x, o.y, g.z + 7 * Out3(t * 3)), 0.035f, col, k);
    }
    float open = Out3(t / 0.9f);
    Orbit(g, 1.75f * open, 0, 0, t * 0.6f, KTAU, 0.012f, col, fade * 0.85f);
    Orbit(g, 1.92f * open, 0, 0, -t * 0.9f, KTAU * 0.3f, 0.008f, col, fade * 0.6f);
    Orbit(g, 1.92f * open, 0, 0, -t * 0.9f + KTAU / 2, KTAU * 0.3f, 0.008f, col, fade * 0.6f);
    if (t < 1.1f) Orbit(g, 0.3f + 3.2f * Out3(t / 1.1f), 0, 0, 0, KTAU, 0.006f, col, (1 - t / 1.1f) * 0.8f);
    Sprite(g, 1.6f * open, Col(col, 0.16f * fade), TX_GLOW, 0);
    for (int i = 0; i < n; i++) {           // debu naik perlahan
        float k = fmodf(t * (0.14f + Rnd(i, 1) * 0.18f) + Rnd(i, 2), 1.0f);
        Vec3 p = Around(g, 0.25f + Rnd(i, 3) * 1.6f, Rnd(i, 4) * KTAU + t * 0.25f, k * 2.9f);
        float tw = 0.55f + 0.45f * sinf(t * 7 + i * 2.1f);
        Sprite(p, 0.022f + Rnd(i, 5) * 0.02f, Col(Lighten(col, 0.5f), sinf(k * 3.14159f) * tw * fade), TX_GLOW, 0);
    }
}

// ---------------------------------------------------------------- 8 efek
// 01 MAHKOTA AURUM: tiga cincin giroskop menyatu menjadi mahkota
static void FxCrown(const Vec3& o, float t, int n, DWORD col, float fade) {
    Vec3 c = V(o.x, o.y, o.z + 1.15f);
    float set = InOut((t - 0.5f) / 1.1f), grow = Out3(t / 0.6f);
    for (int i = 0; i < 3; i++) {
        float tilt = (1 - set) * (0.9f + i * 0.55f);
        float r = (0.95f - i * 0.16f) * grow * (1 - set) + 0.55f * set;
        Orbit(V(c.x, c.y, c.z + set * (i - 1) * 0.07f), r, tilt, t * (2.2f - i * 0.5f) + i * 2.1f, 0, KTAU, i == 1 ? 0.018f : 0.01f, col, fade);
    }
    for (int i = 0; i < 10; i++) {          // puncak mahkota
        float a = i * KTAU / 10 + t * 0.9f, up = Out3((t - 1.0f - i * 0.04f) * 2.5f), h = i % 2 ? 0.22f : 0.42f;
        if (up <= 0) continue;
        Vec3 base = Around(c, 0.55f, a, 0.07f), tip = Around(c, 0.62f, a, 0.07f + h * up);
        Stroke(Around(c, 0.55f, a - KTAU / 20, 0.07f), tip, 0.01f, col, fade);
        Stroke(tip, Around(c, 0.55f, a + KTAU / 20, 0.07f), 0.01f, col, fade);
        Spark(tip, i % 2 ? 0.07f : 0.12f, col, fade * up, t * 1.5f + i);
        Stroke(V(base.x, base.y, o.z - 0.9f), V(base.x, base.y, o.z - 0.9f + 1.6f * up), 0.004f, col, fade * 0.3f);
    }
    Gem(V(c.x, c.y, c.z + 0.75f + sinf(t * 2.5f) * 0.05f), 0.11f, 0.2f, col, fade * Out3((t - 1.4f) * 2));
}
// 02 GERHANA: piringan hitam dengan korona tipis
static void FxEclipse(const Vec3& o, float t, int n, DWORD col, float fade) {
    Vec3 c = V(o.x, o.y, o.z + 1.55f);
    float grow = Out3(t / 0.9f) * (1 - InOut((t - 2.7f) / 0.5f)), r = 0.78f * grow;
    if (grow > 0.02f) {
        Sprite(c, r * 2.4f, Col(col, 0.35f * fade), TX_GLOW, 0);
        for (int i = 0; i < 90; i++) {      // sinar korona
            float a = i * KTAU / 90 + t * 0.12f;
            float len = r * (1.08f + Rnd(i, 7) * 0.6f * (0.7f + 0.3f * sinf(t * 3 + i)));
            Line3D(At(c, cosf(a) * r, sinf(a) * r), At(c, cosf(a) * len, sinf(a) * len), 0.006f, Col(Lighten(col, 0.3f), 0.55f * fade));
        }
        Blend(false);
        for (int i = 0; i < 48; i++) {
            float a = i * KTAU / 48, b = (i + 1) * KTAU / 48;
            DWORD ink = Col(0x05040A, fade);
            Tri3D(c, At(c, cosf(a) * r, sinf(a) * r), At(c, cosf(b) * r, sinf(b) * r), ink, ink, ink);
        }
        Blend(true);
        for (int i = 0; i < 64; i++) {
            float a = i * KTAU / 64, b = (i + 1) * KTAU / 64;
            Stroke(At(c, cosf(a) * r, sinf(a) * r), At(c, cosf(b) * r, sinf(b) * r), 0.016f, col, fade);
        }
        float a = 2.3f - t * 0.55f;          // kilau cincin berlian
        Spark(At(c, cosf(a) * r, sinf(a) * r), 0.42f * grow, col, fade * Sat((t - 0.6f) * 2), 0);
    }
    if (t > 3.0f) {
        Orbit(c, (t - 3.0f) * 4, 1.5708f, atan2f(g_right.y, g_right.x), 0, KTAU, 0.012f, col, Sat((3.6f - t) * 2));
        Spark(c, 0.5f, col, Sat((3.4f - t) * 2.5f), 0);
    }
}
// 03 GUNUNGAN: kayon wayang terbit di belakang korban, motif kawung di tanah
static void FxGunungan(const Vec3& o, float t, int n, DWORD col, float fade) {
    static const float K[][2] = { {0, 2.75f}, {0.12f, 2.5f}, {0.3f, 2.3f}, {0.42f, 2.02f}, {0.66f, 1.8f}, {0.8f, 1.48f}, {1.04f, 1.2f},
        {1.12f, 0.85f}, {1.08f, 0.52f}, {0.9f, 0.3f}, {0.55f, 0.18f}, {0.5f, 0.0f} };
    const int N = sizeof(K) / sizeof(K[0]);
    float rise = Out3((t - 0.15f) / 1.2f), al = fade * Sat(t * 3);
    Vec3 base = V(o.x - g_right.y * 0.55f, o.y + g_right.x * 0.55f, o.z - 0.95f);
    Vec3 mid = At(base, 0, 1.1f * rise);
    for (int s = -1; s <= 1; s += 2)
        for (int i = 0; i + 1 < N; i++) {
            Vec3 a = At(base, s * K[i][0], K[i][1] * rise), b = At(base, s * K[i + 1][0], K[i + 1][1] * rise);
            Blend(false);
            DWORD dark = Col(0x1A0E08, 0.62f * al);
            Tri3D(mid, a, b, dark, Col(0x3A200E, 0.5f * al), Col(0x3A200E, 0.5f * al));
            Blend(true);
            Stroke(a, b, 0.018f, col, al);
            Vec3 ia = At(base, s * K[i][0] * 0.86f, (K[i][1] * 0.9f + 0.12f) * rise);
            Vec3 ib = At(base, s * K[i + 1][0] * 0.86f, (K[i + 1][1] * 0.9f + 0.12f) * rise);
            Stroke(ia, ib, 0.006f, col, al * 0.75f);
            if (i % 2 == 0) Spark(a, 0.055f, col, al * (0.5f + 0.5f * sinf(t * 4 + i)), 0.78f);
        }
    Stroke(At(base, -0.5f, 0), At(base, 0.5f, 0), 0.018f, col, al);
    float tree = Sat((t - 0.7f) / 1.1f);    // pohon hayat tumbuh
    Stroke(At(base, 0, 0.2f * rise), At(base, 0, (0.2f + 2.1f * tree) * rise), 0.012f, col, al);
    for (int j = 0; j < 5; j++) {
        float h = 0.55f + j * 0.33f, w = 0.62f - j * 0.09f, grown = Sat(tree * 6 - j);
        for (int s = -1; s <= 1; s += 2) {  // sulur melingkar
            float px = 0, pz = h;
            for (int i = 1; i <= 16 && i <= (int)(grown * 16); i++) {
                float u = i / 16.0f, curl = u * u * 5.2f, rad = w * u * (1 - 0.45f * u);
                float x = s * rad * cosf(curl * 0.55f), z = h + rad * sinf(curl * 0.8f) * 0.55f;
                Stroke(At(base, px, pz * rise), At(base, x, z * rise), 0.008f, col, al * 0.85f);
                px = x; pz = z;
            }
            if (grown >= 1) Spark(At(base, px, pz * rise), 0.04f, col, al, t);
        }
    }
    float k = Out3((t - 0.3f) / 1.0f);
    Vec3 g = V(o.x, o.y, o.z - 0.93f);
    for (int i = 0; i < 8; i++) {           // kawung
        float a = i * KTAU / 8 + t * 0.15f;
        Vec3 c = Around(g, 1.32f * k, a, 0);
        for (int p = 0; p < 4; p++) {
            float d = a + p * KTAU / 4 + KTAU / 8;
            Vec3 tip = Around(c, 0.34f * k, d, 0), l = Around(c, 0.19f * k, d + 0.5f, 0), r = Around(c, 0.19f * k, d - 0.5f, 0);
            Stroke(c, l, 0.005f, col, fade * 0.7f); Stroke(l, tip, 0.005f, col, fade * 0.7f);
            Stroke(tip, r, 0.005f, col, fade * 0.7f); Stroke(r, c, 0.005f, col, fade * 0.7f);
        }
    }
}
// 04 TERATAI CAHAYA: dua lapis kelopak mekar
static void FxLotus(const Vec3& o, float t, int n, DWORD col, float fade) {
    Vec3 g = V(o.x, o.y, o.z - 0.92f);
    for (int layer = 0; layer < 2; layer++) {
        float open = InOut((t - 0.15f - layer * 0.3f) / 1.4f), len = (layer ? 1.0f : 1.55f) * Out3(t * 1.8f);
        float lean = 0.15f + open * (layer ? 0.75f : 1.15f);    // 0 = kuncup tegak
        for (int i = 0; i < 9; i++) {
            float a = i * KTAU / 9 + layer * KTAU / 18 + t * (layer ? -0.12f : 0.12f);
            Vec3 pl = g, pr = g, pm = g;
            for (int s = 1; s <= 10; s++) {
                float u = s / 10.0f, bend = lean * (1 - u * 0.45f), w = sinf(u * 3.14159f) * 0.27f * len * (1 - u * 0.25f);
                float r = 0.15f + sinf(bend) * len * u, z = cosf(bend) * len * u;
                Vec3 m = Around(g, r, a, z), l = Around(m, w, a + KTAU / 4, 0), rr = Around(m, w, a - KTAU / 4, 0);
                DWORD edge = Col(col, fade * (0.10f + u * 0.20f)), core = Col(col, fade * 0.04f);
                Tri3D(pm, pl, l, core, edge, edge); Tri3D(pm, l, m, core, edge, core);
                Tri3D(pm, pr, rr, core, edge, edge); Tri3D(pm, rr, m, core, edge, core);
                Stroke(pl, l, 0.007f, col, fade * 0.8f); Stroke(pr, rr, 0.007f, col, fade * 0.8f);
                pl = l; pr = rr; pm = m;
            }
            Spark(pm, 0.07f, col, fade * open, a);
        }
    }
    for (int i = 0; i < 7; i++) {           // mutiara melayang
        float up = Out3((t - 0.8f - i * 0.1f) / 1.6f);
        Vec3 p = Around(g, 0.35f + i * 0.07f, i * 2.4f + t * 0.8f, 0.3f + up * (1.3f + i * 0.2f));
        if (up > 0) Spark(p, 0.09f, col, fade, t + i);
    }
}
// 05 SUTRA AURORA: tiga pita sutra berpilin ke langit
static void FxAurora(const Vec3& o, float t, int n, DWORD col, float fade) {
    Vec3 g = V(o.x, o.y, o.z - 0.95f);
    float head = Out3(t / 1.8f);
    for (int r = 0; r < 3; r++) {
        DWORD c = r == 0 ? col : r == 1 ? (((col & 0xFF) << 16) | ((col >> 8) & 0xFFFF)) : Lighten(col, 0.35f);
        Vec3 pa = g, pb = g;
        for (int i = 0; i <= 54; i++) {
            float u = i / 54.0f * head, a = r * KTAU / 3 + u * 9 - t * 2.4f;
            float rad = 0.45f + sinf(u * 3.14159f) * 0.85f + sinf(u * 11 + t * 3 + r) * 0.08f;
            float wide = 0.05f + sinf(i / 54.0f * 3.14159f) * 0.38f;
            Vec3 lo = Around(g, rad, a, u * 3.4f), hi = Around(g, rad * 0.93f, a + 0.12f, u * 3.4f + wide);
            if (i) {
                float al = fade * sinf(i / 54.0f * 3.14159f);
                DWORD clear = Col(c, al * 0.03f), lit = Col(c, al * 0.42f);
                Tri3D(pa, pb, lo, clear, lit, clear); Tri3D(pb, hi, lo, lit, lit, clear);
                Stroke(pb, hi, 0.008f, c, al * 0.9f);
                if (i % 9 == 4) Spark(hi, 0.06f, c, al, t * 2 + i);
            }
            pa = lo; pb = hi;
        }
    }
}
// 06 KUPU PORSELEN: tubuh berubah menjadi kupu-kupu
static void FxButterfly(const Vec3& o, float t, int n, DWORD col, float fade) {
    int count = 12 + n / 3;
    for (int i = 0; i < count; i++) {
        float k = t - 0.45f - Rnd(i, 11) * 0.7f;
        if (k <= 0) continue;
        float a = Rnd(i, 12) * KTAU + k * (Rnd(i, 13) - 0.5f) * 2.4f, out = 0.15f + Out3(k / 2.2f) * (0.7f + Rnd(i, 14) * 1.3f);
        Vec3 c = Around(o, out, a, -0.6f + Rnd(i, 15) * 1.2f + k * (0.35f + Rnd(i, 16) * 0.6f) + sinf(k * 6 + i) * 0.08f);
        float size = 0.13f + Rnd(i, 17) * 0.11f, flap = 0.25f + fabsf(sinf(k * 11 + i)) * 0.95f, head = a + 1.3f;
        float al = fade * Sat(k * 4);
        Vec3 nose = Around(c, size * 0.45f, head, 0), tail = Around(c, -size * 0.45f, head, 0);
        for (int s = -1; s <= 1; s += 2) {
            float side = head + s * 1.5708f, reach = cosf(flap) * size, lift = sinf(flap) * size;
            Vec3 upper = Around(Around(c, reach * 1.35f, side, 0), size * 0.75f, head, lift * 1.2f);
            Vec3 outer = Around(c, reach * 1.1f, side, lift * 0.8f);
            Vec3 lower = Around(Around(c, reach * 0.8f, side, 0), -size * 0.8f, head, lift * 0.5f);
            Blend(false);
            DWORD body = Col(0xF4F0FF, 0.9f * al), rim = Col(col, 0.55f * al);
            Tri3D(nose, upper, outer, body, rim, body); Tri3D(tail, outer, lower, body, body, rim);
            Tri3D(nose, outer, tail, body, body, body);
            Blend(true);
            Stroke(nose, upper, 0.005f, 0xFFD890, al); Stroke(upper, outer, 0.005f, 0xFFD890, al);
            Stroke(outer, lower, 0.005f, 0xFFD890, al); Stroke(lower, tail, 0.005f, 0xFFD890, al);
        }
        Sprite(c, size * 1.8f, Col(col, 0.22f * al), TX_GLOW, 0);
    }
}
// 07 RASI BINTANG: titik cahaya dirangkai menjadi rasi
static void FxStars(const Vec3& o, float t, int n, DWORD col, float fade) {
    static const float S[][2] = { {0, 2.9f}, {0.45f, 2.25f}, {1.2f, 2.1f}, {0.7f, 1.55f}, {1.05f, 0.65f}, {0.3f, 0.95f},
        {0, 0.2f}, {-0.3f, 0.95f}, {-1.05f, 0.65f}, {-0.7f, 1.55f}, {-1.2f, 2.1f}, {-0.45f, 2.25f} };
    const int N = 12;
    Vec3 p[N];
    for (int i = 0; i < N; i++) {
        float k = Out3((t - i * 0.03f) / 0.9f), depth = (Rnd(i, 21) - 0.5f) * 0.7f;
        Vec3 goal = At(V(o.x - g_right.y * depth, o.y + g_right.x * depth, o.z - 0.55f), S[i][0], S[i][1] + sinf(t * 1.7f + i) * 0.04f);
        p[i] = V(o.x + (goal.x - o.x) * k, o.y + (goal.y - o.y) * k, o.z + (goal.z - o.z) * k);
    }
    for (int i = 0; i < N; i++) {
        float draw = Sat((t - 0.6f - i * 0.11f) / 0.3f);
        Vec3 a = p[i], b = p[(i + 1) % N];
        if (draw > 0) Stroke(a, V(a.x + (b.x - a.x) * draw, a.y + (b.y - a.y) * draw, a.z + (b.z - a.z) * draw), 0.007f, col, fade * 0.85f);
        float cross = Sat((t - 1.9f - i * 0.04f) * 2);
        if (i % 2 == 0) Line3D(p[i], p[(i + 4) % N], 0.004f, Col(col, fade * 0.35f * cross));
        Spark(p[i], (i % 3 ? 0.11f : 0.2f) * (0.8f + 0.2f * sinf(t * 6 + i * 1.9f)), col, fade, i % 3 ? 0.78f : 0);
    }
    for (int m = 0; m < 3; m++) {           // bintang jatuh
        float k = (t - 0.8f - m * 0.6f) / 0.7f;
        if (k < 0 || k > 1) continue;
        Vec3 from = At(o, 2.0f - m * 1.6f, 3.6f - m * 0.3f), head = At(from, -1.8f * k, -1.3f * k);
        Stroke(At(head, 0.5f, 0.36f), head, 0.01f, col, fade * sinf(k * 3.14159f));
        Spark(head, 0.1f, col, fade * sinf(k * 3.14159f), 0);
    }
}
// 08 KINTSUGI: retakan emas, serpihan porselen melayang lalu menyatu
static void FxKintsugi(const Vec3& o, float t, int n, DWORD col, float fade) {
    Vec3 g = V(o.x, o.y, o.z - 0.93f);
    float crack = Out3(t / 0.8f);
    for (int b = 0; b < 9; b++) {
        float a = b * KTAU / 9 + Rnd(b, 31);
        Vec3 prev = g;
        for (int i = 1; i <= 8 && i <= (int)(crack * 8 + 0.5f); i++) {
            float r = i * 0.27f;
            Vec3 next = Around(g, r, a + (Rnd(b * 9 + i, 32) - 0.5f) * 0.5f, 0);
            Stroke(prev, next, 0.018f * (1 - i / 10.0f), col, fade);
            if (i == 4) Stroke(next, Around(g, r + 0.4f, a + (b % 2 ? 0.45f : -0.45f), 0), 0.007f, col, fade);
            prev = next;
        }
    }
    float back = InOut((t - 2.1f) / 0.8f), apart = Out3((t - 0.5f) / 1.5f) * (1 - back);
    int count = 18 + n / 3;
    float al = fade * Sat((t - 0.5f) * 6) * (1 - Sat((t - 2.9f) * 4));
    for (int i = 0; i < count && al > 0.01f; i++) {
        float u = 1 - 2 * (i + 0.5f) / count, rr = sqrtf(1 - u * u), a = i * 2.39996f + t * 0.35f;
        float d = 0.3f + apart * (0.8f + Rnd(i, 33) * 0.8f);
        Vec3 c = V(o.x + cosf(a) * rr * d, o.y + sinf(a) * rr * d, o.z + u * (0.8f + apart * 0.5f) + apart * 0.5f);
        float spin = t * (0.8f + Rnd(i, 34)) + i, size = 0.11f + Rnd(i, 35) * 0.12f;
        Vec3 v[3];
        for (int k = 0; k < 3; k++) {
            float q = spin + k * KTAU / 3 + Rnd(i * 3 + k, 36);
            v[k] = V(c.x + g_right.x * cosf(q) * size, c.y + g_right.y * cosf(q) * size, c.z + sinf(q) * size * (k ? 1.0f : 1.5f));
        }
        Blend(false);
        Tri3D(v[0], v[1], v[2], Col(0xFFFDF5, 0.95f * al), Col(0xD8D2C6, 0.9f * al), Col(0x9A948C, 0.9f * al));
        Blend(true);
        for (int k = 0; k < 3; k++) Stroke(v[k], v[(k + 1) % 3], 0.006f, col, al);
    }
    if (t > 2.8f) {
        float k = t - 2.8f;
        Spark(o, 0.9f * Sat(1 - k * 1.6f), col, Sat(1 - k * 1.6f), k);
        Orbit(o, 0.2f + k * 3.5f, 0, 0, 0, KTAU, 0.01f, col, Sat(1 - k * 1.4f));
    }
}

// dipakai di dunia game dan di preview menu
static void Scene(int style, const Vec3& o, float t, int n, DWORD col) {
    const float fade = 1 - InOut((t - 2.8f) / 0.8f);
    Stage(o, t, n, col, fade);
    switch (style) {
    case 0: FxCrown(o, t, n, col, fade); break;
    case 1: FxEclipse(o, t, n, col, fade); break;
    case 2: FxGunungan(o, t, n, col, fade); break;
    case 3: FxLotus(o, t, n, col, fade); break;
    case 4: FxAurora(o, t, n, col, fade); break;
    case 5: FxButterfly(o, t, n, col, fade); break;
    case 6: FxStars(o, t, n, col, fade); break;
    default: FxKintsugi(o, t, n, col, fade); break;
    }
}

// ---------------------------------------------------------------- gerakan duplikat korban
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
    const Vec3 o = e.pos, hidden = V(o.x, o.y, o.z - 25);
    const float ground = o.z - 0.98f;
    FaceCamera(o);
    float yaw = atan2f(-g_right.y, -g_right.x), pitch = 0, roll = 0;    // menghadap kamera
    float z = 0, goneAt = 3.0f;
    const char* anim = "FALL_glide";

    switch (e.style) {
    case 0: z = 0.4f * InOut((t - 0.3f) / 1.4f); break;                 // mahkota: terangkat anggun
    case 1: z = 1.55f * InOut((t - 0.5f) / 1.9f); pitch = -0.2f * Sat(t); goneAt = 2.4f; break;    // gerhana
    case 2: anim = "IDLE_stance"; goneAt = 3.1f; break;                 // gunungan: sembah
    case 3: z = 0.65f * InOut(t / 1.8f); pitch = -0.45f * InOut((t - 0.8f) / 1.2f); break;          // teratai
    case 4: z = 0.55f * t; yaw += 2.2f * t * InOut(t / 1.5f); goneAt = 2.7f; break;                 // aurora
    case 5: anim = "IDLE_stance"; goneAt = 0.9f; break;                 // jadi kupu-kupu
    case 6: z = 0.9f * InOut(t / 2.0f); roll = sinf(t * 1.6f) * 0.1f; goneAt = 2.4f; break;         // rasi
    default: anim = "handsup"; goneAt = 0.6f; break;                    // pecah jadi porselen
    }
    // samakan dengan skala efek
    float sc = g_opt[O_SIZE] / 100.0f * (1 + e.level * 0.08f);
    Vec3 p = V(o.x, o.y, ground + (o.z + z - ground) * sc);
    Animate(e.clone, anim);
    Pose(e.clone, t > goneAt ? hidden : p, yaw, pitch, roll);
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
// koreografi korban untuk tiap efek
static Body KillPose(int style, float t) {
    Body b = Stand();
    float breathe = sinf(t * 2) * 0.06f;
    switch (style) {
    case 0: Arms(b, V(0.75f, 0.15f, -0.65f + breathe), V(0.5f, 0.3f, -0.5f)); b.torso = V(0, -0.12f, 1); break;
    case 1: Arms(b, V(0.5f, -0.1f, -0.8f), V(0.25f, 0.1f, -1)); Legs(b, V(0.08f, 0.05f, -1), V(0.03f, -0.3f, -1)); b.torso = V(0, -0.5f, 1); break;
    case 2: Arms(b, V(0.35f, 0.5f, -0.65f), V(-0.55f, 0.45f, 0.7f)); b.torso = V(0, 0.18f * InOut(t - 0.4f), 1); break;   // sembah
    case 3: Arms(b, V(1, 0.1f, breathe), V(1, 0.15f, 0.15f)); Legs(b, V(0.05f, 0.12f, -1), V(0.02f, -0.2f, -1)); b.torso = V(0, -0.2f, 1); break;
    case 4: Arms(b, V(0.6f, 0.1f, 0.8f + breathe), V(0.1f, 0.1f, 1)); Legs(b, V(0.04f, 0.1f, -1), V(0, -0.25f, -1)); break;
    case 6: Arms(b, V(0.9f, 0.3f, 0.35f + breathe), V(0.6f, 0.3f, 0.75f)); b.torso = V(0, -0.25f, 1); break;
    case 7: Arms(b, V(0.8f, 0.2f, 0.3f), V(0.2f, 0.3f, 1)); break;
    default: break;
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
static void DrawWorld(const Effect& e, DWORD col) {
    const float t = e.age * 100.0f / g_opt[O_TIME];
    const int n = (30 + e.level * 10) * g_opt[O_COUNT] / 100;
    g_origin = e.pos;
    FaceCamera(e.pos);
    g_scale = g_opt[O_SIZE] / 100.0f * (1 + e.level * 0.08f);
    Scene(e.style, e.pos, t, n, col);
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

static DWORD Hue(float h) {
    h = fmodf(h, 360.0f) / 60;
    float c[3];
    static const float off[3] = { 0, 4, 2 };
    for (int i = 0; i < 3; i++) c[i] = Clamp1(fabsf(fmodf(h + off[i], 6.0f) - 3) - 1);
    return ((DWORD)(70 + c[0] * 185) << 16) | ((DWORD)(70 + c[1] * 185) << 8) | (DWORD)(70 + c[2] * 185);
}
static DWORD Tint(DWORD original) {
    if (g_opt[O_COLOR] == 1) return Hue((float)g_opt[O_HUE]);
    if (g_opt[O_COLOR] == 2) return Hue(GetTickCount() % 9000 / 25.0f);
    return original;
}
static DWORD FxColor(const Effect& e) { return Tint(STYLE_COLOR[e.style]); }

static void Diamond(float x, float y, float r, DWORD c) {
    Tri(x - r, y, x, y - r, x + r, y, c, c, c);
    Tri(x - r, y, x, y + r, x + r, y, c, c, c);
}
// garis rambut yang memudar ke satu ujung
static void Fade(float x0, float x1, float y, float h, DWORD a, DWORD b) {
    Tri(x0, y, x1, y, x0, y + h, a, b, a);
    Tri(x1, y, x1, y + h, x0, y + h, b, b, a);
}

static void DrawHud(const Effect& e, float sw, float sh) {
    const float t = e.age * 100.0f / g_opt[O_TIME];
    const DWORD color = FxColor(e);
    if (g_opt[O_FLASH] && t < 1.2f) {       // vinyet lembut, bukan kilatan
        float k = (t < 0.12f ? t / 0.12f : 1 - (t - 0.12f) / 1.08f) * 0.28f;
        DWORD on = Col(color, k), off = Col(color, 0);
        Rect(0, 0, sw, sh * 0.16f, on, off);
        Rect(0, sh * 0.84f, sw, sh * 0.16f, off, on);
    }
    if (!g_opt[O_TEXT] || t >= 3.2f) return;
    float a = Sat(t * 5) * Sat((3.2f - t) * 2), open = Out3(t / 0.7f);
    float y = sh * 0.70f, cx = sw / 2, size = sh / 22.0f, track = size * (0.18f + 0.45f * (1 - open));
    float band = sh * 0.34f * open;
    Fade(cx - band, cx, y - size * 0.35f, size * 2.55f, Col(0x000000, 0), Col(0x000000, 0.42f * a));
    Fade(cx, cx + band, y - size * 0.35f, size * 2.55f, Col(0x000000, 0.42f * a), Col(0x000000, 0));
    TextC(TITLES[e.level], cx, y + sh / 500, size, Col(0x000000, a * 0.7f), F_TITLE, track);
    TextC(TITLES[e.level], cx, y, size, Col(Lighten(color, 0.75f), a), F_TITLE, track);
    float ly = y + size * 1.4f, half = sh * 0.24f * open, gap = sh * 0.015f, th = sh / 700 < 1 ? 1 : sh / 700;
    Fade(cx - half, cx - gap, ly, th, Col(color, 0), Col(color, a));
    Fade(cx + gap, cx + half, ly, th, Col(color, a), Col(color, 0));
    Diamond(cx, ly + th / 2, sh / 150, Col(color, a));
    TextC(e.victim, cx, ly + sh * 0.012f, sh / 38.0f, Col(0xF2EEE6, a), F_UI, sh / 500);
    for (int i = 0; i <= e.level; i++)
        Diamond(cx + (i - e.level / 2.0f) * sh * 0.022f, y - size * 0.6f, sh / 220, Col(color, a));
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
static const char* AURA_NAME[7] = { "Mati", "Benang Emas", "Busur Perak", "Kabut Safir", "Prisma", "Debu Bintang", "Orbit Kuarsa" };
static const DWORD AURA_COL[7] = { 0, 0xE8C27A, 0xC8DCFF, 0x5AA8FF, 0xFF80E0, 0xFFE0A0, 0xC090FF };

// titik di sepanjang a -> b, dipakai di tangan (dunia) dan di preview (layar)
static void AuraShape(int kind, float t, DWORD col, void (*dot)(float, float, float, float, DWORD, int)) {
    for (int i = 0; i < 60; i++) {
        float u = i / 59.0f, k = fmodf(t * 0.45f + i * 0.137f, 1.0f), a = i * 2.4f + t * 3, edge = sinf(u * 3.14159f);
        float x = u, y = 0, z = 0, size = 0.02f, al = 1 - k;
        DWORD c = col;
        int tex = TX_GLOW;
        if (kind == 1) { float q = u * 11 - t * 4 + (i % 2) * 3.14159f; y = sinf(q) * 0.065f * edge; z = cosf(q) * 0.065f * edge; size = 0.022f; al = 0.95f; }
        else if (kind == 2) { float q = floorf(t * 14); y = sinf(q * 7 + u * 23) * 0.04f * edge; z = sinf(q * 3 + u * 37) * 0.05f * edge; size = 0.018f; al = 0.95f; if (i % 14 == 0) { tex = TX_STAR; size = 0.07f; } }
        else if (kind == 3) { z = k * 0.16f; y = sinf(a) * 0.05f; size = 0.07f * (1 - k) + 0.02f; al = (1 - k) * 0.55f; tex = TX_SMOKE; }
        else if (kind == 4) { float q = u * 8 - t * 3.5f + (i % 3) * 2.094f; y = cosf(q) * 0.08f * edge; z = sinf(q) * 0.08f * edge; c = Hue(u * 260 + t * 90); size = 0.025f; al = 0.9f; }
        else if (kind == 5) { y = sinf(a) * 0.12f * k; z = cosf(a * 1.7f) * 0.12f * k - k * 0.06f; size = i % 5 ? 0.014f : 0.05f * (1 - k) + 0.01f; tex = i % 5 ? TX_GLOW : TX_STAR; }
        else { float q = u * KTAU + t * 1.8f; int r = i % 2; x = 0.5f + cosf(q) * 0.56f; y = sinf(q) * 0.11f; z = sinf(q) * (r ? 0.09f : -0.09f); size = 0.018f; al = 0.9f; if (i % 15 < 2) { c = 0xFFFFFF; size = 0.035f; tex = TX_STAR; } }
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

static const DWORD UI_BG = 0x0C0C0F, UI_SIDE = 0x08080A, UI_CARD = 0x141418, UI_LINE = 0x2A2721,
                   UI_GOLD = 0xD8B36A, UI_IVORY = 0xF2EEE6, UI_MUTED = 0x8A857B;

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
static void Round(float x, float y, float w, float h, float r, DWORD top, DWORD bottom) {
    Rect(x + r, y, w - 2 * r, r, top, top);
    Rect(x, y + r, w, h - 2 * r, top, bottom);
    Rect(x + r, y + h - r, w - 2 * r, r, bottom, bottom);
    for (int c = 0; c < 4; c++) {
        float cx = c == 0 || c == 3 ? x + r : x + w - r, cy = c < 2 ? y + r : y + h - r;
        DWORD col = c < 2 ? top : bottom;
        float base = c == 0 ? 3.14159f : c == 1 ? 4.71239f : c == 2 ? 0 : 1.5708f;
        for (int i = 0; i < 5; i++) {
            float a = base + i * 0.31416f, b = a + 0.31416f;
            Tri(cx, cy, cx + cosf(a) * r, cy + sinf(a) * r, cx + cosf(b) * r, cy + sinf(b) * r, col, col, col);
        }
    }
}
static float Hair() { return g_u < 2 ? 1 : floorf(g_u / 2 + 0.5f); }
static void Frame(float x, float y, float w, float h, DWORD c) {
    float t = Hair();
    Rect(x, y, w, t, c, c); Rect(x, y + h - t, w, t, c, c);
    Rect(x, y + t, t, h - 2 * t, c, c); Rect(x + w - t, y + t, t, h - 2 * t, c, c);
}
static void Caption(const char* s, float x, float y) { Text(s, x, y, g_u * 7.5f, Col(UI_MUTED, 1), F_UI, g_u * 1.6f); }

static bool Button(const char* label, float x, float y, float w, float h, bool active) {
    bool hover = Over(x, y, w, h);
    Rect(x, y, w, h, Col(active ? 0x2A2317 : hover ? 0x1D1C20 : UI_CARD, 1), Col(active ? 0x1F1A11 : hover ? 0x1A191D : UI_CARD, 1));
    Frame(x, y, w, h, Col(active ? UI_GOLD : hover ? 0x5A5140 : UI_LINE, 1));
    float size = g_u * 9.5f, tw = TextW(label, size, F_UI, 0);
    if (tw > w - g_u * 6) { size *= (w - g_u * 6) / tw; tw = w - g_u * 6; }
    Text(label, x + (w - tw) / 2, y + h / 2 - size * 0.68f, size, Col(active ? UI_GOLD : hover ? UI_IVORY : 0xB8B2A6, 1));
    return hover && g_click;
}
// baris daftar dengan nomor, nama, dan keterangan
static bool Row(const char* num, const char* name, const char* note, float x, float y, float w, float h, bool active, DWORD dot) {
    bool hover = Over(x, y, w, h);
    if (active || hover) Fade(x, x + w, y, h, Col(active ? 0x2C2415 : 0x1C1B1F, 1), Col(UI_BG, 1));
    if (active) Rect(x, y, g_u * 2, h, Col(UI_GOLD, 1), Col(UI_GOLD, 1));
    Rect(x, y + h - Hair(), w, Hair(), Col(UI_LINE, 0.6f), Col(UI_LINE, 0.6f));
    Text(num, x + g_u * 8, y + h / 2 - g_u * 5.5f, g_u * 8, Col(active ? UI_GOLD : UI_MUTED, 1), F_TITLE);
    float ty = note ? y + g_u * 1.5f : y + h / 2 - g_u * 7;
    Text(name, x + g_u * 28, ty, g_u * 10.5f, Col(active ? UI_IVORY : 0xC4BEB2, 1));
    if (note) Text(note, x + g_u * 28, y + g_u * 14.5f, g_u * 7.5f, Col(UI_MUTED, 1));
    if (dot) Diamond(x + w - g_u * 9, y + h / 2, g_u * 3.2f, Col(dot, active ? 1.0f : 0.55f));
    return hover && g_click;
}
static void Toggle(const char* label, int opt, float x, float y, float w) {
    float h = g_u * 12, bw = g_u * 24;
    Text(label, x, y - g_u * 0.5f, g_u * 9.5f, Col(UI_IVORY, 1));
    float bx = x + w - bw;
    bool on = g_opt[opt] != 0;
    Round(bx, y, bw, h, h / 2, Col(on ? 0x6E5A30 : 0x26252A, 1), Col(on ? 0x58471F : 0x222126, 1));
    float k = h - g_u * 3;
    Round(bx + (on ? bw - k - g_u * 1.5f : g_u * 1.5f), y + g_u * 1.5f, k, k, k / 2, Col(on ? 0xF6DFA8 : 0x8A857B, 1), Col(on ? UI_GOLD : 0x6A665E, 1));
    if (Over(x, y - g_u * 3, w, h + g_u * 6) && g_click) g_opt[opt] = !g_opt[opt];
}
static void Slider(const char* label, int opt, float x, float y, float w, bool rainbow) {
    float ky = y + g_u * 15, h = g_u * 2;
    char val[16];
    snprintf(val, sizeof(val), "%d", g_opt[opt]);
    Caption(label, x, y);
    Text(val, x + w - TextW(val, g_u * 8.5f, F_TITLE, 0), y - g_u, g_u * 8.5f, Col(UI_GOLD, 1), F_TITLE);
    float k = (float)(g_opt[opt] - OPT_MIN[opt]) / (OPT_MAX[opt] - OPT_MIN[opt]);
    if (rainbow)
        for (int i = 0; i < 36; i++) Rect(x + w * i / 36, ky, w / 36 + 1, h, Col(Hue(i * 10.0f), 1), Col(Hue(i * 10.0f), 1));
    else {
        Rect(x, ky, w, h, Col(UI_LINE, 1), Col(UI_LINE, 1));
        Rect(x, ky, w * k, h, Col(UI_GOLD, 1), Col(UI_GOLD, 1));
    }
    Diamond(x + w * k, ky + h / 2, g_u * 5, Col(0xF6DFA8, 1));
    Diamond(x + w * k, ky + h / 2, g_u * 2.2f, Col(UI_BG, 1));
    if (g_held && Over(x - g_u * 6, ky - g_u * 6, w + g_u * 12, h + g_u * 12))
        g_opt[opt] = OPT_MIN[opt] + (int)(Clamp1((g_mx - x) / w) * (OPT_MAX[opt] - OPT_MIN[opt]) + 0.5f);
}

// preview: efek yang sama persis, diproyeksikan ke dalam kotak menu
static void PreviewDot(float x, float y, float z, float size, DWORD c, int tex) {
    float r = size * g_pvS * 1.05f, cx = g_pvX + (x - 0.5f) * g_pvS * 0.62f + y * g_pvS * 0.3f, cy = g_pvY - z * g_pvS * 0.9f;
    float q[8] = { cx - r, cy - r, cx + r, cy - r, cx - r, cy + r, cx + r, cy + r };
    Quad(tex, q, c, 0, 1);
}
static void Preview(float x, float y, float w, float h) {
    const float t = GetTickCount() % 360000 / 1000.0f;
    Rect(x, y, w, h, Col(0x060608, 1), Col(0x15121A, 1));
    Frame(x, y, w, h, Col(UI_LINE, 1));
    Flush();
    RECT clip = { (LONG)x + 1, (LONG)y + 1, (LONG)(x + w) - 1, (LONG)(y + h) - 1 };
    g_dev->SetScissorRect(&clip);
    g_dev->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);
    if (g_tab == 1) {                       // aura: pistol sederhana
        int a = g_opt[O_AURA];
        float cx = x + w / 2, cy = y + h / 2;
        g_pvX = cx; g_pvY = cy; g_pvS = w * 0.8f;
        Rect(cx - w * 0.26f, cy - h * 0.06f, w * 0.52f, h * 0.10f, Col(0x6A675F, 1), Col(0x2E2C29, 1));
        Tri(cx - w * 0.24f, cy + h * 0.04f, cx - w * 0.09f, cy + h * 0.04f, cx - w * 0.29f, cy + h * 0.3f, Col(0x45423C, 1), Col(0x45423C, 1), Col(0x242220, 1));
        Tri(cx - w * 0.09f, cy + h * 0.04f, cx - w * 0.15f, cy + h * 0.32f, cx - w * 0.29f, cy + h * 0.3f, Col(0x45423C, 1), Col(0x242220, 1), Col(0x242220, 1));
        if (a) { Blend(true); AuraShape(a, t, Tint(AURA_COL[a]), PreviewDot); Blend(false); }
    } else {
        int style = g_opt[O_STYLE] >= STYLES ? (int)(t / 3.6f) % STYLES : g_opt[O_STYLE];
        g_preview = true;
        g_pvX = x + w / 2; g_pvY = y + h * 0.54f; g_pvS = h / 5.1f;
        g_pvSpin = sinf(t * 0.5f) * 0.45f;
        g_origin = V(0, 0, 0); g_scale = 1; g_right = V(1, 0, 0); g_z = 0;
        Blend(true);
        Scene(style, V(0, 0, 0), fmodf(t, 3.6f), 30 * g_opt[O_COUNT] / 100, Tint(STYLE_COLOR[style]));
        Blend(false);
        g_preview = false;
        g_z = 0;
        TextC(STYLE_NAME[style], x + w / 2, y + g_u * 6, g_u * 8, Col(UI_MUTED, 1), F_TITLE, g_u);
    }
    Flush();
    g_dev->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
}

static void DrawMenu(float sw, float sh, bool focus) {
    Mouse(sw, sh, focus);
    g_u = sh / 480.0f;
    if (g_u * 580 > sw) g_u = sw / 580.0f;
    const float u = g_u, W = u * 560, H = u * 372;
    const float X = u * 24 + W < sw ? u * 24 : (sw - W) / 2, Y = (sh - H) / 2;
    for (int i = 5; i > 0; i--)             // bayangan lembut
        Round(X - u * i * 2, Y - u * i * 2 + u * 3, W + u * i * 4, H + u * i * 4, u * (6 + i * 2), Col(0x000000, 0.09f), Col(0x000000, 0.09f));
    Rect(X, Y, W, H, Col(UI_BG, 0.98f), Col(UI_BG, 0.98f));
    Rect(X, Y, u * 128, H, Col(UI_SIDE, 1), Col(UI_SIDE, 1));
    Frame(X, Y, W, H, Col(UI_GOLD, 0.55f));
    Frame(X + u * 4, Y + u * 4, W - u * 8, H - u * 8, Col(UI_GOLD, 0.14f));
    Rect(X + u * 128, Y + u * 4, Hair(), H - u * 8, Col(UI_LINE, 1), Col(UI_LINE, 1));

    // sisi kiri: merek, navigasi, author
    TextC("KillFX", X + u * 64, Y + u * 16, u * 23, Col(UI_GOLD, 1), F_TITLE);
    TextC("ATELIER", X + u * 64, Y + u * 46, u * 7.5f, Col(UI_MUTED, 1), F_UI, u * 3.5f);
    Fade(X + u * 20, X + u * 58, Y + u * 66, Hair(), Col(UI_GOLD, 0), Col(UI_GOLD, 0.8f));
    Fade(X + u * 70, X + u * 108, Y + u * 66, Hair(), Col(UI_GOLD, 0.8f), Col(UI_GOLD, 0));
    Diamond(X + u * 64, Y + u * 66, u * 3, Col(UI_GOLD, 1));
    static const char* TABS[4] = { "Kill Efek", "Aura Senjata", "Pengaturan", "Emote" };
    static const char* NUM[4] = { "I", "II", "III", "IV" };
    for (int i = 0; i < 4; i++)
        if (Row(NUM[i], TABS[i], NULL, X + u * 8, Y + u * (82 + i * 30), u * 112, u * 28, g_tab == i, 0)) g_tab = i;
    Caption("AUTHOR", X + u * 18, Y + H - u * 66);
    Text("viella", X + u * 18, Y + H - u * 52, u * 18, Col(UI_GOLD, 1), F_TITLE);
    Text("from yogyakarta", X + u * 18, Y + H - u * 28, u * 9, Col(UI_IVORY, 1), F_UI, u * 0.5f);

    if (Button("X", X + W - u * 30, Y + u * 12, u * 18, u * 18, false)) { ShowMenu(false); return; }
    static const char* HEAD[4] = { "Koleksi Efek", "Aura Senjata", "Pengaturan", "Emote" };
    Text(HEAD[g_tab], X + u * 142, Y + u * 12, u * 15, Col(UI_IVORY, 1), F_TITLE);

    const float lx = X + u * 142, ly = Y + u * 42, lw = u * 204;
    if (g_tab == 0) {
        static const char* NOTE[STYLES + 1] = { "Cincin giroskop dan permata", "Korona dan kilau berlian", "Kayon wayang dan kawung",
            "Kelopak cahaya yang mekar", "Pita sutra berpilin", "Larut menjadi kupu-kupu", "Rasi terangkai di udara", "Retakan emas porselen", "Berganti tiap kill" };
        static const char* IDX[STYLES + 1] = { "01", "02", "03", "04", "05", "06", "07", "08", "--" };
        for (int i = 0; i <= STYLES; i++)
            if (Row(IDX[i], STYLE_NAME[i], NOTE[i], lx, ly + i * u * 33, lw, u * 31, g_opt[O_STYLE] == i,
                    i < STYLES ? STYLE_COLOR[i] : UI_IVORY)) g_opt[O_STYLE] = i;
    } else if (g_tab == 1) {
        static const char* IDX[7] = { "--", "01", "02", "03", "04", "05", "06" };
        for (int i = 0; i < 7; i++)
            if (Row(IDX[i], AURA_NAME[i], NULL, lx, ly + i * u * 30, lw, u * 28, g_opt[O_AURA] == i, AURA_COL[i])) g_opt[O_AURA] = i;
        Caption("AKTIF SAAT PEGANG SENJATA", lx, ly + u * 222);
    } else if (g_tab == 3) {
        static const char* IDX[EMOTES] = { "1", "2", "3", "4", "5", "6" };
        for (int i = 0; i < EMOTES; i++)
            if (Row(IDX[i], EMOTE_NAME[i], NULL, lx, ly + i * u * 30, lw, u * 28, g_emote == i, 0)) { ShowMenu(false); StartEmote(i); return; }
        if (Button("BERHENTI", lx, ly + u * 188, lw, u * 24, false)) g_emote = -1;
        Caption("CEPAT: CTRL + 1 SAMPAI 6", lx, ly + u * 224);
        Caption("HANYA TERLIHAT DI LAYARMU", lx, ly + u * 238);
    } else {
        static const int TOG[5] = { O_ON, O_FLASH, O_TEXT, O_FAST, O_CLONE };
        static const char* TOGN[5] = { "Plugin aktif", "Vinyet layar", "Teks kill", "Deteksi cepat", "Duplikat korban" };
        for (int i = 0; i < 5; i++) Toggle(TOGN[i], TOG[i], lx, ly + u * 2 + i * u * 22, lw);
        Caption("SUARA", lx, ly + u * 116);
        if (Button("<", lx, ly + u * 128, u * 24, u * 20, false)) g_opt[O_SOUND] = (g_opt[O_SOUND] + SOUND_MAX) % (SOUND_MAX + 1);
        Button(SOUND_NAME[g_opt[O_SOUND]], lx + u * 28, ly + u * 128, lw - u * 56, u * 20, false);
        if (Button(">", lx + lw - u * 24, ly + u * 128, u * 24, u * 20, false)) g_opt[O_SOUND] = (g_opt[O_SOUND] + 1) % (SOUND_MAX + 1);
        int vol = g_opt[O_VOL];
        Slider("VOLUME", O_VOL, lx, ly + u * 160, lw, false);
        if (vol != g_opt[O_VOL]) ClearSounds();
        Slider("UKURAN", O_SIZE, lx, ly + u * 192, lw, false);
        Slider("DURASI", O_TIME, lx, ly + u * 224, lw, false);
        Slider("PARTIKEL", O_COUNT, lx, ly + u * 256, lw, false);
    }

    const float rx = X + u * 360, rw = u * 186;
    Preview(rx, ly, rw, u * 168);
    static const char* MODE[3] = { "Asli", "Warnaku", "Pelangi" };
    for (int i = 0; i < 3; i++)
        if (Button(MODE[i], rx + i * (rw / 3), ly + u * 176, rw / 3 - u * 3, u * 20, g_opt[O_COLOR] == i)) g_opt[O_COLOR] = i;
    int hue = g_opt[O_HUE];
    Slider("WARNA", O_HUE, rx, ly + u * 206, rw, true);
    if (hue != g_opt[O_HUE]) g_opt[O_COLOR] = 1;
    Slider("KECERAHAN", O_BRIGHT, rx, ly + u * 236, rw, false);
    if (Button("TES SEKARANG", rx, ly + u * 266, rw, u * 26, true)) { ShowMenu(false); Test(); return; }
    static const char* SRC[4] = { "Posisi: tebakan", "Posisi: nama", "Posisi: bidikan", "Posisi: peluru" };
    Text("CTRL + M buka/tutup", rx, Y + H - u * 26, u * 7.5f, Col(UI_MUTED, 1));
    Text(SRC[g_source], rx, Y + H - u * 16, u * 7.5f, Col(UI_MUTED, 1));
    const char* mode = g_worldHook ? "3D dunia" : "Mode layar";
    Text(mode, rx + rw - TextW(mode, u * 7.5f, F_UI, 0), Y + H - u * 16, u * 7.5f, Col(g_worldHook ? 0x8FC79A : 0xD97A6A, 1));
    // kursor
    Tri(g_mx, g_my, g_mx + u * 10, g_my + u * 8, g_mx + u * 3, g_my + u * 13, Col(0xFFF6E0, 1), Col(UI_GOLD, 1), Col(UI_GOLD, 1));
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
