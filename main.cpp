#include <mod/amlmod.h>
#include <mod/logger.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

MYMOD(net.kamu.widescreen, WideFix, 2.1, KamuDev)

#define BASEDIR  "/storage/emulated/0/Android/data/com.sampmobilerp.game/files/"
#define LOGFILE  BASEDIR "WideFix_log.txt"
#define INIFILE  BASEDIR "WideFix.ini"

#define GL_SCISSOR_TEST     0x0C11
#define GL_COLOR_BUFFER_BIT 0x4000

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
            fprintf(f, "; Rasio area game: 16:9, 4:3, 21:9, atau angka seperti 1.7778\n");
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

// ---------- Fungsi game ----------
typedef void (*fn_iiii)(int, int, int, int);
typedef void (*fn_u)(unsigned);
typedef void (*fn_ffff)(float, float, float, float);
typedef int  (*fn_int)();

static void* hGTASA = nullptr;
static float* pAspectRatio = nullptr;
static fn_iiii emu_glViewport, emu_glScissor;
static fn_u emu_glClear, emu_glEnable, emu_glDisable;
static fn_ffff emu_glClearColor;
static fn_int OS_ScreenGetWidth, OS_ScreenGetHeight;

static void ClearBar(int x, int y, int w, int h)
{
    if (w <= 0 || h <= 0) return;
    emu_glScissor(x, y, w, h);
    emu_glClear(GL_COLOR_BUFFER_BIT);
}

DECL_HOOK(void, CalculateAspectRatio)
{
    CalculateAspectRatio();
    if (cfgEnabled && pAspectRatio) *pAspectRatio = cfgAspect;
}

// Hanya adegan 3D yang dipersempit. HUD dan tombol digambar belakangan
// di layar penuh, jadi tidak tertimpa layar hitam.
DECL_HOOK(void, RenderScene, bool flag)
{
    int W = OS_ScreenGetWidth();
    int H = OS_ScreenGetHeight();

    static int logCount = 0;
    if (logCount < 3)
    {
        char b[120];
        snprintf(b, sizeof(b), "RenderScene #%d layar=%dx%d aspect=%.4f", logCount, W, H, cfgAspect);
        FileLog(b);
        logCount++;
    }

    // Pengaman: ukuran tidak masuk akal -> jangan diubah
    if (!cfgEnabled || W < 320 || H < 240 || W > 8000 || H > 8000)
    {
        RenderScene(flag);
        return;
    }

    float screenAspect = (float)W / (float)H;
    int rx = 0, ry = 0, rw = W, rh = H;

    if (screenAspect > cfgAspect + 0.01f)       // bar kiri/kanan
    {
        rw = (int)(H * cfgAspect);
        rx = (W - rw) / 2;
    }
    else if (screenAspect < cfgAspect - 0.01f)  // bar atas/bawah
    {
        rh = (int)(W / cfgAspect);
        ry = (H - rh) / 2;
    }

    if (pAspectRatio) *pAspectRatio = cfgAspect;

    // 1) cat area hitam
    emu_glEnable(GL_SCISSOR_TEST);
    emu_glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    ClearBar(0, 0, rx, H);                 // kiri
    ClearBar(rx + rw, 0, W - (rx + rw), H); // kanan
    ClearBar(0, 0, W, ry);                 // bawah
    ClearBar(0, ry + rh, W, H - (ry + rh)); // atas

    // 2) batasi adegan 3D ke area tengah
    emu_glScissor(rx, ry, rw, rh);
    emu_glViewport(rx, ry, rw, rh);

    RenderScene(flag);

    // 3) kembalikan ke layar penuh untuk HUD dan tombol
    emu_glViewport(0, 0, W, H);
    emu_glScissor(0, 0, W, H);
    emu_glDisable(GL_SCISSOR_TEST);
}

extern "C" void OnModLoad()
{
    FileLog("== WideFix v2.1 ==");
    LoadConfig();
    FileLog(cfgEnabled ? "Config: aktif" : "Config: mati");

    hGTASA = aml->GetLibHandle("libGTASA.so");
    if (!hGTASA) { FileLog("ERROR: libGTASA.so tidak ditemukan"); return; }

    pAspectRatio      = (float*)aml->GetSym(hGTASA, "_ZN5CDraw15ms_fAspectRatioE");
    emu_glViewport    = (fn_iiii)aml->GetSym(hGTASA, "_Z14emu_glViewportiiii");
    emu_glScissor     = (fn_iiii)aml->GetSym(hGTASA, "_Z13emu_glScissoriiii");
    emu_glClear       = (fn_u)aml->GetSym(hGTASA, "_Z11emu_glClearj");
    emu_glEnable      = (fn_u)aml->GetSym(hGTASA, "_Z12emu_glEnablej");
    emu_glDisable     = (fn_u)aml->GetSym(hGTASA, "_Z13emu_glDisablej");
    emu_glClearColor  = (fn_ffff)aml->GetSym(hGTASA, "_Z16emu_glClearColorffff");
    OS_ScreenGetWidth  = (fn_int)aml->GetSym(hGTASA, "_Z17OS_ScreenGetWidthv");
    OS_ScreenGetHeight = (fn_int)aml->GetSym(hGTASA, "_Z18OS_ScreenGetHeightv");

    if (!pAspectRatio || !emu_glViewport || !emu_glScissor || !emu_glClear ||
        !emu_glEnable || !emu_glDisable || !emu_glClearColor ||
        !OS_ScreenGetWidth || !OS_ScreenGetHeight)
    {
        FileLog("ERROR: ada simbol yang tidak ditemukan, mod dimatikan");
        return;
    }
    FileLog("Semua simbol ditemukan");

    HOOKSYM(CalculateAspectRatio, hGTASA, "_ZN5CDraw20CalculateAspectRatioEv");
    HOOKSYM(RenderScene, hGTASA, "_Z11RenderSceneb");
    FileLog("Hook terpasang - SELESAI");
}
