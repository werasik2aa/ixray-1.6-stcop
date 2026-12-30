////////////////////////////////////////////////////////////////////////////
//	Module 		: intrusive_ptr.h
//	Created 	: 30.07.2004
//  Modified 	: 30.07.2004
//	Author		: Dmitriy Iassenev
//	Description : Intrusive pointer template
////////////////////////////////////////////////////////////////////////////

#pragma once

#ifdef XRGAME_EXPORTS
#	include "Template/object_type_traits.h"
#endif //XRGAME_EXPORTS

#pragma pack(push,4)

struct intrusive_base
{
    xr_atomic_u32 m_ref_count;

    IC intrusive_base() : m_ref_count(0)
    {
    }

    virtual ~intrusive_base() = default;

    template <typename T>
    IC void _release(T*object)
    {
        xr_delete(object);
    }
};

template <typename object_type, typename base_type = intrusive_base>
class intrusive_ptr {
private:
    using base_type_v = base_type;
    using object_type_v = object_type;

    typedef intrusive_ptr<object_type,base_type> self_type;
    typedef const object_type *(intrusive_ptr::*unspecified_bool_type) () const;

private:
#ifdef XRGAME_EXPORTS
    enum {result =
        std::is_base_of<base_type,object_type>::value ||
        std::is_same<base_type,object_type>::value
    };
#else
    enum {result = true };
#endif
private:
    object_type *m_object;

protected:
    IC void dec();

public:
    IC intrusive_ptr();
    IC intrusive_ptr(object_type *rhs);
    IC intrusive_ptr(self_type const &rhs);
    IC ~intrusive_ptr();
    IC self_type &operator= (object_type* rhs);
    IC self_type &operator= (self_type const &rhs);
    IC object_type &operator* () const;
    IC object_type *operator-> () const;
    IC bool operator! () const;
    IC operator unspecified_bool_type() const { return(!m_object? 0: &intrusive_ptr::get);}
    IC u32 size();
    IC void swap(self_type &rhs);
    IC bool equal(const self_type & rhs) const;
    IC void set(object_type* rhs);
    IC void set(self_type const &rhs);
    IC const object_type *get() const;
};

template <typename object_type, typename base_type>
IC bool operator== (intrusive_ptr<object_type,base_type> const & a, intrusive_ptr<object_type,base_type> const & b);

template <typename object_type, typename base_type>
IC bool operator!= (intrusive_ptr<object_type,base_type> const & a, intrusive_ptr<object_type,base_type> const & b);

template <typename object_type, typename base_type>
IC bool operator< (intrusive_ptr<object_type,base_type> const & a, intrusive_ptr<object_type,base_type> const & b);

template <typename object_type, typename base_type>
IC bool operator> (intrusive_ptr<object_type,base_type> const & a, intrusive_ptr<object_type,base_type> const & b);

template <typename object_type, typename base_type>
IC void swap(intrusive_ptr<object_type,base_type> & lhs, intrusive_ptr<object_type,base_type> & rhs);


////////////////////////////////////////////////////////////////////////////
//	Module 		: intrusive_ptr.h
//	Created 	: 30.07.2004
//  Modified 	: 30.07.2004
//	Author		: Dmitriy Iassenev
//	Description : Intrusive pointer template inline functions
////////////////////////////////////////////////////////////////////////////


#define TEMPLATE_SPECIALIZATION template <typename object_type, typename base_type>
#define _intrusive_ptr intrusive_ptr<object_type,base_type>

TEMPLATE_SPECIALIZATION
IC _intrusive_ptr::intrusive_ptr()
{
    m_object = 0;
}

TEMPLATE_SPECIALIZATION
IC _intrusive_ptr::intrusive_ptr(object_type* rhs)
{
    m_object = 0;
    set(rhs);
}

TEMPLATE_SPECIALIZATION
IC _intrusive_ptr::intrusive_ptr(self_type const &rhs)
{
    m_object = 0;
    set(rhs);
}

TEMPLATE_SPECIALIZATION
IC _intrusive_ptr::~intrusive_ptr()
{
    static_assert(result, "Class MUST be derived from the base");
    dec();
}

TEMPLATE_SPECIALIZATION
IC void _intrusive_ptr::dec()
{
    if (!m_object)
        return;

    --m_object->base_type::m_ref_count;
    if (!m_object->base_type::m_ref_count)
        m_object->base_type::_release(m_object);
}

TEMPLATE_SPECIALIZATION
IC typename _intrusive_ptr::self_type &_intrusive_ptr::operator= (object_type* rhs)
{
    set(rhs);
    return ((self_type&)*this);
}

TEMPLATE_SPECIALIZATION
IC typename _intrusive_ptr::self_type &_intrusive_ptr::operator= (self_type const &rhs)
{
    set(rhs);
    return ((self_type&)*this);
}

TEMPLATE_SPECIALIZATION
IC typename _intrusive_ptr::object_type_v &_intrusive_ptr::operator* () const
{
    VERIFY(m_object);
    return (*m_object);
}

TEMPLATE_SPECIALIZATION
IC typename _intrusive_ptr::object_type_v *_intrusive_ptr::operator->() const
{
    VERIFY(m_object);
    return (m_object);
}

TEMPLATE_SPECIALIZATION
IC bool _intrusive_ptr::operator! () const
{
    return (!m_object);
}

TEMPLATE_SPECIALIZATION
IC void _intrusive_ptr::swap(self_type & rhs)
{
    object_type *tmp = m_object;
    m_object = rhs.m_object;
    rhs.m_object = tmp;
}

TEMPLATE_SPECIALIZATION
IC bool _intrusive_ptr::equal(const self_type & rhs) const
{
    return (m_object == rhs.m_object);
}

TEMPLATE_SPECIALIZATION
IC void _intrusive_ptr::set(object_type* rhs)
{
    if (m_object == rhs)
        return;
    dec();
    m_object = rhs;
    if (!m_object)
        return;
    ++m_object->m_ref_count;
}

TEMPLATE_SPECIALIZATION
IC void _intrusive_ptr::set(self_type const &rhs)
{
    if (m_object == rhs.m_object)
        return;
    dec();
    m_object = rhs.m_object;
    if (!m_object)
        return;
    ++m_object->m_ref_count;
}

TEMPLATE_SPECIALIZATION
IC const typename _intrusive_ptr::object_type_v* _intrusive_ptr::get() const
{
    return (m_object);
}

TEMPLATE_SPECIALIZATION
IC bool operator== (_intrusive_ptr const &a, _intrusive_ptr const &b)
{
    return (a.get() == b.get());
}

TEMPLATE_SPECIALIZATION
IC bool operator != (_intrusive_ptr const &a, _intrusive_ptr const &b)
{
    return (a.get() != b.get());
}

TEMPLATE_SPECIALIZATION
IC bool operator< (_intrusive_ptr const &a, _intrusive_ptr const &b)
{
    return (a.get() < b.get());
}

TEMPLATE_SPECIALIZATION
IC bool operator> (_intrusive_ptr const &a, _intrusive_ptr const &b)
{
    return (a.get() > b.get());
}

TEMPLATE_SPECIALIZATION
IC void swap(_intrusive_ptr &lhs, _intrusive_ptr &rhs)
{
    lhs.swap(rhs);
}

#undef TEMPLATE_SPECIALIZATION
#undef _intrusive_ptr

#pragma pack(pop)