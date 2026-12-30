#include "../xrEngine/stdafx.h"
#include "SteamOverlay.h"
#ifdef XR_MP_BUILD
#include "../xrNetServer/NET_Steam.h"
#include "../xrEngine/XR_IOConsole.h"
#include "../xrEngine/device.h"
#endif

// Steamworks has no Android build: the overlay stays inactive there.
#ifndef IXR_ANDROID
#	include <steam/steam_api.h>
#endif

CSteamOverlay::CSteamOverlay() = default;

void CSteamOverlay::BeginPlay()
{
#ifdef IXR_ANDROID
    return;
#else
    bool HasEntryFile = std::filesystem::exists("steam_appid.txt");
    if (!HasEntryFile)
    {
        // FX: Если нет `steam_appid.txt` - не запускаем стим
        return;
    }

    Created = SteamAPI_Init();

    if (Created)
    {
        Msg("Started steamworks mode!");
        auto AppID = SteamUtils()->GetAppID();

        CurrentAppID = (ESteamAppID)AppID;
    }
#endif
}

void CSteamOverlay::StartCallbacks()
{
#ifdef XR_MP_BUILD
    if (Created && SteamManager.Initialize())
    {
        CallbacksStarted = true;
        Device.seqFrame.Add(this, REG_PRIORITY_NORMAL);
        Device.seqAppEnd.Add(this, REG_PRIORITY_NORMAL);
    }
#endif
}

#ifdef XR_MP_BUILD
void CSteamOverlay::OnFrame()
{
    SteamManager.RunCallbacks();

    if (!Console || !g_loading_events.empty())
        return;

    xr_string address;
    if (SteamManager.TakeJoinRequest(address))
    {
        xr_string command = "start client(";
        command += address;
        command += ")";
        Console->Execute(command.c_str());
    }
}

void CSteamOverlay::OnAppEnd()
{
    if (!CallbacksStarted)
        return;

    Device.seqFrame.Remove(this);
    Device.seqAppEnd.Remove(this);
    CallbacksStarted = false;
    SteamManager.Shutdown();
}
#endif

void CSteamOverlay::EndPlay()
{
#ifdef XR_MP_BUILD
    if (CallbacksStarted && DevicePtr)
        OnAppEnd();
#endif
#ifndef IXR_ANDROID
    if (Created)
    {
        SteamAPI_Shutdown();
        Created = false;
    }
#endif
}

CSteamOverlay::~CSteamOverlay()
{
    EndPlay();
}
