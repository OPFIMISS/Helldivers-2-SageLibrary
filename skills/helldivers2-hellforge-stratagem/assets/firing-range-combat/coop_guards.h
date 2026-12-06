#pragma once

/* Only the range's combat guard can grant a short-lived ship combat lease. */
static _Atomic uint32_t field_range_avatar;
static _Atomic ULONGLONG field_range_seen;

static bool field_combat_active(HfMod* mod)
{
    const HfApi* api=HF_API(mod);const uint32_t state=api->game_state(mod);
    if (state==HF_STATE_MISSION) return true;
    const ULONGLONG seen=atomic_load(&field_range_seen),now=GetTickCount64();
    if (state!=HF_STATE_SHIP || !seen || now<seen || now-seen>750) return false;
    const uint32_t avatar=atomic_load(&field_range_avatar);
    return avatar && avatar==optical_avatar(mod,api->module_base("game.dll",NULL));
}

static bool field_world_authority(HfMod* mod)
{
    HfSession s={.role=HF_SESSION_JOINER};HF_API(mod)->session(mod,&s);
    return s.role==HF_SESSION_SOLO || s.role==HF_SESSION_HOST;
}

static uint32_t field_network_entity(HfMod* mod,uint32_t network)
{
    if (network>=0x7FFF) return 0;
    const uint32_t entity=HF_API(mod)->entity_of_network(mod,network);
    return entity==UINT32_MAX?0:entity;
}

static bool field_local_player(HfMod* mod,uint32_t avatar)
{
    const HfApi* api=HF_API(mod);const uintptr_t game=api->module_base("game.dll",NULL);
    return avatar && field_combat_active(mod) &&
        avatar==optical_avatar(mod,game) && api->is_authority(mod,avatar)==1;
}

static bool field_peer_weapon(HfMod* mod,uint64_t peer,uint32_t weapon,HfRef expected)
{
    const HfApi* api=HF_API(mod);const uintptr_t game=api->module_base("game.dll",NULL);
    const uint32_t avatar=optical_peer_avatar(mod,game,peer);
    const uintptr_t inventory=(uintptr_t)hf_global_InventoryManager(mod);
    uint32_t index=0,support=0;HfRef resource=0;
    if (!avatar || !weapon || !inventory || !optical_index(api,inventory+0x28,avatar,&index) || index>=65536) return false;
    const uintptr_t records=optical_ptr(api,inventory+0x50);
    return records && !api->read(records+index*0x30+8,&support,4) && support==weapon &&
        optical_entity_unit(api,(uintptr_t)hf_global_EntityManager(mod),weapon,&resource) && resource==expected;
}

static uint64_t field_damage_peer(HfMod* mod,uint32_t owner,uint32_t source)
{
    const HfApi* api=HF_API(mod);const uintptr_t game=api->module_base("game.dll",NULL);
    const uintptr_t players=optical_ptr(api,game+0x3326468);
    const uintptr_t inventory=(uintptr_t)hf_global_InventoryManager(mod);uint32_t count=0;
    if (!players || api->read(players+0x84,&count,4) || count>4) return 0;
    for (unsigned i=0;i<count;++i) {
        uint64_t peer=0;if (api->read(players+0x2C8+i*0x38,&peer,8) || !peer) continue;
        const uint32_t avatar=optical_peer_avatar(mod,game,peer);if (!avatar) continue;
        if (owner==avatar || source==avatar) return peer;
        uint32_t index=0,items[6]={0};
        if (!source || !inventory || !optical_index(api,inventory+0x28,avatar,&index) || index>=65536) continue;
        const uintptr_t records=optical_ptr(api,inventory+0x50);
        if (!records || api->read(records+index*0x30,items,sizeof(items))) continue;
        for (unsigned j=0;j<6;++j) if (items[j]==source) return peer;
    }
    return 0;
}
