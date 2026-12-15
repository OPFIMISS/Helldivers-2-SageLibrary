#include "field_support.c"

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr,"runtime.c:%d %s\n",__LINE__,#condition);exit(1); } } while (0)
#define CAPACITY 32

static HfDamageInfo damage_rows[CAPACITY];
static HfExplosionSettings explosion_rows[CAPACITY];
static HfProjectileSettings projectile_rows[CAPACITY];
static HfWeaponCharge charge_record;
static unsigned damage_count,explosion_count,projectile_count,beam_count,entity_count,stratagem_count;
static HfEventCallback projectiles_ready;
static HfListener probe_callback;
static const char* mod_path;
static uint32_t session_role;
static bool refuse_projectile;

static const char* fixture_folder(HfMod* mod) {return mod_path;}
static const char* fixture_build(void) {return "25480438";}
static uintptr_t missing_function(HfMod* mod,const char* name) {return 0;}
static void fixture_session(HfMod* mod,HfSession* session) {session->role=session_role;}
static void fixture_log(HfMod* mod,const char* format,...)
{
    va_list args;
    va_start(args,format);
    vprintf(format,args);
    va_end(args);
    puts("");
}
static uint32_t add_damage(HfMod* mod,const HfDamage* row)
{
    CHECK(row->name && ++damage_count<CAPACITY);
    damage_rows[damage_count].id=damage_count;
    return damage_count;
}
static uint32_t add_projectile(HfMod* mod,const HfProjectile* row)
{
    if (refuse_projectile) return 0;
    CHECK(row->damage && row->damage<=damage_count && ++projectile_count<CAPACITY);
    projectile_rows[projectile_count].type=projectile_count;
    projectile_rows[projectile_count].damage=row->damage;
    return projectile_count;
}
static uint32_t add_beam(HfMod* mod,const HfBeam* row)
{
    CHECK(row->damage && row->damage<=damage_count && row->radius>0 && row->length>0);
    return ++beam_count;
}
static uint32_t add_explosion(HfMod* mod,const HfExplosion* row)
{
    CHECK(row->damage && row->damage<=damage_count && ++explosion_count<CAPACITY);
    return explosion_count;
}
static uintptr_t lookup_damage(uint32_t id) {return id && id<=damage_count?(uintptr_t)&damage_rows[id]:0;}
static uintptr_t lookup_projectile(uint32_t id) {return id && id<=projectile_count?(uintptr_t)&projectile_rows[id]:0;}
static uintptr_t lookup_explosion(uint32_t id) {return id && id<=explosion_count?(uintptr_t)&explosion_rows[id]:0;}
static uintptr_t lookup_beam(uint32_t id) {return id && id<=beam_count?(uintptr_t)&beam_count:0;}
static HfRef add_entity(HfMod* mod,const HfEntity* entity)
{
    CHECK(entity->name && entity->base);
    return ++entity_count;
}
static int set_field(HfMod* mod,HfRef ref,const HfField* field,const HfValue* value)
{
    CHECK(ref && field && value);
    return 0;
}
static uint32_t add_stratagem(HfMod* mod,const HfStratagem* stratagem)
{
    CHECK(stratagem->payload_count==2 && stratagem->payload[0] && stratagem->payload[1]);
    CHECK(stratagem->selection_category==12 && stratagem->code && strlen(stratagem->code)<=9);
    return ++stratagem_count;
}
static void* lookup_record(HfMod* mod,HfRef ref,const char* name,uint32_t build,uint32_t size)
{
    if (ref!=nova_weapon[0] || strcmp(name,"WeaponChargeComponentData") || size!=sizeof(charge_record)) return NULL;
    return &charge_record;
}
static int on_event(HfMod* mod,HfEvent event,HfEventCallback callback,void* context)
{
    if (event==HF_EVENT_PROJECTILES_READY) projectiles_ready=callback;
    return 0;
}
static int on_tick(HfMod* mod,HfTickCallback callback,void* context) {return callback!=NULL;}
static int subscribe(HfMod* mod,uint32_t kind,HfListener callback,void* context,int32_t priority)
{
    if (kind==HF_ON_EXPLOSION) probe_callback=callback;
    return callback!=NULL;
}
static HfApi fixture={
    .build_id=fixture_build,.function=missing_function,
    .size=sizeof(HfApi),.version=HF_MOD_SDK_VERSION,.mod_folder=fixture_folder,.session=fixture_session,.log=fixture_log,
    .on=on_event,.on_game_thread=on_tick,.subscribe=subscribe,.record=lookup_record,.set_field=set_field,
    .add_damage=add_damage,.add_beam=add_beam,.add_explosion=add_explosion,.add_projectile=add_projectile,
    .add_entity=add_entity,.add_stratagem=add_stratagem,.damage_row=lookup_damage,.beam_row=lookup_beam,
    .explosion_row=lookup_explosion,.projectile_row=lookup_projectile
};

static void install_fixture(HfMod* mod)
{
    CHECK(nova_install(mod,12) && projectiles_ready && probe_callback);
    CHECK(stratagem_count==4 && field_range_count==2 && projectile_count==4);
    projectiles_ready(mod,HF_EVENT_PROJECTILES_READY,NULL);
    CHECK(nova_ready);
}
static void check_rows(HfMod* mod)
{
    install_fixture(mod);
    CHECK(nova_probe!=nova_direct && projectile_rows[nova_direct].damage==nova_damage[NOVA_LIGHT]);
    CHECK(projectile_rows[nova_probe].damage==nova_probe_damage && damage_rows[nova_probe_damage].standard_damage==0);
    CHECK(projectile_rows[nova_direct].impact_explosion==nova_contact_event);
    CHECK(damage_rows[nova_damage[NOVA_LIGHT]].standard_damage==2000 && damage_rows[nova_damage[NOVA_LIGHT]].durable_damage==2000);
    CHECK(damage_rows[nova_damage[NOVA_HEAVY]].standard_damage==1000);
    CHECK(nova_blast[0]!=nova_blast[1]);
    for (unsigned phase=0;phase<2;++phase) {
        HfExplosionSettings* row=&explosion_rows[nova_blast[phase]];
        CHECK(row->damage==nova_damage[NOVA_BLAST+phase] && row->outer_radius==34 && damage_rows[row->damage].durable_damage==6000);
    }
    nova_select(mod,1);
    CHECK(charge_record.minimum_seconds==3 && charge_record.maximum_seconds==5 && !charge_record.auto_fire_at_full);
    nova_select(mod,0);
    CHECK(charge_record.minimum_seconds<.02f && charge_record.level_1_projectile==nova_round[0]);
}
static void check_probe(HfMod* mod)
{
    install_fixture(mod);
    NovaRay* ray=&nova_rays[0];
    *ray=(NovaRay){.serial=1,.owner=42,.dir={0,1,0},.probing=true};
    HfExplosionEvent event={.type=nova_contact_event,.owner=41,.position={0,73,0}};
    HfExplosionListener callback=(HfExplosionListener)probe_callback;
    callback(mod,&event,NULL);
    CHECK(!ray->answered);
    event.owner=42;event.position[0]=8;
    callback(mod,&event,NULL);
    CHECK(!ray->answered);
    event.position[0]=0;
    callback(mod,&event,NULL);
    CHECK(ray->answered && ray->range==73);
    event.position[1]=18;
    callback(mod,&event,NULL);
    CHECK(ray->range==73);
    session_role=HF_SESSION_JOINER;CHECK(!field_world_authority(mod));
    session_role=HF_SESSION_HOST;CHECK(field_world_authority(mod));
    session_role=HF_SESSION_SOLO;CHECK(field_world_authority(mod));
}
static void check_state(HfMod* mod)
{
    const int rates[]={30,60,75,120,144,240};
    for (unsigned index=0;index<sizeof(rates)/sizeof(*rates);++index) {
        float age=0;int total=0;
        while (age<1.5f) {
            float until=fminf(1.5f,age+1.f/rates[index]);
            total+=nova_budget(until)-nova_budget(age);age=until;
        }
        CHECK(total==1350);
    }
    recoil=(RecoilState){.owner=25,.charge=350,.equipped=true};
    CHECK(recoil_absorb(22,100,0,NULL)==100 && recoil.charge==350);
    CHECK(recoil_absorb(25,323,0,NULL)==0 && recoil.charge==27);
    CHECK(recoil_absorb(25,38,0,NULL)==11 && recoil.broken);
    recoil_regenerate(&recoil,3);CHECK(recoil.charge==0);
    recoil_regenerate(&recoil,5);CHECK(recoil.charge==175);
    recoil_regenerate(&recoil,5);CHECK(recoil.charge==350);
}
static void check_fx(HfMod* mod)
{
    const float point[]={1,2,3};
    nova_effect(NOVA_WELL,point,NULL,2,1,0,true);
    uint32_t serial=nova_fx[0].serial;
    for (unsigned index=0;index<NOVA_FX*3;++index) nova_effect(NOVA_FADE,point,NULL,3,1,0,true);
    CHECK(serial && nova_fx[0].serial==serial);
    nova_update_effects(mod,1);
    CHECK(nova_fx[0].serial==serial && nova_fx[0].phase==0 && !nova_fx[1].serial);
    nova_update_effects(mod,3);
    CHECK(!nova_fx[0].serial);
    nova_effect(NOVA_LAS,point,point,4,1,0,true);
    nova_effect(NOVA_LAS,point,point,4,1,0,true);
    CHECK(nova_fx[0].serial && !nova_fx[1].serial);
    nova_reset();
    CHECK(!nova_fx[0].serial && !nova_rays[0].serial);
}
static void check_range(HfMod* mod)
{
    install_fixture(mod);
    const HfRef donor=HF_ENTITY_GL28_BELTFED_GRENADE_LAUNCHER;
    const HfRef base=HF_ENTITY_BELTFED_GRENADE_LAUNCHER_BACKPACK;
    const HfRef payload[]={1,2};
    HfStratagem sample={.selection_category=12,.payload_count=2,.payload=payload,.code="DU",.title="sample"};
    sample.editor_entities=field_editor(500,donor,base,base);
    CHECK(field_register_support(mod,&sample,"test"));
    CHECK(field_range_entries[2].pack.entity==base && field_range_entries[2].pack.like==base);
    sample.editor_entities=field_editor(501,donor,999,base);
    CHECK(field_register_support(mod,&sample,"test") && field_range_entries[3].pack.entity==999);
    CHECK(!field_range_entries[0].pack.entity && !field_range_entries[1].pack.entity);
}
static unsigned played;
static MMRESULT WINAPI fake_open(LPHWAVEOUT handle,UINT id,LPCWAVEFORMATEX format,DWORD_PTR callback,DWORD_PTR instance,DWORD flags)
{
    *handle=(HWAVEOUT)(uintptr_t)1;
    return 0;
}
static MMRESULT WINAPI fake_header(HWAVEOUT handle,LPWAVEHDR header,UINT size) {return 0;}
static MMRESULT WINAPI fake_write(HWAVEOUT handle,LPWAVEHDR header,UINT size)
{
    CHECK(header->dwBufferLength>0);
    header->dwFlags=WHDR_DONE;
    ++played;
    return 0;
}
static MMRESULT WINAPI fake_close(HWAVEOUT handle) {return 0;}
static void check_audio(HfMod* mod)
{
    optical_gui_mod=mod;
    ice_audio_init(mod);
    for (unsigned index=0;index<sizeof(ice_audio.bank)/sizeof(*ice_audio.bank);++index) {
        if (!ice_audio.bank[index]) fprintf(stderr,"missing audio bank %u\n",index);
        CHECK(ice_audio.bank[index] && ice_audio.bytes[index]);
    }
    ice_audio.open=fake_open;ice_audio.prepare=fake_header;ice_audio.write=fake_write;
    ice_audio.close=fake_close;ice_audio.reset=fake_close;
    const ULONGLONG now=GetTickCount64();
    nova_badge=2;nova_charge=.2f;nova_audio_tick(now);
    CHECK(ice_audio.voices[10] && ice_audio.voices[10]->header.dwBufferLength==ice_audio.bytes[5]);
    ice_audio_collect();
    nova_charge=3;nova_audio_tick(now+3000);ice_audio_collect();
    nova_charge=5.1f;nova_audio_tick(now+5100);ice_audio_collect();
    nova_charge=0;
    const float point[]={0,4,0};
    nova_effect(NOVA_HEAVY,point,point,1,1,0,true);
    nova_effect(NOVA_WELL,point,NULL,1,1,0,true);
    nova_audio_tick(now+5200);ice_audio_collect();
    nova_update_effects(mod,1.6f);nova_audio_tick(now+6800);ice_audio_collect();
    nova_update_effects(mod,.5f);nova_audio_tick(now+7300);
    CHECK(ice_audio.voices[15] && ice_audio.voices[15]->header.dwBufferLength==ice_audio.bytes[11]);
    ice_audio_collect();nova_audio_tick(now+7310);
    CHECK(played==7);
    const unsigned sg[]={12,13,2,3,4};
    for (unsigned i=0;i<5;i++) {
        CHECK(field_audio_play(sg[i],16,19,.72f,now+8000+100*i));
        CHECK(ice_audio.voices[16] && ice_audio.voices[16]->header.dwBufferLength==ice_audio.bytes[sg[i]]);
        ice_audio_collect();
    }
    CHECK(played==12);
}
#include "combat.h"
#include "history_cases.h"
int main(int argc,char** argv)
{
    CHECK(argc==3);
    mod_path=argv[2];
    const HfApi* handle=&fixture;
    HfMod* mod=(HfMod*)&handle;
#ifdef LAB_COMBAT
    if (!strcmp(argv[1],"gravity")) {lab_gravity();return 0;}
    if (!strcmp(argv[1],"supply")) {lab_supply();return 0;}
    if (!strcmp(argv[1],"flame")) {lab_flame(mod);return 0;}
    if (!strcmp(argv[1],"ammo")) {lab_ammo();return 0;}
    if (!strcmp(argv[1],"life")) {lab_lifetime(mod);return 0;}
#endif
    if (!strcmp(argv[1],"rows")) check_rows(mod);
    else if (!strcmp(argv[1],"probe")) check_probe(mod);
    else if (!strcmp(argv[1],"state")) check_state(mod);
    else if (!strcmp(argv[1],"fx")) check_fx(mod);
    else if (!strcmp(argv[1],"range")) check_range(mod);
    else if (!strcmp(argv[1],"audio")) check_audio(mod);
#ifdef LAB_TELEMETRY
    else if (!strcmp(argv[1],"telemetry")) {
        install_fixture(mod);
        field_lab_install(mod);
        field_lab_loaded(mod,HF_EVENT_GAME_LOADED,NULL);
        CHECK(field_lab_channel(0,nova_direct)==0 && field_lab_channel(0,nova_probe)<0);
        CHECK(field_lab_channel(4,nova_contact_event)<0 && field_lab_channel(4,nova_blast[1])==6);
        HfDamageEvent sample={.kind=0,.element=nova_direct,.amount=2000};
        field_lab_damage(mod,&sample,NULL);
        field_lab_damage(mod,&sample,NULL);
    }
#endif
    else if (!strcmp(argv[1],"refusal")) {
        refuse_projectile=true;
        CHECK(!nova_install(mod,12) && !nova_ready && !stratagem_count);
    } else return 2;
    return 0;
}
