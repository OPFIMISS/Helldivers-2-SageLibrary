#pragma once

static bool composite_new_rows(HfMod* mod)
{
    const HfApi* api=HF_API(mod);
    const unsigned damages[]={CD_STORM_FOCUS,CD_FLAK,CD_SLUG};
    for (unsigned i=0;i<3;++i) {
        HfProjectileSettings* row=(HfProjectileSettings*)api->projectile_row(composite_rounds[4+i]);
        if (!row || row->type!=composite_rounds[4+i]) return false;
        row->damage=composite_damage[damages[i]];
        row->impact_explosion=0;row->expiry_explosion=0;
        row->pellet_count=i==1?10:1;
        if (i!=1) {row->velocity=1300;row->gravity=0;row->drag=0;row->lifetime=8;}
        if (i==2) row->penetration_slowdown=0;
    }
    return true;
}

static void composite_new_entities(HfMod* mod)
{
    const HfApi* api=HF_API(mod);
    for (unsigned i=2;i<COMPOSITE_COUNT;++i) {
        if (composite_entities_ready[i]) continue;
        uint32_t stride=0,pack_stride=0;
        HfProjectileWeapon weapon;HfDeposit pack;
        const uintptr_t weapon_row=api->component_record("ProjectileWeaponComponentData",composite_weapons[i],&stride);
        const uintptr_t pack_row=api->component_record("DepositComponentData",composite_packs[i],&pack_stride);
        const bool readable=weapon_row && stride==sizeof(weapon) && !api->read(weapon_row,&weapon,sizeof(weapon));
        const bool fed=pack_row && pack_stride==sizeof(pack) && !api->read(pack_row,&pack,sizeof(pack)) &&
            pack.assisted_reload_weapon==composite_weapons[i] && pack.capacity==(i==2?1000:COMPOSITE_RIPPER_CAPACITY);
        const unsigned state=!readable || !fed?1:
            weapon.projectile!=composite_rounds[i==2?0:5] || !weapon.infinite_ammo ||
                (i==3 && weapon.weapon_function_projectile_type)?2:3;
        if (state!=composite_entity_status[i]) {
            api->log(mod,"Composite %s entity state %u; private feed %u, projectile %u",
                i==2?"Storm":"Ripper",state,fed,readable?weapon.projectile:0);
            composite_entity_status[i]=state;
        }
        composite_entities_ready[i]=state==3;
    }
}

static bool composite_new_install(HfMod* mod,uint32_t heading)
{
    const HfApi* api=HF_API(mod);
    static const char* round_names[]={COMPOSITE_PREFIX"storm_focus",COMPOSITE_PREFIX"ripper_flak",COMPOSITE_PREFIX"ripper_slug"};
    const uint32_t donors[]={HF_PROJECTILE_LAS58_TALON,68,HF_PROJECTILE_APW1_ANTIMATERIEL_RIFLE};
    const unsigned damages[]={CD_STORM_FOCUS,CD_FLAK,CD_SLUG};
    for (unsigned i=0;i<3;++i) {
        const HfProjectile projectile={.size=sizeof(projectile),.base=donors[i],.name=round_names[i],
            .damage=composite_damage[damages[i]]};
        composite_rounds[4+i]=api->add_projectile(mod,&projectile);
        if (!composite_rounds[4+i]) return false;
    }
    static HfSet weapon_fields[2][10],pack_fields[2][5],rack_fields[2][3];
    static HfEntityDef weapons[2],packs[2],racks[2];
    static uint64_t payload[2][2];
    static const char* names[]={COMPOSITE_PREFIX"storm_weapon",COMPOSITE_PREFIX"ripper_weapon"};
    static const char* pack_names[]={COMPOSITE_PREFIX"storm_pack",COMPOSITE_PREFIX"ripper_pack"};
    static const char* rack_names[]={COMPOSITE_PREFIX"storm_rack",COMPOSITE_PREFIX"ripper_rack"};
    static const char* strat_names[]={COMPOSITE_PREFIX"storm",COMPOSITE_PREFIX"ripper"};
    static const char* titles[]={"“雷暴”复合兵装","“撕裂者”复合兵装"};
    static const char* pack_titles[]={"雷暴供能背包","撕裂者弹链背包"};
    static const char* descriptions[]={
        "由专属背包供能的重型电弧兵装。直接激发的电弧可连锁八个目标，未耗尽的电荷将返回已命中的敌人；蓄能模式发射高速激光弹，在落点释放强力电弧。收起武器后仍持续冷却。",
        "由专属弹链背包供弹的重型复合兵装。霰弹模式以十枚高穿甲弹丸扫清前方；狙击模式将十五发弹药集中为一枚高速二十毫米实心弹，贯穿装甲与后方目标。支持调节射速。"};
    static const char* icons[]={"liuli/field_support/icons/storm","liuli/field_support/icons/ripper"};
    static const HfCopy arc_sounds[]={HF_COPY_GROUP(HF_ENTITY_LAS58,ProjectileWeapon,firing_sounds),{0}};
    for (unsigned i=0;i<2;++i) {
        const unsigned kind=2+i,capacity=i?COMPOSITE_RIPPER_CAPACITY:1000;
        unsigned n=0;
        weapon_fields[i][n++]=(HfSet){HF_FIELD(ProjectileWeapon,projectile),HF_U32(composite_rounds[i?5:0])};
        weapon_fields[i][n++]=(HfSet){HF_FIELD(ProjectileWeapon,projectile_entity),HF_U64(0)};
        if (i) weapon_fields[i][n++]=(HfSet){HF_FIELD(ProjectileWeapon,weapon_function_projectile_type),HF_U32(0)};
        weapon_fields[i][n++]=(HfSet){HF_FIELD(ProjectileWeapon,infinite_ammo),HF_U8(1)};
        weapon_fields[i][n++]=(HfSet){HF_FIELD(WeaponData,horizontal_spread),HF_F32(i?400:0)};
        weapon_fields[i][n++]=(HfSet){HF_FIELD(WeaponData,vertical_spread),HF_F32(i?400:0)};
        /* A 50ms carrier cadence permits both 250ms and 300ms fire gates.
         * The actual Storm rates remain 240/200 RPM, not the carrier's 1200. */
        if (!i) for (unsigned slot=0;slot<3;++slot)
            weapon_fields[i][n++]=(HfSet){HF_FIELD_AT(ProjectileWeapon,fire_rate,slot),HF_F32(1200)};
        else weapon_fields[i][n++]=(HfSet){HF_FIELD(ProjectileWeapon,fire_single_audio_event),HF_U32(0x3B1A92BE)};
        weapons[i]=(HfEntityDef){.size=sizeof(HfEntityDef),.name=names[i],
            .base=HF_ENTITY_GL28_BELTFED_GRENADE_LAUNCHER,.own_all=1,.set=weapon_fields[i],
            .copy=i?NULL:arc_sounds,.title=titles[i],.designation="",.description=descriptions[i]};
        composite_weapons[kind]=api->register_entity(mod,&weapons[i]);
        if (!composite_weapons[kind]) return false;
        pack_fields[i][0]=(HfSet){HF_FIELD(Deposit,capacity),HF_U32(capacity)};
        pack_fields[i][1]=(HfSet){HF_FIELD(Deposit,start_amount),HF_I32(capacity)};
        pack_fields[i][2]=(HfSet){HF_FIELD(Deposit,refill_amount),HF_U32(i?100:1000)};
        pack_fields[i][3]=(HfSet){HF_FIELD(Deposit,assisted_reload_weapon),HF_U64(composite_weapons[kind])};
        /* Keep real native ammo-deposit/resupply records, without adding a key
         * to the already-full six-slot TwoPointChain table. Feeding is gated
         * by the actual worn private entity; neither needs an assisted reload. */
        packs[i]=(HfEntityDef){.size=sizeof(HfEntityDef),.name=pack_names[i],
            .base=i?HF_ENTITY_RECOILLESS_RIFLE_BACKPACK:HF_ENTITY_AUTOCANNON_BACKPACK,
            .model_from=HF_ENTITY_BELTFED_GRENADE_LAUNCHER_BACKPACK,
            .set=pack_fields[i],.title=pack_titles[i],.description="专用背包。必须穿戴后才能为配套复合兵装供弹或供能。"};
        composite_packs[kind]=api->register_entity(mod,&packs[i]);
        if (!composite_packs[kind]) return false;
        rack_fields[i][0]=(HfSet){HF_FIELD(HellpodRack,slot0_item),HF_U64(composite_weapons[kind])};
        rack_fields[i][1]=(HfSet){HF_FIELD(HellpodRack,slot1_item),HF_U64(composite_packs[kind])};
        racks[i]=(HfEntityDef){.size=sizeof(HfEntityDef),.name=rack_names[i],.base=ROCKET_RACK,
            .own_all=1,.set=rack_fields[i]};
        payload[i][0]=api->register_entity(mod,&racks[i]);payload[i][1]=ROCKET_POD;
        if (!payload[i][0]) return false;
        const HfStratagem stratagem={.size=sizeof(stratagem),.base=HF_STRATAGEM_GL28_BELTFED_GRENADE_LAUNCHER,
            .name=strat_names[i],.title=titles[i],.description=descriptions[i],.icon=icons[i],
            .code=i?"DLURDLRUL":"DLURULRDU",.cooldown=480,.uses=-1,
            .payload=payload[i],.payload_count=2,.package=0xF24CFA612428175B,
            .loads_item=i?HF_ITEM_APW1_ANTIMATERIEL_RIFLE:HF_ITEM_LAS58,
            .flags=HF_TRAIT_SUPPORT_WEAPON|HF_TRAIT_HELLPOD|HF_TRAIT_BACKPACK|
                HF_TRAIT_ARMOR_PIERCING|HF_TRAIT_CROWD_CONTROL,.selection_category=heading};
        composite_types[kind]=api->add_stratagem(mod,&stratagem);
        if (!composite_types[kind]) return false;
    }
    return true;
}
