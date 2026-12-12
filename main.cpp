#include <mod/amlmod.h>
#include <mod/logger.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

MYMOD(net.kamu.widescreen, WideFix, 3.5, KamuDev)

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
static int   cfgBlackBars = 1;   // 1 = bar hitam, 0 = mati
static int   cfgRadarInArea = 0;     // 1 = radar digeser masuk ke area 16:9
static int   cfgRadarOffsetX = 0;    // tambahan geser radar (piksel, + = kanan)
static int   cfgRadarOffsetY = 0;    // tambahan geser radar (piksel, + = bawah)
static int   cfgTopRightShiftX = 0;  // geser info kanan atas ke kiri (piksel), 0 = mati
static float cfgRegionX = 0.80f;     // wilayah "kanan atas": x lebih besar dari ini (x lebar layar)
static float cfgRegionY = 0.20f;     // dan y lebih kecil dari ini (x tinggi layar)
static int   cfgBarOverlap = 2;      // bar hitam menutup sekian piksel ke dalam area (menghilangkan garis tipis di tepi)
static int   cfgFixWeapons = 1;      // 1 = senjata yang dipegang ikut digambar di area 16:9
static int   cfgFixEffects = 1;      // 1 = efek (cahaya lampu/corona) ikut digambar di area 16:9
static int   cfgFixViewport = 0;     // 1 = paksa viewport tetap di area 16:9 selama adegan 3D (perbaiki lampu/objek yang meleset)
static int   cfgOnlyFromSamp = 1;    // 1 = hanya geser gambar/teks yang digambar oleh libsamp (textdraw server)

// Zona geser: posisi dalam pecahan layar (0..1) + geseran piksel
struct Zone { float x1, y1, x2, y2; int dx, dy; };
static Zone gZones[8];
static int  gZoneCount = 0;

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
            fprintf(f, "; 1 = bar hitam di sisi layar, 0 = tanpa bar hitam (bar mengikuti warna langit)\n");
            fprintf(f, "BlackBars=1\n");
            fprintf(f, "; Radar: 1 = geser radar masuk ke area 16:9 (OffsetX/Y = tambahan geser, piksel)\n");
            fprintf(f, "RadarInArea=0\n");
            fprintf(f, "RadarOffsetX=0\n");
            fprintf(f, "RadarOffsetY=0\n");
            fprintf(f, "; Info kanan atas (jam, uang, logo): geser ke kiri sekian piksel, 0 = mati\n");
            fprintf(f, "TopRightShiftX=0\n");
            fprintf(f, "RegionX=0.80\n");
            fprintf(f, "RegionY=0.20\n");
            fprintf(f, "; 1 = hanya geser textdraw dari server, 0 = geser semua yang ada di zona\n");
            fprintf(f, "OnlyFromSamp=1\n");
            fprintf(f, "; 1 = perbaiki lampu/objek yang meleset (percobaan)\n");
            fprintf(f, "FixViewport=0\n");
            fprintf(f, "; 1 = cahaya lampu dan efek ikut di area 16:9 (0 = mati)\n");
            fprintf(f, "FixEffects=1\n");
            fprintf(f, "; 1 = senjata yang dipegang ikut di area 16:9 (0 = mati)\n");
            fprintf(f, "FixWeapons=1\n");
            fprintf(f, "; Zona: Zone1=kiri,atas,kanan,bawah,geserX,geserY (posisi 0..1, geser dalam piksel)\n");
            fprintf(f, ";Zone1=0.80,0.00,1.00,0.20,-190,0\n");
            fprintf(f, ";Zone2=0.78,0.86,1.00,0.97,-160,0\n");
            fprintf(f, ";Zone3=0.00,0.95,0.30,1.00,140,0\n");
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
        else if (!strcmp(line, "RadarInArea")) cfgRadarInArea = atoi(val);
        else if (!strcmp(line, "RadarOffsetX")) cfgRadarOffsetX = atoi(val);
        else if (!strcmp(line, "RadarOffsetY")) cfgRadarOffsetY = atoi(val);
        else if (!strcmp(line, "TopRightShiftX")) cfgTopRightShiftX = atoi(val);
        else if (!strcmp(line, "RegionX")) cfgRegionX = (float)atof(val);
        else if (!strcmp(line, "RegionY")) cfgRegionY = (float)atof(val);
        else if (!strcmp(line, "OnlyFromSamp")) cfgOnlyFromSamp = atoi(val);
        else if (!strcmp(line, "FixViewport")) cfgFixViewport = atoi(val);
        else if (!strcmp(line, "FixEffects")) cfgFixEffects = atoi(val);
        else if (!strcmp(line, "FixWeapons")) cfgFixWeapons = atoi(val);
        else if (!strcmp(line, "BarOverlap")) cfgBarOverlap = atoi(val);
        else if (!strncmp(line, "Zone", 4) && gZoneCount < 8)
        {
            Zone z;
            if (sscanf(val, "%f,%f,%f,%f,%d,%d", &z.x1, &z.y1, &z.x2, &z.y2, &z.dx, &z.dy) == 6)
                gZones[gZoneCount++] = z;
        }
    }
    fclose(f);

    // Kompatibel dengan setelan lama TopRightShiftX
    if (cfgTopRightShiftX > 0 && gZoneCount == 0)
    {
        Zone z = { cfgRegionX, 0.0f, 1.0f, cfgRegionY, -cfgTopRightShiftX, 0 };
        gZones[gZoneCount++] = z;
    }
}

// ---------- Fungsi game ----------
struct CRect { float x1, y1, x2, y2; };   // kiri, atas, kanan, bawah (piksel)
struct CRGBA { unsigned char r, g, b, a; };

typedef void (*fn_iiii)(int, int, int, int);
typedef int  (*fn_int)();
typedef void (*fn_rect)(const CRect&, const CRGBA&);
typedef void (*fn_void)();

static void* hGTASA = nullptr;
static float* pAspectRatio = nullptr;
static bool gInRender = false;      // true selama adegan 3D sedang digambar
static bool gInEffects = false;     // true selama RenderEffects berjalan
static int  gVpFixLog = 0;
static fn_int OS_ScreenGetWidth, OS_ScreenGetHeight;
static fn_rect DrawRect;
static fn_void RenderVertexBuffer;
static bool gDrawingBars = false;   // supaya kotak bar hitam kita tidak ikut digeser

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

// Selama adegan 3D, game kadang mengembalikan viewport ke layar penuh (misalnya setelah
// menggambar bayangan/pantulan). Itu membuat sebagian objek, lampu, dan efek jatuh di
// posisi yang salah. Di sini viewport layar penuh dialihkan kembali ke area 16:9.
DECL_HOOK(void, emu_glViewport, int x, int y, int w, int h)
{
    if (gInRender && x == 0 && y == 0 && w == gW && h == gH)
    {
        if (gVpFixLog < 8)
        {
            FileLog("Perbaikan viewport: panggilan layar-penuh di dalam RenderScene dialihkan");
            gVpFixLog++;
        }
        emu_glViewport(gRX, gRY, gRW, gRH);
        return;
    }
    emu_glViewport(x, y, w, h);
}

DECL_HOOK(void, CalculateAspectRatio)
{
    CalculateAspectRatio();
    if (cfgEnabled && pAspectRatio) *pAspectRatio = cfgAspect;
}

// Cahaya lampu (corona), percikan hujan, dan efek lain digambar di RenderEffects, SETELAH
// RenderScene. Tanpa ini efek itu digambar dengan viewport layar penuh, sehingga posisinya
// melebar sekitar 1,2x dari tengah layar dan meleset dari lampunya.
DECL_HOOK(void, RenderEffects)
{
    if (!gActive || !cfgFixEffects)
    {
        RenderEffects();
        return;
    }
    emu_glViewport(gRX, gRY, gRW, gRH);
    gInEffects = true;
    RenderEffects();
    gInEffects = false;
    emu_glViewport(0, 0, gW, gH);
}

// Senjata yang dipegang pemain digambar di fungsi ini. Kalau dipanggil di luar adegan 3D
// dan di luar RenderEffects, viewport-nya layar penuh dan senjata meleset dari tangan.
DECL_HOOK(void, RenderWeaponPedsForPC)
{
    static int logCount = 0;
    if (logCount < 4)
    {
        char buf[140];
        snprintf(buf, sizeof(buf), "RenderWeaponPedsForPC #%d aktif=%d dalamRenderScene=%d dalamEffects=%d",
                 logCount, (int)gActive, (int)gInRender, (int)gInEffects);
        FileLog(buf);
        logCount++;
    }
    if (!gActive || !cfgFixWeapons || gInRender || gInEffects)
    {
        RenderWeaponPedsForPC();
        return;
    }
    emu_glViewport(gRX, gRY, gRW, gRH);
    RenderWeaponPedsForPC();
    emu_glViewport(0, 0, gW, gH);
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
    gInRender = true;
    RenderScene(flag);
    gInRender = false;
    emu_glViewport(0, 0, gW, gH);
}

// ---------- Radar: geser seluruh gambar radar lewat viewport ----------
DECL_HOOK(void, CHud_DrawRadar)
{
    if (!gActive || !cfgRadarInArea)
    {
        CHud_DrawRadar();
        return;
    }
    int dx = gRX + cfgRadarOffsetX;
    int dy = -cfgRadarOffsetY;   // viewport GL: y naik = gambar naik
    emu_glViewport(dx, dy, gW, gH);
    CHud_DrawRadar();
    if (RenderVertexBuffer) RenderVertexBuffer();   // pastikan sprite radar tergambar sebelum viewport dikembalikan
    emu_glViewport(0, 0, gW, gH);
}

// ---------- Textdraw / info di zona: geser teks dan gambar ----------
static bool gShifting = false;
static uintptr_t gSampBase = 0, gGtaBase = 0;
static int gHitLog = 0;

static bool FromSamp(void* caller)
{
    if (!gSampBase) gSampBase = aml->GetLib("libsamp.so");
    if (!gSampBase) return false;
    uintptr_t a = (uintptr_t)caller;
    return a >= gSampBase && a < gSampBase + 0x400000;
}

// Cari zona yang cocok untuk titik (x,y). Mengembalikan true kalau harus digeser.
static bool FindShift(float x, float y, void* caller, const char* kind, int* odx, int* ody)
{
    if (!gActive || gShifting || gDrawingBars || gZoneCount == 0) return false;
    for (int i = 0; i < gZoneCount; i++)
    {
        const Zone& z = gZones[i];
        if (x >= z.x1 * gW && x <= z.x2 * gW && y >= z.y1 * gH && y <= z.y2 * gH)
        {
            bool samp = FromSamp(caller);
            if (gHitLog < 25)
            {
                char buf[160];
                uintptr_t a = (uintptr_t)caller;
                const char* who = samp ? "libsamp" : "lain";
                uintptr_t off = samp ? a - gSampBase : (gGtaBase && a >= gGtaBase ? a - gGtaBase : a);
                snprintf(buf, sizeof(buf), "zona%d %s x=%.0f y=%.0f dari=%s+0x%lx %s",
                         i + 1, kind, x, y, who, (unsigned long)off,
                         (cfgOnlyFromSamp && !samp) ? "(dilewati)" : "(digeser)");
                FileLog(buf);
                gHitLog++;
            }
            if (cfgOnlyFromSamp && !samp) return false;
            *odx = z.dx; *ody = z.dy;
            return true;
        }
    }
    return false;
}

DECL_HOOK(void, CFont_PrintString, float x, float y, unsigned short* text)
{
    int dx, dy;
    if (FindShift(x, y, __builtin_return_address(0), "teks", &dx, &dy))
    {
        gShifting = true;
        CFont_PrintString(x + (float)dx, y + (float)dy, text);
        gShifting = false;
        return;
    }
    CFont_PrintString(x, y, text);
}

DECL_HOOK(void, CSprite2d_Draw, void* self, const CRect& r, const CRGBA& c)
{
    int dx, dy;
    if (FindShift((r.x1 + r.x2) * 0.5f, (r.y1 + r.y2) * 0.5f, __builtin_return_address(0), "gambar", &dx, &dy))
    {
        CRect m = { r.x1 + dx, r.y1 + dy, r.x2 + dx, r.y2 + dy };
        gShifting = true;
        CSprite2d_Draw(self, m, c);
        gShifting = false;
        return;
    }
    CSprite2d_Draw(self, r, c);
}

DECL_HOOK(void, CSprite2d_DrawRect, const CRect& r, const CRGBA& c)
{
    int dx, dy;
    if (FindShift((r.x1 + r.x2) * 0.5f, (r.y1 + r.y2) * 0.5f, __builtin_return_address(0), "kotak", &dx, &dy))
    {
        CRect m = { r.x1 + dx, r.y1 + dy, r.x2 + dx, r.y2 + dy };
        gShifting = true;
        CSprite2d_DrawRect(m, c);
        gShifting = false;
        return;
    }
    CSprite2d_DrawRect(r, c);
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

    if (gActive && DrawRect && cfgBlackBars)
    {
        // Hasil tes: game membaca CRect sebagai {kiri, atas, kanan, bawah} dalam piksel,
        // dengan atas < bawah.
        CRGBA black = { 0, 0, 0, 255 };
        float W = (float)gW, H = (float)gH;
        gDrawingBars = true;
        float ov = (float)(cfgBarOverlap < 0 ? 0 : (cfgBarOverlap > 20 ? 20 : cfgBarOverlap));
        if (gRX > 0)
        {
            CRect l = { 0.0f, 0.0f, (float)gRX + ov, H };
            DrawRect(l, black);
            CRect r = { (float)(gRX + gRW) - ov, 0.0f, W, H };
            DrawRect(r, black);
        }
        if (gRY > 0)
        {
            CRect t = { 0.0f, 0.0f, W, (float)gRY + ov };
            DrawRect(t, black);
            CRect bt = { 0.0f, (float)(gRY + gRH) - ov, W, H };
            DrawRect(bt, black);
        }
        if (RenderVertexBuffer) RenderVertexBuffer();
        gDrawingBars = false;
    }
    Render2dStuff();
}

extern "C" void OnModLoad()
{
    FileLog("== WideFix v3.5 ==");
    LoadConfig();
    FileLog(cfgEnabled ? "Config: aktif" : "Config: mati");

    hGTASA = aml->GetLibHandle("libGTASA.so");
    if (!hGTASA) { FileLog("ERROR: libGTASA.so tidak ditemukan"); return; }

    pAspectRatio       = (float*)aml->GetSym(hGTASA, "_ZN5CDraw15ms_fAspectRatioE");
    void* vpSym        = (void*)aml->GetSym(hGTASA, "_Z14emu_glViewportiiii");
    emu_glViewport     = (void (*)(int, int, int, int))vpSym;
    OS_ScreenGetWidth  = (fn_int)aml->GetSym(hGTASA, "_Z17OS_ScreenGetWidthv");
    OS_ScreenGetHeight = (fn_int)aml->GetSym(hGTASA, "_Z18OS_ScreenGetHeightv");

    if (!pAspectRatio || !vpSym || !OS_ScreenGetWidth || !OS_ScreenGetHeight)
    {
        FileLog("ERROR: ada simbol yang tidak ditemukan, mod dimatikan");
        return;
    }
    FileLog("Semua simbol ditemukan");

    HOOKSYM(CalculateAspectRatio, hGTASA, "_ZN5CDraw20CalculateAspectRatioEv");
    if (cfgFixViewport)
    {
        HOOKSYM(emu_glViewport, hGTASA, "_Z14emu_glViewportiiii");
        FileLog("FixViewport aktif");
    }
    HOOKSYM(RenderScene, hGTASA, "_Z11RenderSceneb");
    if (cfgFixEffects)
    {
        HOOKSYM(RenderEffects, hGTASA, "_Z13RenderEffectsv");
        FileLog("FixEffects aktif");
    }
    if (cfgFixWeapons)
    {
        HOOKSYM(RenderWeaponPedsForPC, hGTASA, "_ZN18CVisibilityPlugins21RenderWeaponPedsForPCEv");
        FileLog("FixWeapons aktif");
    }

    if (cfgBlackBars)
    {
        DrawRect           = (fn_rect)aml->GetSym(hGTASA, "_ZN9CSprite2d8DrawRectERK5CRectRK5CRGBA");
        RenderVertexBuffer = (fn_void)aml->GetSym(hGTASA, "_ZN9CSprite2d18RenderVertexBufferEv");
        if (DrawRect)
        {
            HOOKSYM(Render2dStuff, hGTASA, "_Z13Render2dStuffv");
            FileLog("BlackBars aktif");
        }
        else FileLog("BlackBars: simbol DrawRect tidak ditemukan");
    }
    if (cfgRadarInArea)
    {
        RenderVertexBuffer = RenderVertexBuffer ? RenderVertexBuffer :
            (fn_void)aml->GetSym(hGTASA, "_ZN9CSprite2d18RenderVertexBufferEv");
        HOOKSYM(CHud_DrawRadar, hGTASA, "_ZN4CHud9DrawRadarEv");
        FileLog("RadarInArea aktif");
    }
    gGtaBase = aml->GetLib("libGTASA.so");
    if (gZoneCount > 0)
    {
        HOOKSYM(CFont_PrintString, hGTASA, "_ZN5CFont11PrintStringEffPt");
        HOOKSYM(CSprite2d_Draw, hGTASA, "_ZN9CSprite2d4DrawERK5CRectRK5CRGBA");
        HOOKSYM(CSprite2d_DrawRect, hGTASA, "_ZN9CSprite2d8DrawRectERK5CRectRK5CRGBA");
        { char zb[60]; snprintf(zb, sizeof(zb), "Zona aktif: %d (OnlyFromSamp=%d)", gZoneCount, cfgOnlyFromSamp); FileLog(zb); }
    }
    FileLog("Hook terpasang - SELESAI");
}
