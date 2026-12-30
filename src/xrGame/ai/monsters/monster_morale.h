#pragma once

class CBaseMonster;

class CMonsterMorale {

    // external parameters
    float m_hit_quant;
    float m_attack_success_quant;
    float m_team_mate_die;
    float m_v_taking_heart;
    float m_v_despondent;
    float m_v_stable;
    float m_despondent_threshold;


    CBaseMonster *m_object;

    enum EState {
        eStable,
        eTakeHeart,
        eDespondent
    };

    EState m_state;

    float m_morale;

public:
                CMonsterMorale() = default;
                ~CMonsterMorale() = default;

        void init_external(CBaseMonster *obj);
        void load(const char* section);
        void reinit();

        void on_hit();
        void on_attack_success();

        void update_schedule(u32 dt);

    IC void set_despondent();
    IC void set_take_heart();
    IC void set_normal_state();

    IC bool is_despondent();

    IC float get_morale();

private:
    IC void change(float value);
};

IC void CMonsterMorale::set_despondent()
{
    m_state = eDespondent;
}

IC void CMonsterMorale::set_take_heart()
{
    m_state = eTakeHeart;
}

IC void CMonsterMorale::set_normal_state()
{
    m_state = eStable;
}

IC void CMonsterMorale::change(float value)
{
    m_morale += value;
    clamp(m_morale,0.f,1.f);
}

IC bool CMonsterMorale::is_despondent()
{
    return ((m_state == eDespondent) || (m_morale < m_despondent_threshold));
}

IC float CMonsterMorale::get_morale()
{
    return m_morale;
}
