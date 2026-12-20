#pragma once
/* hud module. */

typedef struct FieldStratagemSlot { uint32_t type,uses;uint8_t rest[40]; } FieldStratagemSlot;
static uintptr_t (*field_append_next)(void*,uint32_t,const FieldStratagemSlot*,uint32_t);
static uintptr_t (*field_sync_next)(void*,uintptr_t,uint32_t);
static uint32_t (*field_extra_stock)(void*,uint64_t,uint32_t,uint32_t);
static uintptr_t field_runtime_game;
static bool field_extra_solo(void);

/* Native +606C90 dereferences UINT32_MAX on a missing actor. The wheel has a
 * living avatar, while this map can contain its owning player actor instead. */
static uint64_t field_extra_peer(void* unused,uint32_t avatar)
{
    (void)unused;
    if (!avatar || avatar==UINT32_MAX || !field_runtime_game) return 0;
    const HfApi* api=HF_API(field_restore_mod);
    const uintptr_t players=optical_ptr(api,field_runtime_game+0x3326468);
    uint32_t count=0;uint64_t peer=0;
    OpticalPlayerLayout layout;
    if (!players || !optical_player_layout(field_restore_mod,field_runtime_game,&layout) || api->read(players+layout.count,&count,4) || count>layout.capacity) return 0;
    for (unsigned i=0;i<count;++i) {
        uint32_t life=0,network=UINT32_MAX;
        if (api->read(players+layout.peers+i*0x38,&peer,8) || !peer ||
            api->read(players+layout.life+i*0x38,&life,4) || life!=3 ||
            api->read(players+layout.network+i*0x20,&network,4) || network>=0x7FFF) continue;
        if (api->entity_of_network(field_restore_mod,network)==avatar) return peer;
    }
    return 0;
}

static uintptr_t field_stratagem_state(uint32_t avatar)
{
    if (!avatar || !field_runtime_game) return 0;
    const HfApi* api=HF_API(field_restore_mod);
    const uint64_t peer=field_extra_peer(NULL,avatar);
    if (!peer) return 0;
    const uintptr_t manager=optical_ptr(api,field_runtime_game+0x347CE50);
    uint32_t count=0;
    if (!manager || api->read(manager+0x2D200,&count,4) || count>32) return 0;
    for (unsigned i=0;i<count;++i) {
        const uintptr_t record=manager+(uintptr_t)i*0x1690;uint64_t id=0;
        if (!api->read(record,&id,8) && id==peer) return record+0x38;
    }
    return 0;
}

static bool field_selected_extra(uint32_t type)
{
    const HfStratagemSettings* row=tech_stratagem_row(field_restore_mod,type);
    if (!row || !tech_extra_enabled) return false;
    for (unsigned i=0;i<TECH_EXTRA_SLOTS;++i) if (tech_extra_saved[i]==row->stable_id) return true;
    return false;
}

static void (*field_list_update_next)(void*,float,uint32_t,float);
static void (*field_item_update_next)(void*,float,uint32_t,void*,float,float);
static uint8_t (*field_native_available)(const void*,const void*,uint32_t);

#define FIELD_HUD_PAGE_SIZE 16
#define FIELD_HUD_MAX_PAGES 4
typedef struct FieldHudOrder {
    uintptr_t state;
    uint32_t avatar,source_count,count,slots[32],types[32];
    uint32_t page,page_count,page_offsets[FIELD_HUD_MAX_PAGES+1];
} FieldHudOrder;
static SRWLOCK field_hud_order_lock=SRWLOCK_INIT;
static FieldHudOrder field_hud_order;
static _Atomic uint32_t field_hud_indicator;
static _Atomic ULONGLONG field_hud_render_at;

typedef struct FieldHudFrame {
    uint8_t* list;
    FieldHudOrder order;
    unsigned rows,actual_count;
    bool matched,same_state;
} FieldHudFrame;
static _Thread_local FieldHudFrame* field_hud_frame;

/* The list passes its actual PlayerHistory record as argument four. Its
 * displayed actor is not necessarily the living entity used by optical_avatar.
 * Bind only this list's own rows, before the game updates each one once. */
static void field_item_update(void* item,float dt,uint32_t shown,void* state,float width,float alpha)
{
    FieldHudFrame* frame=field_hud_frame;
    uint8_t* widget=(uint8_t*)item;
    if (!frame || !state || frame->rows>=16 || widget!=frame->list+0x110+frame->rows*0x3760) {
        field_item_update_next(item,dt,shown,state,width,alpha);return;
    }
    const FieldHudOrder* order=&frame->order;
    const unsigned row=frame->rows++;
    if (!row) {
        uint32_t count;memcpy(&count,(uint8_t*)state+0x788,4);
        frame->actual_count=count;
        frame->same_state=order->state==(uintptr_t)state;
        frame->matched=frame->same_state && order->source_count==count && count<=32 &&
            order->page<order->page_count;
        for (unsigned i=0;frame->matched && i<count;++i) {
            uint32_t type;memcpy(&type,(uint8_t*)state+0x188+i*0x30,4);
            if (type!=order->types[i]) frame->matched=false;
        }
    }
    uint32_t slot=row;
    bool empty=false;
    if (frame->matched) {
        const unsigned index=order->page_offsets[order->page]+row;
        empty=index>=order->page_offsets[order->page+1];
        if (!empty) slot=order->slots[index];
    }
    uint32_t previous;memcpy(&previous,widget+0x3748,4);
    /* Native row update checks index >= count before touching any slot. Use
     * that path for blank rows, then restore their normal physical indices. */
    const uint32_t input=empty?order->source_count:slot;
    uint32_t old_type;memcpy(&old_type,widget+0x374C,4);
    const bool changed=empty?old_type!=0:previous!=slot || (frame->matched && old_type!=order->types[slot]);
    if (changed) {
        memset(widget+0x3700,0,8);
        widget[0x36F1]=1;
    }
    memcpy(widget+0x3748,&input,4);
    memcpy(widget+0x1C78,&slot,4); /* icon at +0x7C0, its index at +0x14B8 */
    field_item_update_next(item,dt,shown,state,width,alpha);
    if (empty) memcpy(widget+0x3748,&row,4);
    if (changed) memset(widget+0x3700,0,8);
}

static void field_list_update(void* list,float dt,uint32_t shown,float alpha)
{
    FieldHudFrame frame={.list=(uint8_t*)list};
    AcquireSRWLockShared(&field_hud_order_lock);
    frame.order=field_hud_order;
    ReleaseSRWLockShared(&field_hud_order_lock);
    FieldHudFrame* outer=field_hud_frame;
    field_hud_frame=&frame;
    field_list_update_next(list,dt,shown,alpha);
    field_hud_frame=outer;
    const FieldHudOrder* order=&frame.order;
    if (!list || !order->page_count) return;
    const ULONGLONG now=GetTickCount64();
    const bool open=frame.list[0x37710]!=0;
    static _Thread_local ULONGLONG next_miss;
    if (!frame.matched || frame.rows!=16) {
        if (open && now>=next_miss) {
            next_miss=now+3000;
            HF_API(field_restore_mod)->log(field_restore_mod,
                "HUD render skipped: shown=%u avatar=%u rows=%u local_record=%u count=%u expected=%u map=%u",
                shown,order->avatar,frame.rows,(unsigned)frame.same_state,frame.actual_count,order->source_count,(unsigned)frame.matched);
        }
        return;
    }
    /* The native list owns both position targets and the slide animation.
     * X=0 is the retracted target. Moving a row after its update cancels the
     * game's opening motion even when its eligibility bit is already set. */
    if (!open) return;
    const uint32_t indicator=((order->page+1)<<8)|order->page_count;
    const ULONGLONG last=atomic_exchange(&field_hud_render_at,now);
    const uint32_t old=atomic_exchange(&field_hud_indicator,indicator);
    static _Atomic ULONGLONG sample_at;
    const bool opening=now-last>250 || old!=indicator;
    if (opening) atomic_store(&sample_at,now+300);
    ULONGLONG due=atomic_load(&sample_at);
    const bool settled=due && now>=due && atomic_compare_exchange_strong(&sample_at,&due,0);
    if (!opening && !settled) return;
    const unsigned start=order->page_offsets[order->page];
    const unsigned length=order->page_offsets[order->page+1]-start;
    unsigned bound=0,pos=0;
    char ids[128]={0};
    float xy[2]={0},target[2]={0},opacity=0;
    for (unsigned row=0;row<length && row<16;++row) {
        const uint8_t* widget=frame.list+0x110+row*0x3760;
        if (!widget[0x36F0]) continue;
        uint32_t type;memcpy(&type,widget+0x374C,4);
        if (!bound) {
            memcpy(xy,widget+4,8);memcpy(target,widget+0x3738,8);
            memcpy(&opacity,widget+0x44,4);
        }
        if (pos+12<sizeof(ids)) pos+=(unsigned)snprintf(ids+pos,sizeof(ids)-pos,"%s%u",bound?",":"",type);
        ++bound;
    }
    HF_API(field_restore_mod)->log(field_restore_mod,
        "HUD render: %s shown=%u avatar=%u page=%u/%u rows=%u bound=%u first=(%.1f,%.1f) open_target=(%.1f,%.1f) alpha=%.2f types=[%s]",
        settled?"settled":"opening",shown,order->avatar,order->page+1,order->page_count,length,bound,
        xy[0],xy[1],target[0],target[1],opacity,ids);
}

static bool field_extra_solo(void)
{
    return true; /* Native list capacity is local, independent of session role. */
}

static uintptr_t field_sync(void* manager,uintptr_t peer,uint32_t avatar)
{
    const HfApi* api=HF_API(field_restore_mod);
    const uintptr_t state=field_stratagem_state(avatar);
    uint32_t count=0;
    if (!state || api->read(state+0x788,&count,4))
        return field_sync_next(manager,peer,avatar);
    if (count>32) return 0;
    if (count<=16) return field_sync_next(manager,peer,avatar);
    /* Legacy RPC serialization has fixed 16-element stack arrays.
     * Protect all roles, including lists extended by another mod. */
    const uint32_t bounded=16;
    if (api->write(state+0x788,&bounded,4)) return 0;
    const uintptr_t result=field_sync_next(manager,peer,avatar);
    uint32_t current=0;
    if (!api->read(state+0x788,&current,4) && current==bounded) api->write(state+0x788,&count,4);
    return result;
}

static uintptr_t field_append(void* manager,uint32_t avatar,const FieldStratagemSlot* entries,uint32_t amount)
{
    const HfApi* api=HF_API(field_restore_mod);
    const uintptr_t state=field_extra_solo()?field_stratagem_state(avatar):0;
    uint32_t count=0;
    if (!state || !entries || !amount || api->read(state+0x788,&count,4))
        return field_append_next(manager,avatar,entries,amount);
    if (amount>32 || count>32) return 0;
    FieldStratagemSlot incoming[32],added[32]={0};unsigned length=0;
    if (api->read((uintptr_t)entries,incoming,amount*sizeof(*entries))) return 0;
    /* Free grants can carry a fixed base stock. Our selected extras must use
     * the same peer/ship-upgrade resolver as the four ordinary loadout slots. */
    for (unsigned i=0;i<amount;++i) if (field_coop_extra_selected(avatar,incoming[i].type)) incoming[i].rest[0]=0;
    uint32_t existing[32]={0};
    for (unsigned i=0;i<count;++i)
        if (api->read(state+0x188+i*0x30,&existing[i],4)) return 0;
    for (unsigned i=0;i<amount;++i) {
        if (!incoming[i].type) continue;
        bool duplicate=false;
        for (unsigned j=0;j<count;++j) duplicate|=existing[j]==incoming[i].type;
        for (unsigned j=0;j<length;++j) duplicate|=added[j].type==incoming[i].type;
        if (duplicate && (incoming[i].type==49 || field_coop_extra_selected(avatar,incoming[i].type))) continue;
        if (!tech_stratagem_row(field_restore_mod,incoming[i].type) || count+length>=32) {
            api->log(field_restore_mod,"Extra mission grant refused: %u existing, %u requested; limit 32",count,amount);
            return 0;
        }
        FieldStratagemSlot* slot=&added[length++];slot->type=incoming[i].type;
        slot->rest[1]=incoming[i].rest[1];
        if (incoming[i].rest[0]) slot->uses=incoming[i].uses;
        else {
            const uintptr_t inventory=optical_ptr(api,field_runtime_game+0x33264F8);
            if (!inventory) return 0;
            const uint64_t peer=field_extra_peer(NULL,avatar);
            if (!peer) return 0;
            slot->uses=field_extra_stock((void*)inventory,peer,slot->type,0);
        }
    }
    if (!length) return 0;
    if (count+length<=16) {
        FieldStratagemSlot native[32];unsigned n=0;
        for (unsigned i=0;i<amount;++i) {
            bool kept=false;
            for (unsigned j=0;j<length;++j) kept|=added[j].type==incoming[i].type;
            if (!kept) continue;
            bool repeated=false;
            if (incoming[i].type==49 || field_coop_extra_selected(avatar,incoming[i].type))
                for (unsigned j=0;j<n;++j) repeated|=native[j].type==incoming[i].type;
            if (!repeated) native[n++]=incoming[i];
        }
        return field_append_next(manager,avatar,native,n);
    }
    const uint32_t total=count+length;
    if (api->write(state+0x188+count*0x30,added,length*sizeof(*added)) ||
        api->write(state+0x788,&total,4)) return 0;
    static unsigned notices;
    if (notices++<16) api->log(field_restore_mod,
        "Extra mission grant: %u -> %u entries; native slot-15 overwrite bypassed (first type %u)",count,total,added[0].type);
    const uintptr_t system=optical_ptr(api,field_runtime_game+0x33266D0);
    return field_sync((void*)system,UINTPTR_MAX,avatar);
}

static void field_extra_runtime_bind(HfMod* mod,HfEvent event,void* user)
{
    (void)event;(void)user;const HfApi* api=HF_API(mod);
    const uintptr_t game=api->module_base("game.dll",NULL);
    if (!game || !api->code_matches(game+0x66F190,"48 89 5C 24 20 48 89 4C 24 08") ||
        !api->code_matches(game+0x66F28E,"83 FD 10 41 0F 43 ED") ||
        !api->code_matches(game+0x66FBF0,"4C 8B DC 55 53 41 54") ||
        !api->code_matches(game+0x66F204,"4C 8B 0D 45 DC E0 02") ||
        !api->code_matches(game+0x66F2BE,"48 8B 0D 33 72 CB 02")) {
        api->log(mod,"Extra mission grant: native code mismatch; not installed");return;
    }
    field_restore_mod=mod;field_runtime_game=game;
    field_extra_stock=(void*)(game+0x879550);
    if (api->code_matches(game+0x66C920,"48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 41 54 41 55 41 56 41 57 48 83 EC 70") &&
        api->code_matches(game+0x66D8F1,"48 8B 35 D8 8D CB 02") &&
        api->code_matches(game+0x1837641,"48 8B 0D 88 F0 AE 01 49 8B D5 E8 D0 52 E3 FE"))
        field_native_available=(void*)(game+0x66C920);
    api->log(mod,"Mission context: native availability %s (game+66C920)",field_native_available?"ready":"signature mismatch");
    const FieldHook runtime_hooks[]={
        {game+0x66FBF0,(void*)field_sync,(void**)&field_sync_next,0},
        {game+0x66F190,(void*)field_append,(void**)&field_append_next,0}};
    if (!field_hook_group(mod,runtime_hooks,2)) {
        api->log(mod,"Extra mission grant: hook installation failed");return;
    }
    api->log(mod,"Extra mission grant: 32 live slots and bounded legacy sync enabled");
    /* Only 16 widgets exist. Both passes of the original layout must stay
     * within those widgets even with the separately expanded 32-slot record. */
    if (!api->code_matches(game+0x1834A10,"40 53 55 56 57 41 56") ||
        !api->code_matches(game+0x1834D2F,"41 BC 10 00 00 00") ||
        !api->code_matches(game+0x1834DC2,"41 BD") ||
        !api->code_matches(game+0x1834E80,"41 8D 45") ||
        !api->code_matches(game+0x1836510,"4D 85 C9 0F 84 AD 23 00 00") ||
        !api->code_matches(game+0x1836582,"45 8B B7 48 37 00 00 44 3B B7 88 07 00 00 0F 82") ||
        !api->code_matches(game+0x1835DAE,"49 8D 8F C0 07 00 00") ||
        !api->code_matches(game+0x1839572,"89 81 B8 14 00 00")) {
        api->log(mod,"HUD pages disabled: native row or layout signature mismatch");return;
    }
    uint32_t first=0;uint8_t second=0;
    const uint32_t visible=16;
    const uint8_t rows=16;
    if (api->read(game+0x1834DC4,&first,4) || (first!=16 && first!=32) ||
        api->read(game+0x1834E83,&second,1) || (second!=16 && second!=32) ||
        (first==32 && api->write(game+0x1834DC4,&visible,4)) ||
        (second==32 && api->write(game+0x1834E83,&rows,1))) {
        api->log(mod,"HUD pages disabled: layout bounds unavailable (%u,%u)",first,(unsigned)second);return;
    }
    const FieldHook hud_hooks[]={
        {game+0x1836510,(void*)field_item_update,(void**)&field_item_update_next,0},
        {game+0x1834A10,(void*)field_list_update,(void**)&field_list_update_next,0}};
    if (!field_hook_group(mod,hud_hooks,2)) {
        api->log(mod,"HUD pages disabled: row/list hook refused");return;
    }
    api->log(mod,"Native stratagem HUD: Ctrl+Q/E native positioning, layout=%u/%u -> 16/16, live slots=32",first,(unsigned)second);
}
