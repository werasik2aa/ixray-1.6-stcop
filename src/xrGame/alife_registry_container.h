////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_registry_container.h
//	Created 	: 01.07.2004
//  Modified 	: 01.07.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife registry container class
////////////////////////////////////////////////////////////////////////////
#pragma once
#include "alife_abstract_registry.h"

#include "InfoPortionDefs.h"
#include "PdaMsg.h"
#include "encyclopedia_article_defs.h"
#include "alife_abstract_registry.h"
#include "relation_registry_defs.h"


#include "GameTaskDefs.h"
#include "game_news.h"
#include "map_location_defs.h"

#include "actor_statistic_defs.h"

using CInfoPortionRegistry = CALifeAbstractRegistry<ALife::_OBJECT_ID, KNOWN_INFO_CONTAINER>;
using CRelationRegistry = CALifeAbstractRegistry<ALife::_OBJECT_ID, RELATION_DATA>;
using CGameNewsRegistry = CALifeAbstractRegistry<ALife::_OBJECT_ID, GAME_NEWS_VECTOR>;
using CSpecificCharacterRegistry = CALifeAbstractRegistry<shared_str, int>;
using CEncyclopediaRegistry = CALifeAbstractRegistry<ALife::_OBJECT_ID, ARTICLE_VECTOR>;

class CALifeRegistryContainer
{
public:
    CInfoPortionRegistry m_info_portions;
    CRelationRegistry m_character_relations;
    CGameNewsRegistry m_game_news;
    CSpecificCharacterRegistry m_specific_characters;
    CMapLocationRegistry m_map_locations;
    CGameTaskRegistry m_game_tasks;
    CActorStatisticRegistry m_actor_statistics;
    CEncyclopediaRegistry m_encyclopedia_registry;

    template <typename T>
    T& get();

    template <typename T>
    const T& get() const;

    void load(IReader& file_stream);
    void save(IWriter& memory_stream);
    void Serialize(ISaveObject& Object);
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_registry_container.h
//	Created 	: 01.07.2004
//  Modified 	: 01.07.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife registry container class inline functions
////////////////////////////////////////////////////////////////////////////

template <typename T>
T& CALifeRegistryContainer::get()
{
    if constexpr(std::is_same_v<T, CInfoPortionRegistry>)
        return m_info_portions;
    else if constexpr(std::is_same_v<T, CRelationRegistry>)
        return m_character_relations;
    else if constexpr(std::is_same_v<T, CGameNewsRegistry>)
        return m_game_news;
    else if constexpr(std::is_same_v<T, CSpecificCharacterRegistry>)
        return m_specific_characters;
    else if constexpr(std::is_same_v<T, CMapLocationRegistry>)
        return m_map_locations;
    else if constexpr(std::is_same_v<T, CGameTaskRegistry>)
        return m_game_tasks;
    else if constexpr(std::is_same_v<T, CActorStatisticRegistry>)
        return m_actor_statistics;
    else if constexpr(std::is_same_v<T, CEncyclopediaRegistry>)
        return m_encyclopedia_registry;
    else
    {
        VERIFY(!"no entry");
        return {};//static_assert(false, "Unsupported registry type");
    }
}

template <typename T>
const T& CALifeRegistryContainer::get() const
{
    if constexpr(std::is_same_v<T, CInfoPortionRegistry>)
        return m_info_portions;
    else if constexpr(std::is_same_v<T, CRelationRegistry>)
        return m_character_relations;
    else if constexpr(std::is_same_v<T, CGameNewsRegistry>)
        return m_game_news;
    else if constexpr(std::is_same_v<T, CSpecificCharacterRegistry>)
        return m_specific_characters;
    else if constexpr(std::is_same_v<T, CMapLocationRegistry>)
        return m_map_locations;
    else if constexpr(std::is_same_v<T, CGameTaskRegistry>)
        return m_game_tasks;
    else if constexpr(std::is_same_v<T, CActorStatisticRegistry>)
        return m_actor_statistics;
    else if constexpr(std::is_same_v<T, CEncyclopediaRegistry>)
        return m_encyclopedia_registry;
    else
    {
        VERIFY(!"no entry");
        return {};//static_assert(false, "Unsupported registry type");
    }
}
