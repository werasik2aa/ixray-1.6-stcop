#pragma once

#ifdef XR_MP_BUILD
#include "../xrEngine/pure.h"
#endif

enum class ESteamAppID
{
    Unknown = 0,

    ShadowOfChernobyl = 4500,
    ClearSky = 20510,
    CallOfPripyat = 41700,

    ShadowOfChornobylEnhanced = 2427410,
    ClearSkyEnhanced = 2427420,
    CallOfPripyatEnhanced = 2427430,
};

class CSteamOverlay
#ifdef XR_MP_BUILD
    : public pureFrame, public pureAppEnd
#endif
{
public:
    CSteamOverlay();
    ~CSteamOverlay();

    void BeginPlay();
    void StartCallbacks();
#ifdef XR_MP_BUILD
    void OnFrame() override;
    void OnAppEnd() override;
#endif
    void EndPlay();

public:
    ESteamAppID CurrentAppID = ESteamAppID::Unknown;

private:
    bool Created = false;
#ifdef XR_MP_BUILD
    bool CallbacksStarted = false;
#endif
};