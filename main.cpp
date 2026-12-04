#include <mod/amlmod.h>
#include <mod/logger.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

MYMOD(net.kamu.widescreen, WideFix, 2.6, KamuDev)

#define BASEDIR  "/storage/emulated/0/Android/data/com.sampmobilerp.game/files/"
#define LOGFILE  BASEDIR "WideFix_log.txt"
#define INIFILE  BASEDIR "WideFix.ini"

static void FileLog(const char* msg)
{
    FILE* f = fopen(LOGFILE, "a");
    if (f) { fprintf(f, "%s\n", msg); fclose(f); }
}

// ---------- Config ----------
static int   cfgEnabled   = 1;
static float cfgAspect    = 16.0f / 9.0f;
static int   cfgBlackBars = 0;   // percobaan: gambar bar hitam (0 = aman)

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
            fprintf(f, "; Percobaan: 1 = coba gambar bar hitam, 2 = tes kotak warna, 0 = aman (bar mengikuti warna langit)\n");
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
struct CRect { float left, bottom, right, top; };
struct CRGBA { unsigned char r, g, b, a; };

typedef void (*fn_iiii)(int, int, int, int);
typedef int  (*fn_int)();
typedef void (*fn_rect)(const CRect&, const CRGBA&);
typedef void (*fn_void)();

static void* hGTASA = nullptr;
static float* pAspectRatio = nullptr;
static fn_iiii emu_glViewport;
static fn_int OS_ScreenGetWidth, OS_ScreenGetHeight;
static fn_rect DrawRect;
static fn_void RenderVertexBuffer;

static int  gRX = 0, gRY = 0, gRW = 0, gRH = 0, gW = 0, gH = 0;
static bool gActive = false;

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

    emu_glViewport(gRX, gRY, gRW, gRH);
    RenderScene(flag);
    emu_glViewport(0, 0, gW, gH);
}

// Percobaan bar hitam: gambar kotak hitam lalu langsung "flush" buffer sprite
// supaya benar-benar tampil. Dijalankan sebelum HUD, jadi HUD tidak tertimpa.
DECL_HOOK(void, Render2dStuff)
{
    static int logCount = 0;
    if (logCount < 3)
    {
        char buf[140];
        snprintf(buf, sizeof(buf), "Render2dStuff #%d aktif=%d x=%d w=%d layar=%dx%d",
                 logCount, (int)gActive, gRX, gRW, gW, gH);
        FileLog(buf);
        logCount++;
    }

    // Diagnosa: BlackBars=2 menggambar 3 kotak berwarna untuk mengetes cara kerja DrawRect
    if (cfgBlackBars == 2 && DrawRect)
    {
        CRGBA red = { 255, 0, 0, 255 }, green = { 0, 255, 0, 255 }, yellow = { 255, 255, 0, 255 };
        CRect a = { 100.0f, 300.0f, 300.0f, 100.0f };   // piksel, bottom > top
        DrawRect(a, red);
        CRect b = { 400.0f, 400.0f, 600.0f, 600.0f };   // piksel, bottom < top (terbalik)
        DrawRect(b, green);
        float sx = 640.0f / (float)(gW > 0 ? gW : 2307), sy = 448.0f / (float)(gH > 0 ? gH : 1080);
        CRect c = { 800.0f * sx, 300.0f * sy, 1000.0f * sx, 100.0f * sy };  // satuan virtual 640x448
        DrawRect(c, yellow);
        if (RenderVertexBuffer) RenderVertexBuffer();
    }

    if (gActive && DrawRect && cfgBlackBars == 1)
    {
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
        if (RenderVertexBuffer) RenderVertexBuffer();
    }
    Render2dStuff();
}

extern "C" void OnModLoad()
{
    FileLog("== WideFix v2.6 ==");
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
        DrawRect           = (fn_rect)aml->GetSym(hGTASA, "_ZN9CSprite2d8DrawRectERK5CRectRK5CRGBA");
        RenderVertexBuffer = (fn_void)aml->GetSym(hGTASA, "_ZN9CSprite2d18RenderVertexBufferEv");
        if (DrawRect)
        {
            HOOKSYM(Render2dStuff, hGTASA, "_Z13Render2dStuffv");
            FileLog("BlackBars aktif (percobaan)");
        }
        else FileLog("BlackBars: simbol DrawRect tidak ditemukan");
    }
    FileLog("Hook terpasang - SELESAI");
}
