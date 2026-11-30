#pragma once

#define ION_PREFIX "liuli/field_support/ions/"
enum { ION_PROMINENCE,ION_TIDE,ION_WAVE,ION_ROUNDS=3 };
enum { ID_ATTACH,ID_BURST1,ID_BURST2,ID_BURST3,ID_CORE,ID_WAVE,ID_CONVERGE,ION_DAMAGES };
static const char* ion_names[]={ION_PREFIX"prominence",ION_PREFIX"tide"};
static const int ion_values[][2]={{160,120},{260,260},{600,600},{960,960},{360,300},{100,100},{420,420}};
static const unsigned ion_ap[]={4,4,5,5,5,3,5};
static const float ion_fuse=.70f,ion_velocity[]={95,65,65};
static HfRef ion_weapons[2];
static uint32_t ion_damage[ION_DAMAGES],ion_rounds[ION_ROUNDS];
static bool ion_ready;
static uint32_t ion_serial;
typedef struct IonMark {
    uint32_t serial,source,owner,target,unit,stacks;
    uint64_t peer;
    float point[3],offset[3],remaining;
} IonMark;
typedef struct IonFlight {
    uint32_t type,source,owner,serial;
    ULONGLONG expires;
    float point[3],direction[3],age;
} IonFlight;
static IonMark ion_marks[64];
static IonFlight ion_flights[2048];
static uint16_t ion_slots[256];
static unsigned ion_slot_count;
typedef struct IonFx {
    uint32_t serial,kind,stacks;
    float point[3],age,direction[3];
} IonFx;
static IonFx ion_fx[80];
static unsigned ion_fx_count;
static bool ion_in_mission;
static SRWLOCK ion_lock=SRWLOCK_INIT;
static bool (*ion_realize_next)(void*,const uint8_t*,const uint8_t*,uint32_t*);
static void (*ion_contact_next)(void*,uint32_t,const float*,const float*,bool);
static bool (*ion_fire_next)(void*,uint32_t,uint32_t,const uint8_t*,uint32_t,float,uint32_t,uint8_t,float,float,float,uint8_t);

static unsigned ion_kind(uint32_t source)
{
    HfRef resource=0;
    optical_entity_unit(HF_API(tech_mod),(uintptr_t)hf_global_EntityManager(tech_mod),source,&resource);
    for (unsigned i=0;i<2;++i) if (resource && resource==ion_weapons[i]) return i+1;
    return 0;
}

static bool ion_realize(void* system,const uint8_t* request,const uint8_t* auxiliary,uint32_t* result)
{
    const HfApi* api=HF_API(tech_mod);
    uintptr_t row=0,pos=0,dir=0;uint32_t type=0;
    if (!request || !ion_ready || api->read((uintptr_t)request+16,&row,8) || !row ||
        api->read(row,&type,4) || (type!=ion_rounds[0] && type!=ion_rounds[1]))
        return ion_realize_next && ion_realize_next(system,request,auxiliary,result);
    IonFlight f={.type=type,.expires=GetTickCount64()+5000};
    if (api->read((uintptr_t)request,&pos,8) || api->read((uintptr_t)request+8,&dir,8) ||
        !pos || !dir || api->read(pos,f.point,12) || api->read(dir,f.direction,12) ||
        api->read((uintptr_t)request+24,&f.source,4) || api->read((uintptr_t)request+28,&f.owner,4)) return false;
    *result=rocket_realize_next(system,request,auxiliary);
    if (*result<2048) {
        AcquireSRWLockExclusive(&ion_lock);
        bool tracked=false;
        for (unsigned i=0;i<ion_slot_count;++i) if (ion_slots[i]==*result) {tracked=true;break;}
        if (tracked || ion_slot_count<256) {
            if (!tracked) ion_slots[ion_slot_count++]=(uint16_t)*result;
            f.serial=++ion_serial;ion_flights[*result]=f;
        }
        ReleaseSRWLockExclusive(&ion_lock);
    }
    return true;
}

/* Called under ion_lock. Merge only one shooter's nearby impacts. */
static void ion_mark(const float point[3],uint32_t source,uint32_t owner,uint32_t target,uint32_t unit,uint64_t peer)
{
    if (!source || !point || !isfinite(point[0]) || !isfinite(point[1]) || !isfinite(point[2])) return;
    unsigned at=64;
    for (unsigned i=0;i<64;++i) {
        IonMark* m=&ion_marks[i];
        if (m->serial && m->source==source && ((target && m->target==target) ||
            (!m->target && rocket_distance2(m->point,point)<1.2f*1.2f))) {at=i;break;}
        if (!m->serial && at==64) at=i;
    }
    if (at==64) return;
    IonMark* m=&ion_marks[at];
    if (!m->serial) {
        *m=(IonMark){.serial=++ion_serial,.source=source,.owner=owner,.remaining=ion_fuse};
        memcpy(m->point,point,12);
    }
    if (!target) {if (m->stacks<3) ++m->stacks;return;}
    // Damage attribution attaches the preceding real contact, not another charge.
    if (!m->stacks) m->stacks=1;
    m->target=target;m->unit=unit;m->peer=peer;
    float root[3];
    if (optical_unit_position(HF_API(tech_mod),unit,root))
        for (unsigned j=0;j<3;++j) m->offset[j]=point[j]-root[j];
}

static void ion_contact(void* system,uint32_t slot,const float* point,const float* normal,bool expiry)
{
    if (ion_contact_next) ion_contact_next(system,slot,point,normal,expiry);
    if (!point || !ion_ready || slot>=2048) return;
    const HfApi* api=HF_API(tech_mod);uint32_t type=0;
    if (api->read((uintptr_t)system+0xE5040+slot*4,&type,4)) return;
    AcquireSRWLockExclusive(&ion_lock);
    IonFlight* f=&ion_flights[slot];
    if (f->serial && f->type==type && f->expires>=GetTickCount64()) {
        if (!expiry && type==ion_rounds[0]) ion_mark(point,f->source,f->owner,0,0,0);
        f->serial=0;
    }
    ReleaseSRWLockExclusive(&ion_lock);
}

static void ion_damage_event(HfMod* mod,const HfDamageEvent* e,void* user)
{
    (void)user;
    if (!ion_ready || e->kind!=0 || e->amount!=ion_values[ID_ATTACH][0] ||
        !e->target || e->dealer==0x7FFF) return;
    const HfApi* api=HF_API(mod);
    const uint32_t source=api->entity_of_network(mod,e->dealer);
    if (ion_kind(source)!=1) return;
    HfRef resource=0;
    const uint32_t unit=optical_entity_unit(api,(uintptr_t)hf_global_EntityManager(mod),e->target,&resource);
    if (!unit || !composite_arc_enemy(resource)) return;
    const uint32_t owner=e->owner==0x7FFF?0:api->entity_of_network(mod,e->owner);
    AcquireSRWLockExclusive(&ion_lock);
    IonMark* attached=NULL;IonMark* contact=NULL;
    for (unsigned i=0;i<64;++i) {
        IonMark* m=&ion_marks[i];
        if (!m->serial || m->source!=source) continue;
        if (m->target==e->target) attached=m;
        else if (!m->target && rocket_distance2(m->point,e->position)<1.2f*1.2f) contact=m;
    }
    if (attached && contact) {
        attached->stacks=attached->stacks+contact->stacks>3?3:attached->stacks+contact->stacks;
        *contact=(IonMark){0};
    }
    ion_mark(e->position,source,owner,e->target,unit,e->creditor);
    ReleaseSRWLockExclusive(&ion_lock);
}

static bool ion_fire(void* manager,uint32_t index,uint32_t type,const uint8_t* transform,
    uint32_t owner,float a6,uint32_t seed,uint8_t a8,float a9,float a10,float a11,uint8_t a12)
{
    if (type!=ion_rounds[1]) return ion_fire_next &&
        ion_fire_next(manager,index,type,transform,owner,a6,seed,a8,a9,a10,a11,a12);
    if (!ion_ready || !transform) return true;
    for (unsigned j=0;j<16;++j) if (!isfinite(((const float*)transform)[j])) return true;
    rocket_pellet_next(manager,index,type,transform,owner,a6,seed,a8,a9,a10,a11,a12);
    const float* basis=(const float*)transform;
    float forward[3]={basis[4],basis[5],basis[6]},right[3]={basis[0],basis[1],basis[2]};
    if (!rocket_normalize(forward) || !rocket_normalize(right)) return true;
    const float up[]={right[1]*forward[2]-right[2]*forward[1],
        right[2]*forward[0]-right[0]*forward[2],right[0]*forward[1]-right[1]*forward[0]};
    // Six real, independently colliding rays form the expanding annulus.
    for (unsigned i=0;i<6;++i) {
        float copy[16];memcpy(copy,transform,sizeof(copy));
        const float angle=i*1.0471975512f;
        for (unsigned j=0;j<3;++j) {
            const float radial=cosf(angle)*right[j]+sinf(angle)*up[j];
            copy[4+j]=forward[j]+radial*.025f;copy[12+j]+=radial*.16f;
        }
        rocket_normalize(copy+4);
        rocket_pellet_next(manager,index,ion_rounds[2],(const uint8_t*)copy,owner,a6,seed+i+1,a8,a9,a10,a11,a12);
    }
    return true;
}

static void ion_tick(HfMod* mod,float dt,void* user)
{
    (void)user;const HfApi* api=HF_API(mod);
    if (!isfinite(dt) || dt<0 || dt>1) return;
    const bool mission=api->game_state(mod)==HF_STATE_MISSION;
    if (!mission && !ion_in_mission) return;
    ion_in_mission=mission;
    HfSession session={.role=HF_SESSION_JOINER};api->session(mod,&session);
    const bool authority=session.role==HF_SESSION_SOLO || session.role==HF_SESSION_HOST;
    const uintptr_t system=(uintptr_t)hf_global_ProjectileSystem(mod);
    const uintptr_t entities=(uintptr_t)hf_global_EntityManager(mod);
    IonMark due[16];unsigned count=0;
    const uintptr_t queue=(uintptr_t)hf_global_ExplosionQueue(mod);
    const HfFn_RequestExplosion request=hf_fn_RequestExplosion(mod);
    uint32_t queued=256;
    if (authority && queue && request) api->read(queue+0x20,&queued,4);
    const unsigned budget=!authority?16:ion_ready && queued<240?(240-queued<16?240-queued:16):0;
    const ULONGLONG now=GetTickCount64();
    AcquireSRWLockExclusive(&ion_lock);
    ion_fx_count=0;
    if (!mission) {
        memset(ion_marks,0,sizeof(ion_marks));memset(ion_flights,0,sizeof(ion_flights));ion_slot_count=0;
    }
    else {
        for (unsigned at=0;at<ion_slot_count;) {
            const unsigned i=ion_slots[at];
            IonFlight* f=&ion_flights[i];
            uint32_t type=0;uint16_t flags=0;
            if (!f->serial || !system || f->expires<now || api->read(system+0xE5040+i*4,&type,4) || type!=f->type ||
                api->read(system+0x203C+i*2,&flags,2) || !(flags&2)) {
                f->serial=0;ion_slots[at]=ion_slots[--ion_slot_count];continue;
            }
            // Use native current position, not a visual ray advanced through walls.
            if (api->read(system+12352+i*112,f->point,12)) f->serial=0;
            f->age+=dt;++at;
        }
        for (unsigned i=0;i<64;++i) {
            IonMark* m=&ion_marks[i];if (!m->serial) continue;
            if (m->target) {
                float root[3];
                if (optical_entity_unit(api,entities,m->target,NULL)==m->unit && optical_unit_position(api,m->unit,root))
                    for (unsigned j=0;j<3;++j) m->point[j]=root[j]+m->offset[j];
                else m->target=0;
            }
            m->remaining-=dt;
            if (m->remaining<=0 && count<budget) {due[count++]=*m;*m=(IonMark){0};continue;}
            IonFx* fx=&ion_fx[ion_fx_count++];
            *fx=(IonFx){.serial=m->serial,.kind=1,.stacks=m->stacks,.age=ion_fuse-m->remaining,.direction={0,0,1}};
            memcpy(fx->point,m->point,12);
        }
        unsigned visible=0;
        for (unsigned at=0;at<ion_slot_count && visible<16;++at) {
            IonFlight* f=&ion_flights[ion_slots[at]];
            if (!f->serial || f->type!=ion_rounds[1]) continue;
            IonFx* fx=&ion_fx[ion_fx_count++];
            *fx=(IonFx){.serial=f->serial,.kind=2,.stacks=1,.age=f->age};
            memcpy(fx->point,f->point,12);memcpy(fx->direction,f->direction,12);++visible;
        }
    }
    ReleaseSRWLockExclusive(&ion_lock);
    // Only the authority materialises delayed explosions; peers render marks.
    if (!count || !ion_ready || !authority) return;
    for (unsigned i=0;queue && request && i<count;++i) {
        uint32_t n=256;if (api->read(queue+0x20,&n,4) || n>=240) break;
        IonMark* m=&due[i];
        tech_feedback(mod,ion_names[0],4,ion_values[ID_BURST1+m->stacks-1][0],m->point,1.8f+.3f*(m->stacks-1));
        request((void*)queue,m->point,437+m->stacks-1,m->source,m->owner,
            m->peer?m->peer:composite_local_peer(),0,0,1,0,0,0,0,0,0);
    }
}

static void ion_rows(HfMod* mod,HfEvent event,void* user)
{
    (void)event;(void)user;const HfApi* api=HF_API(mod);ion_ready=false;
    if (!rocket_blast_table) return;
    for (unsigned i=0;i<ION_DAMAGES;++i) {
        HfDamageInfo* d=(HfDamageInfo*)api->damage_row(ion_damage[i]);if (!d) return;
        memset((uint8_t*)d+4,0,sizeof(*d)-4);
        d->standard_damage=ion_values[i][0];d->durable_damage=ion_values[i][1];
        for (unsigned j=0;j<4;++j) d->armor_penetration[j]=ion_ap[i];
        d->stagger=i==ID_CORE || i==ID_CONVERGE?45:20;d->push_force=i==ID_CONVERGE?60:15;
        d->demolition=i==ID_BURST3 || i==ID_CONVERGE?20:10;
    }
    for (unsigned i=0;i<4;++i) {
        HfExplosionSettings* b=&rocket_blast_rows[14+i];
        if (api->read(rocket_blast_table[155],b,sizeof(*b))) return;
        const uint32_t id=437+i;memcpy(b,&id,4);
        b->damage=ion_damage[i==3?ID_CONVERGE:ID_BURST1+i];b->shrapnel_count=0;
        b->inner_radius=i==3?1.4f:1.0f+.25f*i;
        b->outer_radius=i==3?2.4f:1.8f+.3f*i;b->shockwave_radius=b->outer_radius;
    }
    for (unsigned i=0;i<ION_ROUNDS;++i) {
        HfProjectileSettings* p=(HfProjectileSettings*)api->projectile_row(ion_rounds[i]);if (!p) return;
        p->pellet_count=1;p->velocity=ion_velocity[i];p->gravity=0;p->drag=0;
        p->lifetime=i?2.5f:4.0f;p->penetration_slowdown=0;p->mass=i?250:25;
        p->impact_explosion=i==1?440:0;p->expiry_explosion=0;
    }
    ion_ready=true;
    api->log(mod,"Ion 0.7 ready: Prominence160 AP4 + delayed260/600/960 AP4/5/5; Tide360+420 AP5, annulus6x100; cached FX80");
}

static bool ion_install(HfMod* mod)
{
    const HfApi* api=HF_API(mod);
    static const char* dnames[]={"attach","burst1","burst2","burst3","core","wave","converge"};
    for (unsigned i=0;i<ION_DAMAGES;++i) {
        char name[128];snprintf(name,sizeof(name),ION_PREFIX"damage_%s",dnames[i]);
        const HfDamage d={.size=sizeof(d),.base=i?306:56,.name=name};
        ion_damage[i]=api->add_damage(mod,&d);if (!ion_damage[i]) return false;
    }
    static const char* pnames[]={ION_PREFIX"plasma",ION_PREFIX"core",ION_PREFIX"wave"};
    for (unsigned i=0;i<ION_ROUNDS;++i) {
        const HfProjectile p={.size=sizeof(p),.base=i?HF_PROJECTILE_APW1_ANTIMATERIEL_RIFLE:142,
            .name=pnames[i],.damage=ion_damage[i==0?ID_ATTACH:i==1?ID_CORE:ID_WAVE],.visual_from=142,
            .spawn_effect=api->resource_hash(i?ION_PREFIX"cyan_bolt":ION_PREFIX"amber_bolt"),
            .flight_effect=api->resource_hash(i?ION_PREFIX"cyan_trail":ION_PREFIX"amber_trail")};
        ion_rounds[i]=api->add_projectile(mod,&p);if (!ion_rounds[i]) return false;
    }
    static const char* titles[]={"日珥离子投射器","潮汐离子冲击炮"};
    static const char* descriptions[]={
        "将高温离子团投射至目标表面。离子团在短暂膨胀后爆破，连续命中可叠合至三级。请勿近距离欣赏恒星表面活动。",
        "以环列磁场约束低速离子弹束，穿透轻型敌群，并以核心爆破压制重甲目标。潮起之处，自由寸土不让。"};
    static const char* components[]={"ProjectileWeaponComponentData","WeaponMagazineComponentData",
        "WeaponReloadComponentData","WeaponDataComponentData",NULL};
    for (unsigned i=0;i<2;++i) {
        const HfWeapon w={.size=sizeof(w),.base=HF_ITEM_PLAS1_SCORCHER,.unit=ion_names[i],
            .designation=i?"ION-22":"ION-17",.name=titles[i],.description=descriptions[i],
            .own_components=components,.projectile=ion_rounds[i],.own_all=0};
        const uint32_t id=api->add_weapon(mod,&w);if (!id || !(ion_weapons[i]=api->weapon_entity(id))) return false;
        const HfRef entity=ion_weapons[i];
        if (hf_set(mod,entity,WeaponMagazine,capacity,HF_U32(i?10:24)) ||
            hf_set(mod,entity,WeaponMagazine,first_projectile,HF_U32(ion_rounds[i])) ||
            hf_set(mod,entity,WeaponMagazine,max_magazines,HF_U32(6)) ||
            hf_set(mod,entity,WeaponMagazine,starting_magazines,HF_U32(6)) ||
            hf_set(mod,entity,WeaponMagazine,magazines_from_supply,HF_U32(3)) ||
            hf_set(mod,entity,WeaponMagazine,chambered,HF_U8(0)) ||
            hf_set(mod,entity,WeaponReload,duration,HF_F32(i?2.6f:2.1f))) return false;
        for (unsigned j=0;j<3;++j) {
            const HfField field=HF_FIELD_AT(ProjectileWeapon,fire_rate,j);
            const HfValue value=HF_F32(i?100:300);
            if (api->set_field(mod,entity,&field,&value)) return false;
        }
    }
    ion_realize_next=rocket_realize_extension;rocket_realize_extension=ion_realize;
    ion_contact_next=tech_contact_observer;tech_contact_observer=ion_contact;
    ion_fire_next=rocket_equipment_fire;rocket_equipment_fire=ion_fire;
    return !hf_on_projectiles_ready(mod,ion_rows,NULL) && !hf_on_game_thread(mod,ion_tick,NULL) &&
        !hf_on_damage(mod,ion_damage_event,NULL,0);
}
