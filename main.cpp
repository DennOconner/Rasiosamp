#include <mod/amlmod.h>
#include <mod/logger.h>

MYMOD(net.kamu.widescreen, WideFix, 1.0, KamuDev)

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
    logger->Info("WideFix: loading");

    hGTASA = aml->GetLibHandle("libGTASA.so");
    if (!hGTASA)
    {
        logger->Error("WideFix: libGTASA.so tidak ditemukan");
        return;
    }

    pAspectRatio = (float*)aml->GetSym(hGTASA, "_ZN5CDraw15ms_fAspectRatioE");
    if (!pAspectRatio)
    {
        logger->Error("WideFix: simbol ms_fAspectRatio tidak ditemukan");
        return;
    }

    HOOKSYM(CalculateAspectRatio, hGTASA, "_ZN5CDraw20CalculateAspectRatioEv");

    *pAspectRatio = 16.0f / 9.0f;
    logger->Info("WideFix: aspect ratio diset 16:9");
}
