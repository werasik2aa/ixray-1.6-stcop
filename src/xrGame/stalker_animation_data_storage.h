////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_animation_data_storage.h
//	Created 	: 13.10.2005
//  Modified 	: 13.10.2005
//	Author		: Dmitriy Iassenev
//	Description : Stalker animation data storage
////////////////////////////////////////////////////////////////////////////

#pragma once

class CStalkerAnimationData;
class IKinematicsAnimated;

class CStalkerAnimationDataStorage {
public:
    using OBJECT = xr_shared_ptr<CStalkerAnimationData>;
    using OBJECTS = xr_vector<OBJECT>;

private:
    OBJECTS m_objects;

public:
    virtual ~CStalkerAnimationDataStorage();
            xr_shared_ptr<const CStalkerAnimationData> object(IKinematicsAnimated* skeleton_animated);
            void clear();
};

IC CStalkerAnimationDataStorage &stalker_animation_data_storage();

////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_animation_data_storage.h
//	Created 	: 13.10.2005
//  Modified 	: 13.10.2005
//	Author		: Dmitriy Iassenev
//	Description : Stalker animation data storage inline functions
////////////////////////////////////////////////////////////////////////////


#include "ai_space.h"

IC CStalkerAnimationDataStorage &stalker_animation_data_storage()
{
    return ai().animation_data();
}