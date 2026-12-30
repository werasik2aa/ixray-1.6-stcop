////////////////////////////////////////////////////////////////////////////
//	Module 		: object_item_single.h
//	Created 	: 27.05.2004
//  Modified 	: 30.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Object item client or server class
////////////////////////////////////////////////////////////////////////////

#ifndef object_item_singleH
#define object_item_singleH

#pragma once

#include "object_factory_space.h"
#include "object_item_abstract.h"

template <typename _unknown_type, bool _client_type>
class CObjectItemSingle : public CObjectItemAbstract {
protected:
    typedef CObjectItemAbstract inherited;
    typedef _unknown_type SERVER_TYPE;

public:
    IC CObjectItemSingle(const CLASS_ID &clsid, const char* script_clsid);
#ifndef NO_XR_GAME
    virtual ObjectFactory::CLIENT_BASE_CLASS *client_object() const override;
#endif
    virtual ObjectFactory::SERVER_BASE_CLASS *server_object(const char* section) const override;
};

#ifndef NO_XR_GAME
template <typename _unknown_type>
class CObjectItemSingle<_unknown_type,true> : public CObjectItemAbstract {
protected:
    typedef CObjectItemAbstract inherited;
    typedef _unknown_type CLIENT_TYPE;

public:
    IC CObjectItemSingle(const CLASS_ID &clsid, const char* script_clsid);
    virtual ObjectFactory::CLIENT_BASE_CLASS *client_object() const override;
    virtual const std::type_info* client_type() const override { return &typeid(CLIENT_TYPE); }
    virtual ObjectFactory::SERVER_BASE_CLASS *server_object(const char* section) const override;
};
#endif

////////////////////////////////////////////////////////////////////////////
//	Module 		: object_item_single.h
//	Created 	: 27.05.2004
//  Modified 	: 30.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Object item client or server class inline functions
////////////////////////////////////////////////////////////////////////////

#ifndef object_item_single_inlineH
#define object_item_single_inlineH


#define TEMPLATE_SPECIALIZATION template <typename _unknown_type, bool _client_object>
#define CSObjectItemSingle CObjectItemSingle<_unknown_type,_client_object>

TEMPLATE_SPECIALIZATION
IC CSObjectItemSingle::CObjectItemSingle(const CLASS_ID &clsid, const char* script_clsid) :
    inherited(clsid,script_clsid)
{
}

#ifndef NO_XR_GAME
TEMPLATE_SPECIALIZATION
ObjectFactory::CLIENT_BASE_CLASS *CSObjectItemSingle::client_object() const
{
    FATAL("Cannot instantiate client object, because client class is not declared!");
    return (0);
}
#endif

TEMPLATE_SPECIALIZATION
ObjectFactory::SERVER_BASE_CLASS *CSObjectItemSingle::server_object(const char* section) const
{
    return ((new SERVER_TYPE(section))->init());
}

#ifndef NO_XR_GAME
template <typename _unknown_type>
IC CObjectItemSingle<_unknown_type,true>::CObjectItemSingle(const CLASS_ID &clsid, const char* script_clsid) :
    inherited(clsid,script_clsid)
{
}

template <typename _unknown_type>
ObjectFactory::CLIENT_BASE_CLASS *CObjectItemSingle<_unknown_type,true>::client_object() const
{
    return ((new CLIENT_TYPE())->_construct());
}

template <typename _unknown_type>
ObjectFactory::SERVER_BASE_CLASS *CObjectItemSingle<_unknown_type,true>::server_object(const char* section) const
{
    FATAL("Cannot instantiate server object, because server class is not declared!");
    return (0);
}
#endif

#undef TEMPLATE_SPECIALIZATION
#undef CSObjectItemSingle
#endif

#endif