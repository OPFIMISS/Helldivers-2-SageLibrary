/* Field Support 0.15.20, src/gameplay/coop_runtime.h.
 * field_coop_game_tick calls field_hud_tick(mod, avatar, now) for the local player.
 * Reset the order, context flags, input delta and indicator on mission teardown. */
static ULONGLONG field_hud_scan_at;
static uint32_t field_mission_list_avatar,field_context_flags[32];

static const uint32_t field_survey_types[]={HF_STRATAGEM_SEISMIC_PROBE,HF_STRATAGEM_PROSPECTING_DRILL,
    HF_STRATAGEM_UPLOAD_DISCOVERY,HF_STRATAGEM_DRILLING_CHARGE};

static bool field_survey_type(uint32_t type)
{
    for (unsigned index=0;index<sizeof(field_survey_types)/sizeof(*field_survey_types);++index)
        if (type==field_survey_types[index]) return true;
    return false;
}

static bool field_objective(uint32_t type,const HfStratagemSettings* def)
{
    if (!def || type==HF_STRATAGEM_REINFORCEMENT_BEACON || type==145 || type==33 || type==49) return false;
    if (field_survey_type(type) || type==HF_STRATAGEM_SEAF_GUN) return true;
    if (field_selected_extra(type)) return false;
    uint32_t area=0,flags=0;
    memcpy(&area,(const uint8_t*)def+0x7C,4);
    memcpy(&flags,(const uint8_t*)def+0x80,4);
    return area || def->delivery==4 || def->hud_type==1 || (type<150 && !(flags&2));
}

/* Mirror the game's team-stock lookup, including its fallback when the
 * shared list has no entry yet. An exhausted grant stays in PlayerHistory. */
static uint32_t field_uses(const HfApi* api,uintptr_t shared,const HfStratagemSettings* def,uint32_t uses)
{
    if (!shared || !def->cooldown_type || def->uses==UINT32_MAX) return uses;
    for (unsigned j=0;j<16;++j) {
        uint32_t stock[2];
        if (!api->read(shared+0x46F10+j*8,stock,8) && stock[0]==def->type) return stock[1];
    }
    return def->uses;
}

static bool field_mission_ready(HfMod* mod,uint32_t avatar,uintptr_t state,unsigned row,
    const HfStratagemSettings* def,uint32_t uses,uint64_t cool,uint64_t arrival,uint64_t now)
{
    const HfApi* api=HF_API(mod);
    const uintptr_t manager=optical_ptr(api,field_runtime_game+0x33266D0);
    if (!field_native_available || !manager || row>=32) return false;
    const bool available=field_native_available((const void*)manager,(const void*)state,row)!=0;
    const bool ready=available && uses && cool<=now && arrival<=now;
    const uint32_t flags=(def->type<<4)|(unsigned)available|((uses!=0)<<1)|((cool<=now)<<2)|((arrival<=now)<<3);
    if (field_context_flags[row]!=flags) {
        field_context_flags[row]=flags;
        api->log(mod,"Mission context: avatar=%u row=%u type=%u native=%u uses=%u cooldown=%u inbound=%u show=%u code_length=%u",
            avatar,row,def->type,(unsigned)available,uses,(unsigned)(cool>now),(unsigned)(arrival>now),(unsigned)ready,def->code_length);
    }
    return ready;
}

static void field_hud_refresh(HfMod* mod,uint32_t avatar,uintptr_t state,const FieldStratagemSlot entries[32],unsigned count)
{
    const HfApi* api=HF_API(mod);
    const uintptr_t shared=optical_ptr(api,field_runtime_game+0x347CE50);
    const uintptr_t clock=optical_ptr(api,field_runtime_game+0x3326348);
    uint64_t now=0;
    if (!clock || api->read(clock+0x18,&now,8)) return;
    FieldHudOrder order={.state=state,.avatar=avatar,.source_count=count};
    uint32_t mission[32],core[32],extras[32];
    unsigned mission_count=0,core_count=0,extra_count=0;
    for (unsigned index=0;index<count;++index) {
        const uint32_t type=order.types[index]=entries[index].type;
        const HfStratagemSettings* def=tech_stratagem_row(mod,type);
        if (!def) continue;
        if (field_objective(type,def)) {
            uint64_t cool,arrival;
            memcpy(&cool,(const uint8_t*)&entries[index]+0x18,8);
            memcpy(&arrival,(const uint8_t*)&entries[index]+0x20,8);
            const uint32_t uses=field_uses(api,shared,def,entries[index].uses);
            /* A missing predicate leaves filtering to the original HUD. */
            if (field_native_available && !field_mission_ready(mod,avatar,state,index,def,uses,cool,arrival,now)) continue;
            mission[mission_count++]=index;
        } else if (field_selected_extra(type)) {
            if (extra_count<32) extras[extra_count++]=index;
        } else if (core_count<32) core[core_count++]=index;
    }
    order.count=mission_count+core_count+extra_count;
    if (order.count>32) order.count=32;
    unsigned out=0;
    for (unsigned i=0;i<mission_count && out<32;++i) order.slots[out++]=mission[i];
    for (unsigned i=0;i<core_count && out<32;++i) order.slots[out++]=core[i];
    for (unsigned i=0;i<extra_count && out<32;++i) order.slots[out++]=extras[i];
    order.page_count=0;
    unsigned offset=0;
    while (offset<mission_count+core_count && order.page_count<FIELD_HUD_MAX_PAGES) {
        order.page_offsets[order.page_count++]=offset;
        offset+=FIELD_HUD_PAGE_SIZE;
        if (offset>mission_count+core_count) offset=mission_count+core_count;
    }
    while (offset<order.count && order.page_count<FIELD_HUD_MAX_PAGES) {
        order.page_offsets[order.page_count++]=offset;
        offset+=FIELD_HUD_PAGE_SIZE;
        if (offset>order.count) offset=order.count;
    }
    if (!order.page_count) order.page_count=1;
    order.page_offsets[order.page_count]=order.count;
    AcquireSRWLockExclusive(&field_hud_order_lock);
    if (field_hud_order.avatar==avatar && field_hud_order.page<order.page_count) order.page=field_hud_order.page;
    const bool changed=memcmp(&order,&field_hud_order,sizeof(order))!=0;
    field_hud_order=order;
    ReleaseSRWLockExclusive(&field_hud_order_lock);
    if (changed) {
        bool probe=false,drill=false;
        for (unsigned i=0;i<count;++i) {
            probe|=order.types[i]==HF_STRATAGEM_SEISMIC_PROBE;
            drill|=order.types[i]==HF_STRATAGEM_PROSPECTING_DRILL;
        }
        api->log(mod,"HUD priority: avatar=%u total=%u visible=%u mission=%u core=%u extras=%u pages=%u granted_probe=%u granted_drill=%u",
            avatar,count,order.count,mission_count,core_count,extra_count,order.page_count,(unsigned)probe,(unsigned)drill);
    }
}

/* The game thread owns the selected page. A second HUD, observer, or
 * transiently missing widget can neither consume a key nor reset that page. */
static void field_hud_tick(HfMod* mod,uint32_t avatar,ULONGLONG now)
{
    const HfApi* api=HF_API(mod);
    if (!field_runtime_game) return;
    const bool new_avatar=field_mission_list_avatar!=avatar;
    if (new_avatar) {
        field_mission_list_avatar=avatar;
        memset(field_context_flags,0,sizeof(field_context_flags));
        field_hud_scan_at=0;
        AcquireSRWLockExclusive(&field_hud_order_lock);
        field_hud_order=(FieldHudOrder){0};
        ReleaseSRWLockExclusive(&field_hud_order_lock);
        atomic_store(&field_hud_indicator,0);
    }
    if (!avatar) {atomic_store(&field_hud_page_delta,0);return;}
    if (now>=field_hud_scan_at || atomic_load(&field_hud_page_delta)) {
        field_hud_scan_at=now+100;
        const uintptr_t state=field_stratagem_state(avatar);
        uint32_t count=0;FieldStratagemSlot entries[32];
        if (state && !api->read(state+0x788,&count,4) && count && count<=32 &&
            !api->read(state+0x188,entries,count*sizeof(*entries)))
            field_hud_refresh(mod,avatar,state,entries,count);
        else if (atomic_load(&field_hud_page_delta)) {
            static ULONGLONG next_log;
            if (now>=next_log) {
                next_log=now+1000;api->log(mod,"HUD page waiting: avatar=%u state=%u count=%u",avatar,(unsigned)!!state,count);
            }
        }
    }
}

/* Sample and consume in the same tick. The co-op callback can run before the
 * keyboard poll, so it must never discard a freshly pressed Ctrl+E. */
static void field_hud_input(HfMod* mod,bool ctrl)
{
    const bool reopen=atomic_exchange(&field_page_reopen,false);
    AcquireSRWLockExclusive(&field_hud_order_lock);
    const unsigned pages=field_hud_order.page_count;
    if (!ctrl || reopen) field_hud_order.page=0;
    const LONG delta=(pages || !ctrl)?atomic_exchange(&field_hud_page_delta,0):0;
    if (delta && ctrl && pages>1) {
        const int step=(int)(delta%(LONG)pages);
        field_hud_order.page=(unsigned)((int)field_hud_order.page+step+(int)pages)%pages;
    }
    const unsigned page=field_hud_order.page;
    const unsigned rows=pages?field_hud_order.page_offsets[page+1]-field_hud_order.page_offsets[page]:0;
    ReleaseSRWLockExclusive(&field_hud_order_lock);
    static ULONGLONG expect_at;
    if (delta) {
        HF_API(mod)->log(mod,"HUD page: %u/%u delta=%ld ctrl=%u rows=%u avatar=%u",
            page+1,pages,delta,(unsigned)ctrl,rows,field_mission_list_avatar);
        expect_at=GetTickCount64();
    }
    if (!ctrl) expect_at=0;
    if (expect_at && GetTickCount64()-expect_at>=350) {
        const uint32_t seen=atomic_load(&field_hud_indicator);
        if (atomic_load(&field_hud_render_at)<expect_at || (seen>>8)!=page+1)
            HF_API(mod)->log(mod,"HUD render unconfirmed: requested=%u/%u last=%u/%u fresh=%u",
                page+1,pages,seen>>8,seen&255,(unsigned)(atomic_load(&field_hud_render_at)>=expect_at));
        expect_at=0;
    }
}
