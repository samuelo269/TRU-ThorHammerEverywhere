// ThorHammerEverywhere.asi - Tomb Raider: Underworld (Steam/PC v1.1, tru.exe 2008-12-16)
// - Always gives Lara Thor's Hammer on level start / save load / costume change
// - Always removes the per-level "hammer allowed" restriction (attribute 0x40C)
// - Hammer bolt types: swap the hammer's projectile (lightning, Natla's fireball, ...)
// - Power multiplier for the hammer (experimental)
// - Slow-motion ("bullet time") toggle via hotkey
// - F7 in-game overlay menu (+ debug enemy spawner and fire-rate probe)
// - Strips Natla's Fireball weapon (added by v0.4) from the inventory: it has no model for Lara
#include <windows.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MOD_VERSION "0.6.3"

// --- game addresses ---------------------------------------------------------------------------
#define ADDR_INIT_FROM_LISTS   0x7198D0 // Inventory::InitFromLists(lists) thiscall, ret 4
#define ADDR_CALLSITE_1        0x7200FB // call InitFromLists (alternate list)
#define ADDR_CALLSITE_2        0x720116 // call InitFromLists (normal list)
#define ADDR_GIVE_WEAPON       0x716130 // Inventory::GiveWeapon(objectId, bool, bool) thiscall, ret 0xC
#define ADDR_GET_WEAPON        0x6E7B90 // Inventory::GetWeapon(slot, hand) thiscall, ret 8
#define ADDR_REMOVE_WEAPON     0x6E7C10 // Inventory::RemoveWeapon(slot) thiscall, ret 4
#define ADDR_GET_OBJECT_ID     0x5BF770 // int OBTABLE_GetObjectID(const char*) cdecl
#define ADDR_GET_LOADED_OBJECT 0x5BF2D0 // Object* GetLoadedObject(int id) cdecl (NULL if not loaded)
#define ADDR_REQUEST_OBJECT    0x5C1730 // ObjectTracker* RequestObject(int id, int -1) cdecl (async)
#define ADDR_HAMMER_LEVEL_JMP  0x6F5E05 // je (level attribute 0x40C not set) -> hammer blocked
#define ADDR_RESTORE_INVENTORY 0x715EF0 // Inventory::RestoreFromSave() thiscall
#define ADDR_CALLSITE_RESTORE  0x720130 // call RestoreFromSave (loading a save)
#define ADDR_GAME_STATE_PTR    0xC59264 // persistent game state; +0x34C+0x48 = saved weapon instance ids[15]
#define ADDR_GAMELOOP          0x5DFBE0 // GAMELOOP_Process(GameTracker*) cdecl
#define ADDR_CALLSITE_GAMELOOP 0x5E0000 // only call of GAMELOOP_Process (text is flushed right after)
#define ADDR_TIME_DILATION     0xE7F1D0 // float GameTracker::timeDilation (1.0 = normal speed)
#define ADDR_PLAYER_PTR        0xFADB58 // player; +0x500 = inventory, +0x50D = current weapon slot
#define ADDR_MAIN_FONT         0x9DE6D4 // Font*
#define ADDR_FONT_SET_CURSOR   0x474C90 // void Font::SetCursor(float, float) cdecl
#define ADDR_FONT_PRINT        0x476BC0 // void Font::PrintFormatted(const char*, int backdrop) thiscall
#define ADDR_FONT_GET_HEIGHT   0x475870 // float Font::GetHeight() thiscall
#define ADDR_FONT_GET_WIDTH    0x4758C0 // float Font::GetTextWidth(const char*) thiscall
#define ADDR_FONT_COLOR        0x9CE6C0 // u32 text color 0xAABBGGRR (alpha 0x80 = opaque)
#define ADDR_BOX_MIN_X         0x9DE6D0 // backdrop rectangle captured by PrintFormatted(..., 1)
#define ADDR_BOX_MIN_Y         0x9CE6A0
#define ADDR_BOX_MAX_X         0x9CE6C8
#define ADDR_BOX_MAX_Y         0x9CE6B0
#define ADDR_GAME_TRACKER      0xE7F088 // GameTracker; +0x0C playerInstance, +0xC0 StreamUnitID
#define ADDR_TRACKER_BY_NAME   0x5C17D0 // ObjectTracker* STREAM_GetObjectTrackerByName(char*) cdecl
#define ADDR_POLL_LOAD_QUEUE   0x5C1DA0 // bool STREAM_PollLoadQueue() cdecl
#define ADDR_BIRTH_NO_PARENT   0x5BD0F0 // Instance* INSTANCE_BirthObjectNoParent(unit, pos, rot, intro, obj, model, fx)

#define NUM_SLOTS     15
#define HAMMER_SLOT   2
#define OBJ_NAME_OFS  0x60 // Object::name
#define INST_OBJ_OFS  0x10 // Instance::object
#define HAMMER_OBJECT "wp_thorhammer"
#define BANNED_WEAPON "wp_natla_fireball"
#define PR_THORBOLT   71

typedef struct {
    unsigned short* ids;
    unsigned int count;
    unsigned short* ids2;
    unsigned int count2;
} WeaponLists;

// thiscall functions are called through __fastcall pointers (ecx = this, edx unused).
typedef void (__fastcall *InitFromLists_t)(void* inv, void* edx, WeaponLists* lists);
typedef void (__fastcall *RestoreInventory_t)(void* inv, void* edx);
typedef char (__fastcall *GiveWeapon_t)(void* inv, void* edx, int objectId, int a, int b);
typedef void* (__fastcall *GetWeapon_t)(void* inv, void* edx, int slot, int hand);
typedef void (__fastcall *RemoveWeapon_t)(void* inv, void* edx, int slot);
typedef int (__cdecl *GetObjectID_t)(const char* name);
typedef void* (__cdecl *GetLoadedObject_t)(int id);
typedef void* (__cdecl *RequestObject_t)(int id, int unk);
typedef void (__cdecl *GameLoop_t)(void* gameTracker);
typedef void (__cdecl *FontSetCursor_t)(float x, float y);
typedef void (__fastcall *FontPrint_t)(void* font, void* edx, const char* text, int backdrop);
typedef float (__fastcall *FontGetHeight_t)(void* font, void* edx);
typedef float (__fastcall *FontGetWidth_t)(void* font, void* edx, const char* text);
typedef char* (__cdecl *TrackerByName_t)(const char* name);
typedef char (__cdecl *PollLoadQueue_t)(void);
typedef char* (__cdecl *BirthNoParent_t)(int unitId, float* pos, float* rot, void* intro, void* object,
                                         int modelNum, int initEffects);

static const unsigned char kInitPrologue[] = { 0x53, 0x56, 0x57, 0x8B, 0xD9 };
static const unsigned char kCall1[] = { 0xE8, 0xD0, 0x97, 0xFF, 0xFF };
static const unsigned char kCall2[] = { 0xE8, 0xB5, 0x97, 0xFF, 0xFF };
static const unsigned char kHammerJe[] = { 0x74, 0x0E };
static const unsigned char kHammerNop[] = { 0x90, 0x90 };
static const unsigned char kCallRestore[] = { 0xE8, 0xBB, 0x5D, 0xFF, 0xFF };
static const unsigned char kCallGameLoop[] = { 0xE8, 0xDB, 0xFB, 0xFF, 0xFF };

// --- configuration ----------------------------------------------------------------------------
typedef struct {
    int object;          // projectile object id (objectlist.txt)
    const char* label;
    float speed;         // projectile launch speed written into the fire mode (0 = keep original)
} BoltType;

static const BoltType g_bolts[] = {
    { 71,  "Lightning",                     0.0f },
    { 64,  "Natla's Fireball",              2500.0f },
    { 792, "Natla's Fireball (Adrenaline)", 2500.0f },
    { 78,  "Grenade",                       2000.0f },
};
#define NUM_BOLTS ((int)(sizeof g_bolts / sizeof g_bolts[0]))

static const int g_slowSpeeds[] = { 25, 35, 50, 70 };
#define NUM_SLOW_SPEEDS ((int)(sizeof g_slowSpeeds / sizeof g_slowSpeeds[0]))

typedef struct { const char* label; float mult; } Level;
// Multiplier for the fire-mode damage factors.
static const Level g_powerLevels[] = { { "x1", 1.0f }, { "x3", 3.0f }, { "x10", 10.0f } };
#define NUM_POWER ((int)(sizeof g_powerLevels / sizeof g_powerLevels[0]))

// Debug enemy spawner (objects from objectlist.txt that exist as .drm in bigfile.000).
typedef struct { const char* object; const char* label; } EnemyType;
static const EnemyType g_enemies[] = {
    { "yeti_thrall",    "Yeti Thrall" },
    { "viking_thrall",  "Viking Thrall" },
    { "mayan_thrall",   "Mayan Thrall" },
    { "panther_thrall", "Panther Thrall" },
    { "tiger",          "Tiger" },
    { "merc_deux",      "Mercenary" },
};
#define NUM_ENEMIES ((int)(sizeof g_enemies / sizeof g_enemies[0]))

static int g_bolt;            // index into g_bolts
static int g_power;           // index into g_powerLevels
static int g_enemy;           // index into g_enemies
static int g_slowMo;
static int g_slowSpeed = 35;  // percent of normal speed
static int g_slowApplied;
static int g_log = 1;
static int g_menuKey = VK_F7;
static int g_slowKey = VK_F6;
static char g_logPath[MAX_PATH];
static char g_iniPath[MAX_PATH];

static int g_menuOpen;
static char g_status[160];
static DWORD g_statusTime;

static void Log(const char* fmt, ...)
{
    if (!g_log) return;
    FILE* f = fopen(g_logPath, "a");
    if (!f) return;
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(f, "[%02d:%02d:%02d] ", t.wHour, t.wMinute, t.wSecond);
    va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f);
    fclose(f);
}

static void Status(const char* fmt, ...)
{
    va_list ap; va_start(ap, fmt); vsnprintf(g_status, sizeof g_status, fmt, ap); va_end(ap);
    g_statusTime = GetTickCount();
    Log("%s", g_status);
}

static void SaveIniInt(const char* key, int v)
{
    char buf[16];
    snprintf(buf, sizeof buf, "%d", v);
    WritePrivateProfileStringA("ThorHammer", key, buf, g_iniPath);
}

// --- memory helpers ---------------------------------------------------------------------------
static int Readable(const void* p, size_t n)
{
    MEMORY_BASIC_INFORMATION mbi;
    if (!p || !VirtualQuery(p, &mbi, sizeof mbi) || mbi.State != MEM_COMMIT) return 0;
    if (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return 0;
    return (const char*)p + n <= (const char*)mbi.BaseAddress + mbi.RegionSize;
}

static int Matches(DWORD addr, const unsigned char* bytes, size_t n)
{
    return Readable((void*)addr, n) && memcmp((void*)addr, bytes, n) == 0;
}

static void WriteMem(DWORD addr, const void* data, size_t n)
{
    DWORD old;
    VirtualProtect((void*)addr, n, PAGE_EXECUTE_READWRITE, &old);
    memcpy((void*)addr, data, n);
    VirtualProtect((void*)addr, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)addr, n);
}

static void PatchCall(DWORD site, void* target)
{
    unsigned char c[5];
    c[0] = 0xE8;
    *(DWORD*)(c + 1) = (DWORD)target - (site + 5);
    WriteMem(site, c, 5);
}

// --- game helpers -----------------------------------------------------------------------------
static int ObjectId(const char* name)
{
    return ((GetObjectID_t)ADDR_GET_OBJECT_ID)(name);
}

static char* LoadedObject(int id)
{
    return (char*)((GetLoadedObject_t)ADDR_GET_LOADED_OBJECT)(id);
}

static void* GetInventory(void)
{
    char* player = *(char**)ADDR_PLAYER_PTR;
    return player ? *(void**)(player + 0x500) : NULL;
}

static const char* WeaponNameInSlot(void* inv, int slot)
{
    char* inst = (char*)((GetWeapon_t)ADDR_GET_WEAPON)(inv, 0, slot, 0);
    if (!inst) return NULL;
    char* obj = *(char**)(inst + INST_OBJ_OFS);
    if (!obj) return "?";
    const char* name = *(const char**)(obj + OBJ_NAME_OFS);
    return name ? name : "?";
}

static int FindWeaponSlot(void* inv, const char* object)
{
    for (int s = 0; s < NUM_SLOTS; s++) {
        const char* n = WeaponNameInSlot(inv, s);
        if (n && _stricmp(n, object) == 0) return s;
    }
    return -1;
}

static int ListHas(const unsigned short* ids, unsigned int n, int id)
{
    for (unsigned int i = 0; ids && i < n; i++)
        if (ids[i] == id) return 1;
    return 0;
}

static void GiveHammerNow(void)
{
    void* inv = GetInventory();
    if (!inv) { Status("No player loaded"); return; }
    int slot = FindWeaponSlot(inv, HAMMER_OBJECT);
    if (slot >= 0) { Status("Thor's Hammer is already in your inventory"); return; }
    int id = ObjectId(HAMMER_OBJECT);
    if (id <= 0) { Status("wp_thorhammer: object not found"); return; }
    char ok = ((GiveWeapon_t)ADDR_GIVE_WEAPON)(inv, 0, id, 1, 0);
    Status("Give Thor's Hammer -> %s", ok ? "ok" : "failed");
}

// --- hooks ------------------------------------------------------------------------------------
// New level / costume change: append the hammer to the level's weapon list so the game adds it
// together with the normal weapons, before it finalises selection and HUD.
static void __fastcall Hook_InitFromLists(void* inv, void* edx, WeaponLists* lists)
{
    (void)edx;
    static unsigned short ids2[65];
    static WeaponLists patched;
    int id;

    if (inv && lists && lists->count2 < 64 && (id = ObjectId(HAMMER_OBJECT)) > 0 &&
        !ListHas(lists->ids, lists->count, id) && !ListHas(lists->ids2, lists->count2, id) &&
        FindWeaponSlot(inv, HAMMER_OBJECT) < 0) {
        unsigned int n = lists->count2;
        if (n) memcpy(ids2, lists->ids2, n * sizeof ids2[0]);
        ids2[n++] = (unsigned short)id;
        patched = *lists;
        patched.ids2 = ids2;
        patched.count2 = n;
        Log("Level inventory init: adding %s (object %d)", HAMMER_OBJECT, id);
        ((InitFromLists_t)ADDR_INIT_FROM_LISTS)(inv, 0, &patched);
        return;
    }
    ((InitFromLists_t)ADDR_INIT_FROM_LISTS)(inv, 0, lists);
}

// Loading a save: the save stores weapon *instance* ids per slot (restored asynchronously).
// Give the hammer after the original restore if the save doesn't contain it.
static void __fastcall Hook_RestoreInventory(void* inv, void* edx)
{
    (void)edx;
    char* gs = *(char**)ADDR_GAME_STATE_PTR;
    int* saved = gs ? (int*)(gs + 0x34C + 0x48) : 0;
    int hammerId = ObjectId(HAMMER_OBJECT);

    // v0.2 mistakenly wrote the hammer object id here; remove it so it isn't treated as an instance id.
    if (saved && hammerId > 0 && saved[HAMMER_SLOT] == hammerId) {
        saved[HAMMER_SLOT] = 0;
        Log("Save restore: removed invalid hammer entry written by v0.2");
    }

    ((RestoreInventory_t)ADDR_RESTORE_INVENTORY)(inv, 0);
    if (!inv || hammerId <= 0) return;

    if (saved && saved[HAMMER_SLOT] >= 1) {
        Log("Save restore: save already contains the hammer");
        return;
    }
    if (FindWeaponSlot(inv, HAMMER_OBJECT) >= 0) return;
    char ok = ((GiveWeapon_t)ADDR_GIVE_WEAPON)(inv, 0, hammerId, 1, 0);
    Log("Save restore: gave %s (object %d) -> %s", HAMMER_OBJECT, hammerId, ok ? "ok" : "failed");
}

// --- hammer bolt types ------------------------------------------------------------------------
// The hammer's object data contains its fire modes. Each starts with
// { u8 ammoType (0xFF = none), u8 mode, u16 projectile, u16 projectileConcentrated, u8, u8 clip,
//   u32, float projectileSpeed @+0x0C, ... } (0x47 = pr_thorbolt). The hammer's main mode has speed 0
// (instant lightning), so other projectiles need a launch speed or they just hang in the air.
#define MAX_FIRE_MODES 4
#define FIRE_SPEED_OFS 0x0C
static const int kDamageOfs[4] = { 0x18, 0x20, 0x24, 0x28 }; // damage factors (shotgun 15, others 1-5)

typedef struct { float speed, damage[4]; } FireOrig;
static char* g_hammerObj;
static unsigned char* g_fireModes[MAX_FIRE_MODES];
static FireOrig g_fireOrig[MAX_FIRE_MODES];
static int g_fireCount;
static int g_boltApplied = PR_THORBOLT;
static DWORD g_requestTick[NUM_BOLTS];

static int IsBoltId(int id)
{
    for (int i = 0; i < NUM_BOLTS; i++)
        if (g_bolts[i].object == id) return 1;
    return 0;
}

static int IsFireMode(const unsigned char* p)
{
    unsigned short a = *(const unsigned short*)(p + 2), b = *(const unsigned short*)(p + 4);
    return p[0] == 0xFF && p[1] < 16 && a == b && IsBoltId(a);
}

static unsigned short* FireIds(int i) { return (unsigned short*)(g_fireModes[i] + 2); }
static float* FireF(int i, int ofs) { return (float*)(g_fireModes[i] + ofs); }

static int ScanFireModes(const unsigned char* base, size_t len)
{
    static const unsigned char* lastBase;
    int keepOrig = base == lastBase; // same data block -> it may already carry our patch
    lastBase = base;
    g_fireCount = 0;
    for (size_t i = 0; i + 0x70 <= len && g_fireCount < MAX_FIRE_MODES; i += 2) {
        if (!IsFireMode(base + i)) continue;
        int n = g_fireCount++;
        g_fireModes[n] = (unsigned char*)(base + i);
        if (keepOrig) continue;
        FireOrig* o = &g_fireOrig[n];
        o->speed = *FireF(n, FIRE_SPEED_OFS);
        for (int k = 0; k < 4; k++) o->damage[k] = *FireF(n, kDamageOfs[k]);
    }
    return g_fireCount;
}

static void DumpObject(const char* obj)
{
    char line[160];
    for (int o = 0; o < 0x90 && Readable(obj + o, 16); o += 16) {
        int n = snprintf(line, sizeof line, "  obj+%02X:", o);
        for (int k = 0; k < 16; k += 4) n += snprintf(line + n, sizeof line - n, " %08lX", *(const unsigned long*)(obj + o + k));
        Log("%s", line);
    }
}

// Locates the hammer's fire modes (re-done whenever the hammer object is (re)loaded).
static int FindHammerFireModes(void)
{
    static int hammerId;
    if (hammerId <= 0) hammerId = ObjectId(HAMMER_OBJECT);
    char* obj = hammerId > 0 ? LoadedObject(hammerId) : NULL;
    if (!obj) { g_hammerObj = NULL; g_fireCount = 0; return 0; }

    if (obj == g_hammerObj) {
        for (int i = 0; i < g_fireCount; i++)
            if (!Readable(g_fireModes[i], 0x10) || !IsFireMode(g_fireModes[i])) { g_fireCount = 0; break; }
        if (g_fireCount) return g_fireCount;
    }

    g_hammerObj = obj;
    g_fireCount = 0;
    char* candidates[3] = { NULL, NULL, NULL };
    if (Readable(obj, 0x60)) { candidates[0] = *(char**)obj; candidates[1] = *(char**)(obj + 0x5C); candidates[2] = obj; }
    for (int c = 0; c < 3 && !g_fireCount; c++) {
        char* p = candidates[c];
        if (!Readable(p, 0x40)) continue;
        MEMORY_BASIC_INFORMATION mbi;
        VirtualQuery(p, &mbi, sizeof mbi);
        size_t avail = (size_t)((char*)mbi.BaseAddress + mbi.RegionSize - p);
        if (ScanFireModes((unsigned char*)p, avail < 0x3000 ? avail : 0x3000))
            Log("Hammer fire modes found: object %p, data %p (candidate %d), %d modes at +%X/+%X, "
                "speed %.0f, damage %.1f/%.1f/%.1f/%.1f",
                obj, p, c, g_fireCount, (unsigned)((char*)g_fireModes[0] - p),
                (unsigned)((char*)g_fireModes[g_fireCount - 1] - p), g_fireOrig[0].speed,
                g_fireOrig[0].damage[0], g_fireOrig[0].damage[1], g_fireOrig[0].damage[2], g_fireOrig[0].damage[3]);
    }
    if (!g_fireCount) {
        Log("WARNING: hammer fire modes not found (object %p); bolt types disabled", obj);
        DumpObject(obj);
    }
    return g_fireCount;
}

// Makes sure the wanted projectile object is loaded, then writes it into the hammer's fire modes.
static void ApplyBolt(void)
{
    int bolt = g_bolt;
    if (g_bolts[bolt].object != PR_THORBOLT && !LoadedObject(g_bolts[bolt].object)) {
        DWORD now = GetTickCount();
        if (!g_requestTick[bolt] || now - g_requestTick[bolt] > 5000) {
            g_requestTick[bolt] = now ? now : 1;
            void* t = ((RequestObject_t)ADDR_REQUEST_OBJECT)(g_bolts[bolt].object, -1);
            Log("Requested projectile object %d (%s) -> %p", g_bolts[bolt].object, g_bolts[bolt].label, t);
        }
        bolt = 0; // keep lightning until the projectile is streamed in
    }
    int want = g_bolts[bolt].object;
    if (!FindHammerFireModes()) return;
    float power = g_powerLevels[g_power].mult;
    for (int i = 0; i < g_fireCount; i++) {
        const FireOrig* o = &g_fireOrig[i];
        unsigned short* ids = FireIds(i);
        ids[0] = ids[1] = (unsigned short)want;
        *FireF(i, FIRE_SPEED_OFS) = g_bolts[bolt].speed > 0.0f ? g_bolts[bolt].speed : o->speed;
        for (int k = 0; k < 4; k++) *FireF(i, kDamageOfs[k]) = o->damage[k] * power;
    }
    if (g_boltApplied != want) {
        g_boltApplied = want;
        Log("Hammer projectile set to object %d (speed %.0f)", want, *FireF(0, FIRE_SPEED_OFS));
    }
}

// --- slow motion ------------------------------------------------------------------------------
static void ApplySlowMo(int playing)
{
    float* dilation = (float*)ADDR_TIME_DILATION;
    if (g_slowMo && playing) {
        *dilation = g_slowSpeed / 100.0f;
        g_slowApplied = 1;
    } else if (g_slowApplied) {
        *dilation = 1.0f;
        g_slowApplied = 0;
    }
}

// --- debug: enemy spawner ---------------------------------------------------------------------
static void SpawnEnemy(void)
{
    char* gt = (char*)ADDR_GAME_TRACKER;
    char* lara = *(char**)(gt + 0x0C);
    const EnemyType* e = &g_enemies[g_enemy];
    if (!lara || !Readable(lara, 0x40)) { Status("Spawn: no player loaded"); return; }
    if (ObjectId(e->object) <= 0) { Status("Spawn: %s not in object list", e->object); return; }

    char* tracker = ((TrackerByName_t)ADDR_TRACKER_BY_NAME)(e->object);
    if (!tracker) { Status("Spawn: could not request %s", e->object); return; }
    DWORD t0 = GetTickCount();
    while (*(short*)(tracker + 0xE) != 2 && ((PollLoadQueue_t)ADDR_POLL_LOAD_QUEUE)() &&
           GetTickCount() - t0 < 20000) {}
    void* object = *(void**)(tracker + 8);
    if (*(short*)(tracker + 0xE) != 2 || !object) { Status("Spawn: %s failed to load", e->label); return; }

    // cdc vectors are 16-byte aligned (x, y, z, w); rotation is Euler radians, z = heading.
    static float pos[4] __attribute__((aligned(16))), rot[4] __attribute__((aligned(16)));
    memcpy(pos, lara + 0x20, sizeof pos);
    memcpy(rot, lara + 0x30, sizeof rot);
    float yaw = rot[2];
    pos[0] -= sinf(yaw) * 350.0f;
    pos[1] += cosf(yaw) * 350.0f;
    rot[2] = yaw + 3.14159265f;
    char* inst = ((BirthNoParent_t)ADDR_BIRTH_NO_PARENT)(*(int*)(gt + 0xC0), pos, rot, NULL, object, 0, 1);
    Status("Spawned %s%s (load %lu ms)", e->label, inst ? "" : " - FAILED", GetTickCount() - t0);
}

// --- debug: fire-rate probe -------------------------------------------------------------------
// Samples memory around Lara and the hammer for 6 s (2 s idle, 4 s shooting) and logs every dword
// that only changes while shooting; used to find the hammer's real fire cooldown.
#define PROBE_REGIONS   5
#define PROBE_INTERVAL  25
#define PROBE_IDLE      80
#define PROBE_SAMPLES   240
typedef struct { const char* name; char* base; unsigned size; } ProbeRegion;
static ProbeRegion g_probeRegion[PROBE_REGIONS];
static unsigned g_probeDwords;
static unsigned* g_probeData;
static int g_probeCount = -1;
static DWORD g_probeNext;

static int ProbeAddRegion(int i, const char* name, char* base, unsigned size)
{
    for (int k = 0; k < i; k++) if (g_probeRegion[k].base == base) base = NULL;
    if (!Readable(base, size)) base = NULL;
    g_probeRegion[i].name = name;
    g_probeRegion[i].base = base;
    g_probeRegion[i].size = base ? size : 0;
    return base ? (int)(size / 4) : 0;
}

static void StartProbe(void)
{
    char* lara = *(char**)(ADDR_GAME_TRACKER + 0x0C);
    char* player = *(char**)ADDR_PLAYER_PTR;
    void* inv = GetInventory();
    if (!lara || !player || !inv) { Status("Probe: no player loaded"); return; }
    int slot = FindWeaponSlot(inv, HAMMER_OBJECT);
    char* weapon = slot >= 0 ? (char*)((GetWeapon_t)ADDR_GET_WEAPON)(inv, 0, slot, 0) : NULL;
    char* wdata = weapon && Readable(weapon + 0x50, 4) ? *(char**)(weapon + 0x50) : NULL;
    unsigned n = 0;
    n += ProbeAddRegion(0, "lara", lara, 0x800);
    n += ProbeAddRegion(1, "player", player, 0x1000);
    n += ProbeAddRegion(2, "inventory", (char*)inv, 0x400);
    n += ProbeAddRegion(3, "hammer", weapon, 0x400);
    n += ProbeAddRegion(4, "hammerData", wdata, 0x400);
    free(g_probeData);
    g_probeData = (unsigned*)calloc((size_t)n * PROBE_SAMPLES, 4);
    if (!g_probeData) { Status("Probe: out of memory"); return; }
    g_probeDwords = n;
    g_probeCount = 0;
    g_probeNext = GetTickCount();
    Log("Probe start: lara %p player %p inv %p hammer slot %d inst %p data %p (current slot %d)",
        lara, player, inv, slot, weapon, wdata, (signed char)player[0x50D]);
}

static void FormatDword(char* out, size_t n, unsigned v)
{
    float f; memcpy(&f, &v, 4);
    unsigned exp = (v >> 23) & 0xFF;
    if (v == 0) snprintf(out, n, "0");
    else if (exp > 90 && exp < 170) snprintf(out, n, "%.3g", f);
    else snprintf(out, n, "#%X", v);
}

static void FinishProbe(void)
{
    int lines = 0;
    Log("Probe result: dwords that changed only while shooting (values every 250 ms):");
    unsigned idx = 0;
    for (int r = 0; r < PROBE_REGIONS; r++) {
        for (unsigned d = 0; d < g_probeRegion[r].size / 4; d++, idx++) {
            int idleChange = 0, fireChange = 0;
            for (int s = 1; s < PROBE_SAMPLES; s++) {
                unsigned a = g_probeData[(size_t)(s - 1) * g_probeDwords + idx];
                unsigned b = g_probeData[(size_t)s * g_probeDwords + idx];
                if (a != b) { if (s < PROBE_IDLE) idleChange = 1; else fireChange++; }
            }
            if (idleChange || !fireChange || lines >= 400) continue;
            char line[512], v[24];
            int len = snprintf(line, sizeof line, "  %s+%03X (%d changes):", g_probeRegion[r].name, d * 4, fireChange);
            for (int s = PROBE_IDLE - 1; s < PROBE_SAMPLES && len < (int)sizeof line - 24; s += 10) {
                FormatDword(v, sizeof v, g_probeData[(size_t)s * g_probeDwords + idx]);
                len += snprintf(line + len, sizeof line - len, " %s", v);
            }
            Log("%s", line);
            lines++;
        }
    }
    Log("Probe end (%d lines)", lines);
    free(g_probeData);
    g_probeData = NULL;
    g_probeCount = -1;
    Status("Probe finished - send ThorHammerEverywhere.log");
}

static void UpdateProbe(void)
{
    if (g_probeCount < 0 || GetTickCount() < g_probeNext) return;
    g_probeNext += PROBE_INTERVAL;
    unsigned* row = g_probeData + (size_t)g_probeCount * g_probeDwords;
    for (int r = 0; r < PROBE_REGIONS; r++) {
        unsigned words = g_probeRegion[r].size / 4;
        if (words && Readable(g_probeRegion[r].base, g_probeRegion[r].size))
            memcpy(row, g_probeRegion[r].base, words * 4);
        row += words;
    }
    if (g_probeCount == 0) Status("PROBE: stand still, don't shoot (2 s)...");
    if (g_probeCount == PROBE_IDLE) Status("PROBE: HOLD FIRE NOW! (4 s)");
    if (++g_probeCount >= PROBE_SAMPLES) FinishProbe();
}

// --- overlay menu -----------------------------------------------------------------------------
enum { M_BOLT, M_POWER, M_SLOWMO, M_SLOW_SPEED, M_ENEMY, M_SPAWN, M_GIVE_HAMMER, M_PROBE, M_COUNT };

static int KeyPressed(int vk)
{
    static unsigned char prev[256];
    int down = (GetAsyncKeyState(vk) & 0x8000) != 0;
    int pressed = down && !prev[vk];
    prev[vk] = (unsigned char)down;
    return pressed;
}

static int GameHasFocus(void)
{
    DWORD pid = 0;
    HWND fg = GetForegroundWindow();
    if (fg) GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

static void ToggleSlowMo(void)
{
    g_slowMo ^= 1;
    Status("Slow motion: %s", g_slowMo ? "ON" : "OFF");
}

static void RunMenuItem(int item)
{
    switch (item) {
    case M_BOLT:
        g_bolt = (g_bolt + 1) % NUM_BOLTS;
        SaveIniInt("BoltType", g_bolt);
        Status("Hammer bolts: %s%s", g_bolts[g_bolt].label,
               g_bolts[g_bolt].object != PR_THORBOLT && !LoadedObject(g_bolts[g_bolt].object) ? " (loading...)" : "");
        break;
    case M_POWER:
        g_power = (g_power + 1) % NUM_POWER;
        SaveIniInt("Power", g_power);
        Status("Hammer power: %s", g_powerLevels[g_power].label);
        break;
    case M_SLOWMO:
        ToggleSlowMo();
        break;
    case M_SLOW_SPEED: {
        int i = 0;
        while (i < NUM_SLOW_SPEEDS && g_slowSpeeds[i] <= g_slowSpeed) i++;
        g_slowSpeed = g_slowSpeeds[i % NUM_SLOW_SPEEDS];
        SaveIniInt("SlowMoSpeed", g_slowSpeed);
        Status("Slow motion speed: %d%%", g_slowSpeed);
        break;
    }
    case M_ENEMY:
        g_enemy = (g_enemy + 1) % NUM_ENEMIES;
        SaveIniInt("SpawnEnemy", g_enemy);
        Status("Enemy to spawn: %s", g_enemies[g_enemy].label);
        break;
    case M_SPAWN: SpawnEnemy(); break;
    case M_GIVE_HAMMER: GiveHammerNow(); break;
    case M_PROBE:
        if (g_probeCount < 0) StartProbe();
        break;
    }
}

static void HandleInput(void)
{
    int focus = GameHasFocus();
    if (KeyPressed(g_menuKey) && focus) g_menuOpen = !g_menuOpen;
    if (g_slowKey && KeyPressed(g_slowKey) && focus) ToggleSlowMo();
    for (int i = 0; i < M_COUNT; i++) {
        int a = KeyPressed('1' + i);
        int b = KeyPressed(VK_NUMPAD1 + i);
        if (g_menuOpen && focus && (a || b)) RunMenuItem(i);
    }
}

// Colors are 0xAABBGGRR; the game treats alpha 0x80 as fully opaque.
#define COL_WHITE  0x80FFFFFFu
#define COL_GOLD   0x8030C8FFu
#define COL_KEY    0x8000D8FFu
#define COL_GREY   0x80A8A8A8u
#define COL_DIM    0x80707070u
#define COL_ON     0x8060FF70u
#define COL_OFF    0x806868FFu
#define COL_VALUE  0x80FFE070u
#define COL_STATUS 0x80A0F0FFu

static void* g_font;

static float TextWidth(const char* s)
{
    float w = ((FontGetWidth_t)ADDR_FONT_GET_WIDTH)(g_font, 0, s);
    return (w > 0.0f && w < 4000.0f) ? w : (float)strlen(s) * 9.0f;
}

static void Text(float x, float y, DWORD color, const char* s)
{
    *(DWORD*)ADDR_FONT_COLOR = color;
    ((FontSetCursor_t)ADDR_FONT_SET_CURSOR)(x, y);
    ((FontPrint_t)ADDR_FONT_PRINT)(g_font, 0, s, 0);
}

// The font's backdrop draws a translucent black box over the rectangle stored in the box globals;
// layering it a few times gives a dark, readable panel.
static void Panel(float x0, float y0, float x1, float y1, int layers)
{
    float* bx0 = (float*)ADDR_BOX_MIN_X; float* by0 = (float*)ADDR_BOX_MIN_Y;
    float* bx1 = (float*)ADDR_BOX_MAX_X; float* by1 = (float*)ADDR_BOX_MAX_Y;
    float sx0 = *bx0, sy0 = *by0, sx1 = *bx1, sy1 = *by1;
    *bx0 = x0; *by0 = y0; *bx1 = x1; *by1 = y1;
    for (int i = 0; i < layers; i++) {
        ((FontSetCursor_t)ADDR_FONT_SET_CURSOR)(x0, y0);
        ((FontPrint_t)ADDR_FONT_PRINT)(g_font, 0, " ", 1);
    }
    *bx0 = sx0; *by0 = sy0; *bx1 = sx1; *by1 = sy1;
}

typedef struct {
    char key[8];
    char label[48];
    char value[64];
    DWORD color;
} MenuRow;

static void DrawMenu(void)
{
    g_font = *(void**)ADDR_MAIN_FONT;
    if (!g_font) return;
    float h = ((FontGetHeight_t)ADDR_FONT_GET_HEIGHT)(g_font, 0);
    if (h < 8.0f || h > 64.0f) h = 18.0f;
    float lh = h * 1.25f, pad = h * 0.6f;
    float x = 24.0f, y = 48.0f;
    DWORD oldColor = *(DWORD*)ADDR_FONT_COLOR;

    int boltLoading = g_bolts[g_bolt].object != g_boltApplied;
    MenuRow rows[M_COUNT];
    memset(rows, 0, sizeof rows);
    for (int i = 0; i < M_COUNT; i++) snprintf(rows[i].key, sizeof rows[i].key, "[%d]", i + 1);
    snprintf(rows[M_BOLT].label, sizeof rows[0].label, "Hammer bolts");
    snprintf(rows[M_BOLT].value, sizeof rows[0].value, "%s%s", g_bolts[g_bolt].label, boltLoading ? "  (loading)" : "");
    rows[M_BOLT].color = COL_VALUE;
    snprintf(rows[M_POWER].label, sizeof rows[0].label, "Power (experimental)");
    snprintf(rows[M_POWER].value, sizeof rows[0].value, "%s", g_powerLevels[g_power].label);
    rows[M_POWER].color = g_power ? COL_ON : COL_VALUE;
    snprintf(rows[M_SLOWMO].label, sizeof rows[0].label, "Slow motion");
    snprintf(rows[M_SLOWMO].value, sizeof rows[0].value, "%s", g_slowMo ? "ON" : "OFF");
    rows[M_SLOWMO].color = g_slowMo ? COL_ON : COL_OFF;
    snprintf(rows[M_SLOW_SPEED].label, sizeof rows[0].label, "Slow motion speed");
    snprintf(rows[M_SLOW_SPEED].value, sizeof rows[0].value, "%d%%", g_slowSpeed);
    rows[M_SLOW_SPEED].color = COL_VALUE;
    snprintf(rows[M_GIVE_HAMMER].label, sizeof rows[0].label, "Give Thor's Hammer now");
    rows[M_GIVE_HAMMER].color = COL_VALUE;
    snprintf(rows[M_ENEMY].label, sizeof rows[0].label, "Debug: enemy type");
    snprintf(rows[M_ENEMY].value, sizeof rows[0].value, "%s", g_enemies[g_enemy].label);
    rows[M_ENEMY].color = COL_VALUE;
    snprintf(rows[M_SPAWN].label, sizeof rows[0].label, "Debug: spawn enemy in front of Lara");
    snprintf(rows[M_PROBE].label, sizeof rows[0].label, "Debug: fire-rate probe");
    snprintf(rows[M_PROBE].value, sizeof rows[0].value, "%s", g_probeCount >= 0 ? "RUNNING" : "");
    rows[M_PROBE].color = COL_ON;

    char title[] = "THOR'S HAMMER MOD";
    char ver[] = "v" MOD_VERSION;
    char info1[] = "Hammer: always in inventory, usable in every level";
    char info2[96], slowName[16];
    if (g_slowKey >= VK_F1 && g_slowKey <= VK_F24) snprintf(slowName, sizeof slowName, "F%d", g_slowKey - VK_F1 + 1);
    else snprintf(slowName, sizeof slowName, "key %d", g_slowKey);
    snprintf(info2, sizeof info2, "F7 close   1-%d select   %s slow motion", M_COUNT, slowName);
    int showStatus = g_status[0] && GetTickCount() - g_statusTime < 6000;

    float keyW = TextWidth("[8]") + h * 0.6f, labelW = 0.0f, valueW = 0.0f;
    for (int i = 0; i < M_COUNT; i++) {
        float lw = TextWidth(rows[i].label), vw = rows[i].value[0] ? TextWidth(rows[i].value) : 0.0f;
        if (lw > labelW) labelW = lw;
        if (vw > valueW) valueW = vw;
    }
    labelW += h * 1.5f;
    float width = keyW + labelW + valueW;
    float extra[4] = { TextWidth(title) + TextWidth(ver) + h * 2.0f, TextWidth(info1), TextWidth(info2), showStatus ? TextWidth(g_status) : 0.0f };
    for (int i = 0; i < 4; i++) if (extra[i] > width) width = extra[i];

    char sep[128];
    int n = 0;
    while (n < (int)sizeof sep - 2) { sep[n++] = '-'; sep[n] = 0; if (TextWidth(sep) >= width) break; }

    int lines = 1 + 1 + M_COUNT + 1 + 2 + (showStatus ? 1 : 0);
    float height = lines * lh + lh * 0.5f;
    Panel(x - pad, y - pad, x + width + pad, y + height + pad * 0.5f, 3);

    Text(x, y, COL_GOLD, title);
    Text(x + width - TextWidth(ver), y, COL_DIM, ver);
    y += lh;
    Text(x, y, COL_DIM, sep);
    y += lh;
    for (int i = 0; i < M_COUNT; i++) {
        Text(x, y, COL_KEY, rows[i].key);
        Text(x + keyW, y, COL_WHITE, rows[i].label);
        if (rows[i].value[0]) Text(x + keyW + labelW, y, rows[i].color, rows[i].value);
        y += lh;
    }
    Text(x, y, COL_DIM, sep);
    y += lh;
    Text(x, y, COL_GREY, info1);
    y += lh;
    Text(x, y, COL_GREY, info2);
    y += lh;
    if (showStatus) {
        y += lh * 0.25f;
        Text(x, y, COL_STATUS, g_status);
    }
    *(DWORD*)ADDR_FONT_COLOR = oldColor;
}

// v0.4 could give Natla's Fireball; it has no weapon model for Lara and crashes when selected.
static void RemoveBannedWeapon(char* player)
{
    void* inv = *(void**)(player + 0x500);
    if (!inv) return;
    int slot = FindWeaponSlot(inv, BANNED_WEAPON);
    if (slot < 0 || (signed char)player[0x50D] == slot) return;
    ((RemoveWeapon_t)ADDR_REMOVE_WEAPON)(inv, 0, slot);
    Status("Removed Natla's Fireball weapon from slot %d (not usable by Lara)", slot);
}

static void __cdecl Hook_GameLoop(void* gameTracker)
{
    static unsigned int frame;
    ((GameLoop_t)ADDR_GAMELOOP)(gameTracker);
    char* player = *(char**)ADDR_PLAYER_PTR; // cleared by the game when Lara is unloaded
    HandleInput();
    UpdateProbe();
    ApplySlowMo(player != NULL);
    if (player) {
        ++frame;
        if (frame % 10 == 0) ApplyBolt();
        if (frame % 30 == 0) RemoveBannedWeapon(player);
    }
    if (g_menuOpen) DrawMenu();
}

// --- setup ------------------------------------------------------------------------------------
static DWORD WINAPI PatchThread(LPVOID unused)
{
    (void)unused;
    // tru.exe is SteamStub-encrypted on disk; wait until the code is decrypted in memory.
    for (int i = 0; i < 12000; i++) {
        if (Matches(ADDR_INIT_FROM_LISTS, kInitPrologue, sizeof kInitPrologue)) break;
        Sleep(5);
    }
    if (!Matches(ADDR_INIT_FROM_LISTS, kInitPrologue, sizeof kInitPrologue) ||
        !Matches(ADDR_CALLSITE_1, kCall1, sizeof kCall1) ||
        !Matches(ADDR_CALLSITE_2, kCall2, sizeof kCall2)) {
        Log("ERROR: unsupported tru.exe version (code bytes differ). Nothing patched.");
        return 0;
    }

    PatchCall(ADDR_CALLSITE_1, (void*)Hook_InitFromLists);
    PatchCall(ADDR_CALLSITE_2, (void*)Hook_InitFromLists);
    Log("Hooked inventory init (level start)");

    if (Matches(ADDR_CALLSITE_RESTORE, kCallRestore, sizeof kCallRestore)) {
        PatchCall(ADDR_CALLSITE_RESTORE, (void*)Hook_RestoreInventory);
        Log("Hooked save inventory restore");
    } else {
        Log("WARNING: save restore call bytes differ, not hooked");
    }

    if (Matches(ADDR_HAMMER_LEVEL_JMP, kHammerJe, sizeof kHammerJe)) {
        WriteMem(ADDR_HAMMER_LEVEL_JMP, kHammerNop, sizeof kHammerNop);
        Log("Removed per-level hammer restriction");
    } else {
        Log("WARNING: hammer restriction bytes differ");
    }

    if (Matches(ADDR_CALLSITE_GAMELOOP, kCallGameLoop, sizeof kCallGameLoop)) {
        PatchCall(ADDR_CALLSITE_GAMELOOP, (void*)Hook_GameLoop);
        Log("Hooked game loop (F7 menu)");
    } else {
        Log("WARNING: game loop call bytes differ, menu disabled");
    }
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinst);
        char path[MAX_PATH];
        GetModuleFileNameA(hinst, path, MAX_PATH);
        char* dot = strrchr(path, '.');
        if (dot) *dot = 0;
        snprintf(g_iniPath, sizeof g_iniPath, "%s.ini", path);
        snprintf(g_logPath, sizeof g_logPath, "%s.log", path);
        g_log       = GetPrivateProfileIntA("ThorHammer", "Log", 1, g_iniPath);
        g_menuKey   = GetPrivateProfileIntA("ThorHammer", "MenuKey", VK_F7, g_iniPath);
        g_slowKey   = GetPrivateProfileIntA("ThorHammer", "SlowMoKey", VK_F6, g_iniPath);
        g_slowSpeed = GetPrivateProfileIntA("ThorHammer", "SlowMoSpeed", 35, g_iniPath);
        g_bolt      = GetPrivateProfileIntA("ThorHammer", "BoltType", 0, g_iniPath);
        g_power     = GetPrivateProfileIntA("ThorHammer", "Power", 0, g_iniPath);
        g_enemy     = GetPrivateProfileIntA("ThorHammer", "SpawnEnemy", 0, g_iniPath);
        if (g_bolt < 0 || g_bolt >= NUM_BOLTS) g_bolt = 0;
        if (g_enemy < 0 || g_enemy >= NUM_ENEMIES) g_enemy = 0;
        if (g_power < 0 || g_power >= NUM_POWER) g_power = 0;
        if (g_slowSpeed < 5 || g_slowSpeed > 100) g_slowSpeed = 35;
        DeleteFileA(g_logPath);
        Log("ThorHammerEverywhere v" MOD_VERSION " loaded (bolts=%s, power=%s, slowMoSpeed=%d%%)",
            g_bolts[g_bolt].label, g_powerLevels[g_power].label, g_slowSpeed);
        HANDLE h = CreateThread(NULL, 0, PatchThread, NULL, 0, NULL);
        if (h) CloseHandle(h);
    }
    return TRUE;
}
