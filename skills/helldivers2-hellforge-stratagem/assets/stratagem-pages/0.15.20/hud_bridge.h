/* Field Support 0.15.20, src/hud/optical_hud.h, inside tech_lua_menu. */
    if (index==40) {
        optical_lua.push(lua,field_value(FS_COMPOSITE_OPACITY)/100.0f);
        optical_lua.push(lua,field_value(FS_MODULE_OPACITY)/100.0f);
        const uint32_t hint=atomic_load(&tech_stratagem_gameplay) && GetTickCount64()-atomic_load(&field_hud_render_at)<180?
            atomic_load(&field_hud_indicator):0;
        optical_lua.push(lua,hint>>8);optical_lua.push(lua,hint&255);
        return 4;
    }
