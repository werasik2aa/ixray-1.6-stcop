#pragma once
#include "NET_Client.h"

class XRNETSERVER_API IPureClientSteam : public IPureClient
{
    using inherited = IPureClient;
public:
    explicit IPureClientSteam(CTimer* timer);
    ~IPureClientSteam() override;

protected:
    bool CreateConnection(ClientConnectionOptions& options) override;
    void DestroyConnection() override;
    void ProcessCallbacks() override;
};
