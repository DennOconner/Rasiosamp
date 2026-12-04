#include <mod/amlmod.h>
#include <mod/logger.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

MYMOD(net.kamu.widescreen, WideFix, 2.3, KamuDev)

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
struct RwRGBA { unsigned char r, g, b, a; };

typedef void (*fn_iiii)(int, int, int, int);
typedef int  (*fn_int)();

static void* hGTASA = nullptr;
static float* pAspectRatio = nullptr;
static fn_iiii emu_glViewport;
static fn_int OS_ScreenGetWidth, OS_ScreenGetHeight;

static int  gRX = 0, gRY = 0, gRW = 0, gRH = 0, gW = 0, gH = 0;
static bool gActive = false;
static bool gInFrameStart = false;

// Hitung area 3D di tengah layar sesuai AspectRatio di ini
static bool ComputeRect()
{
    int W = OS_ScreenGetWidth();
    int H = OS_ScreenGetHeight();
    gActive = false;
    if (!cfgEnabled || W < 320 || H < 240 || W > 8000 || H > 8000) return false;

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
    gRX = rx; gRY = ry; gRW = rw; gRH = rh; gW = W; gH = H;
    gActive = true;
    if (pAspectRatio) *pAspectRatio = cfgAspect;
    return true;
}

DECL_HOOK(void, CalculateAspectRatio)
{
    CalculateAspectRatio();
    if (cfgEnabled && pAspectRatio) *pAspectRatio = cfgAspect;
}

// Saat awal frame game membersihkan layar dengan warna langit lalu menggambar
// gradasi langit. Di sini: bersihkan dengan HITAM, dan gradasi langit dibatasi
// ke area tengah lewat viewport. Hasilnya bar kiri/kanan jadi hitam.
#include <mod/amlmod.h>
#include <mod/logger.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

MYMOD(net.kamu.widescreen, WideFix, 2.4, KamuDev)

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
static int   cfgBlackBars = 0;   // percobaan: bar hitam sungguhan (0 = aman)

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
            fprintf(f, "; Percobaan: 1 = bar hitam sungguhan, 0 = aman (bar mengikuti warna langit)\n");
            fprintf(f, "BlackBars=0\n");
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
        else if (!strcmp(line, "BlackBars")) cfgBlackBars = atoi(val);
    }
    fclose(f);
}

// ---------- Fungsi game ----------
struct RwRGBA { unsigned char r, g, b, a; };

typedef void (*fn_iiii)(int, int, int, int);
typedef int  (*fn_int)();

static void* hGTASA = nullptr;
static float* pAspectRatio = nullptr;
static fn_iiii emu_glViewport;
static fn_int OS_ScreenGetWidth, OS_ScreenGetHeight;

static int  gRX = 0, gRY = 0, gRW = 0, gRH = 0, gW = 0, gH = 0;
static bool gActive = false;
static bool gInFrameStart = false;
static bool gInGame = false;   // true setelah adegan 3D pertama dirender (bukan loading)

// Hitung area 3D di tengah layar sesuai AspectRatio di ini
static bool ComputeRect()
{
    int W = OS_ScreenGetWidth();
    int H = OS_ScreenGetHeight();
    gActive = false;
    if (!cfgEnabled || W < 320 || H < 240 || W > 8000 || H > 8000) return false;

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
    gRX = rx; gRY = ry; gRW = rw; gRH = rh; gW = W; gH = H;
    gActive = true;
    if (pAspectRatio) *pAspectRatio = cfgAspect;
    return true;
}

DECL_HOOK(void, CalculateAspectRatio)
{
    CalculateAspectRatio();
    if (cfgEnabled && pAspectRatio) *pAspectRatio = cfgAspect;
}

// Saat awal frame game membersihkan layar dengan warna langit lalu menggambar
// gradasi langit. Di sini: bersihkan dengan HITAM, dan gradasi langit dibatasi
// ke area tengah lewat viewport. Hasilnya bar kiri/kanan jadi hitam.
DECL_HOOK(void*, RwCameraClear, void* cam, RwRGBA* color, int flags)
{
    if (gInFrameStart)
    {
        static RwRGBA black = { 0, 0, 0, 255 };
        return RwCameraClear(cam, &black, flags);
    }
    return RwCameraClear(cam, color, flags);
}

#define FRAME_START_HOOK(NAME)                                                         \
DECL_HOOK(void, NAME, short a, short b, short c, short d, short e, short f, short g)  \
{                                                                                      \
    static int logCount = 0;                                                           \
    bool ok = gInGame && ComputeRect();                                                \
    if (logCount < 3)                                                                  \
    {                                                                                  \
        char buf[140];                                                                 \
        snprintf(buf, sizeof(buf), #NAME " #%d ok=%d x=%d w=%d y=%d h=%d",            \
                 logCount, (int)ok, gRX, gRW, gRY, gRH);                               \
        FileLog(buf);                                                                  \
        logCount++;                                                                    \
    }                                                                                  \
    if (ok)                                                                            \
    {                                                                                  \
        gInFrameStart = true;                                                          \
        emu_glViewport(gRX, gRY, gRW, gRH);                                            \
        NAME(a, b, c, d, e, f, g);                                                     \
        emu_glViewport(0, 0, gW, gH);                                                  \
        gInFrameStart = false;                                                         \
    }                                                                                  \
    else NAME(a, b, c, d, e, f, g);                                                    \
}

FRAME_START_HOOK(DoRWStuffStartOfFrame)
FRAME_START_HOOK(DoRWStuffStartOfFrame_Horizon)

// Adegan 3D dibatasi ke area tengah; HUD dan tombol tetap di layar penuh.
DECL_HOOK(void, RenderScene, bool flag)
{
    static int logCount = 0;
    bool ok = ComputeRect();
    if (logCount < 3)
    {
        char buf[120];
        snprintf(buf, sizeof(buf), "RenderScene #%d ok=%d layar=%dx%d aspect=%.4f",
                 logCount, (int)ok, gW, gH, cfgAspect);
        FileLog(buf);
        logCount++;
    }
    if (!ok) { RenderScene(flag); return; }
    gInGame = true;

    emu_glViewport(gRX, gRY, gRW, gRH);
    RenderScene(flag);
    emu_glViewport(0, 0, gW, gH);
}

extern "C" void OnModLoad()
{
    FileLog("== WideFix v2.4 ==");
    LoadConfig();
    FileLog(cfgEnabled ? "Config: aktif" : "Config: mati");

    hGTASA = aml->GetLibHandle("libGTASA.so");
    if (!hGTASA) { FileLog("ERROR: libGTASA.so tidak ditemukan"); return; }

    pAspectRatio       = (float*)aml->GetSym(hGTASA, "_ZN5CDraw15ms_fAspectRatioE");
    emu_glViewport     = (fn_iiii)aml->GetSym(hGTASA, "_Z14emu_glViewportiiii");
    OS_ScreenGetWidth  = (fn_int)aml->GetSym(hGTASA, "_Z17OS_ScreenGetWidthv");
    OS_ScreenGetHeight = (fn_int)aml->GetSym(hGTASA, "_Z18OS_ScreenGetHeightv");

    if (!pAspectRatio || !emu_glViewport || !OS_ScreenGetWidth || !OS_ScreenGetHeight)
    {
        FileLog("ERROR: ada simbol yang tidak ditemukan, mod dimatikan");
        return;
    }
    FileLog("Semua simbol ditemukan");

    HOOKSYM(CalculateAspectRatio, hGTASA, "_ZN5CDraw20CalculateAspectRatioEv");
    HOOKSYM(RenderScene, hGTASA, "_Z11RenderSceneb");
    if (cfgBlackBars)
    {
        FileLog("BlackBars aktif (percobaan)");
        HOOKSYM(RwCameraClear, hGTASA, "_Z13RwCameraClearP8RwCameraP6RwRGBAi");
        HOOKSYM(DoRWStuffStartOfFrame, hGTASA, "_Z21DoRWStuffStartOfFramesssssss");
        HOOKSYM(DoRWStuffStartOfFrame_Horizon, hGTASA, "_Z29DoRWStuffStartOfFrame_Horizonsssssss");
    }
    FileLog("Hook terpasang - SELESAI");
}
