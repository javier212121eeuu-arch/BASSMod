#include <mod/amlmod.h>
#include <mod/logger.h>

#include <algorithm>
#include <fstream>
#include <stdint.h>
#include <unistd.h>
#include <ibass.h>

MYMOD(net.rusjj.basslib, BASS Sound Library, 1.2.1, RusJJ)
BEGIN_DEPLIST()
    ADD_DEPENDENCY_VER(net.rusjj.aml, 1.0.2.1)
END_DEPLIST()

std::string loadFrom;
std::string loadSSLFrom;
uintptr_t pGTASA;
extern IBASS* bass;

#ifdef AML32
    extern unsigned char bassData[240108];
    extern unsigned char bass_sslData[1345044];
#else
    extern unsigned char bassData[324744];
    extern unsigned char bass_sslData[1716392];
#endif

#include "bass_vars.h"

ON_MOD_PRELOAD()
{
    logger->SetTag("BASS Mod");
    pGTASA = aml->GetLib("libGTASA.so");

    loadFrom = aml->GetDataPath();
    loadSSLFrom = loadFrom + "/bass_ssl.so";
    loadFrom += "/bass_mod.so";

    std::ofstream fs(loadFrom.data(), std::ios::out | std::ios::binary);
    fs.write((const char*)bassData, sizeof(bassData));
    fs.close();
    void* pBASSHandle = dlopen(loadFrom.data(), RTLD_NOW);
    if(pBASSHandle == NULL)
    {
        logger->Error("Failed to load BASS library!");
        return;
    }
    std::ofstream fs_ssl(loadSSLFrom.data(), std::ios::out | std::ios::binary);
    fs_ssl.write((const char*)bass_sslData, sizeof(bass_sslData));
    fs_ssl.close();

    #include "bass_things.h"
    
    logger->Info("Trying to initialize BASS...");
    BASS_SetConfigPtr(BASS_CONFIG_NET_AGENT, "BASS/AML_Mod/1.2.0.0");
    BASS_SetConfigPtr(BASS_CONFIG_LIBSSL, loadSSLFrom.data());
    BASS_SetConfig(BASS_CONFIG_NET_PLAYLIST, 1);
    BASS_SetConfig(BASS_CONFIG_NET_TIMEOUT, 10000);

    BASS_SetConfig(BASS_CONFIG_ASYNCFILE_BUFFER, 1024 * 192);
    // Spread update work so the game thread blocks less on BASS's channel lock, but
    // keep it under the core count -- more threads than that starve the render thread.
    int nCores = (int)sysconf(_SC_NPROCESSORS_ONLN);
    if (nCores < 1) nCores = 1; // sysconf failed
    int nUpdateThreads = std::clamp(nCores / 2, 2, 4);
    BASS_SetConfig(BASS_CONFIG_UPDATETHREADS, nUpdateThreads);

    // Game and CLEO audio is overwhelmingly 44100. If the output runs at anything else,
    // BASS resamples every channel instead of the OS resampling one final mix, so ask
    // for 44100 first and fall back to whatever the device insists on.
    if (!BASS_Init(-1, 44100, BASS_DEVICE_FREQ) && !BASS_Init(-1, 44100, 0))
    {
        logger->Error("Failed to initialize BASS library! Error Code: %d", BASS_ErrorGetCode());
        return;
    }
    RegisterInterface("BASS", bass);

    // Whatever we ended up with decides how much resampling quality we can afford:
    // matched rate means almost nothing resamples, mismatched means every channel does.
    BASS_INFO info;
    uint32_t outRate = BASS_GetInfo(&info) ? info.freq : 44100;
    BASS_SetConfig(BASS_CONFIG_SRC, (outRate == 44100) ? 2 : 0);

    logger->Info("BASS initialized!");
}