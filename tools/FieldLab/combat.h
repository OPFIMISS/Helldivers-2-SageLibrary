#ifdef LAB_COMBAT
static int lab_read(uintptr_t ptr,void* out,size_t size)
{
    if (!ptr || !out) return 1;
    memcpy(out,(const void*)ptr,size);return 0;
}
static int lab_write(uintptr_t ptr,const void* data,size_t size)
{
    if (!ptr || !data) return 1;
    memcpy((void*)ptr,data,size);return 0;
}
static void lab_rows(HfMod* mod)
{
    fixture.read=lab_read;fixture.write=lab_write;
    for(unsigned i=0;i<CD_COUNT;i++) {
        composite_damage[i]=i+1;damage_rows[i+1].id=i+1;
    }
    damage_count=CD_COUNT;
    damage_rows[CD_SPRAY+1].status_1_type=HF_STATUS_FIRE_PANIC;
    damage_rows[CD_SPRAY+1].status_1_strength=7;
    CHECK(composite_damage_rows(mod));
    HfExplosionSettings src[3]={0};
    src[2].shrapnel_count=11;src[2]._unknown_00[0]=32;
    ((unsigned char*)&src[2])[140]=0x5a;
    rocket_blast_table=rocket_blast_view;
    rocket_blast_view[41]=(uintptr_t)&src[0];rocket_blast_view[154]=(uintptr_t)&src[1];
    rocket_blast_view[HF_EXPLOSION_G8_IMMOLATION_DETONATION]=(uintptr_t)&src[2];
    for(unsigned i=0;i<6;i++)rocket_blast_types[8+i]=800+i;
    projectile_count=7;
    for(unsigned i=0;i<7;i++) {
        if (i==3) continue;
        composite_rounds[i]=i+1;projectile_rows[i+1].type=i+1;
        projectile_rows[i+1].lifetime_variance=1;
        projectile_rows[i+1].velocity=450;
    }
    CHECK(composite_payload_rows(mod) && composite_new_rows(mod));
    CHECK(src[2].shrapnel_count==11 && ((unsigned char*)&src[2])[140]==0x5a);
}
static void lab_flame(HfMod* mod)
{
    lab_rows(mod);
    HfSprayWeapon donor={.damage=17},copy=donor;
    HfDamageInfo* d=&damage_rows[composite_damage[CD_SPRAY]];
    CHECK(!composite_bind_spray(&fixture,(uintptr_t)&donor,(uintptr_t)&donor,sizeof(donor),d->id));
    CHECK(!composite_bind_spray(&fixture,(uintptr_t)&copy,(uintptr_t)&donor,0,d->id));
    copy.projectile=38;
    CHECK(!composite_bind_spray(&fixture,(uintptr_t)&copy,(uintptr_t)&donor,sizeof(copy),d->id));
    copy=donor;
    CHECK(composite_bind_spray(&fixture,(uintptr_t)&copy,(uintptr_t)&donor,sizeof(copy),d->id));
    CHECK(copy.damage==d->id && copy.projectile==0 && donor.damage==17 && !copy.link_radius);
    CHECK(d->standard_damage==5 && d->durable_damage==5 && d->push_force==180 && d->stagger==65 && d->demolition==30);
    CHECK(d->status_1_type==HF_STATUS_FIRE_PANIC && d->status_1_strength==7);
    const HfProjectileSettings* shot=&projectile_rows[composite_rounds[2]];
    const HfExplosionSettings* burst=rocket_blast_row(10);
    CHECK(shot->damage==composite_damage[CD_NONE] && !shot->arming_distance && !shot->ricochets);
    CHECK(shot->impact_explosion==rocket_blast_id(433) && !shot->expiry_explosion);
    CHECK(burst->damage==composite_damage[CD_BURST] && burst->shrapnel_count==11);
    CHECK(((const unsigned char*)burst)[140]==0x5a && burst->outer_radius==3.5f);
    CHECK(damage_rows[burst->damage].standard_damage==320);
    printf("spray=%u push=%u stagger=%u demo=%u G8=32 impact=%u\n",copy.projectile,d->push_force,d->stagger,d->demolition,shot->impact_explosion);
}
static void lab_ammo(void)
{
    for(unsigned n=0;n<=400;++n) {
        CHECK(composite_display_amount(COMPOSITE_FLAME,false,true,n,0)==n);
        CHECK(composite_display_amount(COMPOSITE_FLAME,false,false,n,0)==0);
        CHECK(composite_display_amount(COMPOSITE_FLAME,true,true,n,0)==400);
        if(n>=COMPOSITE_FLAME_AMMO_PER_SHOT)
            CHECK(composite_display_amount(COMPOSITE_FLAME,false,true,n-COMPOSITE_FLAME_AMMO_PER_SHOT,0)==n-12);
    }
    TwinCell cell={0};
    CHECK(twin_pulse(&cell,TWIN_DISCHARGE,false)==TWIN_DISCHARGE && cell.spent);
    twin_magazine(&cell,1);CHECK(cell.spent);
    twin_magazine(&cell,0);CHECK(cell.spent && cell.saw_empty);
    twin_magazine(&cell,1);CHECK(!cell.spent && !cell.saw_empty && cell.heat==0);
    for (unsigned n=0;n<48;n++) CHECK(twin_pulse(&cell,TWIN_PLASMA,false)==TWIN_PLASMA);
    CHECK(cell.spent && !twin_allowed(&cell,TWIN_SAFE));
    CHECK(composite_ripper_cost(0)==1 && composite_ripper_cost(1)==12);
    CHECK(composite_display_amount(COMPOSITE_RIPPER,true,false,0,0)==200);
    CHECK(composite_display_amount(COMPOSITE_RIPPER,false,true,188,0)==188);
    CHECK(composite_display_amount(COMPOSITE_THUNDER,false,true,65535,42.1f)==57);
    CHECK(composite_display_amount(COMPOSITE_STORM,false,true,10,NAN)==0);
    CHECK(composite_display_amount(COMPOSITE_STORM,false,false,10,0)==0);
    CHECK(composite_display_amount(COMPOSITE_STORM,false,true,10,100)==0);
}
static void lab_lifetime(HfMod* mod)
{
    install_fixture(mod);
    CHECK(lab_flight_valid(&projectile_rows[nova_direct]) && lab_flight_valid(&projectile_rows[nova_probe]));
    CHECK(projectile_rows[nova_direct].velocity*projectile_rows[nova_direct].lifetime>=NOVA_RANGE-.1f);
    lab_rows(mod);
    for(unsigned i=0;i<7;i++)if(i!=3)CHECK(lab_flight_valid(&projectile_rows[composite_rounds[i]]));
    HfProjectileSettings bad={0};
    CHECK(!lab_flight_valid(&bad));bad.lifetime=NAN;CHECK(!lab_flight_valid(&bad));
    bad.lifetime=1;bad.lifetime_variance=1;CHECK(!lab_flight_valid(&bad));
    bad.lifetime_variance=.25f;CHECK(lab_flight_valid(&bad));
}
#endif
