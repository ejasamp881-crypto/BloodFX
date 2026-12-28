// BloodFX - GTA San Andreas Android (AML plugin), armeabi-v7a + arm64-v8a
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#define EXPORT extern "C" __attribute__((visibility("default")))
extern "C" { void* dlopen(const char*, int); void* dlsym(void*, const char*);
             int __android_log_print(int, const char*, const char*, ...); }
#define LOG(...) __android_log_print(4, "BloodFX", __VA_ARGS__)

static const float COLOR_MULT = 1.70f;   // pengali warna darah (1.0 = default game)

struct ModInfo { char guid[48], name[48], version[24], author[48]; uint16_t v[4]; };
static ModInfo info = { "net.sugushytam.bloodfx", "BloodFX", "1.0", "SugusHytam", {1,0,0,0} };
class IAML { public:
    virtual const char* GetCurrentGame();
    virtual const char* GetConfigPath();
    virtual bool      HasMod(const char*);
    virtual bool      HasModOfVersion(const char*, const char*);
    virtual uintptr_t GetLib(const char*);
    virtual uintptr_t GetSym(void*, const char*);
    virtual bool      Hook(void* target, void* repl, void** orig);
};

// true hanya selama Fx_c::AddBlood sedang berjalan
static bool bloodActive = false;

typedef void (*BloodFn)(void*, void*, void*, int, float);
typedef void (*ParticleFn)(void*, void*, void*, float, float*, float, float, float, uint8_t);
static BloodFn oBlood;
static ParticleFn oParticleMat, oParticleVec;

static void applyBloodColor(float* prt) {   // 3 float pertama = R, G, B
    if (!bloodActive || !prt) return;
    prt[0] = prt[1] = prt[2] = COLOR_MULT;
}
static void hBlood(void* self, void* pos, void* dir, int amount, float light) {
    bool prev = bloodActive;
    bloodActive = true;
    oBlood(self, pos, dir, amount, light);
    bloodActive = prev;
}
static void hParticleMat(void* self, void* mat, void* pos, float a, float* prt, float b, float c, float d, uint8_t e) {
    applyBloodColor(prt);
    oParticleMat(self, mat, pos, a, prt, b, c, d, e);
}
static void hParticleVec(void* self, void* pos, void* vel, float a, float* prt, float b, float c, float d, uint8_t e) {
    applyBloodColor(prt);
    oParticleVec(self, pos, vel, a, prt, b, c, d, e);
}

#ifdef __aarch64__
#define PLATFORM "x64"
#else
#define PLATFORM "x32"
#endif

// Buat BloodFX.ini berisi info mod (ditulis ulang tiap game dibuka)
static void writeInfo(const char* dir) {
    char path[512];
    size_t n = strlen(dir);
    snprintf(path, sizeof(path), "%s%s%s", dir, (n && dir[n - 1] == '/') ? "" : "/", "BloodFX.ini");
    FILE* f = fopen(path, "w");
    if (!f) { LOG("cannot write %s", path); return; }
    fputs("CREDIT = @SugusHytam\n"
          "VERSION = 1.0\n"
          "PLATFORM = " PLATFORM "\n"
          "_______________________\n", f);
    fclose(f);
}

EXPORT ModInfo* __GetModInfo() { return &info; }
EXPORT const char* __INeedASpecificGame() { return "com.rockstargames.gtasa"; }

EXPORT void OnModLoad() {
    void* lib = dlopen("libAML.so", 2);
    if (!lib) return;
    void* (*getIf)(const char*) = (void* (*)(const char*))dlsym(lib, "GetInterface");
    IAML* aml = getIf ? (IAML*)getIf("AMLInterface") : 0;
    if (!aml) return;
    writeInfo(aml->GetConfigPath());
    void* game = dlopen("libGTASA.so", 2);
    if (!game) { LOG("libGTASA.so not found"); return; }

    void* blood = dlsym(game, "_ZN4Fx_c8AddBloodER7CVectorS1_if");
    void* mat = dlsym(game, "_ZN10FxSystem_c11AddParticleEP11RwMatrixTagP5RwV3dfP11FxPrtMult_cfffh");
    void* vec = dlsym(game, "_ZN10FxSystem_c11AddParticleEP5RwV3dS1_fP11FxPrtMult_cfffh");
    if (!blood || !mat || !vec) { LOG("symbol missing %d %d %d", !blood, !mat, !vec); return; }

    aml->Hook(blood, (void*)&hBlood, (void**)&oBlood);
    aml->Hook(mat, (void*)&hParticleMat, (void**)&oParticleMat);
    aml->Hook(vec, (void*)&hParticleVec, (void**)&oParticleVec);
    LOG("BloodFX loaded");
}
