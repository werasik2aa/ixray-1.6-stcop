////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_obstacle.h
//	Created 	: 02.04.2007
//  Modified 	: 06.04.2007
//	Author		: Dmitriy Iassenev
//	Description : ai obstacle class inline functions
////////////////////////////////////////////////////////////////////////////

#ifndef AI_OBSTACLE_H
#define AI_OBSTACLE_H

#include "moving_objects.h"
#include "magic_box3.h"

class CGameObject;

class ai_obstacle {
public:
    typedef moving_objects::AREA AREA;

private:
    enum {
        PLANE_COUNT = 6,
    };

private:
    typedef Fplane CPlanesArray[PLANE_COUNT];

private:
    struct CPlanes {
        CPlanesArray m_planes;
    };

private:
    CGameObject *m_object;
    bool m_actual;
    AREA m_area;
    AREA m_danger_area;
    u32 m_crc;
    CPlanes m_box;
    MagicBox3 m_min_box;

private:
    IC bool inside(const Fvector &position, const float &radius) const;
    IC bool inside(const Fvector &position, const float &radius, const float &increment, const u32 step_count) const;
            void prepare_inside(Fvector &start, Fvector &dest);
            void correct_position(Fvector &position);
            void compute_impl();
            void compute();
            void compute_matrix(Fmatrix &result, const Fvector &additional);

public:
    IC ai_obstacle(CGameObject *object);
    IC const AREA &area();
    IC const AREA &danger_area();
            void on_move();
    IC bool inside(const u32 &vertex_id) const;
    IC const u32 &crc();
            float distance_to(const Fvector &position) const;
    IC const MagicBox3 min_box();
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_obstacle.h
//	Created 	: 02.04.2007
//  Modified 	: 06.04.2007
//	Author		: Dmitriy Iassenev
//	Description : ai obstacle class inline functions
////////////////////////////////////////////////////////////////////////////

#ifndef AI_OBSTACLE_INLINE_H
#define AI_OBSTACLE_INLINE_H

IC ai_obstacle::ai_obstacle(CGameObject *object)
{
    m_object = object;
    m_actual = false;

    m_min_box = MagicBox3(Fidentity,Fvector().set(.5,1.f,.5f));
    m_min_box.Center().y += 1.f;
}

IC void ai_obstacle::compute()
{
    if (m_actual)
        return;

    m_actual = true;
    compute_impl();
}

IC const ai_obstacle::AREA &ai_obstacle::area()
{
    compute();
    return (m_area);
}

IC const ai_obstacle::AREA &ai_obstacle::danger_area()
{
//	compute_danger			();
    return (m_danger_area);
}

IC const u32 &ai_obstacle::crc()
{
    compute();
    return (m_crc);
}

IC const MagicBox3 ai_obstacle::min_box()
{
//	compute					();
    return (m_min_box);
}

#endif // AI_OBSTACLE_INLINE_H

#endif // AI_OBSTACLE_H