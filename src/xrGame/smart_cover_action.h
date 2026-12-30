////////////////////////////////////////////////////////////////////////////
//	Module 		: smart_cover_action.h
//	Created 	: 16.08.2007
//	Author		: Alexander Dudin
//	Description : Action class for smart cover
////////////////////////////////////////////////////////////////////////////

#ifndef SMART_COVER_ACTION_H_INCLUDED
#define SMART_COVER_ACTION_H_INCLUDED

#include "smart_cover_detail.h"
#include "../xrScripts/script_space_forward.h"
#include "ai_monster_space.h"
#include "../xrCore/Containers/associative_vector.h"

namespace smart_cover{

class action final
{
private:
    class animation_predicate {

    public:
        IC bool operator() (shared_str const &lhs, shared_str const &rhs) const
        {
            return (lhs._get() < rhs._get());
        }
};

public:
    typedef xr_vector<shared_str> Animations;
    typedef associative_vector<shared_str, Animations*, animation_predicate> AnimationList;

private:
    AnimationList m_animations;

    bool m_movement;
    Fvector m_target_position;

public:
    action(const action& other) = delete;
    action& operator=(const action& other) = delete;
                            action(luabind::object const &description);
                            ~action();
    IC bool const &movement() const;
    IC Fvector const &target_position() const;
    IC Animations const &animations(shared_str const& cover_id, shared_str const &id) const;

private:
        void add_animation(const char* animation_type, luabind::object const &table);
};

} // namespace smart_cover

////////////////////////////////////////////////////////////////////////////
//	Module 		: smart_cover_action.h
//	Created 	: 03.09.2007
//	Author		: Alexander Dudin
//	Description : Inline functions for action class
////////////////////////////////////////////////////////////////////////////

#ifndef SMART_COVER_ACTION_INLINE_H_INCLUDED
#define SMART_COVER_ACTION_INLINE_H_INCLUDED

namespace smart_cover {

IC bool const &action::movement() const
{
    return (m_movement);
}

IC Fvector const &action::target_position() const
{
    return (m_target_position);
}

IC action::Animations const &action::animations(shared_str const& cover_id, shared_str const &id) const
{
    AnimationList::const_iterator found = m_animations.find(id);
    VERIFY2(found != m_animations.end(), make_string<const char*>("can't find animation %s in smart cover %s", id.c_str(), cover_id.c_str()));
    return (*found->second);
}

} // namespace smart_cover

#endif // SMART_COVER_ACTION_INLINE_H_INCLUDED

#endif // SMART_COVER_ACTION_H_INCLUDED