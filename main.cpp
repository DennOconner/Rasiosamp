#include <mod/amlmod.h>
#include <mod/logger.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>

MYMOD(net.kamu.widescreen, WideFix, 2.0, KamuDev)

#define BASEDIR  "/storage/emulated/0/Android/data/com.sampmobilerp.game/files/"
#define LOGFILE  BASEDIR "WideFix_log.txt"
#define INIFILE  BASEDIR "WideFix.ini"

// Konstanta OpenGL ES
#define GL_VIEWPORT          0x0BA2
#define GL_SCISSOR_BOX       0x0C10
#define GL_SCISSOR_TEST      0x0C11
#define GL_COLOR_CLEAR_VALUE 0x0C22
#define GL_COLOR_BUFFER_BIT  0x4000

static void FileLog(const char* msg)
{
    FILE* f = fopen(LOGFILE, "a");
    if (f) { fprintf(f, "%s\n", msg); fclose(f); }
}

// ---------- Config ----------
static int   cfgEnabled = 1;
static float cfgAspect  = 16.0f / 9.0f;

static float ParseAspect(const char* s)
{
    const char* colon = strchr(s, ':');
    if (colon)
    {
        float a = (float)atof(s), b = (float)atof(colon + 1);
        if (a > 0 && b > 0) return a / b;
        return 16.0f / 9.0f;
    }
    float v = (float)atof(s);
    return v > 0.5f ? v : 16.0f / 9.0f;
}

static void LoadConfig()
{
    FILE* f = fopen(INIFILE, "r");
    if (!f)
    {
        f = fopen(INIFILE, "w");
        if (f)
        {
            fprintf(f, "[WideFix]\n");
            fprintf(f, "; 1 = aktif, 0 = mati\n");
            fprintf(f, "Enabled=1\n");
            fprintf(f, "; Rasio area game: bisa 16:9, 4:3, 21:9, atau angka seperti 1.7778\n");
            fprintf(f, "; Sisa layar di kiri/kanan (atau atas/bawah) jadi hitam\n");
            fprintf(f, "AspectRatio=16:9\n");
            fclose(f);
        }
        return;
    }
    char line[128];
    while (fgets(line, sizeof(line), f))
    {
        if (line[0] == ';' || line[0] == '[' || line[0] == '\n') continue;
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        char* val = eq + 1;
        if (!strcmp(line, "Enabled")) cfgEnabled = atoi(val);
        else if (!strcmp(line, "AspectRatio")) cfgAspect = ParseAspect(val);
    }
    fclose(f);
}

// ---------- GL ----------
typedef void (*fn_iiii)(int, int, int, int);
typedef void (*fn_geti)(unsigned, int*);
typedef void (*fn_getf)(unsigned, float*);
typedef void (*fn_u)(unsigned);
typedef unsigned char (*fn_isen)(unsigned);
typedef void (*fn_clrc)(float, float, float, float);

static void* hGTASA = nullptr;
static float* pAspectRatio = nullptr;
static fn_iiii emu_glViewport = nullptr, emu_glScissor = nullptr;
static fn_geti glGetIntegerv_ = nullptr;
static fn_getf glGetFloatv_ = nullptr;
static fn_u glClear_ = nullptr, glEnable_ = nullptr, glDisable_ = nullptr;
static fn_isen glIsEnabled_ = nullptr;
static fn_clrc glClearColor_ = nullptr;

static void ClearBar(int x, int y, int w, int h)
{
    if (w <= 0 || h <= 0) return;
    emu_glScissor(x, y, w, h);
    glClear_(GL_COLOR_BUFFER_BIT);
}

DECL_HOOK(void, CalculateAspectRatio)
{
    CalculateAspectRatio();
    if (cfgEnabled && pAspectRatio) *pAspectRatio = cfgAspect;
}

// Hanya adegan 3D yang dipersempit. HUD dan tombol digambar belakangan
// (Render2dStuff) di layar penuh, jadi tidak tertimpa layar hitam.
DECL_HOOK(void, RenderScene, bool flag)
{
    if (!cfgEnabled || !glGetIntegerv_)
    {
        RenderScene(flag);
        return;
    }

    int vp[4], sc[4];
    float cc[4];
    glGetIntegerv_(GL_VIEWPORT, vp);
    glGetIntegerv_(GL_SCISSOR_BOX, sc);
    glGetFloatv_(GL_COLOR_CLEAR_VALUE, cc);
    bool scissorWas = glIsEnabled_(GL_SCISSOR_TEST);

    static int logCount = 0;
    if (logCount < 10)
    {
        char b[200];
        snprintf(b, sizeof(b), "RenderScene #%d flag=%d vp=%d,%d,%d,%d scissor=%d,%d,%d,%d scissorOn=%d",
                 logCount, (int)flag, vp[0], vp[1], vp[2], vp[3], sc[0], sc[1], sc[2], sc[3], (int)scissorWas);
        FileLog(b);
        logCount++;
    }

    int W = vp[2], H = vp[3];
    float screenAspect = (float)W / (float)H;
    int rx = vp[0], ry = vp[1], rw = W, rh = H;

    if (screenAspect > cfgAspect + 0.01f)       // layar lebih lebar: bar kiri/kanan
    {
        rw = (int)(H * cfgAspect);
        rx = vp[0] + (W - rw) / 2;
    }
    else if (screenAspect < cfgAspect - 0.01f)  // layar lebih sempit: bar atas/bawah
    {
        rh = (int)(W / cfgAspect);
        ry = vp[1] + (H - rh) / 2;
    }

    if (pAspectRatio) *pAspectRatio = cfgAspect;

    // 1) cat area hitam
    glEnable_(GL_SCISSOR_TEST);
    glClearColor_(0.0f, 0.0f, 0.0f, 1.0f);
    ClearBar(vp[0], vp[1], rx - vp[0], H);                       // kiri
    ClearBar(rx + rw, vp[1], (vp[0] + W) - (rx + rw), H);        // kanan
    ClearBar(vp[0], vp[1], W, ry - vp[1]);                       // bawah
    ClearBar(vp[0], ry + rh, W, (vp[1] + H) - (ry + rh));        // atas

    // 2) batasi adegan 3D ke area tengah
    emu_glScissor(rx, ry, rw, rh);
    emu_glViewport(rx, ry, rw, rh);

    RenderScene(flag);

    // 3) kembalikan ke layar penuh untuk HUD dan tombol
    emu_glViewport(vp[0], vp[1], vp[2], vp[3]);
    emu_glScissor(sc[0], sc[1], sc[2], sc[3]);
    if (!scissorWas) glDisable_(GL_SCISSOR_TEST);
    glClearColor_(cc[0], cc[1], cc[2], cc[3]);
}

extern "C" void OnModLoad()
{
    FileLog("== WideFix v2 ==");
    LoadConfig();
    FileLog(cfgEnabled ? "Config: aktif" : "Config: mati");

    hGTASA = aml->GetLibHandle("libGTASA.so");
    if (!hGTASA) { FileLog("ERROR: libGTASA.so tidak ditemukan"); return; }

    pAspectRatio = (float*)aml->GetSym(hGTASA, "_ZN5CDraw15ms_fAspectRatioE");
    emu_glViewport = (fn_iiii)aml->GetSym(hGTASA, "_Z14emu_glViewportiiii");
    emu_glScissor  = (fn_iiii)aml->GetSym(hGTASA, "_Z13emu_glScissoriiii");

    void* gl = dlopen("libGLESv2.so", RTLD_NOW);
    if (gl)
    {
        glGetIntegerv_ = (fn_geti)dlsym(gl, "glGetIntegerv");
        glGetFloatv_   = (fn_getf)dlsym(gl, "glGetFloatv");
        glClear_       = (fn_u)dlsym(gl, "glClear");
        glEnable_      = (fn_u)dlsym(gl, "glEnable");
        glDisable_     = (fn_u)dlsym(gl, "glDisable");
        glIsEnabled_   = (fn_isen)dlsym(gl, "glIsEnabled");
        glClearColor_  = (fn_clrc)dlsym(gl, "glClearColor");
    }

    if (!pAspectRatio || !emu_glViewport || !emu_glScissor || !gl ||
        !glGetIntegerv_ || !glGetFloatv_ || !glClear_ || !glEnable_ ||
        !glDisable_ || !glIsEnabled_ || !glClearColor_)
    {
        FileLog("ERROR: ada simbol/fungsi GL yang tidak ditemukan, mod dimatikan");
        return;
    }
    FileLog("Semua simbol ditemukan");

    HOOKSYM(CalculateAspectRatio, hGTASA, "_ZN5CDraw20CalculateAspectRatioEv");
    HOOKSYM(RenderScene, hGTASA, "_Z11RenderSceneb");
    FileLog("Hook terpasang - SELESAI");
}
