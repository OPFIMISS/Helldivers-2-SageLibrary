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
static ULONGLONG mobility_flight_started;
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
        !optical_index(api,manager+0xF8,mobility_pack_wearer,&index) || index>=4) return NULL;
    const uintptr_t state=manager+0x53E468+(uintptr_t)index*0x1238;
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
    HfRef real=0;
    if (*previous && *previous!=mobility_pack &&
        optical_entity_unit(api,(uintptr_t)hf_global_EntityManager(tech_mod),*previous,&real) &&
        (real==HF_ENTITY_LIFT850_JUMP_PACK || real==HF_ENTITY_LIFT182_WARP_PACK)) return 0;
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
    InterlockedCompareExchange((volatile LONG*)slot,(LONG)previous,(LONG)mobility_pack);
}

static void mobility_native_takeoff(void* state,float dt)
{
    uint32_t previous=0;const uintptr_t slot=mobility_borrow_pack(state,&previous);
    mobility_takeoff_next(state,dt);
    mobility_return_pack(slot,previous);
}

static void mobility_native_enter(void* state,uint32_t reason)
{
    uint32_t previous=0;const uintptr_t slot=mobility_borrow_pack(state,&previous);
    if (slot) {
        optical_unit_position(HF_API(tech_mod),mobility_body,mobility_jump_origin);
        mobility_jump_observe=GetTickCount64();
        mobility_flight_started=mobility_jump_observe;
        mobility_pack_hide();
        HF_API(tech_mod)->log(tech_mod,"Jump native state entry: wearer=%u pack=%u saved_backpack=%u",mobility_pack_wearer,mobility_pack,previous);
    }
    mobility_enter_next(state,reason);
    mobility_return_pack(slot,previous);
    if (slot) {
        uint8_t active=0;const HfApi* api=HF_API(tech_mod);
        const uintptr_t native=mobility_pack_record(optical_ptr(api,tech_game+0x3326BB8),0x20,0x50,5);
        if (native) api->read(native,&active,1);
        api->log(tech_mod,"Jump native state returned: active=%u backpack_restored=%u; awaiting observed movement",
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
        HF_API(tech_mod)->log(tech_mod,"Jump native exit: paired motion release; avatar_jump=%u thrust=%u backpack_restored=%u",
            (unsigned)((mobility_avatar_jump_flags(state)>>34)&1),
            (unsigned)((mobility_avatar_jump_flags(state)>>5)&1),
            tech_inventory(tech_mod,mobility_pack_wearer,6)==previous);
        mobility_flight_started=0;mobility_ending=false;
        mobility_pack_hide();
    }
}

static void mobility_native_active(void* manager,uint32_t entity,uint8_t active,uint8_t force)
{
    mobility_active_next(manager,entity,active,force);
    if (entity!=mobility_pack || active || mobility_ending || !mobility_flight_started ||
        !mobility_pack_live() || !mobility_pack_bound()) return;
    void* state=mobility_avatar_jump_state();
    if (!state) return;
    /* Fuel/contact can end flight independently of the avatar callback. */
    HF_API(tech_mod)->log(tech_mod,"Jump native: pack flight ended; restoring avatar controls and animation");
    mobility_native_leave(state);
}

static void mobility_native_clear(void)
{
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
    mobility_pack=mobility_pack_unit=mobility_pack_wearer=0;
    mobility_pack_retry=mobility_jump_observe=mobility_flight_started=0;
    mobility_real_pack=0;mobility_real_pack_known=false;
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
    /* Bit 2 is NOT a verified ground-contact flag. It stays set while rising.
     * Ending flight on it cut native approach braking after just 0.7 seconds. */
    if (mobility_flight_started && GetTickCount64()-mobility_flight_started>700 &&
        mobility_pack_live() && mobility_pack_bound()) {
        const HfApi* api=HF_API(tech_mod);void* avatar=mobility_avatar_jump_state();
        const uintptr_t record=mobility_pack_record(optical_ptr(api,tech_game+0x3326BB8),0x20,0x50,5);
        uint8_t active=1;if (record) api->read(record,&active,1);
        const uint64_t flags=mobility_avatar_jump_flags(avatar);
        if (avatar && record && !active) {
            api->log(tech_mod,"Jump native stopped-flight recovery: active=%u avatar_jump=%u",
                active,(unsigned)((flags>>34)&1));
            mobility_native_leave(avatar);
        }
    }
    if (!mobility_pack_scope && mobility_pack_live()) {
        const HfApi* api=HF_API(tech_mod);
        uint32_t worn=tech_inventory(tech_mod,mobility_pack_wearer,6);
        if (worn==mobility_pack && mobility_real_pack_known) {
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
    const bool position=optical_unit_position(api,body,p);
    api->log(tech_mod,"Jump native observed: pack=%u active=%u dz=%.2f horizontal=%.2f position_valid=%u elapsed=%llu ms",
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
        !optical_index(api,avatars+0xF8,wearer,&index) || index>=4) return false;
    void* state=(void*)(avatars+0x53D900+(uintptr_t)index*0x1238+0xB68);
    if (api->read((uintptr_t)state+0x14,&identity,4) || identity!=wearer) {
        api->log(tech_mod,"Jump native: avatar state identity mismatch (%u != %u)",identity,wearer);return false;
    }
    const bool allowed=((uint8_t(*)(void*))(tech_game+0xA635E0))(state)!=0;
    const bool ready=((uint8_t(*)(void*,uint32_t))(tech_game+0x9B3F00))(NULL,mobility_pack)!=0;
    api->log(tech_mod,"Jump native request: wearer=%u pack=%u avatar_gate=%u recharge_ready=%u",wearer,mobility_pack,allowed,ready);
    if (!allowed || !ready) return false;
    optical_unit_position(api,body,mobility_jump_origin);mobility_jump_observe=GetTickCount64();
    mobility_native_enter(state,0);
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
