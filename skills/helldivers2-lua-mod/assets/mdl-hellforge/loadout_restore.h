#pragma once

typedef struct FieldRestoreU32 { uint32_t count,items[32]; } FieldRestoreU32;
typedef struct FieldRestoreU64 { uint64_t count,items[32]; } FieldRestoreU64;
typedef struct FieldRestoreU8 { uint32_t count;uint8_t items[32]; } FieldRestoreU8;
static HfMod* field_restore_mod;
static uintptr_t field_restore_return;
static uintptr_t (*field_restore_next)(void*,const FieldRestoreU32*,const FieldRestoreU32*,
    const FieldRestoreU64*,void*,const FieldRestoreU8*);

static uintptr_t field_restore(void* player,const FieldRestoreU32* types,const FieldRestoreU32* uses,
    const FieldRestoreU64* times,void* extra,const FieldRestoreU8* flags)
{
    /* 13620A0 serializes 32 live slots into temporaries containing only 16 slots.
     * Its 13632C0 consumer retains the original count. Never read the missing tail. */
    if (!types || types->count<=16 || (field_restore_return &&
        (uintptr_t)__builtin_return_address(0)!=field_restore_return))
        return field_restore_next(player,types,uses,times,extra,flags);
    const HfApi* api=HF_API(field_restore_mod);
    FieldRestoreU32 safe_types={0},safe_uses={0};
    FieldRestoreU64 safe_times={0};FieldRestoreU8 safe_flags={0};
    const unsigned count=types->count;
    bool recover=count<=32 && uses && times && flags;
    if (recover) {
        memcpy(safe_types.items,types->items,16*4);
        memcpy(safe_uses.items,uses->items,16*4);
        memcpy(safe_times.items,times->items,16*8);
        memcpy(safe_flags.items,flags->items,16);
        uint32_t live_count=0;
        recover=!api->read((uintptr_t)player+0x788,&live_count,4) && live_count==count;
        for (unsigned i=0;recover && i<16;++i) {
            uint32_t type=0;
            recover=!api->read((uintptr_t)player+0x188+i*0x30,&type,4) && type==safe_types.items[i];
        }
        const uintptr_t game=api->module_base("game.dll",NULL);
        const uintptr_t clock=optical_ptr(api,game+0x3326348);uint64_t now=0;
        recover=recover && clock && !api->read(clock+0x18,&now,8);
        for (unsigned i=16;recover && i<count;++i) {
            const uintptr_t entry=(uintptr_t)player+0x188+i*0x30;uint64_t deadline=0;
            recover=!api->read(entry,&safe_types.items[i],4) &&
                !api->read(entry+4,&safe_uses.items[i],4) &&
                !api->read(entry+9,&safe_flags.items[i],1) && !api->read(entry+0x18,&deadline,8) &&
                safe_types.items[i]<246 && tech_stratagem_row(field_restore_mod,safe_types.items[i]);
            safe_times.items[i]=deadline>now?deadline-now:0;
        }
    }
    unsigned kept=recover?count:16;
    if (!recover) {
        if (!uses || !times || !flags) kept=0;
        else {
            memcpy(safe_types.items,types->items,16*4);memcpy(safe_uses.items,uses->items,16*4);
            memcpy(safe_times.items,times->items,16*8);memcpy(safe_flags.items,flags->items,16);
        }
    }
    for (unsigned i=0;i<kept;++i)
        if (safe_types.items[i]>=246 || !tech_stratagem_row(field_restore_mod,safe_types.items[i])) {kept=i;break;}
    safe_types.count=safe_uses.count=safe_times.count=safe_flags.count=kept;
    static unsigned notices;
    if (notices++<8) api->log(field_restore_mod,"Loadout restore: %u entries, %u preserved; 16-slot temporary overread blocked",count,kept);
    return field_restore_next(player,&safe_types,&safe_uses,&safe_times,extra,&safe_flags);
}

static void field_restore_bind(HfMod* mod,HfEvent event,void* unused)
{
    (void)event;(void)unused;const HfApi* api=HF_API(mod);const uintptr_t game=api->module_base("game.dll",NULL);
    if (!game || !api->code_matches(game+0x11E82D0,"48 89 5C 24 08 4C 89 4C 24 20 4C 89 44 24 18") ||
        !api->code_matches(game+0x1362787,"41 8B B4 24 88 07 00 00") ||
        !api->code_matches(game+0x1363111,"8B 85 E0 04 00 00")) {
        api->log(mod,"Loadout restore: code identity mismatch; guard not installed");return;
    }
    field_restore_mod=mod;
    field_restore_return=game+0x1363628;
    if (api->hook(mod,game+0x11E82D0,(void*)field_restore,(void**)&field_restore_next))
        api->log(mod,"Loadout restore: hook failed");
    else api->log(mod,"Loadout restore: 32-slot live data recovery installed for native 16-slot temporaries");
}
