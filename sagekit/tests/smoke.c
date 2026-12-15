#include <assert.h>
#include <stdio.h>
#include <math.h>
#include "sagekit.h"
struct HfMod { const HfApi* api; };
static struct { HfListener fn; void* user; } routes[64];
static uint32_t state=HF_STATE_SHIP;
static HfTickCallback update;
static void* tick_user;
static int listeners, refuse, load_requests, fired, order, events, load_rc;
static uint32_t game_state(HfMod* m) { (void)m; return state; }
static int on(HfMod* m,HfEvent e,HfEventCallback f,void* u) {
    if (!load_rc) f(m,e,u);
    return load_rc;
}
static int subscribe(HfMod* m,uint32_t k,HfListener f,void* u,int32_t priority) {
    (void)m; (void)priority;
    if (++listeners==refuse) return 0;
    assert(k<64);
    routes[k].fn=f;
    routes[k].user=u;
    return 1;
}
static int tick(HfMod* m,HfTickCallback f,void* u) {
    (void)m;
    update=f;
    tick_user=u;
    return 1;
}
static int load(HfMod* m,uint64_t id) {
    (void)m;
    assert(id==100);
    return ++load_requests==1?HF_PACKAGE_LOADING:HF_PACKAGE_RESIDENT;
}
static void record(SkContext* c,void* u) { (void)c; (void)u; ++fired; }
static void reschedule(SkContext* c,void* u) {
    (void)u;
    ++fired;
    assert(sk_after(c,1,0,record,NULL));
}
static void ready(HfMod* m,HfEvent e,void* u) { (void)m; (void)e; (void)u; ++events; }
static void listener(SkContext* c,const HfEventInfo* e,void* u) {
    assert(c->mission && e->kind==HF_ON_MISSION_START);
    order=order*10+*(int*)u;
}
static void emit(HfMod* mod,uint32_t kind,uint32_t size) {
    HfStateEvent e={0};
    e.info.size=size;
    e.info.kind=kind;
    routes[kind].fn(mod,&e.info,routes[kind].user);
}
int main(void) {
    HfApi api={.version=20,.size=sizeof(HfApi),.game_state=game_state,.subscribe=subscribe,
               .on=on,.on_game_thread=tick,.load_package=load};
    HfMod mod={&api};
    SkContext broken={0},ctx={0};
    api.size=offsetof(HfApi,subscribe);
    assert(!sk_init(&broken,&api,&mod));
    api.size=sizeof(HfApi);
    assert(sk_init(&broken,&api,&mod));
    refuse=2;
    assert(!sk_start(&broken));
    emit(&mod,HF_ON_MISSION_START,sizeof(HfStateEvent));
    assert(!broken.mission && !broken.active);
    puts("PASS capability bounds and inert partial registration");
    listeners=refuse=0;
    assert(sk_init(&ctx,&api,&mod));
    assert(sk_on_load(&ctx,HF_EVENT_ENTITIES_READY,ready,NULL) && events==1);
    load_rc=1;
    assert(!sk_on_load(&ctx,HF_EVENT_ENTITIES_READY,ready,NULL) && events==1);
    int a=1,b=2;
    assert(sk_listen(&ctx,HF_ON_MISSION_START,sizeof(HfStateEvent),1,listener,&a));
    assert(sk_listen(&ctx,HF_ON_MISSION_START,sizeof(HfStateEvent),2,listener,&b));
    assert(sk_start(&ctx) && !sk_start(&ctx) && listeners==2);
    emit(&mod,HF_ON_MISSION_START,sizeof(HfEventInfo));
    assert(!order && !ctx.mission);
    state=HF_STATE_MISSION;
    emit(&mod,HF_ON_MISSION_START,sizeof(HfStateEvent));
    assert(order==21);
    puts("PASS loader return values, event size, priority and deduplication");
    uint64_t old=sk_after(&ctx,1,1,record,NULL);
    assert(sk_cancel(&ctx,old) && !sk_cancel(&ctx,old));
    assert(sk_after(&ctx,1,.5,reschedule,NULL) && !sk_cancel(&ctx,old));
    assert(sk_after(&ctx,2,0,record,NULL) && sk_cancel_owner(&ctx,2)==1);
    update(&mod,.25f,tick_user); assert(fired==0);
    update(&mod,.25f,tick_user); assert(fired==1);
    update(&mod,.01f,tick_user); assert(fired==2);
    assert(!sk_after(&ctx,1,NAN,record,NULL));
    for (int i=0;i<SK_MAX_TASKS;++i) assert(sk_after(&ctx,1,0,record,NULL));
    assert(!sk_after(&ctx,1,0,record,NULL));
    state=HF_STATE_SHIP;
    emit(&mod,HF_ON_MISSION_END,sizeof(HfStateEvent));
    state=HF_STATE_MISSION;
    update(&mod,3,tick_user); assert(fired==2);
    puts("PASS deferred work, owner cancellation, capacity and mission cleanup");
    assert(sk_package(&ctx,100)==HF_PACKAGE_LOADING && sk_package(&ctx,100)==HF_PACKAGE_LOADING && load_requests==1);
    update(&mod,.1f,tick_user);
    assert(sk_package(&ctx,100)==HF_PACKAGE_RESIDENT);
    update(&mod,.1f,tick_user);
    assert(sk_package(&ctx,100)==HF_PACKAGE_RESIDENT && load_requests==2);
    sk_stop(&ctx);
    assert(sk_package(&ctx,100)==-1 && !sk_after(&ctx,1,1,record,NULL));
    puts("PASS package coalescing and shutdown");
    HfProjectileSettings row={0};
    float shortest;
    assert(!sk_lifetime(&row,&shortest));
    row.lifetime=2; row.lifetime_variance=.25f;
    assert(sk_lifetime(&row,&shortest) && shortest==1.5f);
    row.lifetime_variance=1;
    assert(!sk_lifetime(&row,&shortest));
    row.lifetime=NAN; row.lifetime_variance=0;
    assert(!sk_lifetime(&row,&shortest));
    SkAmmo s;
    for (unsigned i=0;i<=400;++i) {
        assert(sk_ammo(&s,i,400,12));
        assert(s.shots*12+s.remainder==i && s.remainder<12);
    }
    assert(!sk_ammo(&s,401,400,12) && !sk_ammo(&s,400,400,0));
    puts("PASS resolved lifetime and read-only ammunition snapshots");
    return 0;
}
