/* Field Support 0.15.20, src/gameplay/extra_stratagems.h.
 * Excerpts for the keyboard observer and game thread. The ship editor is omitted. */
static _Atomic bool tech_stratagem_ctrl,tech_stratagem_gameplay;
static _Atomic uint32_t field_page_hook_down;
static _Atomic LONG field_hud_page_delta,field_page_hook_events,field_page_poll_events,field_page_last_key;
static void field_hud_input(HfMod* mod,bool ctrl);
static _Atomic bool field_page_reopen;

static void field_page_press(DWORD key,bool hook)
{
    atomic_store(&field_page_last_key,(LONG)key);
    atomic_fetch_add(&field_hud_page_delta,key=='E'?1:-1);
    if (hook) atomic_fetch_add(&field_page_hook_events,1);
    else atomic_fetch_add(&field_page_poll_events,1);
}

static bool tech_menu_keyboard(const KBDLLHOOKSTRUCT* key)
{
    static uint32_t swallowed,page_swallowed,down;
    if (key->flags&LLKHF_INJECTED) return false;
    const bool released=(key->flags&LLKHF_UP)!=0;
    if (key->vkCode==VK_CONTROL || key->vkCode==VK_LCONTROL || key->vkCode==VK_RCONTROL) {
        atomic_store(&tech_stratagem_ctrl,!released);
        if (released) atomic_store(&field_page_reopen,true);
    }
    if (key->vkCode=='Q' || key->vkCode=='E') {
        const uint32_t bit=key->vkCode=='E'?2u:1u;
        if (released) {
            down&=~bit;
            atomic_fetch_and(&field_page_hook_down,~bit);
            if (page_swallowed&bit) {page_swallowed&=~bit;return true;}
        } else {
            const bool first=!(down&bit);
            down|=bit;
            const bool capture=atomic_load(&tech_stratagem_gameplay) && atomic_load(&rocket_tv_foreground) &&
                !atomic_load(&rocket_tv_control) && (atomic_load(&tech_stratagem_ctrl) || (GetAsyncKeyState(VK_CONTROL)&0x8000));
            if (first && capture) {
                atomic_fetch_or(&field_page_hook_down,bit);
                field_page_press(key->vkCode,true);
                page_swallowed|=bit;
            }
            if ((page_swallowed&bit) && atomic_load(&rocket_tv_foreground)) return true;
        }
    }
    if (GetTickCount64()<atomic_load(&rocket_gameplay_input_until) &&
        tech_aux_keyboard && tech_aux_keyboard(key)) return true;
    const int keys[]={tech_menu_key,VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,VK_PRIOR,VK_NEXT,VK_DELETE,VK_RETURN,VK_ESCAPE,VK_TAB,'1','2','3','4','5','6','7','8','9','0','M'};
    unsigned index=22;
    for (unsigned i=0;i<22;++i) if (key->vkCode==(DWORD)keys[i]) {index=i;break;}
    if (index==22) return false;
    const uint32_t bit=1u<<index;
    if (key->flags&LLKHF_UP) {
        const bool consumed=(swallowed&bit)!=0;swallowed&=~bit;return consumed;
    }
    if (GetTickCount64()>=atomic_load(&tech_menu_capture_until)) {swallowed=0;return false;}
    if (swallowed&bit) return true;
    if (!index && !field_binding_allowed(FS_MENU_KEY)) return false;
    if (GetTickCount64()>=atomic_load(&tech_menu_capture_until) ||
        !atomic_load(&rocket_tv_foreground) || atomic_load(&rocket_tv_control)) return false;
    swallowed|=bit;atomic_fetch_or(&tech_menu_presses,bit);return true;
}

static uint32_t tech_ui_screen(HfMod* mod)
{
    uint32_t stack[6]={0};const HfApi* api=HF_API(mod);
    static uintptr_t game;
    if (!game) game=api->module_base("game.dll",NULL);
    const uintptr_t states=game?optical_ptr(api,game+0x347CE28):0;
    return states && !api->read(states+0x429C,stack,sizeof(stack)) && stack[5]>=1 && stack[5]<=5?
        stack[stack[5]-1]:UINT32_MAX;
}

static void tech_extra_tick(HfMod* mod)
{
    static bool was[22];
    static bool was_ship;
    static uint32_t page_keys_was;
    static bool last_gameplay,last_ctrl;
    static uint32_t previous_screen=UINT32_MAX;
    const int keys[]={tech_menu_key,VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,VK_PRIOR,VK_NEXT,VK_DELETE,VK_RETURN,VK_ESCAPE,VK_TAB,'1','2','3','4','5','6','7','8','9','0','M'};
    const uint32_t captured=atomic_exchange(&tech_menu_presses,0);
    bool pressed[22];
    rocket_tv_focus();
    for (unsigned i=0;i<22;++i) {
        const bool down=tech_key(keys[i]);
        pressed[i]=(captured&(1u<<i))!=0 || (!tech_extra_open && down&&!was[i]);was[i]=down;
    }
    AcquireSRWLockExclusive(&tech_menu_lock);
    const bool ship=HF_API(mod)->game_state(mod)==HF_STATE_SHIP;
    HfSession session={.role=HF_SESSION_JOINER};HF_API(mod)->session(mod,&session);
    if (session.role!=HF_SESSION_SOLO && tech_native_count && tech_native_commit(mod,NULL,0)) tech_native_pending=true;
    if (ship && session.role==HF_SESSION_SOLO && tech_native_pending && tech_extra_enabled && tech_extra_loaded &&
        !tech_extra_apply(mod,tech_extra_saved)) tech_extra_status=2;
    const uint32_t screen=tech_ui_screen(mod);
    /* A living mission avatar may survive the debrief/ship transition. Never
     * let its wheel or missile input observer consume loadout mouse events. */
    const bool gameplay=HF_API(mod)->game_state(mod)==HF_STATE_MISSION &&
        screen==UINT32_MAX && atomic_load(&rocket_tv_foreground);
    atomic_store(&rocket_gameplay_input_until,gameplay?GetTickCount64()+200:0);
    const bool paging=gameplay && !atomic_load(&rocket_tv_control);
    atomic_store(&tech_stratagem_gameplay,paging);
    const bool ctrl=atomic_load(&tech_stratagem_ctrl) || (GetAsyncKeyState(VK_CONTROL)&0x8000)!=0;
    const uint32_t held=((GetAsyncKeyState('Q')&0x8000)?1u:0u)|((GetAsyncKeyState('E')&0x8000)?2u:0u);
    /* A swallowed hook event may never enter the async key state. Poll even
     * when the hook is installed, excluding keys already taken by the hook. */
    const uint32_t fresh=held&~page_keys_was&~atomic_load(&field_page_hook_down);
    page_keys_was=held;
    if (paging && ctrl) {
        if (fresh&1) field_page_press('Q',false);
        if (fresh&2) field_page_press('E',false);
    }
    const bool changed=screen!=previous_screen;previous_screen=screen;
    const LONG hooked=atomic_exchange(&field_page_hook_events,0),polled=atomic_exchange(&field_page_poll_events,0);
    if (paging!=last_gameplay || (ctrl!=last_ctrl && !ship && atomic_load(&rocket_tv_foreground)))
        HF_API(mod)->log(mod,"HUD controls: gameplay=%u ctrl=%u screen=%u foreground=%u keyboard_hook=%u",
            (unsigned)paging,(unsigned)ctrl,screen,(unsigned)atomic_load(&rocket_tv_foreground),(unsigned)atomic_load(&rocket_keyboard_ready));
    last_gameplay=paging;last_ctrl=ctrl;
    if (hooked || polled) HF_API(mod)->log(mod,"HUD page input: key=%c hook=%ld poll=%ld ctrl=%u gameplay=%u pending=%ld",
        (char)atomic_load(&field_page_last_key),hooked,polled,(unsigned)ctrl,(unsigned)paging,atomic_load(&field_hud_page_delta));
    if (!paging) {
        atomic_store(&tech_stratagem_ctrl,false);
        atomic_store(&field_hud_page_delta,0);
        atomic_store(&field_page_reopen,true);
        atomic_store(&field_page_hook_down,0);
    }
    if (!ship) field_hud_input(mod,paging && ctrl);
    /* Close the ship panel independently of the mission keyboard observer. */
    if (!ship || !was_ship || changed || !atomic_load(&rocket_tv_foreground) || screen!=UINT32_MAX || atomic_load(&rocket_tv_control)) {
        if (!gameplay && tech_input_reset) tech_input_reset();
        if (changed || ship!=was_ship || tech_extra_open)
            HF_API(mod)->log(mod,"Input context: screen %u ship %u panel %u; gameplay capture %u",
                screen,(unsigned)ship,(unsigned)tech_extra_open,(unsigned)gameplay);
        was_ship=ship;
        atomic_store(&tech_menu_presses,0);
        atomic_store(&tech_menu_dx,0);atomic_store(&tech_menu_dy,0);
        atomic_store(&tech_menu_wheel,0);atomic_store(&tech_menu_click,false);
        tech_extra_open=false;tech_menu_publish();ReleaseSRWLockExclusive(&tech_menu_lock);return;
    }
    /* Ship-only editor continues here with tech_menu_lock held. */
    ReleaseSRWLockExclusive(&tech_menu_lock);
}
