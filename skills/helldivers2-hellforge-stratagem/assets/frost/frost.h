#pragma once
/* gameplay module. */

#define FROST_PREFIX "liuli/field_support/frost/"
#define FROST_TARGETS 128u
enum { FROST_DIRECT,FROST_BITE,FROST_SLOW,FROST_FREEZE,FROST_BREAK,FROST_DAMAGE_COUNT };
static HfRef frost_weapon;
static uint32_t frost_damage[FROST_DAMAGE_COUNT],frost_round;
static bool frost_ready,frost_native_ready;
static uintptr_t frost_game;
typedef struct FrostTarget {
    SingularityTarget target;
    uint32_t source,owner;
    uint64_t peer;
    ULONGLONG hit,until,frozen,thaw;
    float meter,raw,applied;
    bool projected,queued,was_frozen;
    /* Only timers created by this rifle may be lengthened or shortened. */
    uint8_t status_owned,status_pending;
    float status_end[4];
} FrostTarget;
typedef struct FrostImpact {float point[3];uint32_t source,owner;uint64_t peer;ULONGLONG stamp;} FrostImpact;
static FrostTarget frost_targets[FROST_TARGETS];
static FrostImpact frost_impacts[64];
static FrostImpact frost_clouds[32];
static unsigned frost_cloud_cursor;
static unsigned frost_impact_count;
static SRWLOCK frost_lock=SRWLOCK_INIT;
static HfFn_QueueStatusRequest frost_status_request;
static void (*frost_slow_multiply_next)(void*,uint32_t,uint32_t,float);
static void (*frost_slow_set_next)(void*,uint32_t,uint32_t,float);

static float frost_threshold(unsigned rank) {return rank>=2?24.0f:rank?10.0f:5.0f;}

static FrostTarget* frost_find(uint32_t entity)
{
    for (unsigned i=0;i<FROST_TARGETS;++i)
        if (frost_targets[i].target.entity==entity && entity) return &frost_targets[i];
    return NULL;
}

static uintptr_t frost_speed_record(uint32_t entity)
{
    const HfApi* api=HF_API(tech_mod);
    const uintptr_t manager=optical_ptr(api,frost_game+0x3326CF8);
    uint32_t index=UINT32_MAX;
    if (!manager || !optical_index(api,manager+0x20,entity,&index) || index>=65536) return 0;
    const uintptr_t records=optical_ptr(api,manager+0x48);
    return records?records+(uintptr_t)index*0x34+4:0;
}

static void frost_speed_restore(FrostTarget* t)
{
    if (!t->projected) return;
    const uintptr_t at=frost_speed_record(t->target.entity);float value;
    if (at && !HF_API(tech_mod)->read(at,&value,4) && value==t->applied)
        HF_API(tech_mod)->write(at,&t->raw,4);
    t->projected=false;
}

static void frost_speed_apply(FrostTarget* t,ULONGLONG now)
{
    const uintptr_t at=frost_speed_record(t->target.entity);float raw;
    if (!at || HF_API(tech_mod)->read(at,&raw,4) || !isfinite(raw) || raw<0 || raw>16) return;
    if (t->projected && raw==t->applied) raw=t->raw;
    t->raw=raw;t->applied=raw*(now<t->frozen?0.0f:now<t->until?.40f:1.0f);
    t->projected=!HF_API(tech_mod)->write(at,&t->applied,4);
}

__attribute__((used,noinline)) static void frost_slow_multiply(void* manager,uint32_t entity,uint32_t channel,float value)
{
    /* The original has no missing-record guard; match the earlier exoskeleton hook. */
    if (!entity || !frost_speed_record(entity)) return;
    AcquireSRWLockExclusive(&frost_lock);FrostTarget* t=frost_find(entity);
    if (t) frost_speed_restore(t);
    ReleaseSRWLockExclusive(&frost_lock);
    frost_slow_multiply_next(manager,entity,channel,value);
    AcquireSRWLockExclusive(&frost_lock);t=frost_find(entity);
    if (t) frost_speed_apply(t,GetTickCount64());
    ReleaseSRWLockExclusive(&frost_lock);
}

__attribute__((used,noinline)) static void frost_slow_set(void* manager,uint32_t entity,uint32_t channel,float value)
{
    if (!entity || !frost_speed_record(entity)) return;
    frost_slow_set_next(manager,entity,channel,value);
    if (channel!=1) return;
    AcquireSRWLockExclusive(&frost_lock);FrostTarget* t=frost_find(entity);
    if (t) {t->projected=false;frost_speed_apply(t,GetTickCount64());}
    ReleaseSRWLockExclusive(&frost_lock);
}

/* Preserve the native non-ABI register contract, as in exoskeleton.h. */
#define FROST_SPEED_BRIDGE(name,worker) \
__attribute__((used,naked)) static void name(void) { __asm__ volatile( \
    "pushq %rax\n\tpushq %rcx\n\tpushq %rdx\n\tpushq %r8\n\tpushq %r9\n\tpushq %r10\n\tpushq %r11\n\tsubq $128,%rsp\n\t" \
    "movdqu %xmm0,32(%rsp)\n\tmovdqu %xmm1,48(%rsp)\n\tmovdqu %xmm2,64(%rsp)\n\tmovdqu %xmm3,80(%rsp)\n\tmovdqu %xmm4,96(%rsp)\n\tmovdqu %xmm5,112(%rsp)\n\t" \
    "callq " #worker "\n\t" \
    "movdqu 32(%rsp),%xmm0\n\tmovdqu 48(%rsp),%xmm1\n\tmovdqu 64(%rsp),%xmm2\n\tmovdqu 80(%rsp),%xmm3\n\tmovdqu 96(%rsp),%xmm4\n\tmovdqu 112(%rsp),%xmm5\n\t" \
    "addq $128,%rsp\n\tpopq %r11\n\tpopq %r10\n\tpopq %r9\n\tpopq %r8\n\tpopq %rdx\n\tpopq %rcx\n\tpopq %rax\n\tretq\n\t"); }
FROST_SPEED_BRIDGE(frost_multiply_bridge,frost_slow_multiply)
FROST_SPEED_BRIDGE(frost_set_bridge,frost_slow_set)
#undef FROST_SPEED_BRIDGE

static uintptr_t frost_status_slot(uint32_t entity,uint32_t status)
{
    const HfApi* api=HF_API(tech_mod);
    const uintptr_t manager=optical_ptr(api,frost_game+0x3326620);
    uint32_t index,count=0;
    if (!manager || !optical_index(api,manager+0x12C0,entity,&index) || index>=65536) return 0;
    const uintptr_t records=optical_ptr(api,manager+0x12E0);
    const uintptr_t record=records+(uintptr_t)index*0xDD8;
    if (!records || api->read(record+8,&count,4) || count>32) return 0;
    for (unsigned i=0;i<count;++i) {
        const uintptr_t at=record+0x530+i*0x30;uint32_t type=0;
        if (!api->read(at,&type,4) && type==status) return at;
    }
    return 0;
}

static bool frost_queue_status(uint32_t entity,uint32_t status,uint32_t owner)
{
    const HfApi* api=HF_API(tech_mod);const HfCombatQueues* q=hf_global_CombatQueues(tech_mod);
    const uintptr_t row=optical_ptr(api,frost_game+0x37C5C50+status*8);
    uint32_t type=0;
    if (!frost_status_request || !q || q->status_count>=4000 || !row ||
        api->read(row,&type,4) || type!=status) return false;
    frost_status_request(NULL,status,entity,1000,owner,0);return true;
}

static void frost_status_timers(FrostTarget* t,ULONGLONG now)
{
    const HfApi* api=HF_API(tech_mod);
    for (unsigned k=0;k<4;++k) if ((t->status_owned|t->status_pending)&(1u<<k)) {
        const uintptr_t at=frost_status_slot(t->target.entity,37+k);
        float elapsed=0,end=0;
        if (!at || api->read(at+0xC,&elapsed,4) || api->read(at+0x10,&end,4) ||
            !isfinite(elapsed) || !isfinite(end)) continue;
        if ((t->status_owned&(1u<<k)) && fabsf(end-t->status_end[k])>.05f) {
            /* Another source refreshed this status. Leave its longer stun alone. */
            t->status_owned&=~(1u<<k);t->status_pending&=~(1u<<k);continue;
        }
        const float remaining=now<t->frozen?(t->frozen-now)*.001f:0;
        const float desired=elapsed+remaining;
        if (!api->write(at+0x10,&desired,4)) {
            t->status_end[k]=desired;t->status_owned|=1u<<k;t->status_pending&=~(1u<<k);
        }
    }
}

static bool frost_identity(HfMod* mod,uint32_t entity,SingularityTarget* result)
{
    const HfApi* api=HF_API(mod);const HfHealthManager* h=hf_global_HealthManager(mod);
    if (!entity || !h || !h->descriptors || !h->records || h->count>65536) return false;
    for (unsigned i=0;i<h->count;++i) {
        struct {HfRef resource;uint32_t entity,unit;} d;
        const uintptr_t p=optical_ptr(api,(uintptr_t)h->descriptors+i*8);
        if (!p || api->read(p,&d,sizeof(d)) || d.entity!=entity) continue;
        if (!composite_arc_enemy(d.resource)) return false;
        *result=(SingularityTarget){.entity=entity,.unit=d.unit,.index=i,.resource=d.resource,
            .rank=rocket_target_rank(d.resource)};
        return singularity_target_position(mod,result,result->point);
    }
    return false;
}

/* Game-thread only. Repeated pellets/impact callbacks of one shot count once. */
static void frost_hit(HfMod* mod,const SingularityTarget* target,const FrostImpact* hit)
{
    const ULONGLONG now=hit->stamp;
    AcquireSRWLockExclusive(&frost_lock);FrostTarget* t=frost_find(target->entity);
    if (t && t->target.unit!=target->unit) {*t=(FrostTarget){0};t=NULL;}
    if (!t) for (unsigned i=0;i<FROST_TARGETS;++i) if (!frost_targets[i].target.entity) {
        t=&frost_targets[i];*t=(FrostTarget){.target=*target};break;
    }
    if (t && (!t->hit || now>=t->hit+30)) {
        t->hit=now;t->until=now+8000;t->source=hit->source;t->owner=hit->owner;t->peer=hit->peer;
        if (now>=t->frozen && now>=t->thaw && (t->meter+=1)>=frost_threshold(target->rank)) {
            t->meter=0;t->frozen=now+4000;t->was_frozen=true;t->queued=true;
        }
    }
    ReleaseSRWLockExclusive(&frost_lock);
    (void)mod;
}

static void frost_pre(HfMod* mod,const HfEventInfo* info,void* unused)
{
    (void)unused;HfDamagePreEvent* pre=(HfDamagePreEvent*)info;
    if (!frost_ready || !singularity_authority(mod) || HF_API(mod)->game_state(mod)!=HF_STATE_MISSION) return;
    const ULONGLONG now=GetTickCount64();bool brittle=false;
    AcquireSRWLockShared(&frost_lock);FrostTarget* t=frost_find(pre->damage.target);
    brittle=t && now<t->until;
    ReleaseSRWLockShared(&frost_lock);
    if (brittle && pre->damage.amount>0) {
        const int64_t damage=(int64_t)pre->damage.amount*115+50;
        pre->damage.amount=(int32_t)(damage/100>INT32_MAX?INT32_MAX:damage/100);
    }
}

static void frost_damage_event(HfMod* mod,const HfDamageEvent* e,void* unused)
{
    (void)unused;
    if (!frost_ready || e->kind!=0 || !e->target || !singularity_authority(mod)) return;
    const HfApi* api=HF_API(mod);const uint32_t source=e->dealer==0x7FFF?0:api->entity_of_network(mod,e->dealer);
    HfRef resource=0;optical_entity_unit(api,(uintptr_t)hf_global_EntityManager(mod),source,&resource);
    /* Impact dealers may be the projectile instead of its weapon entity. */
    if (resource!=frost_weapon && e->element!=frost_round && e->element!=frost_damage[FROST_DIRECT]) return;
    SingularityTarget target;if (!frost_identity(mod,e->target,&target)) return;
    FrostImpact hit={.source=source,.owner=e->owner==0x7FFF?0:api->entity_of_network(mod,e->owner),
        .peer=e->creditor,.stamp=GetTickCount64()};
    memcpy(hit.point,e->position,12);frost_hit(mod,&target,&hit);
}

static void frost_explosion(HfMod* mod,const HfExplosionEvent* e,void* unused)
{
    (void)unused;
    if (!frost_ready || e->type!=451 || !singularity_authority(mod)) return;
    AcquireSRWLockExclusive(&frost_lock);
    if (frost_impact_count<64) {
        FrostImpact* p=&frost_impacts[frost_impact_count++];
        *p=(FrostImpact){.source=e->source,.owner=e->owner,.peer=e->creditor,.stamp=GetTickCount64()};
        memcpy(p->point,e->position,12);
        frost_clouds[frost_cloud_cursor++%32]=*p;
    }
    ReleaseSRWLockExclusive(&frost_lock);
}

static void frost_tick(HfMod* mod,float dt,void* unused)
{
    (void)unused;const HfApi* api=HF_API(mod);if (!isfinite(dt) || dt<=0 || dt>1) return;
    const bool mission=api->game_state(mod)==HF_STATE_MISSION && singularity_authority(mod);
    if (!frost_native_ready) return;
    const ULONGLONG now=GetTickCount64();FrostImpact impacts[64];unsigned count=0;
    AcquireSRWLockExclusive(&frost_lock);
    count=frost_impact_count;memcpy(impacts,frost_impacts,count*sizeof(*impacts));frost_impact_count=0;
    ReleaseSRWLockExclusive(&frost_lock);
    /* One scan for a batch of impacts, never a whole-enemy scan per frame. */
    const HfHealthManager* h=count && mission?hf_global_HealthManager(mod):NULL;
    for (unsigned i=0;h && h->count<=65536 && h->descriptors && h->records && i<h->count;++i) {
        struct {HfRef resource;uint32_t entity,unit;} d;
        const uintptr_t p=optical_ptr(api,(uintptr_t)h->descriptors+i*8);
        if (!p || api->read(p,&d,sizeof(d)) || !composite_arc_enemy(d.resource)) continue;
        SingularityTarget target={.entity=d.entity,.unit=d.unit,.index=i,.resource=d.resource,
            .rank=rocket_target_rank(d.resource)};
        if (!singularity_target_position(mod,&target,target.point)) continue;
        target.point[2]+=.5f;
        for (unsigned j=0;j<count;++j) if (rocket_distance2(target.point,impacts[j].point)<=1.3f*1.3f)
            frost_hit(mod,&target,&impacts[j]);
    }
    FrostTarget breaks[16];unsigned broken=0;
    AcquireSRWLockExclusive(&frost_lock);
    for (unsigned i=0;i<FROST_TARGETS;++i) {
        FrostTarget* t=&frost_targets[i];if (!t->target.entity) continue;
        float point[3];const bool alive=singularity_target_position(mod,&t->target,point);
        if (!mission || !alive) {
            if (alive) {frost_speed_restore(t);t->frozen=0;frost_status_timers(t,now);}
            *t=(FrostTarget){0};continue;
        }
        memcpy(t->target.point,point,12);
        if (t->queued) {
            t->queued=false;t->status_owned=t->status_pending=0;
            for (unsigned k=0;k<4;++k) if (!frost_status_slot(t->target.entity,37+k) &&
                frost_queue_status(t->target.entity,37+k,t->owner)) t->status_pending|=1u<<k;
        }
        frost_status_timers(t,now);
        if (now<t->frozen) {
            float velocity[3]={0};if (singularity_set_velocity) singularity_set_velocity(NULL,t->target.entity,velocity);
        } else if (t->was_frozen && broken<16) {
            breaks[broken++]=*t;t->was_frozen=false;t->thaw=now+100;t->status_owned=t->status_pending=0;
        }
        if (now>t->hit+4000) t->meter=fmaxf(0,t->meter-dt*frost_threshold(t->target.rank)/6.0f);
        if (now>=t->until) frost_speed_restore(t);else frost_speed_apply(t,now);
        if (now>=t->until && !t->was_frozen && t->meter<=0) *t=(FrostTarget){0};
    }
    ReleaseSRWLockExclusive(&frost_lock);
    const uintptr_t queue=(uintptr_t)hf_global_ExplosionQueue(mod);
    const HfFn_RequestExplosion request=hf_fn_RequestExplosion(mod);
    for (unsigned i=0;queue && request && i<broken;++i) {
        uint32_t n=256;if (api->read(queue+0x20,&n,4) || n>=240) break;
        FrostTarget* t=&breaks[i];float point[3];uint32_t node=16;
        memcpy(point,t->target.point,12);point[2]+=.45f;
        /* The root of a tall enemy can be below its collision actors. */
        float bone[3];if (rocket_native_node(api,t->target.entity,&node,bone)) memcpy(point,bone,12);
        tech_feedback(mod,FROST_PREFIX"rifle",4,320,point,.65f);
        request((void*)queue,point,452,t->source,t->owner,t->peer,0,0,1,0,0,0,0,0,0);
    }
}

static void frost_bind(HfMod* mod,HfEvent event,void* unused)
{
    (void)event;(void)unused;const HfApi* api=HF_API(mod);frost_game=api->module_base("game.dll",NULL);
    frost_status_request=(HfFn_QueueStatusRequest)hf_function_(mod,"QueueStatusRequest");
    if (!frost_game || !frost_status_request ||
        !api->code_matches(frost_game+0x699D10,"48 83 EC 38 8B C2 4C 69 D0 D8 0D 00 00") ||
        !api->code_matches(frost_game+0x69A3BD,"F3 41 0F 11 6D 18")) {
        api->log(mod,"Frost: native status-instance layout refused; cryo effects disabled");return;
    }
    if (api->hook_ex(mod,frost_game+0x9CCA30,(void*)frost_multiply_bridge,(void**)&frost_slow_multiply_next,10)) {
        api->log(mod,"Frost: speed multiplier hook refused");return;
    }
    if (api->hook_ex(mod,frost_game+0x9CCAE0,(void*)frost_set_bridge,(void**)&frost_slow_set_next,10)) {
        api->unhook(mod,frost_game+0x9CCA30);
        api->log(mod,"Frost: speed setter hook refused; multiplier hook removed");return;
    }
    frost_native_ready=true;
}

static void frost_rows(HfMod* mod,HfEvent event,void* unused)
{
    (void)event;(void)unused;const HfApi* api=HF_API(mod);frost_ready=false;
    if (!rocket_blast_table) return;
    for (unsigned i=0;i<FROST_DAMAGE_COUNT;++i) {
        HfDamageInfo* d=(HfDamageInfo*)api->damage_row(frost_damage[i]);if (!d) return;
        memset((uint8_t*)d+4,0,sizeof(*d)-4);
        d->standard_damage=i==FROST_DIRECT?48:i==FROST_BREAK?320:0;
        d->durable_damage=i==FROST_DIRECT?36:i==FROST_BREAK?320:0;
        for (unsigned j=0;j<4;++j) d->armor_penetration[j]=4;
        d->stagger=i==FROST_BREAK?35:5;
    }
    for (unsigned i=0;i<2;++i) {
        HfExplosionSettings* b=&rocket_blast_rows[28+i];
        if (api->read(rocket_blast_table[154],b,sizeof(*b))) return;
        memset((uint8_t*)b+0x20,0,sizeof(*b)-0x20);
        const uint32_t type=451+i;memcpy(b,&type,4);
        b->damage=frost_damage[i?FROST_BREAK:FROST_SLOW];
        b->inner_radius=b->outer_radius=i?.65f:1.3f;b->shockwave_radius=0;
    }
    HfProjectileSettings* p=(HfProjectileSettings*)api->projectile_row(frost_round);if (!p) return;
    p->pellet_count=1;p->velocity=950;p->gravity=p->drag=0;p->lifetime=2;
    p->impact_explosion=451;p->expiry_explosion=0;p->mass=5;
    /* Native enemy slow starts on the damage path; rifle lifetimes stay local. */
    HfDamageInfo* direct=(HfDamageInfo*)api->damage_row(frost_damage[FROST_DIRECT]);
    direct->status_1_type=HF_STATUS_FLAMER_SLOWED;direct->status_1_strength=100;
    frost_ready=true;
    api->log(mod,"Frost CR-40:48/36 AP4,750rpm,40/8,950m/s; cryo1.3m/8s; incoming1.15,speed0.4,freeze5/10/24hits/4s,thaw320AP4");
}

static void frost_entities(HfMod* mod,HfEvent event,void* unused)
{
    (void)event;(void)unused;const HfApi* api=HF_API(mod);
    /* Component records exist only after ENTITIES_READY. */
    uint32_t donor_size=0,own_size=0,modes[3];
    const uintptr_t donor=api->component_record("WeaponDataComponentData",HF_ENTITY_AR23_LIBERATOR,&donor_size);
    const uintptr_t own=api->component_record("WeaponDataComponentData",frost_weapon,&own_size);
    const size_t needed=offsetof(HfWeaponData,fire_modes)+sizeof(modes);
    if (!donor || !own || donor_size<needed || own_size<needed ||
        api->read(donor+offsetof(HfWeaponData,fire_modes),modes,sizeof(modes)) ||
        api->write(own+offsetof(HfWeaponData,fire_modes),modes,sizeof(modes)))
        api->log(mod,"Frost ERROR: native automatic-trigger copy failed");
}

static bool frost_install(HfMod* mod)
{
    const HfApi* api=HF_API(mod);
    static const char* names[]={"direct","frostbite","cryoslow","freeze","shatter"};
    for (unsigned i=0;i<FROST_DAMAGE_COUNT;++i) {
        char name[128];snprintf(name,sizeof(name),FROST_PREFIX"%s",names[i]);
        const HfDamage d={.size=sizeof(d),.base=56,.name=name};
        if (!(frost_damage[i]=api->add_damage(mod,&d))) return false;
    }
    const HfProjectile p={.size=sizeof(p),.base=149,.visual_from=149,.name=FROST_PREFIX"bolt",
        .damage=frost_damage[FROST_DIRECT],.spawn_effect=api->resource_hash(FROST_PREFIX"white_bolt"),
        .flight_effect=api->resource_hash(FROST_PREFIX"white_trail")};
    if (!(frost_round=api->add_projectile(mod,&p))) return false;
    static const char* components[]={"ProjectileWeaponComponentData","WeaponMagazineComponentData",
        "WeaponReloadComponentData","WeaponDataComponentData",NULL};
    const HfWeapon w={.size=sizeof(w),.base=HF_ITEM_PLAS1_SCORCHER,.unit=FROST_PREFIX"rifle",
        .designation="CR-40",.name="寒霜急冻步枪",
        .description="将超冷凝束送入敌人体内，寒气侵蚀装甲并逐步冻结目标。冻伤使其更易遭受伤害，解冻时的破冰冲击负责完成最后的说服。科研部保证：自由的热情，不受低温影响。",
        .own_components=components,.projectile=frost_round};
    const uint32_t id=api->add_weapon(mod,&w);if (!id || !(frost_weapon=api->weapon_entity(id))) return false;
    if (hf_set(mod,frost_weapon,WeaponMagazine,capacity,HF_U32(40)) ||
        hf_set(mod,frost_weapon,WeaponMagazine,first_projectile,HF_U32(frost_round)) ||
        hf_set(mod,frost_weapon,WeaponMagazine,starting_magazines,HF_U32(8)) ||
        hf_set(mod,frost_weapon,WeaponMagazine,max_magazines,HF_U32(8)) ||
        hf_set(mod,frost_weapon,WeaponMagazine,magazines_from_supply,HF_U32(4)) ||
        hf_set(mod,frost_weapon,WeaponMagazine,chambered,HF_U8(0)) ||
        hf_set(mod,frost_weapon,WeaponReload,duration,HF_F32(2.1f))) return false;
    for (unsigned i=0;i<3;++i) {
        const HfField f=HF_FIELD_AT(ProjectileWeapon,fire_rate,i);const HfValue v=HF_F32(750);
        if (api->set_field(mod,frost_weapon,&f,&v)) return false;
    }
    return !hf_on_game_loaded(mod,frost_bind,NULL) && !hf_on_entities_ready(mod,frost_entities,NULL) &&
        !hf_on_projectiles_ready(mod,frost_rows,NULL) &&
        !hf_on_game_thread(mod,frost_tick,NULL) && !hf_on_damage(mod,frost_damage_event,NULL,0) &&
        !hf_on_explosion(mod,frost_explosion,NULL,0) && api->subscribe(mod,HF_ON_DAMAGE_PRE,frost_pre,NULL,10);
}
