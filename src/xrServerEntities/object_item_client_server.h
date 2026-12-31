////////////////////////////////////////////////////////////////////////////
//	Module 		: object_item_client_server.h
//	Created 	: 27.05.2004
//  Modified 	: 30.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Object item client and server class
////////////////////////////////////////////////////////////////////////////

#ifndef object_item_client_serverH
#define object_item_client_serverH

#pragma once

#include "object_factory_space.h"
#include "object_item_abstract.h"
#include "object_factory.h"

template <typename _client_type, typename _server_type>
class CObjectItemClientServer : public CObjectItemAbstract {
protected:
    typedef CObjectItemAbstract inherited;
    typedef _client_type CLIENT_TYPE;
    typedef _server_type SERVER_TYPE;

public:
    IC CObjectItemClientServer(const CLASS_ID &clsid, const char* script_clsid);
#ifndef NO_XR_GAME
    virtual ObjectFactory::CLIENT_BASE_CLASS *client_object() const override;
    virtual const std::type_info* client_type() const override { return &typeid(CLIENT_TYPE); }
#endif
    virtual ObjectFactory::SERVER_BASE_CLASS *server_object(const char* section) const override;
};

#ifndef NO_XR_GAME
    template <typename _client_type_single, typename _client_type_mp, typename _server_type_single, typename _server_type_mp>
    class CObjectItemClientServerSingleMp : public CObjectItemAbstract {
    typedef CObjectItemAbstract inherited;
    public:
        IC CObjectItemClientServerSingleMp(const CLASS_ID &clsid, const char* script_clsid);
    virtual ObjectFactory::CLIENT_BASE_CLASS *client_object() const override;
    virtual ObjectFactory::SERVER_BASE_CLASS *server_object(const char* section) const override;
    };
#endif // NO_XR_GAME

////////////////////////////////////////////////////////////////////////////
//	Module 		: object_item_client_server.h
//	Created 	: 27.05.2004
//  Modified 	: 30.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Object item client and server class inline functions
////////////////////////////////////////////////////////////////////////////


#include "Level.h"

#define TEMPLATE_SPECIALIZATION template <typename _client_type, typename _server_type>
#define CSObjectItemClientServer CObjectItemClientServer<_client_type,_server_type>

TEMPLATE_SPECIALIZATION
IC CSObjectItemClientServer::CObjectItemClientServer(const CLASS_ID &clsid, const char* script_clsid) :
    inherited(clsid,script_clsid)
{
}

#ifndef NO_XR_GAME
TEMPLATE_SPECIALIZATION
ObjectFactory::CLIENT_BASE_CLASS *CSObjectItemClientServer::client_object() const
{
    return ((new CLIENT_TYPE())->_construct());
}
#endif

TEMPLATE_SPECIALIZATION
ObjectFactory::SERVER_BASE_CLASS *CSObjectItemClientServer::server_object(const char* section) const
{
    ObjectFactory::SERVER_BASE_CLASS * o = (new SERVER_TYPE(section))->init();
    R_ASSERT(o);
    return (o);
}

#undef TEMPLATE_SPECIALIZATION
#undef CSObjectItemClientServer

#ifndef NO_XR_GAME
#	define TEMPLATE_SPECIALIZATION template <typename _client_type_single, typename _client_type_mp, typename _server_type_single, typename _server_type_mp>
#	define CSObjectItemClientServerSingleMp CObjectItemClientServerSingleMp<_client_type_single,_client_type_mp,_server_type_single,_server_type_mp>

    TEMPLATE_SPECIALIZATION
    IC CSObjectItemClientServerSingleMp::CObjectItemClientServerSingleMp(const CLASS_ID &clsid, const char* script_clsid) :
        inherited(clsid,script_clsid)
    {
    }

    TEMPLATE_SPECIALIZATION
    ObjectFactory::CLIENT_BASE_CLASS *CSObjectItemClientServerSingleMp::client_object() const
    {
        ObjectFactory::CLIENT_BASE_CLASS *result =
            IsGameTypeSingle() ?
            new _client_type_single() :
            new _client_type_mp();

        return (result->_construct());
    }

    TEMPLATE_SPECIALIZATION
    ObjectFactory::SERVER_BASE_CLASS *CSObjectItemClientServerSingleMp::server_object(const char* section) const
    {
        ObjectFactory::SERVER_BASE_CLASS *result;
        if (IsGameTypeSingle())
            result = new _server_type_single(section);
        else
            result = new _server_type_mp(section);

        result = result->init();
        R_ASSERT(result);
        return (result);
    }

#	undef TEMPLATE_SPECIALIZATION
#	undef CSObjectItemClientServerSingleMp

#endif // NO_XR_GAME

#endif