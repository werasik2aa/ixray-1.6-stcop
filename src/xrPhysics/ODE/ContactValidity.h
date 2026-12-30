#pragma once

namespace ContactValidity
{
    inline bool Vector(const dReal* Point)
    {
        return xr_isfinite(Point[0]) && xr_isfinite(Point[1]) && xr_isfinite(Point[2]);
    }

    inline bool History(const dReal* Last)
    {
        return Last[0] != -dInfinity && Vector(Last);
    }

    inline bool LostPlane(bool MissingHistory, bool ContainsCenter)
    {
        return MissingHistory && !ContainsCenter;
    }

    inline bool Contact(const dContactGeom& Contact)
    {
        return xr_isfinite(Contact.depth) && Vector(Contact.normal) && Vector(Contact.pos);
    }
}
