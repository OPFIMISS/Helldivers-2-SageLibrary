/* Field Support 0.15.9, src/hud/optical_hud.h. Requires the host Lua bindings and module state. */
static void tech_lua_unit(OpticalLua* lua,uint32_t unit)
{
    if (unit) optical_lua.pointer(lua,(void*)((uintptr_t)unit<<2));
    else optical_lua.nil(lua);
}

static int mobility_lua_poll(OpticalLua* lua)
{
    const double request=optical_lua.number(lua,1);
    if (!isfinite(request) || request<0 || request>4 || request!=floor(request)) return 0;
    AcquireSRWLockShared(&mobility_lock);
    if (request==3 || request==4) {
        const double ticket=optical_lua.number(lua,2),mask=optical_lua.number(lua,3);
        const double right=optical_lua.number(lua,4),left=optical_lua.number(lua,5);
        const ULONGLONG now=GetTickCount64();
        if (ticket && ticket==mobility_pose_counter && mobility_pose_until && mask>=0 && mask<=3 &&
            !mobility_flight_started && now<=mobility_pose_until+1000 && isfinite(right) && isfinite(left)) {
            const float view=now-atomic_load(&rocket_camera_at)<180?atomic_load(&rocket_camera[5]):9.f;
            if (request==3) {
                FIELD_NOTE(50,mask!=3,"jump.pose_events","ticket=%u jump_done=%u land_light=%u item=%u dz_RL=%.2f/%.2f view_z=%.2f",
                    (unsigned)ticket,(unsigned)mask&1,((unsigned)mask>>1)&1,rocket_weapon,right,left,view);
                atomic_store(&mobility_pose_sample_at,now+400);
            } else {
                FIELD_NOTE(51,0,"jump.pose_result","ticket=%u item=%u dz_RL=%.2f/%.2f view_z=%.2f",
                    (unsigned)ticket,rocket_weapon,right,left,view);
            }
        }
        ReleaseSRWLockShared(&mobility_lock);return 0;
    }
    if (request==2) {
        const double serial=optical_lua.number(lua,2),result=optical_lua.number(lua,3);
        if (isfinite(serial) && serial==mobility_serial && mobility_command && (result==0 || result==1)) {
            atomic_store(&mobility_ack_result,(uint32_t)result);
            atomic_store(&mobility_ack_serial,mobility_serial);
        }
        ReleaseSRWLockShared(&mobility_lock);return 0;
    }
    if (request==0) {
        optical_lua.push(lua,mobility_jump_left);optical_lua.push(lua,mobility_warp_heat);
        optical_lua.boolean(lua,tech_module_installed(5));optical_lua.boolean(lua,tech_module_installed(6));
        optical_lua.push(lua,field_value(FS_MOBILITY_INPUT));optical_lua.push(lua,field_value(FS_MOBILITY_PRIORITY));
        ReleaseSRWLockShared(&mobility_lock);return 6;
    }
    const uint32_t command=mobility_command;
    const ULONGLONG sample_at=atomic_load(&mobility_pose_sample_at);
    if (!command && (atomic_load(&mobility_pose_ticket) || (sample_at && GetTickCount64()>=sample_at))) {
        const uint32_t ticket=sample_at?(atomic_exchange(&mobility_pose_sample_at,0)?mobility_pose_counter:0):
            atomic_exchange(&mobility_pose_ticket,0);
        if (ticket && GetTickCount64()<=(sample_at?sample_at+350:mobility_pose_until) && !mobility_flight_started &&
            mobility_exit_body==mobility_body && mobility_exit_owner==mobility_wearer &&
            optical_alive(mobility_body) && tech_module_installed(5) &&
            HF_API(optical_gui_mod)->game_state(optical_gui_mod)==HF_STATE_MISSION &&
            optical_entity_unit(HF_API(optical_gui_mod),(uintptr_t)hf_global_EntityManager(optical_gui_mod),mobility_wearer,NULL)==mobility_body) {
            optical_lua.push(lua,ticket);optical_lua.push(lua,sample_at?4:3);tech_lua_unit(lua,mobility_body);
            ReleaseSRWLockShared(&mobility_lock);return 3;
        }
    }
    if (!command || GetTickCount64()-mobility_started>1000 ||
        HF_API(optical_gui_mod)->game_state(optical_gui_mod)!=HF_STATE_MISSION) {ReleaseSRWLockShared(&mobility_lock);return 0;}
    optical_lua.push(lua,mobility_serial);optical_lua.push(lua,command);tech_lua_unit(lua,mobility_body);
    for (unsigned j=0;j<3;++j) optical_lua.push(lua,mobility_forward[j]);
    ReleaseSRWLockShared(&mobility_lock);return 6;
}
