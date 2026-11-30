#pragma once

static bool composite_arc_enemy(HfRef resource);
typedef struct CompositeArcTarget { uint32_t unit,entity,index; } CompositeArcTarget;
static CompositeArcTarget composite_arc_targets[4096];
static SRWLOCK composite_arc_target_lock=SRWLOCK_INIT;
static ULONGLONG composite_arc_target_at;
static bool composite_arc_filter_ready;
static void* composite_arc_ray_next;
static void* composite_arc_first_next;
static void* composite_arc_chain_next;
static void* composite_arc_ray_reject;
static void* composite_arc_first_reject;
static void* composite_arc_chain_reject;

static void composite_arc_refresh(HfMod* mod)
{
    const ULONGLONG now=GetTickCount64();
    if (now<composite_arc_target_at) return;
    composite_arc_target_at=now+200;
    const HfApi* api=HF_API(mod);
    const HfHealthManager* health=hf_global_HealthManager(mod);
    CompositeArcTarget entries[4096]={0};
    unsigned used=0;
    if (health && health->count<=65536 && health->descriptors && health->records) {
        for (unsigned i=0;i<health->count;++i) {
            struct { HfRef resource;uint32_t entity,unit; } d;
            const uintptr_t descriptor=optical_ptr(api,(uintptr_t)health->descriptors+i*8);
            if (!descriptor || api->read(descriptor,&d,sizeof(d)) || !d.entity || !d.unit ||
                !composite_arc_enemy(d.resource)) continue;
            unsigned at=(d.unit*2654435761u)&4095;
            for (unsigned n=0;n<4096;++n,at=(at+1)&4095)
                if (!entries[at].unit || entries[at].unit==d.unit) {
                    if (!entries[at].unit) ++used;
                    entries[at]=(CompositeArcTarget){d.unit,d.entity,i};break;
                }
            if (used==4096) break;
        }
    }
    AcquireSRWLockExclusive(&composite_arc_target_lock);
    memcpy(composite_arc_targets,entries,sizeof(entries));
    ReleaseSRWLockExclusive(&composite_arc_target_lock);
}

static CompositeArcTarget composite_arc_cached(uint32_t unit)
{
    CompositeArcTarget target={0};
    if (!unit) return target;
    AcquireSRWLockShared(&composite_arc_target_lock);
    unsigned at=(unit*2654435761u)&4095;
    for (unsigned n=0;n<4096 && composite_arc_targets[at].unit;++n,at=(at+1)&4095)
        if (composite_arc_targets[at].unit==unit) {target=composite_arc_targets[at];break;}
    ReleaseSRWLockShared(&composite_arc_target_lock);
    return target;
}

static bool composite_arc_living(uint32_t unit)
{
    const CompositeArcTarget target=composite_arc_cached(unit);
    if (!target.unit) return false;
    const HfApi* api=HF_API(rocket_mod);
    const HfHealthManager* health=hf_global_HealthManager(rocket_mod);
    struct { HfRef resource;uint32_t entity,unit; } d;
    int32_t hp=0;uint32_t life=2;
    if (!health || !health->descriptors || !health->records || health->count>65536 || target.index>=health->count)
        return false;
    const uintptr_t descriptor=optical_ptr(api,(uintptr_t)health->descriptors+target.index*8);
    const uintptr_t record=(uintptr_t)health->records+target.index*0x1B8;
    return descriptor && !api->read(descriptor,&d,sizeof(d)) && d.entity==target.entity && d.unit==unit &&
        !api->read(record+0x14,&hp,4) && hp>0 && !api->read(record+0x19C,&life,4) && life==0 &&
        optical_unit_alive && optical_unit_alive(unit);
}

__attribute__((used,noinline)) static bool composite_arc_candidate(const uint8_t* arc,uint32_t unit,uint32_t ray)
{
    const HfArcSettings* settings=NULL;
    memcpy(&settings,arc+0xD0,8);
    if (settings!=&composite_storm_arcs[0] && settings!=&composite_storm_arcs[1]) return true;
    /* Raw ray contacts retain solid terrain/cover. Only known enemy corpses
     * are skipped here; acquisition/chain lists admit living enemies only. */
    if (ray && !composite_arc_cached(unit).unit) return true;
    return composite_arc_living(unit);
}

/* Mid-function sites are in native call-aligned frames. Preserve flags, every
 * volatile GPR and XMM0..5 before deciding which original branch to resume. */
#define COMPOSITE_ARC_SAVE \
    "pushfq\n\tpushq %rax\n\tpushq %rcx\n\tpushq %rdx\n\tpushq %r8\n\t" \
    "pushq %r9\n\tpushq %r10\n\tpushq %r11\n\tsubq $128,%rsp\n\t" \
    "movdqu %xmm0,32(%rsp)\n\tmovdqu %xmm1,48(%rsp)\n\t" \
    "movdqu %xmm2,64(%rsp)\n\tmovdqu %xmm3,80(%rsp)\n\t" \
    "movdqu %xmm4,96(%rsp)\n\tmovdqu %xmm5,112(%rsp)\n\t"
#define COMPOSITE_ARC_RESTORE \
    "movdqu 32(%rsp),%xmm0\n\tmovdqu 48(%rsp),%xmm1\n\t" \
    "movdqu 64(%rsp),%xmm2\n\tmovdqu 80(%rsp),%xmm3\n\t" \
    "movdqu 96(%rsp),%xmm4\n\tmovdqu 112(%rsp),%xmm5\n\t" \
    "addq $128,%rsp\n\tpopq %r11\n\tpopq %r10\n\tpopq %r9\n\t" \
    "popq %r8\n\tpopq %rdx\n\tpopq %rcx\n\tpopq %rax\n\tpopfq\n\t"
#define COMPOSITE_ARC_BRIDGE(name,ray) \
    __attribute__((used,naked)) static void name(void) { __asm__ volatile( \
        COMPOSITE_ARC_SAVE "movq %r15,%rcx\n\tmovl 28(%r13),%edx\n\t" \
        "movl $" #ray ",%r8d\n\tcallq composite_arc_candidate\n\ttestb %al,%al\n\tjz 1f\n\t" \
        COMPOSITE_ARC_RESTORE "jmpq *" #name "_next(%rip)\n\t1:\n\t" \
        COMPOSITE_ARC_RESTORE "jmpq *" #name "_reject(%rip)\n\t"); }
COMPOSITE_ARC_BRIDGE(composite_arc_first,0)
COMPOSITE_ARC_BRIDGE(composite_arc_chain,0)
COMPOSITE_ARC_BRIDGE(composite_arc_ray,1)
#undef COMPOSITE_ARC_BRIDGE
#undef COMPOSITE_ARC_RESTORE
#undef COMPOSITE_ARC_SAVE

static bool composite_arc_filter_bind(HfMod* mod,uintptr_t game)
{
    const HfApi* api=HF_API(mod);
    if (!api->code_matches(game+0x13B57D0,"41 8B 7D 1C 8B D7 E8 A5 41 C2 FF") ||
        !api->code_matches(game+0x13B5FC4,"41 F7 45 20 00 00 80 00 75 32 41 8B 55 1C") ||
        !api->code_matches(game+0x13B7263,"85 FF 0F 84 62 09 00 00 41 3B 7F 40") ||
        !api->code_matches(game+0x13B65EA,"8B 4C 24 7C 48 8B 45 80") ||
        !api->code_matches(game+0x13B7BCD,"8B 4C 24 54 4C 8B 6C 24 70") ||
        !api->code_matches(game+0x13B5DBB,"8B 44 24 7C FF C0")) return false;
    composite_arc_ray_reject=(void*)(game+0x13B5DBB);
    composite_arc_first_reject=(void*)(game+0x13B65EA);
    composite_arc_chain_reject=(void*)(game+0x13B7BCD);
    return !api->hook_ex(mod,game+0x13B57D0,(void*)composite_arc_ray,&composite_arc_ray_next,0) &&
        !api->hook_ex(mod,game+0x13B5FC4,(void*)composite_arc_first,&composite_arc_first_next,0) &&
        !api->hook_ex(mod,game+0x13B7263,(void*)composite_arc_chain,&composite_arc_chain_next,0);
}
