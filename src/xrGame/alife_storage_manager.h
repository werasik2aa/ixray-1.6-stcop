////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_storage_manager.h
//	Created 	: 25.12.2002
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife Simulator storage manager
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "alife_simulator_base.h"

class NET_Packet;
bool valid_saved_game_name(const char* file_name);

class CALifeStorageManager : public virtual CALifeSimulatorBase {
    friend class CALifeUpdatePredicate;
protected:
    typedef CALifeSimulatorBase inherited;

protected:
    string_path m_save_name;
    const char* m_section;
private:
            void prepare_objects_for_save();
            bool load(IReader* stream, const char* file_name);

public:
    xr_vector<u8> marshal_save_data;
    IC CALifeStorageManager(xrServer *server, const char* section);
    virtual ~CALifeStorageManager() override;
            bool load(const char* save_name = 0);
            bool save(const char* save_name = 0, bool update_name = true, bool non_async = false);
            bool save(NET_Packet& net_packet, shared_str& game_name);
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_storage_manager.h
//	Created 	: 25.12.2002
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife Simulator storage manager inline functions
////////////////////////////////////////////////////////////////////////////


IC CALifeStorageManager::CALifeStorageManager(xrServer *server, const char* section) :
    inherited(server,section)
{
    m_section = section;
    xr_strcpy(m_save_name,"");
}