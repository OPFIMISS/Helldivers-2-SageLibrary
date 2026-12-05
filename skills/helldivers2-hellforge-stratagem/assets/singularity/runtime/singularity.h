#pragma once
/* gameplay module. */
#include <float.h>

#define SG_PREFIX "liuli/field_support/singularity/"
#define SG_ORBS 12u
#define SG_TARGETS 256u
enum { SG_PASS,SG_GRAVITY,SG_COLLAPSE,SG_DAMAGE_COUNT=6 };
static HfRef singularity_weapon;
static uint32_t singularity_rounds[2],singularity_damage[SG_DAMAGE_COUNT],singularity_serial;
static const int singularity_base_damage[3][2]={{110,85},{18,12},{300,240}};
static bool singularity_ready;
typedef struct SingularityOrb {
    uint32_t serial,source,owner,slot,type;
    uint64_t creditor;
    unsigned charged,hit_count;
    unsigned pull_cursor;
    float travel;
    uint32_t hit_units[48];
    float point[3],previous[3],velocity[3],age,stop_age,pulse,radius,stay;
    bool stopped,grenade,expanded;
} SingularityOrb;
typedef struct SingularityTarget {uint32_t entity,unit,index;HfRef resource;unsigned rank;float point[3];} SingularityTarget;
static SingularityOrb singularity_orbs[SG_ORBS];
static SingularityTarget singularity_targets[SG_TARGETS];
static unsigned singularity_target_count;
static ULONGLONG singularity_scan_at;
static SRWLOCK singularity_lock=SRWLOCK_INIT;
static _Atomic float singularity_charge_view;
static _Atomic uint32_t singularity_held_view;
static float singularity_charge_time;
static bool singularity_trigger;
static bool (*singularity_realize_next)(void*,const uint8_t*,const uint8_t*,uint32_t*);
static bool (*singularity_contact_next)(void*,uint32_t,const float*,const float*,bool);
static HfFn_SetVelocity singularity_set_velocity;
static float singularity_asset_clock;
static unsigned (*singularity_extra_centers)(float centers[][3],unsigned capacity);
typedef struct GravityMove { SingularityTarget target;float velocity[3],step,limit;ULONGLONG stamp; } GravityMove;
static GravityMove gravity_moves[96];
static unsigned gravity_move_count;
static SRWLOCK gravity_move_lock=SRWLOCK_INIT;

static bool singularity_point_valid(const float point[3])
{
    for (unsigned j=0;j<3;++j) if (!isfinite(point[j]) || fabsf(point[j])>2000000) return false;
    return true;
}

static void gravity_move_bounded(const SingularityTarget* target,const float velocity[3],float step,float limit)
{
    if (!target || !velocity || !target->unit || !target->entity || target->rank>=2 ||
        !isfinite(step) || step<=0 || !isfinite(limit) || limit<=0) return;
    for (unsigned j=0;j<3;++j) if (!isfinite(velocity[j]) || fabsf(velocity[j])>1000) return;
    AcquireSRWLockExclusive(&gravity_move_lock);
    unsigned at=gravity_move_count;
    for (unsigned i=0;i<gravity_move_count;++i) if (gravity_moves[i].target.unit==target->unit) {at=i;break;}
    if (at<96) {
        const bool pending=at<gravity_move_count;
        if (at==gravity_move_count) ++gravity_move_count;
        const float accumulated=pending && gravity_moves[at].target.entity==target->entity &&
            gravity_moves[at].target.resource==target->resource && gravity_moves[at].target.index==target->index &&
            GetTickCount64()-gravity_moves[at].stamp<100?gravity_moves[at].step:0;
        gravity_moves[at]=(GravityMove){.target=*target,.step=fminf(accumulated+step,.1f),.limit=limit,.stamp=GetTickCount64()};
        memcpy(gravity_moves[at].velocity,velocity,12);
    }
    ReleaseSRWLockExclusive(&gravity_move_lock);
}

static void gravity_move(const SingularityTarget* target,const float velocity[3],float step)
{
    gravity_move_bounded(target,velocity,step,1.2f);
}

static bool singularity_authority(HfMod* mod)
{
    HfSession s={.role=HF_SESSION_JOINER};
    HF_API(mod)->session(mod,&s);
    return s.role==HF_SESSION_SOLO || s.role==HF_SESSION_HOST;
}

static bool singularity_realize(void* system,const uint8_t* request,const uint8_t* aux,uint32_t* result)
{
    const HfApi* api=HF_API(tech_mod);uintptr_t row=0,pos=0;uint32_t type=0;
    if (!request || !singularity_ready || api->read((uintptr_t)request+16,&row,8) || !row ||
        api->read(row,&type,4) || (type!=singularity_rounds[0] && type!=singularity_rounds[1]))
        return singularity_realize_next && singularity_realize_next(system,request,aux,result);
    SingularityOrb orb={.slot=UINT32_MAX,.type=type,.charged=type==singularity_rounds[1],.pulse=.5f};
    if (api->read((uintptr_t)request,&pos,8) || !pos || api->read(pos,orb.point,12) ||
        api->read((uintptr_t)request+24,&orb.source,4) || api->read((uintptr_t)request+28,&orb.owner,4)) return false;
    if (!result || !rocket_realize_next) return false;
    for (unsigned j=0;j<3;++j) if (!isfinite(orb.point[j])) return false;
    uint8_t copy[48];float direction[3];uintptr_t dir=0;
    if (api->read((uintptr_t)request,copy,sizeof(copy)) || api->read((uintptr_t)request+8,&dir,8) ||
        !dir || api->read(dir,direction,12)) return false;
    field_weapon_muzzle(orb.source,orb.point,direction);
    if (!rocket_normalize(direction)) return false;
    for (unsigned j=0;j<3;++j) if (!isfinite(orb.point[j])) return false;
    AcquireSRWLockExclusive(&singularity_lock);
    unsigned reserved=SG_ORBS;
    for (unsigned i=0;i<SG_ORBS;++i) if (!singularity_orbs[i].serial) {reserved=i;break;}
    if (reserved==SG_ORBS) {ReleaseSRWLockExclusive(&singularity_lock);return false;}
    orb.serial=++singularity_serial;if (!orb.serial) orb.serial=++singularity_serial;
    singularity_orbs[reserved]=orb;
    ReleaseSRWLockExclusive(&singularity_lock);
    for (unsigned j=0;j<3;++j) orb.velocity[j]=direction[j]*field_value(FS_SG_SPEED);
    pos=(uintptr_t)orb.point;dir=(uintptr_t)direction;memcpy(copy,&pos,8);memcpy(copy+8,&dir,8);
    *result=rocket_realize_next(system,copy,aux);
    if (*result>=2048) {
        AcquireSRWLockExclusive(&singularity_lock);
        if (singularity_orbs[reserved].serial==orb.serial) singularity_orbs[reserved].serial=0;
        ReleaseSRWLockExclusive(&singularity_lock);return true;
    }
    api->write((uintptr_t)system+12352+*result*112,orb.point,12);
    api->write((uintptr_t)system+12352+*result*112+12,orb.velocity,12);
    orb.slot=*result;orb.radius=1.5f*field_value(orb.charged?FS_SG_FULL_RADIUS:FS_SG_RADIUS);
    orb.stay=field_value(orb.charged?FS_SG_STAY:FS_SG_NORMAL_STAY);memcpy(orb.previous,orb.point,12);
    AcquireSRWLockExclusive(&singularity_lock);
    if (singularity_orbs[reserved].serial==orb.serial) singularity_orbs[reserved]=orb;
    ReleaseSRWLockExclusive(&singularity_lock);
    return true;
}

static bool singularity_contact(void* system,uint32_t slot,const float* point,const float* normal,bool expiry)
{
    bool handled=singularity_contact_next && singularity_contact_next(system,slot,point,normal,expiry);
    if (!singularity_ready || slot>=2048 || !point) return handled;
    for (unsigned j=0;j<3;++j)
        if (!isfinite(point[j]) || (normal && !isfinite(normal[j]))) return handled;
    const HfApi* api=HF_API(tech_mod);uint32_t type=0;
    if (api->read((uintptr_t)system+0xE5040+slot*4,&type,4) ||
        (type!=singularity_rounds[0] && type!=singularity_rounds[1])) return handled;
    AcquireSRWLockExclusive(&singularity_lock);
    for (unsigned i=0;i<SG_ORBS;++i) {
        SingularityOrb* o=&singularity_orbs[i];
        if (!o->serial || o->slot!=slot || o->type!=type || o->stopped) continue;
        if (!expiry) for (unsigned j=0;j<3;++j) o->point[j]=point[j]+(normal?normal[j]*.18f:0);
        o->stopped=true;o->stop_age=o->age;o->slot=UINT32_MAX;break;
    }
    ReleaseSRWLockExclusive(&singularity_lock);
    return true; /* Suppress the nonzero contact-dispatch sentinel. */
}

static bool singularity_ignore(void* system,uint32_t unit,uint32_t slot)
{
    if (!singularity_ready || slot>=2048 || !unit) return false;
    uint32_t type=0;
    const HfApi* api=HF_API(tech_mod);
    if (api->read((uintptr_t)system+0xE5040+slot*4,&type,4) ||
        (type!=singularity_rounds[0] && type!=singularity_rounds[1])) return false;
    bool ignore=false;
    AcquireSRWLockShared(&singularity_lock);
    for (unsigned i=0;i<singularity_target_count;++i)
        if (singularity_targets[i].unit==unit) {ignore=singularity_targets[i].rank<2;break;}
    ReleaseSRWLockShared(&singularity_lock);
    return ignore; /* Terrain remains solid. Pass-through damage is once per unit. */
}

static void singularity_scan(HfMod* mod)
{
    const HfApi* api=HF_API(mod);const HfHealthManager* h=hf_global_HealthManager(mod);
    SingularityTarget targets[SG_TARGETS];unsigned count=0;
    float centers[SG_ORBS+32][3];unsigned center_count=0;
    AcquireSRWLockShared(&singularity_lock);
    for (unsigned i=0;i<SG_ORBS;++i) if (singularity_orbs[i].serial)
        memcpy(centers[center_count++],singularity_orbs[i].point,12);
    ReleaseSRWLockShared(&singularity_lock);
    if (singularity_extra_centers)
        center_count+=singularity_extra_centers(centers+center_count,SG_ORBS+32-center_count);
    float home[3];
    const uint32_t home_unit=optical_entity_unit(api,(uintptr_t)hf_global_EntityManager(mod),rocket_weapon,NULL);
    const bool has_home=home_unit && optical_unit_position(api,home_unit,home);
    if (!h || h->count>65536 || !h->descriptors || !h->records) {
        AcquireSRWLockExclusive(&singularity_lock);singularity_target_count=0;
        ReleaseSRWLockExclusive(&singularity_lock);return;
    }
    for (unsigned i=0;i<h->count && count<SG_TARGETS;++i) {
        const uintptr_t p=optical_ptr(api,(uintptr_t)h->descriptors+i*8);
        struct {HfRef resource;uint32_t entity,unit;} d;
        int32_t hp=0;uint32_t life=2;float point[3];
        if (!p || api->read(p,&d,sizeof(d)) || !composite_arc_enemy(d.resource) ||
            api->read((uintptr_t)h->records+i*0x1B8+0x14,&hp,4) || hp<=0 ||
            api->read((uintptr_t)h->records+i*0x1B8+0x19C,&life,4) || life ||
            !optical_unit_position(api,d.unit,point)) continue;
        bool nearby=has_home && rocket_distance2(point,home)<50*50;
        for (unsigned j=0;j<center_count;++j) if (
            rocket_distance2(point,centers[j])<45*45) {nearby=true;break;}
        if (!nearby) continue;
        targets[count]=(SingularityTarget){.entity=d.entity,.unit=d.unit,.resource=d.resource,
            .rank=rocket_target_rank(d.resource),.index=i};
        memcpy(targets[count++].point,point,12);
    }
    AcquireSRWLockExclusive(&singularity_lock);
    memcpy(singularity_targets,targets,count*sizeof(*targets));singularity_target_count=count;
    ReleaseSRWLockExclusive(&singularity_lock);
}

static bool singularity_explode(HfMod* mod,const SingularityOrb* o,unsigned kind,const float point[3])
{
    const HfApi* api=HF_API(mod);const uintptr_t queue=(uintptr_t)hf_global_ExplosionQueue(mod);
    const HfFn_RequestExplosion request=hf_fn_RequestExplosion(mod);uint32_t queued=256;
    if (!queue || !request || api->read(queue+0x20,&queued,4) || queued>=232) return false;
    if (kind==SG_COLLAPSE) tech_feedback(mod,o->grenade?"liuli/field_support/viewpoint/grenade":SG_PREFIX"weapon",4,
        (int32_t)(singularity_base_damage[kind][0]*1.3f*(o->charged?1.7f:1)*field_value(FS_SG_DAMAGE)),point,o->charged?5.0f:3.0f);
    const uint32_t type=o->grenade?(kind==SG_COLLAPSE?450:449):441+kind+o->charged*3;
    request((void*)queue,point,type,o->source,o->owner,
        o->creditor?o->creditor:composite_local_peer(),0,0,1,0,0,0,0,0,0);
    return true;
}

static float singularity_segment_distance(const float p[3],const float a[3],const float b[3])
{
    float d[3],length=0,dot=0;
    for (unsigned j=0;j<3;++j) {d[j]=b[j]-a[j];length+=d[j]*d[j];dot+=(p[j]-a[j])*d[j];}
    const float t=length>.00001f?fminf(1,fmaxf(0,dot/length)):0;
    float q[3];for (unsigned j=0;j<3;++j) q[j]=a[j]+t*d[j];
    return rocket_distance2(p,q);
}

static bool singularity_motion(HfMod* mod,const SingularityTarget* target,float velocity[3])
{
    const HfApi* api=HF_API(mod);const HfMotionManager* m=hf_global_MotionManager(mod);
    uint32_t index=0,entity=0,flags=0;
    if (!m || !optical_index(api,(uintptr_t)m+0x48A0,target->entity,&index) || index>=m->count) return false;
    const uintptr_t descriptor=optical_ptr(api,(uintptr_t)m->descriptors+index*8);
    return descriptor && !api->read(descriptor+8,&entity,4) && entity==target->entity &&
        !api->read(descriptor+0x14,&flags,4) && (flags&1) &&
        !api->read((uintptr_t)m->records+index*0x84,velocity,12);
}

static bool singularity_target_position(HfMod* mod,const SingularityTarget* target,float point[3])
{
    const HfApi* api=HF_API(mod);const HfHealthManager* health=hf_global_HealthManager(mod);
    struct {HfRef resource;uint32_t entity,unit;} identity;
    int32_t hp=0;uint32_t life=2;
    const uintptr_t descriptor=health && health->descriptors && target->index<health->count?
        optical_ptr(api,(uintptr_t)health->descriptors+target->index*8):0;
    return health && health->records && target->index<health->count && descriptor &&
        !api->read(descriptor,&identity,sizeof(identity)) && identity.entity==target->entity &&
        identity.unit==target->unit && identity.resource==target->resource &&
        !api->read((uintptr_t)health->records+target->index*0x1B8+0x14,&hp,4) && hp>0 &&
        !api->read((uintptr_t)health->records+target->index*0x1B8+0x19C,&life,4) && !life &&
        optical_entity_unit(api,(uintptr_t)hf_global_EntityManager(mod),target->entity,NULL)==target->unit &&
        optical_unit_position(api,target->unit,point);
}

static void singularity_tick(HfMod* mod,float dt,void* unused)
{
    (void)unused;const HfApi* api=HF_API(mod);
    if (!isfinite(dt) || dt<0 || dt>1) return;
    const bool mission=api->game_state(mod)==HF_STATE_MISSION;
    if ((singularity_asset_clock-=dt)<=0 && (mission || api->game_state(mod)==HF_STATE_SHIP)) {
        singularity_asset_clock=1;
        static bool resident;
        if (!resident) resident=api->load_package(mod,UINT64_C(0xC51F160470B34AE3))==HF_PACKAGE_RESIDENT;
    }
    HfRef held=0;optical_entity_unit(api,(uintptr_t)hf_global_EntityManager(mod),rocket_weapon,&held);
    const bool equipped=mission && held && held==singularity_weapon;
    const bool trigger=equipped && tech_key(VK_LBUTTON) && !tech_extra_open && !atomic_load(&rocket_tv_control);
    if (trigger) singularity_charge_time=fminf(field_value(FS_SG_CHARGE),singularity_charge_time+dt);
    else singularity_charge_time=0;
    singularity_trigger=trigger;
    atomic_store(&singularity_charge_view,equipped?singularity_charge_time/field_value(FS_SG_CHARGE):0);
    atomic_store(&singularity_held_view,equipped);
    if (!mission) {
        AcquireSRWLockExclusive(&singularity_lock);
        memset(singularity_orbs,0,sizeof(singularity_orbs));singularity_target_count=0;singularity_scan_at=0;
        ReleaseSRWLockExclusive(&singularity_lock);
        AcquireSRWLockExclusive(&gravity_move_lock);gravity_move_count=0;ReleaseSRWLockExclusive(&gravity_move_lock);return;
    }
    bool active=false;
    AcquireSRWLockShared(&singularity_lock);
    for (unsigned i=0;i<SG_ORBS;++i) active|=singularity_orbs[i].serial!=0;
    ReleaseSRWLockShared(&singularity_lock);
    const ULONGLONG now=GetTickCount64();
    const bool authority=singularity_authority(mod);
    if (!singularity_set_velocity) singularity_set_velocity=hf_fn_SetVelocity(mod);
    if ((active || equipped) && now>=singularity_scan_at) {singularity_scan_at=now+150;singularity_scan(mod);}
    if (!active) return;
    const uintptr_t system=(uintptr_t)hf_global_ProjectileSystem(mod);
    unsigned damage_budget=16,push_budget=96;
    /* Game-thread owner; Lua only copies snapshots under this lock. */
    AcquireSRWLockExclusive(&singularity_lock);
    uint8_t target_checked[SG_TARGETS]={0};float target_points[SG_TARGETS][3];
    static unsigned first_orb;
    const unsigned begin=first_orb++%SG_ORBS;
    for (unsigned visited_orb=0;visited_orb<SG_ORBS;++visited_orb) {
        const unsigned i=(begin+visited_orb)%SG_ORBS;
        SingularityOrb* o=&singularity_orbs[i];if (!o->serial) continue;
        const bool was_flying=!o->stopped;
        o->age+=dt;
        if (!o->stopped) {
            uint16_t flags=0;uint32_t type=0;
            float travel=0,next[3];
            if (!system || o->slot>=2048 || api->read(system+0xE5040+o->slot*4,&type,4) || type!=o->type ||
                api->read(system+0x203C+o->slot*2,&flags,2) || !(flags&2) ||
                api->read(system+12352+o->slot*112+48,&travel,4) || !isfinite(travel) || travel+.1f<o->travel ||
                api->read(system+12352+o->slot*112,next,12) || !singularity_point_valid(next)) {
                o->stopped=true;o->stop_age=o->age;o->slot=UINT32_MAX;
            } else if (o->age>=2.5f) {
                memcpy(o->point,next,12);
                const float zero[3]={0};api->write(system+12352+o->slot*112+12,zero,12);
                o->stopped=true;o->stop_age=o->age;
            } else {
                memcpy(o->point,next,12);
                /* Retain the muzzle launch vector: native inherited velocity must not steer the orb. */
                api->write(system+12352+o->slot*112+12,o->velocity,12);
            }
            o->travel=travel;
        } else if (system && o->slot<2048) {
            uint32_t type=0;uint16_t flags=0;float travel=0;
            if (!api->read(system+0xE5040+o->slot*4,&type,4) && type==o->type &&
                !api->read(system+0x203C+o->slot*2,&flags,2) && (flags&2) &&
                !api->read(system+12352+o->slot*112+48,&travel,4) && isfinite(travel) && travel+.1f>=o->travel) {
                const float zero[3]={0};api->write(system+12352+o->slot*112+12,zero,12);
            } else o->slot=UINT32_MAX;
        }
        if (o->stopped && !o->grenade && !o->expanded) {o->radius*=1.3f;o->expanded=true;}
        if (o->stopped && o->age-o->stop_age>=o->stay) {
            if (!authority || (damage_budget && singularity_explode(mod,o,SG_COLLAPSE,o->point)) ||
                o->age-o->stop_age>o->stay+1) {
                if (authority && damage_budget) --damage_budget;
                o->serial=0;
            }
            continue;
        }
        const bool gravity=true;
        const float final_pull=o->stopped?1.0f+3.0f*fminf(1,fmaxf(0,(o->age-o->stop_age-(o->stay-.8f))/.8f)):1.0f;
        o->pulse-=dt;
        const bool pulse_due=gravity && o->pulse<=0;
        if (pulse_due) o->pulse=.5f;
        if (authority && pulse_due && damage_budget) {
            /* A native AP4 radial event every half second, independent of frame rate. */
            if (singularity_explode(mod,o,SG_GRAVITY,o->point)) --damage_budget;
        }
        /* AI walking rewrites velocity every update; reuse cached targets but pull every frame. */
        const float step=fminf(dt,.1f);
        const unsigned start=o->pull_cursor;
        if (authority) for (unsigned visited=0;visited<singularity_target_count;++visited) {
            const unsigned t=(start+visited)%singularity_target_count;
            o->pull_cursor=(t+1)%singularity_target_count;
            SingularityTarget* target=&singularity_targets[t];float point[3];
            if (rocket_distance2(target->point,o->point)>(o->radius+4)*(o->radius+4)) continue;
            if (!target_checked[t]) target_checked[t]=singularity_target_position(mod,target,target_points[t])?1:2;
            if (target_checked[t]!=1) continue;
            memcpy(point,target_points[t],12);
            point[2]+=.65f;
            if ((was_flying || rocket_distance2(o->previous,o->point)>.00001f) && damage_budget && o->hit_count<48 &&
                singularity_segment_distance(point,o->previous,o->point)<1.2f*1.2f) {
                bool seen=false;for (unsigned j=0;j<o->hit_count;++j) seen|=o->hit_units[j]==target->unit;
                if (!seen && singularity_explode(mod,o,SG_PASS,point)) {
                    o->hit_units[o->hit_count++]=target->unit;--damage_budget;
                }
            }
            const float distance=sqrtf(rocket_distance2(point,o->point));
            if (!push_budget) break;
            if (!gravity || distance>=o->radius) continue;
            float velocity[3]={0};const bool motion=singularity_motion(mod,target,velocity);
            if (target->rank>=2) {
                /* Per-second damping, never global time dilation or an absolute freeze. */
                const float damping=expf(-40.0f*step*field_value(FS_SG_PULL)*final_pull);
                velocity[0]*=damping;velocity[1]*=damping;
                if (pulse_due && field_value(FS_SG_PULL)>0)
                    api->apply_status(mod,target->entity,HF_STATUS_FLAMER_SLOWED,100);
            } else {
                const float strength=field_value(FS_SG_PULL)*final_pull;
                const float power=(target->rank?480.0f:720.0f)*strength;
                const float factor=fminf(1,step*power),speed=(target->rank?85.0f:105.0f)*strength;
                for (unsigned j=0;j<3;++j) {
                    const float carry=o->stopped?0:o->velocity[j];
                    const float convergence=fminf(50,1.0f/fmaxf(step,.001f));
                    const float desired=carry+(o->point[j]-point[j])*fminf(speed/fmaxf(distance,.2f),convergence);
                    velocity[j]+=factor*(desired-velocity[j]);
                }
                velocity[2]=fminf(12.0f,fmaxf(-12,velocity[2]));
                if (pulse_due && field_value(FS_SG_PULL)>0)
                    api->apply_status(mod,target->entity,HF_STATUS_FLAMER_SLOWED,100);
            }
            if (isfinite(velocity[0]) && isfinite(velocity[1]) && isfinite(velocity[2])) {
                if (motion && singularity_set_velocity) singularity_set_velocity(NULL,target->entity,velocity);
                if (field_value(FS_SG_PULL)>0) gravity_move_bounded(target,velocity,step,1.5f);--push_budget;
            }
        }
        memcpy(o->previous,o->point,12);
    }
    ReleaseSRWLockExclusive(&singularity_lock);
}

static void singularity_apply(HfMod* mod)
{
    if (!singularity_weapon) return;
    const HfApi* api=HF_API(mod);
    for (unsigned c=0;c<2;++c) for (unsigned k=0;k<3;++k) {
        const unsigned i=c*3+k;HfDamageInfo* d=(HfDamageInfo*)api->damage_row(singularity_damage[i]);
        if (!d) return;
        const float scale=1.3f*(c?1.7f:1)*field_value(FS_SG_DAMAGE);
        d->standard_damage=(int32_t)lroundf(singularity_base_damage[k][0]*scale);
        d->durable_damage=(int32_t)lroundf(singularity_base_damage[k][1]*scale);
        for (unsigned j=0;j<4;++j) d->armor_penetration[j]=4;
        d->stagger=k==SG_GRAVITY?0:100;d->push_force=k==SG_GRAVITY?0:60;
        d->demolition=k==SG_COLLAPSE?(c?40:30):0;
        HfExplosionSettings* b=&rocket_blast_rows[18+i];
        b->damage=singularity_damage[i];b->shrapnel_count=0;
        b->inner_radius=k==SG_GRAVITY?field_value(c?FS_SG_FULL_RADIUS:FS_SG_RADIUS):k==SG_PASS?.4f:c?2.5f:1.5f;
        b->outer_radius=k==SG_GRAVITY?b->inner_radius:k==SG_PASS?.8f:c?5.0f:3.0f;
        if (k==SG_GRAVITY) b->inner_radius*=.95f;
        b->shockwave_radius=k==SG_GRAVITY?0:b->outer_radius;
    }
    for (unsigned i=0;i<2;++i) {
        HfProjectileSettings* p=(HfProjectileSettings*)api->projectile_row(singularity_rounds[i]);
        if (p) {p->velocity=field_value(FS_SG_SPEED);p->gravity=p->drag=0;p->mass=1000;
            p->pellet_count=1;p->penetration_slowdown=0;p->lifetime=24;p->spawn_effect=p->flight_effect=0;
            p->impact_explosion=tech_impact_bound?436:0;p->expiry_explosion=0;}
    }
    uint32_t stride=0;
    HfWeaponCharge* charge=(HfWeaponCharge*)api->component_record("WeaponChargeComponentData",singularity_weapon,&stride);
    if (charge && stride==sizeof(*charge)) {
        charge->level_1=.01f;charge->level_1_projectile=singularity_rounds[0];
        charge->level_2=field_value(FS_SG_CHARGE);charge->level_2_projectile=singularity_rounds[1];
        charge->level_3=field_value(FS_SG_CHARGE)+.01f;charge->level_3_projectile=singularity_rounds[1];
        charge->minimum_seconds=charge->maximum_seconds=1;
        charge->damage_multiplier_min=charge->damage_multiplier_overcharge=1;
        charge->penetration_multiplier_min=charge->penetration_multiplier_overcharge=1;
        charge->arc_distance_multiplier_min=charge->arc_distance_multiplier_overcharge=1;
        charge->auto_fire_at_full=charge->explode_at_overcharge=0;
        charge->burst_shots=1;charge->overcharge_explosion=0;charge->overcharge_limit_seconds=FLT_MAX;
    }
    HfWeaponReload* reload=(HfWeaponReload*)api->component_record("WeaponReloadComponentData",singularity_weapon,&stride);
    if (reload && stride==sizeof(*reload)) reload->duration=field_value(FS_SG_RELOAD);
}

static void singularity_rows(HfMod* mod,HfEvent event,void* unused)
{
    (void)event;(void)unused;const HfApi* api=HF_API(mod);
    if (!rocket_blast_table) return;
    for (unsigned i=0;i<6;++i) {
        HfDamageInfo* d=(HfDamageInfo*)api->damage_row(singularity_damage[i]);if (!d) return;
        memset((uint8_t*)d+4,0,sizeof(*d)-4);
        HfExplosionSettings* b=&rocket_blast_rows[18+i];
        /* Gravity/pass pulses use a quiet native damage-only profile, not six grenade FX per second. */
        if (api->read(rocket_blast_table[i%3==SG_COLLAPSE?155:154],b,sizeof(*b))) return;
        if (i%3!=SG_COLLAPSE) memset((uint8_t*)b+0x20,0,sizeof(*b)-0x20);
        const uint32_t id=441+i;memcpy(b,&id,4);
    }
    singularity_apply(mod);singularity_ready=true;
    api->log(mod,"SG-12 ready: immediate gravity, AP4, 7.5/14m pull, 6/10s stay, 3/5m collapse");
}

static void singularity_entities(HfMod* mod,HfEvent event,void* unused)
{
    (void)event;(void)unused;singularity_apply(mod);
    uint32_t size=0;
    const uintptr_t charge=HF_API(mod)->component_record("WeaponChargeComponentData",singularity_weapon,&size);
    if (!charge || size!=sizeof(HfWeaponCharge)) HF_API(mod)->log(mod,"SG-12 ERROR: missing private native charge component");
}

static bool singularity_install(HfMod* mod)
{
    const HfApi* api=HF_API(mod);
    for (unsigned i=0;i<6;++i) {
        char name[96];snprintf(name,sizeof(name),SG_PREFIX"damage_%u",i);
        const HfDamage d={.size=sizeof(d),.base=56,.name=name};
        if (!(singularity_damage[i]=api->add_damage(mod,&d))) return false;
    }
    for (unsigned i=0;i<2;++i) {
        const HfProjectile p={.size=sizeof(p),.base=HF_PROJECTILE_APW1_ANTIMATERIEL_RIFLE,
            .name=i?SG_PREFIX"charged":SG_PREFIX"ordinary",.damage=singularity_damage[i*3]};
        if (!(singularity_rounds[i]=api->add_projectile(mod,&p))) return false;
    }
    static const char* components[]={"ProjectileWeaponComponentData","WeaponMagazineComponentData",
        "WeaponReloadComponentData","WeaponDataComponentData","WeaponChargeComponentData",NULL};
    const HfWeapon weapon={.size=sizeof(weapon),.base=HF_ITEM_PLAS101_PURIFIER,
        .unit=SG_PREFIX"weapon",.designation="SG-12",.name="奇点",
        .description="科研部将稳定的微型黑洞封装进单兵投射器。轻扣扳机释放引力核心，持续蓄能则展开更大的事件视界。坍缩之前，众生平等。难以置信，我们追逐着星空！",
        .own_components=components,.projectile=singularity_rounds[0],.sound_from=HF_ITEM_PLAS1_SCORCHER};
    const uint32_t id=api->add_weapon(mod,&weapon);
    if (!id || !(singularity_weapon=api->weapon_entity(id))) return false;
    if (hf_set(mod,singularity_weapon,WeaponMagazine,capacity,HF_U32(2)) ||
        hf_set(mod,singularity_weapon,WeaponMagazine,first_projectile,HF_U32(singularity_rounds[0])) ||
        hf_set(mod,singularity_weapon,WeaponMagazine,max_magazines,HF_U32(4)) ||
        hf_set(mod,singularity_weapon,WeaponMagazine,starting_magazines,HF_U32(4)) ||
        hf_set(mod,singularity_weapon,WeaponMagazine,magazines_from_supply,HF_U32(2)) ||
        hf_set(mod,singularity_weapon,WeaponMagazine,chambered,HF_U8(0)) ||
        hf_set(mod,singularity_weapon,WeaponReload,duration,HF_F32(1.65f))) return false;
    for (unsigned i=0;i<3;++i) {
        const HfField field=HF_FIELD_AT(ProjectileWeapon,fire_rate,i);const HfValue v=HF_F32(60);
        if (api->set_field(mod,singularity_weapon,&field,&v)) return false;
    }
    singularity_realize_next=rocket_realize_extension;rocket_realize_extension=singularity_realize;
    singularity_contact_next=tech_contact_observer;tech_contact_observer=singularity_contact;
    field_projectile_ignore=singularity_ignore;
    return !hf_on_projectiles_ready(mod,singularity_rows,NULL) &&
        !hf_on_entities_ready(mod,singularity_entities,NULL) && !hf_on_game_thread(mod,singularity_tick,NULL);
}
