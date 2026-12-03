#include <mod/amlmod.h>
#include <mod/logger.h>
#include <stdio.h>

MYMOD(net.kamu.widescreen, WideFix, 1.0, KamuDev)

#define LOGFILE "/storage/emulated/0/Android/data/com.sampmobilerp.game/files/WideFix_log.txt"

static void FileLog(const char* msg)
{
    FILE* f = fopen(LOGFILE, "a");
    if (f)
    {
        fprintf(f, "%s\n", msg);
        fclose(f);
    }
}

// Jalan saat file .so ini berhasil dibuka oleh game (sebelum OnModLoad)
__attribute__((constructor)) static void OnSoOpened()
{
    FileLog("1. libWideFix.so berhasil dibuka");
}

void* hGTASA = nullptr;
float* pAspectRatio = nullptr;

DECL_HOOK(void, CalculateAspectRatio)
{
    CalculateAspectRatio();
    if (pAspectRatio)
    {
        *pAspectRatio = 16.0f / 9.0f;
    }
}

extern "C" void OnModLoad()
{
    FileLog("2. OnModLoad dipanggil");

    hGTASA = aml->GetLibHandle("libGTASA.so");
    if (!hGTASA)
    {
        FileLog("ERROR: libGTASA.so tidak ditemukan");
        return;
    }
    FileLog("3. libGTASA.so ditemukan");

    pAspectRatio = (float*)aml->GetSym(hGTASA, "_ZN5CDraw15ms_fAspectRatioE");
    if (!pAspectRatio)
    {
        FileLog("ERROR: simbol ms_fAspectRatio tidak ditemukan");
        return;
    }
    FileLog("4. simbol ms_fAspectRatio ditemukan");

    HOOKSYM(CalculateAspectRatio, hGTASA, "_ZN5CDraw20CalculateAspectRatioEv");
    FileLog("5. hook terpasang");

    *pAspectRatio = 16.0f / 9.0f;
    FileLog("6. aspect ratio diset 16:9 - SELESAI");
}
