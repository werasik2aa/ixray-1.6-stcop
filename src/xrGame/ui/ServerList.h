#pragma once
#include "../../xrUI/Widgets/UIWindow.h"
#include "mixed_delegate.h"

class CUIXml;

enum enum_connect_error
{
    ece_unique_nick_not_registred = 0x01,
    ece_unique_nick_expired
};

using connect_error_cb = mixed_delegate<void (enum_connect_error, const char*)>;

class SServerFilters final
{
public:
    bool empty;
    bool full;
    bool with_pass;
    bool without_pass;
    bool without_ff;
    bool listen_servers;
};

class CServerList final : public CUIWindow
{
public:
    void InitFromXml(CUIXml& xml, const char* path);
    void SetConnectionErrCb(connect_error_cb) {}
    void ConnectToSelected() {}
    void SetFilters(SServerFilters&) {}
    void SetPlayerName(const char*) {}
    void SetSortFunc(const char*, bool) {}
    void NetRadioChanged(bool) {}
    void RefreshList(bool) {}
    void RefreshQuick() {}
    void ShowServerInfo() {}
};
