////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_animation_pair.h
//	Created 	: 25.02.2003
//  Modified 	: 19.11.2004
//	Author		: Dmitriy Iassenev
//	Description : Stalker animation pair
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "../Include/xrRender/Kinematics.h"
#include "ai/ai_monsters_anims.h"

class CBlend;
class CAI_Stalker;

class CStalkerAnimationPair
{
public:
    enum
    {
        all_bone_parts = u16(0xf),
    };

public:
    using ANIMATION_WEIGHTS = xr_vector<float>;
    using BLEND_ID = std::pair<const char*, const char*>;

public:
    using CALLBACK_ID = xr_delegate<void()>;
    using CALLBACKS = xr_vector<CALLBACK_ID>;

private:
    MotionID m_animation;
    CBlend *m_blend;
    bool m_actual;
    bool m_step_dependence;
    bool m_global_animation;
    MotionID m_array_animation;
    const ANIM_VECTOR *m_array;
    CALLBACKS m_callbacks;
    Fmatrix *m_target_matrix;
    CAI_Stalker* m_object;

    const char* m_object_name;
    const char* m_animation_type_name;

public:
    bool m_just_started;
    Fmatrix m_target_matrix_impl;

private:
            void select_animation(const ANIM_VECTOR &array, const ANIMATION_WEIGHTS *weights);
            void play_global_animation(IKinematicsAnimated *skeleton_animated, PlayCallback callback, const u32 &bone_part, const bool &use_animation_movement_control, const bool &local_animation, bool mix_animations);

public:
    IC CStalkerAnimationPair(CAI_Stalker* object);
            void reset();
            void synchronize(IKinematicsAnimated *skeleton_animated, const CStalkerAnimationPair &stalker_animation_pair) const;
            MotionID select(const ANIM_VECTOR &array, const ANIMATION_WEIGHTS *weights = 0);
    IC bool actual() const;
    IC bool animation(const MotionID &animation);
    IC const MotionID &animation() const;
    IC CBlend * const& blend() const;
    IC void step_dependence(bool value);
    IC bool step_dependence() const;
    IC void global_animation(bool global_animation);
    IC bool global_animation() const;
    IC void make_inactual();

public:
            void play(IKinematicsAnimated *skeleton_animated, PlayCallback callback, const bool &use_animation_movement_control, const bool &local_animation, bool continue_interrupted_animation = true, const u32 &bone_part = all_bone_parts, bool mix_animations = true);

#ifdef DEBUG
public:
    IC void set_dbg_info(const char* object_name, const char* animation_type_name);
            BLEND_ID *blend_id(IKinematicsAnimated *skeleton_animated, BLEND_ID &result) const;
#endif // DEBUG

public:
    IC const CALLBACK_ID *callback(const CALLBACK_ID &callback) const;
    IC void add_callback(const CALLBACK_ID &callback);
    IC void remove_callback(const CALLBACK_ID &callback);
            void on_animation_end();
    IC bool need_update() const;
    IC void target_matrix();
    IC void target_matrix(Fmatrix const &matrix);
            void target_matrix(Fvector const &position, Fvector const &direction);
            bool use_animation_movement_control(IKinematicsAnimated *skeleton_animated, MotionID const &motion_id) const;
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_animation_pair.h
//	Created 	: 25.02.2003
//  Modified 	: 19.11.2004
//	Author		: Dmitriy Iassenev
//	Description : Stalker animation pair inline functions
////////////////////////////////////////////////////////////////////////////


IC CStalkerAnimationPair::CStalkerAnimationPair(CAI_Stalker* object) :
    m_object(object),
    m_step_dependence(false),
    m_global_animation(false),
    m_target_matrix(0)
#ifdef DEBUG
    ,m_object_name("unassigned"),
    m_animation_type_name("unassigned")
#endif
{
    reset();
}

IC bool CStalkerAnimationPair::actual() const
{
    return (m_actual);
}

IC bool CStalkerAnimationPair::animation(const MotionID &animation)
{
    VERIFY(animation.valid());
    bool result = (m_animation == animation);
    m_actual = m_actual && result;
    m_animation = animation;
    return (result);
}

IC const MotionID &CStalkerAnimationPair::animation() const
{
    return (m_animation);
}

IC CBlend * const&CStalkerAnimationPair::blend() const
{
    return (m_blend);
}

IC void CStalkerAnimationPair::step_dependence(bool value)
{
    m_step_dependence = value;
}

IC bool CStalkerAnimationPair::step_dependence() const
{
    return (m_step_dependence);
}

#ifdef DEBUG
IC void CStalkerAnimationPair::set_dbg_info(const char* object_name, const char* animation_type_name)
{
    m_object_name = object_name;
    m_animation_type_name = animation_type_name;
}
#endif

IC void CStalkerAnimationPair::global_animation(bool global_animation)
{
    m_global_animation = global_animation;
}

IC bool CStalkerAnimationPair::global_animation() const
{
    return (m_global_animation);
}

IC void CStalkerAnimationPair::make_inactual()
{
    m_actual = false;
}

IC const CStalkerAnimationPair::CALLBACK_ID *CStalkerAnimationPair::callback(const CALLBACK_ID &callback) const
{
    CALLBACKS::const_iterator I = std::find(m_callbacks.begin(),m_callbacks.end(),callback);
    if (I != m_callbacks.end())
        return (&*I);

    return (0);
}

IC void CStalkerAnimationPair::add_callback(const CALLBACK_ID &callback)
{
    VERIFY(std::find(m_callbacks.begin(),m_callbacks.end(),callback) == m_callbacks.end());
    m_callbacks.push_back(callback);
}

IC void CStalkerAnimationPair::remove_callback(const CALLBACK_ID &callback)
{
    CALLBACKS::iterator I = std::find(m_callbacks.begin(),m_callbacks.end(),callback);
    VERIFY(I != m_callbacks.end());
    m_callbacks.erase(I);
}

IC bool CStalkerAnimationPair::need_update() const
{
    return (!m_callbacks.empty());
}

IC void CStalkerAnimationPair::target_matrix()
{
    m_target_matrix = 0;
}

IC void CStalkerAnimationPair::target_matrix(Fmatrix const &matrix)
{
    m_target_matrix_impl = matrix;
    m_target_matrix = &m_target_matrix_impl;
}
