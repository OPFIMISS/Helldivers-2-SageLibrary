/* A log-only module. Use an owner ID per feature. Keep all user data alive until cancellation. */
#include "sagekit.h"

static SkContext context;
enum { DEMO_OWNER=1 };

static void report(SkContext* c, void* user) {
    (void)user;
    c->api->log(c->mod,"[SageKit] mission timer completed on the game thread");
}

static void enter(SkContext* c, const HfEventInfo* event, void* user) {
    (void)event;
    (void)user;
    if (!sk_after(c,DEMO_OWNER,2.0,report,NULL))
        c->api->log(c->mod,"[SageKit] timer request was refused");
}

static void ready(HfMod* mod, HfEvent event, void* user) {
    (void)event;
    (void)user;
    HF_API(mod)->log(mod,"[SageKit] entity data ready");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod) {
    if (!sk_init(&context,api,mod) || !SK_HAS(api,log)) return 1;
    if (!sk_listen(&context,HF_ON_MISSION_START,sizeof(HfStateEvent),0,enter,NULL)) return 1;
    if (!sk_on_load(&context,HF_EVENT_ENTITIES_READY,ready,NULL)) return 1;
    return sk_start(&context) ? 0 : 1;
}
