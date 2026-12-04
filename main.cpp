#include <mod/amlmod.h>
#include <mod/logger.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

MYMOD(net.kamu.widescreen, WideFix, 2.2, KamuDev)

#define BASEDIR  "/storage/emulated/0/Android/data/com.sampmobilerp.game/files/"
#define LOGFILE  BASEDIR "WideFix_log.txt"
#define INIFILE  BASEDIR "WideFix.ini"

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
struct CRect { float left, bottom, right, top; };
struct CRGBA { unsigned char r, g, b, a; };

typedef void (*fn_iiii)(int, int, int, int);
typedef int  (*fn_int)();
typedef void (*fn_rect)(const CRect&, const CRGBA&);

static void* hGTASA = nullptr;
static float* pAspectRatio = nullptr;
static fn_iiii emu_glViewport;
static fn_rect DrawRect;
static fn_int OS_ScreenGetWidth, OS_ScreenGetHeight;

// Area 3D (dihitung ulang tiap frame)
static int gRX = 0, gRW = 0, gRY = 0, gRH = 0, gW = 0, gH = 0;
static bool gActive = false;

DECL_HOOK(void, CalculateAspectRatio)
{
    CalculateAspectRatio();
    if (cfgEnabled && pAspectRatio) *pAspectRatio = cfgAspect;
}

static void DrawBars()
{
    if (!gActive || !DrawRect) return;
    CRGBA black = { 0, 0, 0, 255 };
    float W = (float)gW, H = (float)gH;
    if (gRX > 0)
    {
        CRect l = { 0.0f, H, (float)gRX, 0.0f };
        DrawRect(l, black);
        CRect r = { (float)(gRX + gRW), H, W, 0.0f };
        DrawRect(r, black);
    }
    if (gRY > 0)
    {
        CRect t = { 0.0f, (float)gRY, W, 0.0f };
        DrawRect(t, black);
        CRect bt = { 0.0f, H, W, (float)(gRY + gRH) };
        DrawRect(bt, black);
    }
}

// Hanya adegan 3D yang dipersempit lewat viewport.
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

    gActive = false;
    if (!cfgEnabled || W < 320 || H < 240 || W > 8000 || H > 8000)
    {
        RenderScene(flag);
        return;
    }

    float screenAspect = (float)W / (float)H;
    int rx = 0, ry = 0, rw = W, rh = H;

    if (screenAspect > cfgAspect + 0.01f)
    {
        rw = (int)(H * cfgAspect);
        rx = (W - rw) / 2;
    }
    else if (screenAspect < cfgAspect - 0.01f)
    {
        rh = (int)(W / cfgAspect);
        ry = (H - rh) / 2;
    }

    if (pAspectRatio) *pAspectRatio = cfgAspect;

    gRX = rx; gRY = ry; gRW = rw; gRH = rh; gW = W; gH = H;
    gActive = true;

    emu_glViewport(rx, ry, rw, rh);
    RenderScene(flag);
    emu_glViewport(0, 0, W, H);   // HUD dan tombol kembali ke layar penuh
    DrawBars();                   // percobaan 1: gambar bar tepat setelah adegan 3D
}

// Gambar bar hitam SEBELUM HUD, jadi HUD dan tombol tetap di atasnya.
DECL_HOOK(void, Render2dStuff)
{
    static int logCount = 0;
    if (logCount < 3)
    {
        char b[160];
        snprintf(b, sizeof(b), "Render2dStuff #%d aktif=%d area3D x=%d w=%d y=%d h=%d layar=%dx%d",
                 logCount, (int)gActive, gRX, gRW, gRY, gRH, gW, gH);
        FileLog(b);
        logCount++;
    }
    DrawBars();                   // percobaan 2: gambar bar tepat sebelum HUD
    Render2dStuff();
}

extern "C" void OnModLoad()
{
    FileLog("== WideFix v2.2 ==");
    LoadConfig();
    FileLog(cfgEnabled ? "Config: aktif" : "Config: mati");

    hGTASA = aml->GetLibHandle("libGTASA.so");
    if (!hGTASA) { FileLog("ERROR: libGTASA.so tidak ditemukan"); return; }

    pAspectRatio       = (float*)aml->GetSym(hGTASA, "_ZN5CDraw15ms_fAspectRatioE");
    emu_glViewport     = (fn_iiii)aml->GetSym(hGTASA, "_Z14emu_glViewportiiii");
    DrawRect           = (fn_rect)aml->GetSym(hGTASA, "_ZN9CSprite2d8DrawRectERK5CRectRK5CRGBA");
    OS_ScreenGetWidth  = (fn_int)aml->GetSym(hGTASA, "_Z17OS_ScreenGetWidthv");
    OS_ScreenGetHeight = (fn_int)aml->GetSym(hGTASA, "_Z18OS_ScreenGetHeightv");

    if (!pAspectRatio || !emu_glViewport || !DrawRect ||
        !OS_ScreenGetWidth || !OS_ScreenGetHeight)
    {
        FileLog("ERROR: ada simbol yang tidak ditemukan, mod dimatikan");
        return;
    }
    FileLog("Semua simbol ditemukan");

    HOOKSYM(CalculateAspectRatio, hGTASA, "_ZN5CDraw20CalculateAspectRatioEv");
    HOOKSYM(RenderScene, hGTASA, "_Z11RenderSceneb");
    HOOKSYM(Render2dStuff, hGTASA, "_Z13Render2dStuffv");
    FileLog("Hook terpasang - SELESAI");
}
