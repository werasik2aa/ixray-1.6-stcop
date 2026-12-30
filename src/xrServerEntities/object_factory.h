////////////////////////////////////////////////////////////////////////////
//	Module 		: object_factory.h
//	Created 	: 27.05.2004
//  Modified 	: 27.05.2004
//	Author		: Dmitriy Iassenev
//	Description : Object factory
////////////////////////////////////////////////////////////////////////////

#ifndef object_factoryH
#define object_factoryH

#pragma once
#include "../xrEngine/IGame_ObjectFactory.h"
#include "../xrScripts/script_export_space.h"
#include "object_item_abstract.h"
#include "xrServer_Objects.h"

class CObjectFactory:
    public IGame_ObjectFactory
{
public:
#ifndef NO_XR_GAME
    using CLIENT_BASE_CLASS = ObjectFactory::CLIENT_BASE_CLASS ;
    using CLIENT_SCRIPT_BASE_CLASS = ObjectFactory::CLIENT_SCRIPT_BASE_CLASS;
#endif

    using SERVER_BASE_CLASS = ObjectFactory::SERVER_BASE_CLASS ;
    using SERVER_SCRIPT_BASE_CLASS = ObjectFactory::SERVER_SCRIPT_BASE_CLASS;

protected:
    struct CObjectItemPredicate {
        IC bool operator() (const CObjectItemAbstract *item1, const CObjectItemAbstract *item2) const;
        IC bool operator() (const CObjectItemAbstract *item, const CLASS_ID &clsid) const;
    };

    struct CObjectItemPredicateCLSID {
        CLASS_ID m_clsid;

        IC CObjectItemPredicateCLSID(const CLASS_ID &clsid);
        IC bool operator() (const CObjectItemAbstract *item) const;
    };

    struct CObjectItemPredicateScript {
        shared_str m_script_clsid_name;

        IC CObjectItemPredicateScript(const shared_str &script_clsid_name);
        IC bool operator() (const CObjectItemAbstract *item) const;
    };

public:
    typedef xr_vector<CObjectItemAbstract*> OBJECT_ITEM_STORAGE;
    typedef OBJECT_ITEM_STORAGE::iterator iterator;
    typedef OBJECT_ITEM_STORAGE::const_iterator const_iterator;

protected:
    mutable OBJECT_ITEM_STORAGE m_clsids;
    mutable bool m_actual;

protected:
            void register_classes();
    IC void add(CObjectItemAbstract *item);
    IC const OBJECT_ITEM_STORAGE &clsids() const;
    IC void actualize() const;
    template <typename _unknown_type>
    IC void add(const CLASS_ID &clsid, const char* script_clsid);

#ifndef NO_XR_GAME
    template <typename _client_type, typename _server_type>
    IC void add(const CLASS_ID &clsid, const char* script_clsid);
    IC const CObjectItemAbstract &item(const CLASS_ID &clsid) const;
#else
    IC const CObjectItemAbstract *item(const CLASS_ID &clsid, bool no_assert) const;
#endif

public:
                                        CObjectFactory();
    virtual ~CObjectFactory() override;
    virtual void init() override;
#ifndef NO_XR_GAME
    IC CLIENT_BASE_CLASS *client_object(const CLASS_ID &clsid) const;
    IC SERVER_BASE_CLASS *server_object(const CLASS_ID &clsid, const char* section) const;
#else
    IC SERVER_BASE_CLASS *server_object(const CLASS_ID &clsid, const char* section) const;
#endif

    // Read only: the Level Editor bakes the ltx schemas of the registered classes
    IC const OBJECT_ITEM_STORAGE &items() const { return clsids(); }
    IC virtual int script_clsid(const CLASS_ID &clsid) const override;
    virtual void register_script() const override;
            const CObjectItemAbstract* FindItem(const CLASS_ID& clsid) const;
            void register_script_class(const char* client_class, const char* server_class, const char* clsid, const char* script_clsid);
            void register_script_class(const char* unknown_class, const char* clsid, const char* script_clsid);
            void register_script_classes();
            void release_script_engine(const CScriptEngine* engine) const;

    virtual void init_script(const char* str) override;
    virtual void export_classes(lua_State* L) override;

        DECLARE_SCRIPT_REGISTER_FUNCTION
    };

IC const CObjectFactory &object_factory();

////////////////////////////////////////////////////////////////////////////
//	Module 		: object_factory.h
//	Created 	: 27.05.2004
//  Modified 	: 27.05.2004
//	Author		: Dmitriy Iassenev
//	Description : Object factory inline functions
////////////////////////////////////////////////////////////////////////////

#include "object_item_script.h"

IC const CObjectFactory &object_factory()
{
    if (!g_object_factory) {
        g_object_factory = new CObjectFactory();
        g_object_factory->init();
    }
    return (*(CObjectFactory*)g_object_factory);
}

IC bool CObjectFactory::CObjectItemPredicate::operator() (const CObjectItemAbstract *item1, const CObjectItemAbstract *item2) const
{
    return (item1->clsid() < item2->clsid());
}

IC bool CObjectFactory::CObjectItemPredicate::operator() (const CObjectItemAbstract *item, const CLASS_ID &clsid) const
{
    return (item->clsid() < clsid);
}

IC CObjectFactory::CObjectItemPredicateCLSID::CObjectItemPredicateCLSID(const CLASS_ID &clsid) :
    m_clsid(clsid)
{
}

IC bool CObjectFactory::CObjectItemPredicateCLSID::operator() (const CObjectItemAbstract *item) const
{
    return (m_clsid == item->clsid());
}

IC CObjectFactory::CObjectItemPredicateScript::CObjectItemPredicateScript(const shared_str &script_clsid_name) :
    m_script_clsid_name(script_clsid_name)
{
}

IC bool CObjectFactory::CObjectItemPredicateScript::operator() (const CObjectItemAbstract *item) const
{
    return (m_script_clsid_name == item->script_clsid());
}

IC const CObjectFactory::OBJECT_ITEM_STORAGE &CObjectFactory::clsids() const
{
    return (m_clsids);
}

#ifndef NO_XR_GAME
IC const CObjectItemAbstract &CObjectFactory::item(const CLASS_ID &clsid) const
{
    const CObjectItemAbstract* found = FindItem(clsid);
    if (!found)
    {
        string16 temp;
        CLSID2TEXT(clsid, temp);
        R_ASSERT3(found, "Unable to find class_id", temp);
    }
    return *found;
}
#else
IC const CObjectItemAbstract *CObjectFactory::item(const CLASS_ID &clsid, bool no_assert) const
{
    const CObjectItemAbstract* found = FindItem(clsid);
    if (!found)
    {
        string16 temp;
        CLSID2TEXT(clsid, temp);
        R_ASSERT3(found, "Unable to find class_id", temp);
    }
    return found;
}
#endif

IC void CObjectFactory::add(CObjectItemAbstract *item)
{
    const_iterator I;

    I = std::find_if(clsids().begin(),clsids().end(),CObjectItemPredicateCLSID(item->clsid()));
    if (I != clsids().end())
    {
        CObjectItemScript* existing = dynamic_cast<CObjectItemScript*>(*I);
        CObjectItemScript* incoming = dynamic_cast<CObjectItemScript*>(item);
        if (existing != nullptr && incoming != nullptr && existing->script_clsid() == item->script_clsid())
        {
            existing->AddCreators(*incoming);
            xr_delete(item);
            return;
        }
        string16 temp;
        CLSID2TEXT(item->clsid(),temp);
        VERIFY2(0, make_string<const char*>("clsid is duplicated : %s",temp));
    }

#ifndef NO_XR_GAME
    I = std::find_if(clsids().begin(),clsids().end(),CObjectItemPredicateScript(item->script_clsid()));
    VERIFY(I == clsids().end());
#endif

    m_actual = false;
    m_clsids.push_back(item);
}

IC int CObjectFactory::script_clsid(const CLASS_ID &clsid) const
{
    actualize();
    const_iterator I = std::lower_bound(clsids().begin(), clsids().end(), clsid, CObjectItemPredicate());
    if (I == clsids().end() || (*I)->clsid() != clsid)
    {
        string16 temp;
        CLSID2TEXT(clsid, temp);
        R_ASSERT3(false, "Unable to find class_id", temp);
        return -1;
    }
    return int(I - clsids().begin());
}

#ifndef NO_XR_GAME
IC CObjectFactory::CLIENT_BASE_CLASS *CObjectFactory::client_object(const CLASS_ID &clsid) const
{
    return (item(clsid).client_object());
}

IC CObjectFactory::SERVER_BASE_CLASS *CObjectFactory::server_object(const CLASS_ID &clsid, const char* section) const
{
    return (item(clsid).server_object(section));
}
#else
IC CObjectFactory::SERVER_BASE_CLASS *CObjectFactory::server_object(const CLASS_ID &clsid, const char* section) const
{
    const CObjectItemAbstract *object = item(clsid,true);
    return (object ? object->server_object(section) : 0);
}
#endif

IC void CObjectFactory::actualize() const
{
    if (m_actual)
        return;

    m_actual = true;
    std::sort(m_clsids.begin(),m_clsids.end(),CObjectItemPredicate());
}
#endif