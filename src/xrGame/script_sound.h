////////////////////////////////////////////////////////////////////////////
//	Module 		: script_sound.h
//	Created 	: 06.02.2004
//  Modified 	: 06.02.2004
//	Author		: Dmitriy Iassenev
//	Description : XRay Script sound class
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "../xrScripts/script_export_space.h"
#include "../xrSound/ai_sounds.h"

class CScriptGameObject;

class CScriptSound {
    mutable ref_sound m_sound;
    shared_str m_caSoundToPlay;

    friend class CScriptSoundAction;
public:

                                CScriptSound(const char* caSoundName, ESoundTypes sound_type = SOUND_TYPE_NO_SOUND);
    virtual ~CScriptSound() noexcept(false);
    IC u32 Length();
    IC void Play(CScriptGameObject *object);
    IC void Play(CScriptGameObject *object, float delay);
            void Play(CScriptGameObject *object, float delay, int flags);
    IC void PlayAtPos(CScriptGameObject *object, const Fvector &position);
    IC void PlayAtPos(CScriptGameObject *object, const Fvector &position, float delay);
            void PlayAtPos(CScriptGameObject *object, const Fvector &position, float delay, int flags);
            void PlayNoFeedback(CScriptGameObject *object, u32 flags/*!< Looping */, float delay/*!< Delay */, Fvector pos, float vol);
    IC void AttachTail(const char* caSoundName);
    IC void Stop();
    IC void StopDeffered();
    IC void SetPosition(const Fvector &position);
    IC void SetPanning(double left, double right);
    IC void SetFrequency(float frequency);
    IC void SetVolume(float volume);
    IC CSound_params GetParams();
    IC void SetParams(CSound_params *sound_params);
            void SetMinDistance(const float fMinDistance);
    IC void SetMaxDistance(const float fMaxDistance);
            Fvector GetPosition() const;
    IC const float GetFrequency() const;
    IC const float GetMinDistance() const;
    IC const float GetMaxDistance() const;
    IC const float GetVolume() const;
    IC bool IsPlaying() const;

            // Sound shaders by name ("radio", "low_pass", ...)
            void AddShader(const char* shader);
            void RemoveShader(const char* shader);
            void ClearShaders();
            void SetShaderParam(const char* shader, const char* param, float value);
            // Automation: curve "linear" / "exp" / "smooth", shape "sine" / "triangle" / "square" / "saw_up" / "saw_down" / "random"
            void RampShaderParam(const char* shader, const char* param, float value, float seconds, const char* curve);
    IC void RampShaderParamLinear(const char* shader, const char* param, float value, float seconds) { RampShaderParam(shader, param, value, seconds, nullptr); }
            void SetShaderLfo(const char* shader, const char* param, float rate, float depth, const char* shape);
    IC void SetShaderLfoSine(const char* shader, const char* param, float rate, float depth) { SetShaderLfo(shader, param, rate, depth, nullptr); }
            void StopShaderAutomation(const char* shader, const char* param);
    IC void StopShaderAutomationAll(const char* shader) { StopShaderAutomation(shader, nullptr); }
    IC bool GetIgnoreBusShaders() const { return m_sound.ignores_bus_shaders(); }
    IC void SetIgnoreBusShaders(bool value) { m_sound.set_ignore_bus_shaders(value); }
    // Bus the sound is mixed into instead of its own ("" restores), kept across plays
    IC const char* GetRouteBus() const { return m_sound.route_bus(); }
    IC void SetRouteBus(const char* bus) { m_sound.set_route_bus(bus); }

    DECLARE_SCRIPT_REGISTER_FUNCTION
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: script_sound.h
//	Created 	: 06.02.2004
//  Modified 	: 06.02.2004
//	Author		: Dmitriy Iassenev
//	Description : XRay Script sound class inline functions
////////////////////////////////////////////////////////////////////////////


IC u32 CScriptSound::Length()
{
    return iFloor(m_sound.get_length_sec()*1000.0f);
}

IC void CScriptSound::Play(CScriptGameObject *object)
{
    Play(object,0.f,0);
}

IC void CScriptSound::Play(CScriptGameObject *object, float delay)
{
    Play(object,delay,0);
}

IC void CScriptSound::PlayAtPos(CScriptGameObject *object, const Fvector &position)
{
    PlayAtPos(object,position,0.f,0);
}

IC void CScriptSound::PlayAtPos(CScriptGameObject *object, const Fvector &position, float delay)
{
    PlayAtPos(object,position,delay,0);
}

IC void CScriptSound::SetMinDistance(const float fMinDistance)
{
    m_sound.set_range(fMinDistance,GetMaxDistance());
}

IC void CScriptSound::SetMaxDistance(const float fMaxDistance)
{
    m_sound.set_range(GetMinDistance(),fMaxDistance);
}

IC const float CScriptSound::GetFrequency() const
{
    return (m_sound.get_params().freq);
}

IC const float CScriptSound::GetMinDistance() const
{
    return (m_sound.get_params().min_distance);
}

IC const float CScriptSound::GetMaxDistance() const
{
    return (m_sound.get_params().max_distance);
}

IC const float CScriptSound::GetVolume() const
{
    return (m_sound.get_params().volume);
}

IC bool CScriptSound::IsPlaying() const
{
    return (m_sound.is_playing());
}

IC void CScriptSound::AttachTail(const char* caSoundName)
{
    m_sound.attach_tail(caSoundName);
}

IC void CScriptSound::Stop()
{
    m_sound.stop();
}

IC void CScriptSound::StopDeffered()
{
    m_sound.stop_deffered();
}

IC void CScriptSound::SetPosition(const Fvector &position)
{
    m_sound.set_position(position);
}

IC void CScriptSound::SetPanning(double left, double right)
{
    m_sound.set_panning(left, right);
}

IC void CScriptSound::SetFrequency(float frequency)
{
    m_sound.set_frequency(frequency);
}

IC void CScriptSound::SetVolume(float volume)
{
    m_sound.set_volume(volume);
}

IC CSound_params CScriptSound::GetParams()
{
    return (m_sound.get_params());
}

IC void CScriptSound::SetParams(CSound_params *sound_params)
{
    m_sound.set_params(sound_params);
}
