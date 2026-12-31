#pragma once

// CL	== client 2 server message
// SV	== server 2 client message

enum {
    M_UPDATE = 0,
    M_SPAWN,
    M_SV_SPAWNS,
    M_SV_CONFIG_NEW_CLIENT,

    M_SV_CONFIG_GAME,
    M_SV_CONFIG_FINISHED,

    M_EVENT,
    M_CL_UPDATE_1OBJECT = 8,
    M_CL_UPDATE_OBJECTS,

    M_SV_UPDATE_OBJECTS,
    M_CLIENTREADY,
    M_CREATE_PLAYER_STATE,

    M_CHANGE_LEVEL = 13, // Anomaly Together / Lua compatibility
    M_LOAD_GAME,
    M_RELOAD_GAME,
    M_SAVE_GAME,
    M_SAVE_PACKET_OBJECTS,
    // 18 reserved (former switch distance request)

    M_GAME_EVENT = 19,
    M_EVENT_PACK,
    M_CLIENT_CONNECT_RESULT,

    M_CHAT_MESSAGE,
    M_CHANGE_LEVEL_GAME,
    M_BULLET_CHECK_RESPOND,
    M_STATISTIC_UPDATE,

    M_STATISTIC_UPDATE_RESPOND,
    M_PLAYER_FIRE,
    // 28 reserved (former mass teleport)
    M_RESERVED_MOVE_ARTEFACTS = 29, // reserved wire slot; replicated by the object update
    // 30 reserved (former teleport acknowledgement)
    M_REMOTE_CONTROL_AUTH = 31,
    M_REMOTE_CONTROL_CMD,

    M_FILE_TRANSFER,
    M_VOICE_MESSAGE,
    M_SCRIPT_EVENT,
    M_COMPRESSED_PACKET,
    M_GTIME_UPDATE,
    M_SERVER_INFO_PORTIONS,
    M_SV_STORY_IDS,
    M_SV_MAP_LOCATIONS,
    M_SV_GAME_TASKS,
    M_SV_CAR_SEAT_RESULT,
    M_COOP_DIALOG = 48,
    M_GAME_MESSAGE, // server -> client: script news / iconed talk
    M_RPC, // script action request/result
    M_ADD_RESTRICTION,
    M_REMOVE_RESTRICTION,
    M_REMOVE_ALL_RESTRICTIONS,
    M_SV_GAME_NEWS, // server -> client: PDA news history
    M_SV_RELATION_UPDATE = 55, // server -> client: ALife relations and character values

    MSG_FORCEDWORD = u32(-1)
};

enum EClientConnectResult : u8
{
    eClientConnectMaxPlayers,
    eClientConnectBanned,
    eClientConnectAccepted,
    eClientConnectLevelLoading = 4,
    eClientConnectRejected
};

enum {
    GE_RESPAWN,
    GE_OWNERSHIP_TAKE, // DUAL: Client request for ownership of an item
    GE_OWNERSHIP_REJECT = 3, // DUAL: Client request ownership rejection
    GE_TRANSFER_AMMO, // DUAL: Take ammo out of weapon for our weapon
    GE_HIT, //
    GE_DIE, //
    GE_ASSIGN_KILLER, //
    GE_DESTROY, // authorative client request for entity-destroy
    GE_DESTROY_REJECT, // GE_DESTROY + GE_OWNERSHIP_REJECT
    // 10 reserved (former teleport object request)

    // 11-13 reserved (restrictions now use M_* messages)

    GE_INFO_TRANSFER = 15, //transfer _new_ info on PDA

    GE_TRADE_SELL,
    GE_TRADE_BUY,

    GE_WPN_STATE_CHANGE = 19,
    GE_WPN_UNLOAD_AMMO,
    GE_WPN_UPDATE_AMMO,

    GE_ADDON_ATTACH,
    GE_ADDON_DETACH,
    GE_ADDON_CHANGE,
    GE_REPAIR_ITEM,
    GE_INSTALL_UPGRADE,

    GE_GRENADE_EXPLODE,
    GE_INV_ACTION, //a action beign taken on inventory
    GE_INV_BOX_STATUS,
    GE_INV_OWNER_STATUS,

    GE_ZONE_STATE_CHANGE,

    GE_MOVE_ACTOR, //move actor to desired position instantly
    GE_ACTOR_MAX_POWER = 34,

    GE_CHANGE_POS = 36,

    GE_GAME_EVENT,

    GE_CHANGE_VISUAL,
    GE_MONEY,
    GE_ITEM_UPDATE_CONDITION,

    GEG_PLAYER_ACTIVATE_SLOT,
    GEG_PLAYER_ITEM2SLOT,
    GEG_PLAYER_ITEM2BELT,
    GEG_PLAYER_ITEM2RUCK,
    GEG_PLAYER_ITEM_EAT,
    GEG_PLAYER_ITEM_SELL,
    GEG_PLAYER_ACTIVATEARTEFACT,

    GEG_PLAYER_WEAPON_HIDE_STATE,
    GEG_PLAYER_DISABLE_SPRINT,


    GEG_PLAYER_ATTACH_HOLDER,
    GEG_PLAYER_DETACH_HOLDER,

    GEG_PLAYER_PLAY_HEADSHOT_PARTICLE,
    //-------------------------------------
    GE_HIT_STATISTIC,
    //-------------------------------------
    GE_KILL_SOMEONE,

    GE_FREEZE_OBJECT,
    GE_LAUNCH_ROCKET,

    GEG_PLAYER_USE_BOOSTER,
    GEG_PLAYER_START_HUD_ANIMATOR,
    GE_REQUEST_PLAYERS_INFO,
    GE_CLEAR_SAVED_BONES,


    GE_PSEUDO_GIGANT_KICK,

    GE_BURER_GRAVI_PARTICLES,
    GE_BURER_GRAVI_WAVE,
    GE_BURER_SHIELD,
    GE_BURER_SHIELD_HIT,
    GE_BLOODSUCKER_VAMPIRE_START,
    GE_BLOODSUCKER_VAMPIRE_STOP,
    GE_CONTROLLER_PSY_FIRE,


    GE_STALKER_DIALOG,
    GE_STALKER_ANIMATION,
    GE_OBJECT_DESTROY = 72, // server to client: bool permanent (true = remove CSE, false = offline)

    GE_DIALOG_OPEN = 80,
    GE_DIALOG_SELECT,
    GE_DIALOG_CLOSE,
    GE_TRADE_ITEM_SELLBUY,
    GE_TRADE_TECHNIC_OPEN,
    GE_PSYDOG_PHANTOM_APPEAR = 85,
    GE_POLTERGEIST_FLAME = 86,
    GE_MONSTER_HIT_EFFECT = 87,
    GE_PLAYER_ITEM2QSLOT = 88, // client -> server: u8 slot, section string
    GE_INSTALL_UPGRADE_REQUEST = 89,
    GE_INPUT_ACTION = 90, // client -> server: u16 action, u8 pressed
    GE_TELEKINESIS_PARTICLES = 91, // server -> client: bool active, particle section
    GE_REPAIR_ITEM_REQUEST = 92, // client -> server: mechanic and item IDs
    GE_DEVICE_SWITCH = 93, // torch/NVG: bool; detector: state request; tactical: flags + mask, reply flags
    GE_ATTACHMENT_TAKE = 94, // destination entity, attachment ID, bone
    GE_ITEM_UPDATE_REMAINUSE = 95, // server -> client: u8 remaining uses

    GE_FORCEDWORD = u32(-1)
};


enum EGameMessages { //game_cl <----> game_sv messages
    GAME_EVENT_PLAYER_READY,
    GAME_EVENT_PLAYER_KILL, //player wants to die
    GAME_EVENT_PLAYER_BUY_FINISHED, //player end to buy items
    GAME_EVENT_PLAYER_BUYMENU_OPEN,
    GAME_EVENT_PLAYER_BUYMENU_CLOSE,
    GAME_EVENT_PLAYER_BUY_SPAWN,

    GAME_EVENT_PLAYER_GAME_MENU,
    GAME_EVENT_PLAYER_GAME_MENU_RESPOND,

    GAME_EVENT_PLAYER_CONNECTED ,
    GAME_EVENT_PLAYER_DISCONNECTED ,
    GAME_EVENT_PLAYER_ENTERED_GAME ,

    GAME_EVENT_PLAYER_KILLED ,//////!!!!!
    GAME_EVENT_PLAYER_HITTED,

    GAME_EVENT_PLAYER_JOIN_TEAM ,
    GAME_EVENT_ROUND_STARTED ,
    GAME_EVENT_ROUND_END ,

    GAME_EVENT_ARTEFACT_SPAWNED ,
    GAME_EVENT_ARTEFACT_DESTROYED ,
    GAME_EVENT_ARTEFACT_TAKEN,
    GAME_EVENT_ARTEFACT_DROPPED ,
    GAME_EVENT_ARTEFACT_ONBASE ,

    GAME_EVENT_PLAYER_ENTER_TEAM_BASE ,
    GAME_EVENT_PLAYER_LEAVE_TEAM_BASE ,

    GAME_EVENT_BUY_MENU_CLOSED ,
    GAME_EVENT_TEAM_MENU_CLOSED ,
    GAME_EVENT_SKIN_MENU_CLOSED ,

    GAME_EVENT_ON_HIT = 27,

    GAME_EVENT_VOTE_START = 29,
    GAME_EVENT_VOTE_YES,
    GAME_EVENT_VOTE_NO,
    GAME_EVENT_VOTE_STOP,
    GAME_EVENT_VOTE_END,
    GAME_EVENT_GET_ACTIVE_VOTE,

    GAME_EVENT_PLAYER_NAME = 36,

    GAME_EVENT_SPEECH_MESSAGE,

    //-----------------------------------------
    GAME_EVENT_PLAYERS_MONEY_CHANGED,
    GAME_EVENT_SERVER_STRING_MESSAGE,
    GAME_EVENT_SERVER_DIALOG_MESSAGE,

    GAME_EVENT_PLAYER_STARTED,
    GAME_EVENT_RECEIVE_SERVER_LOGO = 43,
    GAME_EVENT_CREATE_PLAYER_STATE,
    GAME_EVENT_PLAYERS_INFO_REPLY,

    //-----------------------------------------
    GAME_EVENT_SCRIPT_BEGINS_FROM = 54, // old IDs reserved; don't add messages after this
    GAME_EVENT_FORCEDWORD = u32(-1)
};

enum
{
    M_SPAWN_OBJECT_LOCAL = (1<<0), // after spawn it becomes local (authorative)
    M_SPAWN_OBJECT_HASUPDATE = (1<<2), // after spawn info it has update inside message
    M_SPAWN_OBJECT_ASPLAYER = (1<<3), // after spawn it must become viewable
    M_SPAWN_OBJECT_PHANTOM = (1<<4), // after spawn it must become viewable
    M_SPAWN_VERSION = (1<<5), // control version
    M_SPAWN_UPDATE = (1<<6), // + update packet
    M_SPAWN_TIME = (1<<7), // + spawn time
    M_SPAWN_OFFLINE = (1<<8), // register the SE without spawning a client object

    // default/develop collision fix + future SPAWN ID upgrade
    M_SPAWN_FLAG_A = 1<<9, // default flag
    M_SPAWN_FLAG_B = 1<<10, // develop flag
    M_SPAWN_FLAG_AB = M_SPAWN_FLAG_A|M_SPAWN_FLAG_B,
    M_SPAWN_CLIENT_DATA_ADVANCED = 1<<11, // client_data contains a serialized save chunk

    M_SPAWN_OBJECT_FORCEDWORD = u32(-1)
};
