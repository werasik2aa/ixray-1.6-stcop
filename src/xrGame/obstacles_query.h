////////////////////////////////////////////////////////////////////////////
//	Module 		: obstacles_query.h
//	Created 	: 10.04.2007
//  Modified 	: 10.04.2007
//	Author		: Dmitriy Iassenev
//	Description : obstacles query
////////////////////////////////////////////////////////////////////////////

#ifndef OBSTACLES_QUERY_H
#define OBSTACLES_QUERY_H

#include "object_broker.h"
#include "../xrCore/Containers/associative_vector.h"

class CGameObject;

class obstacles_query {
public:
    typedef xr_vector<u32> AREA;
    typedef associative_vector<
                const CGameObject*,
                u32
            > OBSTACLES;

private:
    AREA m_area;
    OBSTACLES m_obstacles;
    u32 m_crc;
    bool m_actual = false;

private:
    IC void init();
            void merge(const AREA &object_area);
            void compute_area();
                            obstacles_query(const obstacles_query &);
            obstacles_query &operator= (const obstacles_query &);

public:
    IC obstacles_query();
    IC void clear();
    IC void swap(obstacles_query &object);
    IC void copy(const obstacles_query &object);
    IC void add(const CGameObject *object);
    IC bool refresh_objects();
            void set_intersection(const obstacles_query &query);
            void merge(const obstacles_query &query);
            bool merge(const Fvector &position, const float &radius, const obstacles_query &query);
            bool objects_changed(const Fvector &position, const float &radius) const;
            bool remove_objects(const Fvector &position, const float &radius);
            void RemoveInactiveStaticObstacles();
    IC bool update_objects(const Fvector &position, const float &radius);
            void remove_links(CObject *object);

public:
    IC bool operator== (const obstacles_query &object) const;
    IC bool operator!= (const obstacles_query &object) const;
    IC AREA &area();
    IC const AREA &area() const;
    IC const OBSTACLES &obstacles() const;
    IC const u32 &crc() const;
    IC const bool &actual() const;
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: obstacles_query.h
//	Created 	: 10.04.2007
//  Modified 	: 10.04.2007
//	Author		: Dmitriy Iassenev
//	Description : obstacles query inline functions
////////////////////////////////////////////////////////////////////////////

#ifndef OBSTACLES_QUERY_INLINE_H
#define OBSTACLES_QUERY_INLINE_H

IC obstacles_query::obstacles_query()
{
    init();
}

IC void obstacles_query::init()
{
    m_crc = 0;
}

IC void obstacles_query::clear()
{
    m_area.resize(0);
    m_obstacles.clear();
    init();
}

IC void obstacles_query::swap(obstacles_query &object)
{
    m_area.swap(object.m_area);
    m_obstacles.swap(object.m_obstacles);
    std::swap(m_crc,object.m_crc);
    std::swap(m_actual,object.m_actual);
}

IC void obstacles_query::copy(const obstacles_query &object)
{
    m_area = object.m_area;
    m_obstacles = object.m_obstacles;
    m_crc = object.m_crc;
    m_actual = object.m_actual;
}

IC void obstacles_query::add(const CGameObject *object)
{
    VERIFY(object);
    if (m_obstacles.find(object) != m_obstacles.end())
        return;

    m_actual = false;
    m_obstacles.insert(std::make_pair(object,u32(-1)));
}

IC bool obstacles_query::refresh_objects()
{
    m_actual = false;
    u32 crc_before = crc();
    compute_area();
    return (crc_before != crc());
}

IC bool obstacles_query::update_objects(const Fvector &position, const float &radius)
{
    return (objects_changed(position, radius) ? refresh_objects() : false);
}

IC bool obstacles_query::operator== (const obstacles_query &object) const
{
    if (crc() != object.crc())
        return (false);

    if (!equal(area(),object.area()))
        return (false);

//	if (!equal(obstacles(),object.obstacles()))
//		return				(false);

    return (true);
}

IC bool obstacles_query::operator!= (const obstacles_query &object) const
{
    return (!operator==(object));
}

IC const obstacles_query::AREA &obstacles_query::area() const
{
    return (const_cast<obstacles_query*>(this)->area());
}

IC obstacles_query::AREA &obstacles_query::area()
{
    if (!actual())
        compute_area();

    return (m_area);
}

IC const obstacles_query::OBSTACLES &obstacles_query::obstacles() const
{
    return (m_obstacles);
}

IC const u32 &obstacles_query::crc() const
{
    return (m_crc);
}

IC const bool &obstacles_query::actual() const
{
    return (m_actual);
}

#endif // OBSTACLES_QUERY_INLINE_H

#endif // OBSTACLES_QUERY_H
