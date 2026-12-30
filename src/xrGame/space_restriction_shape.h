////////////////////////////////////////////////////////////////////////////
//	Module 		: space_restriction_shape.h
//	Created 	: 17.08.2004
//  Modified 	: 27.08.2004
//	Author		: Dmitriy Iassenev
//	Description : Space restriction shape
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "space_restriction_base.h"
#include "../xrEngine/xr_collide_form.h"

class CSpaceRestrictor;

class CSpaceRestrictionShape : public CSpaceRestrictionBase {
private:
    friend struct CBorderMergePredicate;

public:
    using CSpaceRestrictionBase::inside;

protected:
    CSpaceRestrictor *m_restrictor;
    bool m_default;
    xrCriticalSection InitLock;

protected:
    IC Fvector position(const CCF_Shape::shape_def &data) const;
    IC float radius(const CCF_Shape::shape_def &data) const;
                void build_border();
                void fill_shape(const CCF_Shape::shape_def &shape);

public:
    IC CSpaceRestrictionShape(CSpaceRestrictor *space_restrictor, bool default_restrictor);
    virtual IC void initialize() override;
    virtual bool inside(const Fsphere &sphere) override;
    virtual shared_str name() const override;
    virtual IC bool shape() const override;
    virtual IC bool default_restrictor() const override;
    virtual Fsphere sphere() const override;
#ifdef DEBUG
                void test_correctness();
#endif
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: space_restriction_shape.h
//	Created 	: 17.08.2004
//  Modified 	: 27.08.2004
//	Author		: Dmitriy Iassenev
//	Description : Space restriction shape inline functions
////////////////////////////////////////////////////////////////////////////


IC Fvector CSpaceRestrictionShape::position(const CCF_Shape::shape_def &data) const
{
    switch (data.type) {
        case 0 : return(data.data.sphere.P);
        case 1 : return(data.data.Box.box.c);
        default : NODEFAULT;
    }
#ifdef DEBUG
    return (Fvector().set(0.f,0.f,0.f));
#endif
}

IC float CSpaceRestrictionShape::radius(const CCF_Shape::shape_def &data) const
{
    switch (data.type) {
        case 0 : return(data.data.sphere.R);
        case 1 : return(Fbox().set(Fvector().set(-.5f,-.5f,-.5f),Fvector().set(.5f,.5f,.5f)).xform(data.data.Box.box).getradius());
        default : NODEFAULT;
    }
#ifdef DEBUG
    return (0.f);
#endif
}

IC CSpaceRestrictionShape::CSpaceRestrictionShape(CSpaceRestrictor *space_restrictor, bool default_restrictor)
{
    m_default = default_restrictor;

    VERIFY(space_restrictor);
    m_restrictor = space_restrictor;

    m_initialized = false;
}

IC void CSpaceRestrictionShape::initialize()
{
    if (m_initialized)
    {
        return;
    }

    xrCriticalSectionGuard Guard(InitLock);
    if (!m_initialized)
    {
        PROF_EVENT("CSpaceRestrictionShape: build border");
        m_initialized = true;
        build_border();
    }
}

IC bool CSpaceRestrictionShape::shape() const
{
    return (true);
}

IC bool CSpaceRestrictionShape::default_restrictor() const
{
    return (m_default);
}
