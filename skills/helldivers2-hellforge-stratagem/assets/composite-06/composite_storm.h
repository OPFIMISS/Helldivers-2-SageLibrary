#pragma once

typedef struct CompositeArcHit {
    uint8_t event[0x70];
    uint32_t target,unit;
} CompositeArcHit;
typedef struct CompositeArcVolley {
    uint32_t source,unit,count;
    ULONGLONG started,last_hit;
    void* system;
    uint64_t args[4];
    CompositeArcHit hits[8];
} CompositeArcVolley;
static CompositeArcVolley composite_volleys[16];
static SRWLOCK composite_volley_lock=SRWLOCK_INIT;
static CompositeSealHit composite_storm_impacts[32];
static unsigned composite_storm_impact_count;
static SRWLOCK composite_storm_impact_lock=SRWLOCK_INIT;

static bool composite_heat_weapon(unsigned kind)
{
    return kind==COMPOSITE_THUNDER || kind==COMPOSITE_STORM;
}

static bool composite_heat_capacity(float heat,float cost)
{
    return isfinite(heat) && heat>=0 && heat+cost<=100.00001f;
}

static unsigned composite_ripper_cost(unsigned mode)
{
    return mode?COMPOSITE_RIPPER_SLUG_COST:1;
}

static void composite_ripper_begin(CompositeWeapon* w)
{
    w->volley_seen=false;w->volley_remaining=0;w->volley_allowed=false;
}

static bool composite_ripper_repeat(CompositeWeapon* w,uint32_t pellets)
{
    if (w->volley_seen && w->volley_remaining) {--w->volley_remaining;return true;}
    w->volley_seen=true;w->volley_remaining=pellets-1;
    w->volley_mode=w->mode;w->volley_allowed=false;
    return false;
}

static void composite_storm_begin(uint32_t source,uint32_t unit)
{
    const ULONGLONG now=GetTickCount64();
    AcquireSRWLockExclusive(&composite_volley_lock);
    for (unsigned i=0;i<16;++i) if (!composite_volleys[i].source) {
        composite_volleys[i]=(CompositeArcVolley){.source=source,.unit=unit,.started=now,.last_hit=now};
        break;
    }
    ReleaseSRWLockExclusive(&composite_volley_lock);
}

static void composite_storm_capture(void* system,const uint8_t* event,uint32_t source,uint32_t target,
    uint64_t r8,uint64_t r9,uint64_t s5,uint64_t s6)
{
    HfRef resource=0;
    const uint32_t unit=optical_entity_unit(HF_API(tech_mod),
        (uintptr_t)hf_global_EntityManager(tech_mod),target,&resource);
    if (!unit || !composite_arc_enemy(resource) || !composite_arc_living(unit)) return;
    const ULONGLONG now=GetTickCount64();
    AcquireSRWLockExclusive(&composite_volley_lock);
    for (unsigned i=0;i<16;++i) {
        CompositeArcVolley* volley=&composite_volleys[i];
        if (volley->source!=source || now-volley->started>180 || volley->count>=8) continue;
        CompositeArcHit* hit=&volley->hits[volley->count++];
        memcpy(hit->event,event,sizeof(hit->event));hit->target=target;hit->unit=unit;
        volley->system=system;volley->args[0]=r8;volley->args[1]=r9;
        volley->args[2]=s5;volley->args[3]=s6;volley->last_hit=now;
        break;
    }
    ReleaseSRWLockExclusive(&composite_volley_lock);
}

static unsigned composite_return_index(unsigned count,unsigned hit)
{
    return count && count<=8 && hit>=count && hit<8?hit%count:UINT32_MAX;
}

static void composite_storm_returns(HfMod* mod,ULONGLONG now)
{
    const HfApi* api=HF_API(mod);
    const uintptr_t entities=(uintptr_t)hf_global_EntityManager(mod);
    for (unsigned i=0;i<16;++i) {
        CompositeArcVolley volley={0};
        AcquireSRWLockExclusive(&composite_volley_lock);
        CompositeArcVolley* pending=&composite_volleys[i];
        if (pending->source && (now-pending->last_hit>=60 || now-pending->started>=180)) {
            volley=*pending;*pending=(CompositeArcVolley){0};
        }
        ReleaseSRWLockExclusive(&composite_volley_lock);
        if (!volley.source || !volley.count || !volley.system || !composite_damage_next ||
            optical_entity_unit(api,entities,volley.source,NULL)!=volley.unit) continue;
        /* Reuse only real, native hits. Never invent a hit through a wall or on
         * an ally. The captured 25480438 consumer reads the self-contained raw
         * event; R8/R9 are overwritten before use and no stack args are read. */
        for (unsigned hit=volley.count;hit<8;++hit) {
            const unsigned at=composite_return_index(volley.count,hit);
            CompositeArcHit* stored=&volley.hits[at];
            HfRef resource=0;
            if (optical_entity_unit(api,entities,stored->target,&resource)!=stored->unit ||
                !composite_arc_enemy(resource) || !composite_arc_living(stored->unit)) continue;
            uint8_t copy[0x70];memcpy(copy,stored->event,sizeof(copy));
            composite_damage_next(volley.system,copy,volley.args[0],volley.args[1],volley.args[2],volley.args[3]);
        }
    }
}

static uint64_t composite_local_peer(void)
{
    const HfApi* api=HF_API(tech_mod);
    const uintptr_t record=optical_ptr(api,tech_game+0x347CEF0);
    uint64_t peer=0;
    if (record) api->read(record+0xB398,&peer,8);
    return peer;
}

static bool composite_storm_emit(const float point[3],const float direction[3],uint32_t source,
    uint32_t owner,uint32_t seed,unsigned mode)
{
    const uintptr_t manager=optical_ptr(HF_API(tech_mod),tech_game+0x346D5B0);
    if (!manager || !composite_arc_create_next || mode>1 || !composite_arc_filter_ready) return false;
    composite_arc_refresh(tech_mod);
    const uint32_t slot=composite_arc_create((void*)manager,point,direction,&composite_storm_arcs[mode],
        source,owner,composite_local_peer(),seed,1);
    return slot<256;
}

static void composite_storm_impact_tick(void)
{
    CompositeSealHit pending[32];
    AcquireSRWLockExclusive(&composite_storm_impact_lock);
    const unsigned count=composite_storm_impact_count;
    memcpy(pending,composite_storm_impacts,count*sizeof(*pending));composite_storm_impact_count=0;
    ReleaseSRWLockExclusive(&composite_storm_impact_lock);
    for (unsigned i=0;i<count;++i) {
        float direction[3];
        for (unsigned j=0;j<3;++j) direction[j]=pending[i].origin[j]-pending[i].point[j];
        if (!rocket_normalize(direction)) {direction[0]=1;direction[1]=direction[2]=0;}
        /* Step out of the contact surface, so the native arc starts in air. */
        float point[3];
        for (unsigned j=0;j<3;++j) point[j]=pending[i].point[j]+direction[j]*0.08f;
        composite_storm_emit(point,direction,pending[i].source,pending[i].owner,(uint32_t)GetTickCount64(),1);
    }
}

static bool composite_new_install(HfMod* mod,uint32_t heading);
static void composite_new_entities(HfMod* mod);
static bool composite_new_rows(HfMod* mod);
