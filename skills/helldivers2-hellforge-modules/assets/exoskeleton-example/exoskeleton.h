/* Historical snapshot: slow accumulator rewriting is superseded.
 * See references/exoskeleton.md and slow-product.h before reusing. */
#pragma once

static HfMod* exo_mod;
static uintptr_t exo_game;
static bool exo_ready;
static _Atomic uint32_t exo_wearer;
static uint32_t exo_body;
static float exo_slow_raw=1,exo_slow_applied=1;
static bool exo_slow_tracked;
static _Thread_local unsigned exo_raw_stats;
static void* (*exo_movement_next)(const void*);
static float (*exo_stat_next)(void*,uint32_t,uint32_t);
static void (*exo_rebuild_next)(uint32_t);
static void (*exo_slow_multiply_next)(void*,uint32_t,uint32_t,float);
static void (*exo_slow_set_next)(void*,uint32_t,uint32_t,float);

static float exo_reload_factor(uint32_t wearer)
{
    return wearer && wearer==atomic_load(&exo_wearer)?1.25f:1.0f;
}

static float exo_reduce_slow(float raw)
{
    return isfinite(raw) && raw>=0 && raw<1 ? 1-(1-raw)*0.30f : raw;
}

static uintptr_t exo_slow_record(uint32_t wearer)
{
    const HfApi* api=HF_API(exo_mod);
    const uintptr_t manager=optical_ptr(api,exo_game+0x3326CF8);
    uint32_t index;
    if (!manager || !optical_index(api,manager+0x20,wearer,&index) || index>=65536) return 0;
    const uintptr_t records=optical_ptr(api,manager+0x48);
    return records?records+(uintptr_t)index*0x34+4:0;
}

static bool exo_slow_read(uintptr_t at,float* value)
{
    return at && !HF_API(exo_mod)->read(at,value,4) && isfinite(*value) && *value>=0;
}

static bool exo_slow_write(uintptr_t at,float value)
{
    return !HF_API(exo_mod)->write(at,&value,4);
}

static bool exo_slow_matches(float value)
{
    return exo_slow_tracked && value==exo_slow_applied;
}

static void exo_slow_project(uintptr_t at,float raw)
{
    const float effective=exo_reduce_slow(raw);
    exo_slow_tracked=false;
    if (exo_slow_write(at,effective)) {
        exo_slow_raw=raw;exo_slow_applied=effective;exo_slow_tracked=true;
    }
}

static void exo_slow_multiply(void* manager,uint32_t wearer,uint32_t unused,float factor)
{
    const bool own=wearer && wearer==atomic_load(&exo_wearer);
    const uintptr_t at=own?exo_slow_record(wearer):0;
    float value;
    /* Native status removal multiplies by the inverse of its original factor.
     * Keep that accumulator raw for the transaction, then project the result. */
    if (exo_slow_read(at,&value) && exo_slow_matches(value)) exo_slow_write(at,exo_slow_raw);
    exo_slow_multiply_next(manager,wearer,unused,factor);
    if (own && exo_slow_read(at,&value)) exo_slow_project(at,value);
}

static void exo_slow_set(void* manager,uint32_t wearer,uint32_t channel,float value)
{
    exo_slow_set_next(manager,wearer,channel,value);
    if (channel==1 && wearer && wearer==atomic_load(&exo_wearer)) {
        const uintptr_t at=exo_slow_record(wearer);
        float raw;
        if (exo_slow_read(at,&raw)) exo_slow_project(at,raw);
    }
}

static void* exo_movement(const void* descriptor)
{
    const void* original=exo_movement_next(descriptor);
    uint32_t wearer=0;
    if (!original || !descriptor) return (void*)original;
    memcpy(&wearer,(const uint8_t*)descriptor+8,4);
    if (!wearer || wearer!=atomic_load(&exo_wearer)) return (void*)original;
    static _Thread_local _Alignas(16) uint8_t copy[0x354];
    memcpy(copy,original,sizeof(copy));
    for (unsigned at=8;at<=0x2C;at+=4) {
        float speed;memcpy(&speed,copy+at,4);
        if (isfinite(speed) && speed>=0 && speed<=65) {
            speed*=1.15f;memcpy(copy+at,&speed,4);
        }
    }
    return copy;
}

__attribute__((used,noinline)) static float exo_stat(void* manager,uint32_t wearer,uint32_t stat)
{
    const float value=exo_stat_next(manager,wearer,stat);
    return stat==10 && !exo_raw_stats ? value*exo_reload_factor(wearer):value;
}

/* Native stat callers keep the stat id in r8 and an additive term in xmm2
 * across GetStat. A normal C detour is allowed to destroy both. */
__attribute__((used,naked)) static void exo_stat_bridge(void)
{
    __asm__ volatile(
        "pushq %rax\n\tpushq %rcx\n\tpushq %rdx\n\tpushq %r8\n\t"
        "pushq %r9\n\tpushq %r10\n\tpushq %r11\n\tsubq $112,%rsp\n\t"
        "movdqu %xmm1,32(%rsp)\n\tmovdqu %xmm2,48(%rsp)\n\t"
        "movdqu %xmm3,64(%rsp)\n\tmovdqu %xmm4,80(%rsp)\n\tmovdqu %xmm5,96(%rsp)\n\t"
        "callq exo_stat\n\t"
        "movdqu 32(%rsp),%xmm1\n\tmovdqu 48(%rsp),%xmm2\n\t"
        "movdqu 64(%rsp),%xmm3\n\tmovdqu 80(%rsp),%xmm4\n\tmovdqu 96(%rsp),%xmm5\n\t"
        "addq $112,%rsp\n\tpopq %r11\n\tpopq %r10\n\tpopq %r9\n\t"
        "popq %r8\n\tpopq %rdx\n\tpopq %rcx\n\tpopq %rax\n\tretq\n\t");
}

static void exo_rebuild(uint32_t wearer)
{
    /* Passive recalculation reads stats before writing them back. Do not bake
     * the temporary module bonus into armor stats or multiply it repeatedly. */
    ++exo_raw_stats;exo_rebuild_next(wearer);--exo_raw_stats;
}

static void exo_clear(void)
{
    const uint32_t wearer=atomic_exchange(&exo_wearer,0);
    if (wearer && exo_body && optical_entity_unit(HF_API(exo_mod),
        (uintptr_t)hf_global_EntityManager(exo_mod),wearer,NULL)==exo_body) {
        const uintptr_t at=exo_slow_record(wearer);
        float value;
        if (exo_slow_read(at,&value) && exo_slow_matches(value)) exo_slow_write(at,exo_slow_raw);
    }
    exo_body=0;exo_slow_tracked=false;
}

static void exo_state(uint32_t wearer,uint32_t unit)
{
    if (!exo_ready || !wearer || !unit) {exo_clear();return;}
    if (wearer!=atomic_load(&exo_wearer) || unit!=exo_body) {
        exo_clear();exo_body=unit;atomic_store(&exo_wearer,wearer);
    }
    const uintptr_t at=exo_slow_record(wearer);
    float raw;
    if (exo_slow_read(at,&raw) && !exo_slow_matches(raw)) exo_slow_project(at,raw);
}

static void exo_bind(HfMod* mod,HfEvent event,void* user)
{
    (void)event;(void)user;
    const HfApi* api=HF_API(mod);exo_mod=mod;exo_game=api->module_base("game.dll",NULL);
    if (!exo_game ||
        !api->code_matches(exo_game+0x508DB0,"48 83 EC 28 4C 8B D1 48 85 C9 75 07 33 C0 48 83 C4 28 C3 8B 41 08 3B 05 58 AE F7 02") ||
        !api->code_matches(exo_game+0xA079B0,"48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 40") ||
        !api->code_matches(exo_game+0x11DA190,"4C 8B DC 55 53 49 8D 6B E8 48 81 EC 08 01 00 00") ||
        !api->code_matches(exo_game+0x9CCA30,"48 83 EC 08 3B 15 E6 71 AB 02 4C 8B 15 B7 A2 95 02") ||
        !api->code_matches(exo_game+0x9CCAE0,"40 55 3B 15 38 71 AB 02 4C 8B 15 09 A2 95 02")) {
        api->log(mod,"Exoskeleton disabled: native movement/reload/slow signatures mismatch");return;
    }
    if (api->hook_ex(mod,exo_game+0x508DB0,(void*)exo_movement,(void**)&exo_movement_next,0) ||
        api->hook_ex(mod,exo_game+0x11DA190,(void*)exo_rebuild,(void**)&exo_rebuild_next,0) ||
        api->hook_ex(mod,exo_game+0xA079B0,(void*)exo_stat_bridge,(void**)&exo_stat_next,0) ||
        api->hook_ex(mod,exo_game+0x9CCA30,(void*)exo_slow_multiply,(void**)&exo_slow_multiply_next,0) ||
        api->hook_ex(mod,exo_game+0x9CCAE0,(void*)exo_slow_set,(void**)&exo_slow_set_next,0)) {
        api->log(mod,"Exoskeleton disabled: shared hook refused");return;
    }
    exo_ready=true;
    api->log(mod,"Exoskeleton: movement x1.15, received slow x0.30, all reload speeds x1.25");
}
