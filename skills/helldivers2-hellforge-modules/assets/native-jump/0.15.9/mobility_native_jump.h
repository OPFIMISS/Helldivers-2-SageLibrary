#pragma once

/* Build 25480438: a real LIFT-850 owns flight, animation and recharge.
 * Only its avatar state callbacks borrow slot 6; no backpack is unequipped. */
static bool mobility_native_ready;
static uint32_t mobility_pack,mobility_pack_unit,mobility_pack_wearer;
static ULONGLONG mobility_pack_retry,mobility_jump_observe;
static float mobility_jump_origin[3];
static void (*mobility_takeoff_next)(void*,float);
static void (*mobility_enter_next)(void*,uint32_t);
static void (*mobility_leave_next)(void*);
static void (*mobility_active_next)(void*,uint32_t,uint8_t,uint8_t);
static _Thread_local bool mobility_ending;
static ULONGLONG mobility_flight_started,mobility_stopped_at;
static ULONGLONG mobility_land_until,mobility_exit_check;
static uint32_t mobility_exit_owner,mobility_exit_body;
static ULONGLONG mobility_exit_deadline;
static bool mobility_exit_retried,mobility_departed,mobility_origin_valid;
static _Atomic uint32_t mobility_pose_ticket;
static _Atomic ULONGLONG mobility_pose_sample_at;
static uint32_t mobility_pose_counter;
static ULONGLONG mobility_pose_until;
static void mobility_cancel_landing(void)
{
    mobility_exit_check=mobility_exit_deadline=mobility_pose_until=0;
    mobility_exit_owner=mobility_exit_body=0;mobility_exit_retried=false;
    atomic_store(&mobility_pose_ticket,0);atomic_store(&mobility_pose_sample_at,0);
}
static void mobility_begin_landing(ULONGLONG now)
{
    if (!mobility_flight_started) return;
    mobility_flight_started=mobility_stopped_at=0;
    mobility_land_until=now+350;
    mobility_exit_check=now+220;mobility_exit_deadline=now+3200;
    mobility_exit_owner=mobility_pack_wearer;mobility_exit_body=mobility_body;
    mobility_exit_retried=false;
}
static void field_jump_pose(bool landed);
#include "jump_policy.h"
static ULONGLONG mobility_height_at,mobility_descending_until;
static ULONGLONG mobility_level_since;
static float mobility_height;
static uint32_t mobility_real_pack;
static bool mobility_real_pack_known;
static _Thread_local unsigned mobility_pack_scope;
typedef void (*MobilityOwner)(void*,uint32_t,uint32_t,uint8_t,uint8_t,const void*);

static uintptr_t mobility_pack_record(uintptr_t manager,unsigned map,unsigned rows,unsigned stride)
{
    const HfApi* api=HF_API(tech_mod);uint32_t index=UINT32_MAX;
    if (!manager || !mobility_pack || !optical_index(api,manager+map,mobility_pack,&index) || index>=65536) return 0;
    const uintptr_t records=optical_ptr(api,manager+rows);
    return records?records+(uintptr_t)index*stride:0;
}

static bool mobility_pack_live(void)
{
    HfRef ref=0;const HfApi* api=HF_API(tech_mod);
    return mobility_pack && mobility_pack_unit &&
        optical_entity_unit(api,(uintptr_t)hf_global_EntityManager(tech_mod),mobility_pack,&ref)==mobility_pack_unit &&
        ref==HF_ENTITY_LIFT850_JUMP_PACK && optical_alive(mobility_pack_unit);
}

static bool mobility_pack_bound(void)
{
    const HfApi* api=HF_API(tech_mod);uint32_t owner=0;
    const uintptr_t record=mobility_pack_record(optical_ptr(api,tech_game+0x3326DC0),0x20,0x40,0x30);
    return record && !api->read(record+4,&owner,4) && owner==mobility_pack_wearer;
}

static bool mobility_pack_hidden(uint32_t unit)
{
    return unit && unit==mobility_pack_unit && mobility_pack_live();
}

static void mobility_pack_hide(void)
{
    /* Never touch the avatar's current backpack: only our spawned LIFT-850. */
    if (optical_visibility && mobility_pack_live())
        optical_visibility(mobility_pack_unit,0,1);
}

static uintptr_t mobility_avatar_pack_slot(uint32_t wearer)
{
    const HfApi* api=HF_API(tech_mod);uint32_t index=UINT32_MAX;
    const uintptr_t manager=(uintptr_t)hf_global_InventoryManager(tech_mod);
    if (!manager || !optical_index(api,manager+0x28,wearer,&index) || index>=65536) return 0;
    const uintptr_t records=optical_ptr(api,manager+0x50);
    return records?records+(uintptr_t)index*0x30+0xC:0;
}

static void* mobility_avatar_jump_state(void)
{
    const HfApi* api=HF_API(tech_mod);uint32_t index=UINT32_MAX,identity=0;
    const uintptr_t manager=optical_ptr(api,tech_game+0x3326D20);
    if (!manager || !mobility_pack_wearer ||
        !optical_index(api,manager+optical_avatar_field(api,false),mobility_pack_wearer,&index) || index>=4) return NULL;
    const uintptr_t state=manager+optical_avatar_field(api,true)+0x2F8+(uintptr_t)index*0x1238;
    return !api->read(state+0x14,&identity,4) && identity==mobility_pack_wearer?(void*)state:NULL;
}

static uint64_t mobility_avatar_jump_flags(void* state)
{
    uint64_t flags=0;
    if (state) HF_API(tech_mod)->read((uintptr_t)state+0x420,&flags,8);
    return flags;
}

static uintptr_t mobility_borrow_pack(void* state,uint32_t* previous)
{
    const HfApi* api=HF_API(tech_mod);uint32_t wearer=0;
    if (!mobility_native_ready || !state || !mobility_pack_live() ||
        api->read((uintptr_t)state+0x14,&wearer,4) || wearer!=mobility_pack_wearer ||
        !mobility_pack_bound()) return 0;
    const uintptr_t slot=mobility_avatar_pack_slot(wearer);
    if (!slot || api->read(slot,previous,4)) return 0;
    /* A real native mobility backpack keeps its own input and state. */
    HfRef real=0;uint32_t stride=0;
    if (*previous && *previous!=mobility_pack &&
        optical_entity_unit(api,(uintptr_t)hf_global_EntityManager(tech_mod),*previous,&real) &&
        (api->component_record("JumppackComponentData",real,&stride) ||
            api->component_record("DisplacementComponentData",real,&stride))) return 0;
    if ((uint32_t)InterlockedCompareExchange((volatile LONG*)slot,(LONG)mobility_pack,(LONG)*previous)!=*previous) return 0;
    if (!mobility_pack_scope && *previous!=mobility_pack) {
        mobility_real_pack=*previous;mobility_real_pack_known=true;
    }
    ++mobility_pack_scope;
    return slot;
}

static void mobility_return_pack(uintptr_t slot,uint32_t previous)
{
    if (!slot) return;
    if (mobility_pack_scope) --mobility_pack_scope;
    /* A nested native callback sees the borrowed pack, not the real slot.
     * Only the outermost callback may restore the remembered real backpack. */
    if (!mobility_pack_scope && previous==mobility_pack && mobility_real_pack_known)
        previous=mobility_real_pack;
    /* An empty slot may retain the module until the native landing update.
       Never hide a real backpack between callbacks. */
    if (!mobility_pack_scope && !previous && mobility_flight_started && !mobility_ending) return;
    InterlockedCompareExchange((volatile LONG*)slot,(LONG)previous,(LONG)mobility_pack);
}

static void mobility_native_takeoff(void* state,float dt)
{
    /* The game's hold action also reaches this path without mobility_native_launch. */
    if (!mobility_flight_started && GetTickCount64()<mobility_descending_until) {
        mobility_takeoff_next(state,dt);return;
    }
    uint32_t previous=0;const uintptr_t slot=mobility_borrow_pack(state,&previous);
    mobility_takeoff_next(state,dt);
    mobility_return_pack(slot,previous);
}

static void mobility_native_enter(void* state,uint32_t reason)
{
    if (state==mobility_avatar_jump_state() && (mobility_flight_started || (mobility_pack_scope && GetTickCount64()<mobility_land_until) ||
        (mobility_pack_scope && GetTickCount64()<mobility_descending_until))) return;
    uint32_t previous=0;const uintptr_t slot=mobility_borrow_pack(state,&previous);
    if (slot) {
        mobility_departed=false;
        mobility_origin_valid=optical_unit_position(HF_API(tech_mod),mobility_body,mobility_jump_origin);
        mobility_jump_observe=GetTickCount64();
        mobility_cancel_landing();
        mobility_flight_started=mobility_jump_observe;
        mobility_stopped_at=mobility_level_since=0;
        mobility_pack_hide();
        field_jump_pose(false);
        FIELD_NOTE(12,0,"jump.enter","Jump native state entry: wearer=%u pack=%u saved_backpack=%u",mobility_pack_wearer,mobility_pack,previous);
    }
    mobility_enter_next(state,reason);
    mobility_return_pack(slot,previous);
    if (slot) {
        uint8_t active=0;const HfApi* api=HF_API(tech_mod);
        const uintptr_t native=mobility_pack_record(optical_ptr(api,tech_game+0x3326BB8),0x20,0x50,5);
        if (native && !api->read(native,&active,1) && active) mobility_departed=true;
        FIELD_NOTE(13,0,"jump.return","Jump native state returned: active=%u backpack_restored=%u; awaiting observed movement",
            active,tech_inventory(tech_mod,mobility_pack_wearer,6)==previous);
    }
}

static void mobility_native_leave(void* state)
{
    uint32_t previous=0;const uintptr_t slot=mobility_borrow_pack(state,&previous);
    const bool finish=slot && !mobility_ending;
    if (finish) {
        mobility_ending=true;
        /* Avatar exit does not remove the pack's Motion controller (0x47).
         * SetJumppackActive(false) does; both ends must use the same pack. */
        const HfApi* api=HF_API(tech_mod);
        const uintptr_t manager=optical_ptr(api,tech_game+0x3326BB8);
        const uintptr_t record=mobility_pack_record(manager,0x20,0x50,5);uint8_t active=0;
        if (record && !api->read(record,&active,1) && active)
            mobility_active_next((void*)manager,mobility_pack,0,0);
    }
    mobility_leave_next(state);
    mobility_return_pack(slot,previous);
    if (finish) {
        FIELD_NOTE(14,0,"jump.exit","Jump native exit: paired motion release; avatar_jump=%u thrust=%u backpack_restored=%u",
            (unsigned)((mobility_avatar_jump_flags(state)>>34)&1),
            (unsigned)((mobility_avatar_jump_flags(state)>>5)&1),
            tech_inventory(tech_mod,mobility_pack_wearer,6)==previous);
        mobility_begin_landing(GetTickCount64());
        mobility_ending=false;
        mobility_pack_hide();
    }
}

static void mobility_native_active(void* manager,uint32_t entity,uint8_t active,uint8_t force)
{
    mobility_active_next(manager,entity,active,force);
    if (entity!=mobility_pack || active || mobility_ending || !mobility_flight_started ||
        !mobility_pack_live() || !mobility_pack_bound()) return;
    /* Let the native landing transition finish before attempting recovery. */
    if (!mobility_stopped_at) mobility_stopped_at=GetTickCount64();
}

static void mobility_native_clear(void)
{
    if (mobility_pack && mobility_real_pack_known) {
        const uintptr_t slot=mobility_avatar_pack_slot(mobility_pack_wearer);
        uint32_t restore=mobility_real_pack;
        if (restore && !optical_entity_unit(HF_API(tech_mod),(uintptr_t)hf_global_EntityManager(tech_mod),restore,NULL)) restore=0;
        if (slot) InterlockedCompareExchange((volatile LONG*)slot,(LONG)restore,(LONG)mobility_pack);
    }
    if (mobility_pack_live() && HF_API(tech_mod)->is_authority(tech_mod,mobility_pack)==1) {
        const uintptr_t equipment=optical_ptr(HF_API(tech_mod),tech_game+0x3326DC0);
        const uintptr_t jumps=optical_ptr(HF_API(tech_mod),tech_game+0x3326BB8);
        const uintptr_t state=mobility_pack_record(jumps,0x20,0x50,5);uint8_t active=0;
        if (state && mobility_pack_bound() &&
            !HF_API(tech_mod)->read(state,&active,1) && active &&
            optical_alive(optical_entity_unit(HF_API(tech_mod),(uintptr_t)hf_global_EntityManager(tech_mod),mobility_pack_wearer,NULL)))
            ((void(*)(void*,uint32_t,uint8_t,uint8_t))(tech_game+0x9B3420))((void*)jumps,mobility_pack,0,0);
        if (mobility_pack_record(equipment,0x20,0x40,0x30))
            ((MobilityOwner)(tech_game+0x8BF870))((void*)equipment,mobility_pack,0,0,0,NULL);
        tech_retire((void*)hf_global_EntityManager(tech_mod),mobility_pack);
    }
    mobility_departed=mobility_origin_valid=false;
    mobility_pack=mobility_pack_unit=mobility_pack_wearer=0;
    mobility_pack_retry=mobility_jump_observe=mobility_flight_started=0;
    mobility_stopped_at=mobility_height_at=mobility_descending_until=mobility_level_since=0;
    mobility_real_pack=0;mobility_real_pack_known=false;
    mobility_land_until=0;mobility_cancel_landing();
}

static bool mobility_native_prepare(uint32_t wearer,uint32_t body)
{
    const HfApi* api=HF_API(tech_mod);
    if (!mobility_native_ready || !tech_module_installed(5) || !optical_alive(body)) return false;
    if (mobility_pack_live() && mobility_pack_wearer==wearer) return mobility_pack_bound();
    if (GetTickCount64()<mobility_pack_retry) return false;
    mobility_native_clear();mobility_pack_retry=GetTickCount64()+1500;
    if (api->load_package(tech_mod,0x3E78581FDAB81A73ull)!=HF_PACKAGE_RESIDENT) return false;
    const uintptr_t engine=optical_ptr(api,tech_game+0x3326308);
    const uintptr_t entity_api=engine?optical_ptr(api,engine+0xC0):0;
    const uintptr_t table=entity_api?optical_ptr(api,entity_api):0;
    const uintptr_t allocate=table?optical_ptr(api,table+0x18):0;
    const uintptr_t entities=(uintptr_t)hf_global_EntityManager(tech_mod);
    const uintptr_t allocator=entities?optical_ptr(api,entities):0;
    HfFn_SpawnEntity spawn=hf_fn_SpawnEntity(tech_mod);
    float position[3];
    if (!allocate || !allocator || !spawn || !optical_unit_position(api,body,position)) return false;
    _Alignas(16) uint8_t context[0x8A0]={0},info[0x60]={0};
    _Alignas(16) float pose[16]={0};pose[0]=pose[5]=pose[10]=pose[15]=1;
    memcpy(pose+12,position,12);info[0]=1;
    const uint32_t network=0x7FFF;const uintptr_t ctx=(uintptr_t)context;
    memcpy(info+4,&network,4);memcpy(info+8,pose,64);memcpy(info+0x48,&ctx,8);
    const uint32_t entity=((SeafAllocate)allocate)((void*)allocator,0xB04D927AFB137B9Bull,info+8);
    if (!entity || entity==UINT32_MAX) return false;
    spawn((void*)entities,entity,HF_ENTITY_LIFT850_JUMP_PACK,info,0,0);
    HfRef ref=0;const uint32_t unit=optical_entity_unit(api,entities,entity,&ref);
    if (!unit || ref!=HF_ENTITY_LIFT850_JUMP_PACK) {
        api->log(tech_mod,"Jump native: spawn refused entity=%u unit=%u",entity,unit);return false;
    }
    mobility_pack=entity;mobility_pack_unit=unit;mobility_pack_wearer=wearer;
    const uintptr_t equipment=optical_ptr(api,tech_game+0x3326DC0);
    const uintptr_t jumps=optical_ptr(api,tech_game+0x3326BB8);
    const uintptr_t recharge=optical_ptr(api,tech_game+0x3326768);
    const uintptr_t owner=mobility_pack_record(equipment,0x20,0x40,0x30);
    if (!owner || !mobility_pack_record(jumps,0x20,0x50,5) ||
        !mobility_pack_record(recharge,0x20,0x48,4)) {
        api->log(tech_mod,"Jump native: missing equipment/jumppack/recharge component; launch refused");
        mobility_native_clear();mobility_pack_retry=GetTickCount64()+3000;return false;
    }
    const uint32_t backpack=tech_inventory(tech_mod,wearer,6);
    mobility_real_pack=backpack;mobility_real_pack_known=true;
    ((MobilityOwner)(tech_game+0x8BF870))((void*)equipment,entity,wearer,0,0,NULL);
    mobility_pack_hide();
    uint32_t bound=0;api->read(owner+4,&bound,4);
    api->log(tech_mod,"Jump native: pack=%u unit=%u owner=%u expected=%u real_backpack=%u preserved=%u",
        entity,unit,bound,wearer,backpack,tech_inventory(tech_mod,wearer,6)==backpack);
    return bound==wearer;
}

static void mobility_native_observe(uint32_t body)
{
    const ULONGLONG now=GetTickCount64();
    if (now-mobility_height_at>=45) {
        float position[3];
        if (optical_unit_position(HF_API(tech_mod),body,position)) {
            if (mobility_flight_started && mobility_origin_valid && position[2]>mobility_jump_origin[2]+.25f)
                mobility_departed=true;
            const ULONGLONG delta=now-mobility_height_at;
            if (!mobility_height_at || delta>250 || fabsf(position[2]-mobility_height)>.0012f*delta)
                mobility_level_since=0;
            else if (!mobility_level_since) mobility_level_since=now;
            if (mobility_height_at && delta<=250 && mobility_height-position[2]>.0035f*delta)
                mobility_descending_until=now+150;
            mobility_height=position[2];mobility_height_at=now;
        }
    }
    /* Bit 2 is NOT a verified ground-contact flag. It stays set while rising.
     * Ending flight on it cut native approach braking after just 0.7 seconds. */
    if (mobility_exit_check && now>=mobility_exit_check) {
        const bool same=body && body==mobility_exit_body && mobility_exit_owner==mobility_pack_wearer &&
            mobility_wearer==mobility_exit_owner && !mobility_flight_started && mobility_pack_live() && mobility_pack_bound();
        const HfApi* api=HF_API(tech_mod);
        void* avatar=same?mobility_avatar_jump_state():NULL;
        const uintptr_t rec=avatar?mobility_pack_record(optical_ptr(api,tech_game+0x3326BB8),0x20,0x50,5):0;
        uint64_t flags=0;uint8_t active=1;
        const bool observed=rec && !api->read(rec,&active,1) && !active &&
            !api->read((uintptr_t)avatar+0x420,&flags,8);
        const bool level=mobility_level_since && now-mobility_level_since>=140 && now-mobility_height_at<250;
        const FieldLanding action=field_landing_step(same,observed,level,now<mobility_descending_until,
            mobility_ending || mobility_pack_scope,flags,mobility_exit_retried,now>=mobility_exit_deadline);
        mobility_exit_check=now+65;
        if (action==FIELD_LAND_RETRY) {
            mobility_exit_retried=true;mobility_exit_check=now+220;
            mobility_native_leave(avatar);
        } else if (action==FIELD_LAND_POSE) {
            mobility_exit_check=0;
            if (!mobility_departed) {
                FIELD_NOTE(49,1,"jump.pose_skip","no observed module activation or rise");
                mobility_cancel_landing();
            } else {
                field_jump_pose(true);
                if (!++mobility_pose_counter) ++mobility_pose_counter;
                mobility_pose_until=now+350;
                atomic_store(&mobility_pose_ticket,mobility_pose_counter);
                FIELD_NOTE(20,0,"jump.settle","owner=%u avatar=1 jump=0 thrust=0 held=%u retry=%u ticket=%u",
                    mobility_exit_owner,backpack_held_item(mobility_exit_owner),mobility_exit_retried,mobility_pose_counter);
            }
        } else if (action==FIELD_LAND_DROP) {
            FIELD_NOTE(49,1,"jump.pose_skip","same=%u observed=%u level=%u retry=%u",same,observed,level,mobility_exit_retried);
            mobility_cancel_landing();
        }
    }
    const ULONGLONG started=mobility_flight_started;
    if (started && now>=started && now-started>700 &&
        mobility_pack_live() && mobility_pack_bound()) {
        const HfApi* api=HF_API(tech_mod);void* avatar=mobility_avatar_jump_state();
        const uintptr_t record=mobility_pack_record(optical_ptr(api,tech_game+0x3326BB8),0x20,0x50,5);
        uint8_t active=1;if (record) api->read(record,&active,1);
        const uint64_t flags=mobility_avatar_jump_flags(avatar);
        if (active) mobility_stopped_at=0;
        else if (!mobility_stopped_at) mobility_stopped_at=now;
        const ULONGLONG stopped=mobility_stopped_at;
        if (avatar && record && !active && !mobility_pack_scope && !mobility_ending &&
            stopped && now>=stopped && now-stopped>=450 && now>=mobility_descending_until &&
            ((mobility_level_since && now-mobility_level_since>=140 && now-mobility_height_at<250) || now-stopped>=3000)) {
            FIELD_NOTE(15,0,"jump.recover","Jump native stopped-flight recovery: active=%u avatar_jump=%u",
                active,(unsigned)((flags>>34)&1));
            if (flags&((1ull<<34)|(1ull<<5))) mobility_native_leave(avatar);
            else mobility_begin_landing(now);
        }
    }
    if (!mobility_pack_scope && mobility_pack_live()) {
        const HfApi* api=HF_API(tech_mod);
        uint32_t worn=tech_inventory(tech_mod,mobility_pack_wearer,6);
        if (worn==mobility_pack && mobility_real_pack_known && (!mobility_flight_started || mobility_real_pack)) {
            uint32_t restore=mobility_real_pack;
            if (restore && !optical_entity_unit(api,(uintptr_t)hf_global_EntityManager(tech_mod),restore,NULL)) restore=0;
            const uintptr_t slot=mobility_avatar_pack_slot(mobility_pack_wearer);
            if (slot && (uint32_t)InterlockedCompareExchange((volatile LONG*)slot,(LONG)restore,(LONG)mobility_pack)==mobility_pack) {
                api->log(tech_mod,"Jump native inventory recovery: auxiliary pack %u removed from slot; real backpack %u retained",mobility_pack,restore);
                worn=restore;
            }
        } else if (worn!=mobility_pack && (!mobility_real_pack_known || worn!=mobility_real_pack)) {
            mobility_real_pack=worn;mobility_real_pack_known=true;
            api->log(tech_mod,"Jump native real backpack changed: %u (auxiliary=%u); no detach or retirement",worn,mobility_pack);
        }
        if (!mobility_flight_started) mobility_pack_hide();
    }
    if (!mobility_jump_observe || GetTickCount64()-mobility_jump_observe<600) return;
    const HfApi* api=HF_API(tech_mod);float p[3]={0};uint8_t active=0;
    const uintptr_t state=mobility_pack_record(optical_ptr(api,tech_game+0x3326BB8),0x20,0x50,5);
    if (state) api->read(state,&active,1);
    const bool position=mobility_origin_valid && optical_unit_position(api,body,p);
    if (mobility_flight_started && active) mobility_departed=true;
    FIELD_NOTE(16,0,"jump.observed","Jump native observed: pack=%u active=%u dz=%.2f horizontal=%.2f position_valid=%u elapsed=%llu ms",
        mobility_pack,active,position?p[2]-mobility_jump_origin[2]:0,
        position?hypotf(p[0]-mobility_jump_origin[0],p[1]-mobility_jump_origin[1]):0,position,
        (unsigned long long)(GetTickCount64()-mobility_jump_observe));
    mobility_jump_observe=0;
}

static bool mobility_native_launch(uint32_t wearer,uint32_t body)
{
    const HfApi* api=HF_API(tech_mod);uint32_t index=UINT32_MAX,identity=0;
    const uintptr_t avatars=optical_ptr(api,tech_game+0x3326D20);
    if (!mobility_native_prepare(wearer,body) || !avatars ||
        !optical_index(api,avatars+optical_avatar_field(api,false),wearer,&index) || index>=4) return false;
    void* state=(void*)(avatars+optical_avatar_field(api,true)+(uintptr_t)index*0x1238+0x2F8);
    if (api->read((uintptr_t)state+0x14,&identity,4) || identity!=wearer) {
        api->log(tech_mod,"Jump native: avatar state identity mismatch (%u != %u)",identity,wearer);return false;
    }
    const bool allowed=((uint8_t(*)(void*))(tech_game+0xA635E0))(state)!=0;
    const bool ready=((uint8_t(*)(void*,uint32_t))(tech_game+0x9B3F00))(NULL,mobility_pack)!=0;
    const uint32_t held=backpack_held_item(wearer);
    uint64_t flags[2]={0};
    const bool have_flags=!api->read((uintptr_t)state+0x418,flags,sizeof(flags));
    const uint64_t blocks=flags[1]&0x019D1A31A1284000ull;
    /* Check the exact observed carry signature. Do not clear flags or move the carried item. */
    const bool carry=held && field_value(FS_BACKPACK_OPTIMIZE)>=.5f;
    const ULONGLONG now=GetTickCount64();
    const bool level=mobility_level_since && now-mobility_level_since>=140 && now-mobility_height_at<250;
    const bool carry_jump=carry && have_flags && field_carry_gate(flags[0],flags[1],blocks,level);
    const bool refused=(!allowed && !carry_jump) || !ready || mobility_flight_started || mobility_ending ||
        now<mobility_descending_until || now<mobility_land_until;
    FIELD_NOTE(refused?18:17,refused,refused?"jump.denied":"jump.request","wearer=%u pack=%u held=%u carrying=%u gate=%u ready=%u flags=%llX/%llX carry_jump=%u level=%u flight=%u landing=%u descent=%u",
        wearer,mobility_pack,held,carry,allowed,ready,(unsigned long long)flags[0],(unsigned long long)flags[1],carry_jump,level,!!mobility_flight_started,now<mobility_land_until,now<mobility_descending_until);
    if (refused) return false;
    optical_unit_position(api,body,mobility_jump_origin);mobility_jump_observe=GetTickCount64();
    mobility_native_enter(state,0);
    if (!mobility_flight_started) {mobility_jump_observe=0;return false;}
    return true;
}

static void mobility_native_bind(HfMod* mod,HfEvent event,void* unused)
{
    (void)event;(void)unused;const HfApi* api=HF_API(mod);
    const uintptr_t game=api->module_base("game.dll",NULL);
    if (!game || !api->code_matches(game+0x8BF870,"4C 8B DC 55 53 41 56") ||
        !api->code_matches(game+0x9B3420,"48 89 5C 24 10 48 89 6C 24 18") ||
        !api->code_matches(game+0x9B3F00,"48 89 5C 24 08 48 89 6C 24 10") ||
        !api->code_matches(game+0xA635E0,"48 83 EC 08 8B 41 14") ||
        !api->code_matches(game+0xA63790,"48 89 5C 24 18 48 89 6C 24 20") ||
        !api->code_matches(game+0xA63F20,"48 89 5C 24 10 48 89 6C 24 18") ||
        !api->code_matches(game+0xA64AA0,"48 89 5C 24 08 48 89 6C 24 10")) {
        api->log(mod,"Jump native: code signatures refused; no simulated launch or false cooldown");return;
    }
    const FieldHook hooks[]={
        {game+0xA63790,(void*)mobility_native_takeoff,(void**)&mobility_takeoff_next,0},
        {game+0xA63F20,(void*)mobility_native_enter,(void**)&mobility_enter_next,0},
        {game+0xA64AA0,(void*)mobility_native_leave,(void**)&mobility_leave_next,0},
        {game+0x9B3420,(void*)mobility_native_active,(void**)&mobility_active_next,0}};
    mobility_native_ready=field_hook_group(mod,hooks,4);
    if (mobility_native_ready) field_auxiliary_hidden=mobility_pack_hidden;
    api->log(mod,"Jump native: LIFT-850 owner binding and scoped avatar states %s; native flight/recharge, no velocity substitute",
        mobility_native_ready?"ready":"REFUSED");
}
