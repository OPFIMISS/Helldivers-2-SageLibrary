/* SageKit 0.1.0. Embed this file in one SDK20 mod. No global state or additional DLL. */
#ifndef SAGEKIT_H
#define SAGEKIT_H
#include "hellforge_mod.h"
#define SK_VERSION 100
#define SK_MAX_LISTENERS 32
#define SK_MAX_TASKS 64
#define SK_MAX_PACKAGES 32
#define SK_HAS(api, member) ((api) && (api)->size >= offsetof(HfApi, member) + sizeof((api)->member) && (api)->member != NULL)

typedef struct SkContext SkContext;
typedef void (*SkCallback)(SkContext*, void*);
typedef void (*SkEventFn)(SkContext*, const HfEventInfo*, void*);
typedef struct SkListener {
    uint32_t kind;
    uint32_t bytes;
    int32_t priority;
    SkEventFn fn;
    void* user;
} SkListener;
typedef struct SkTask {
    uint64_t ticket;
    uint32_t owner;
    double due;
    SkCallback fn;
    void* user;
} SkTask;
typedef struct SkPackage {
    uint64_t id;
    uint64_t checked;
    int state;
} SkPackage;
typedef struct SkAmmo {
    uint32_t units;
    uint32_t capacity;
    uint32_t shots;
    uint32_t remainder;
    uint32_t cost;
} SkAmmo;
struct SkContext {
    const HfApi* api;
    HfMod* mod;
    uint32_t listeners;
    uint32_t packages;
    int started;
    int active;
    int mission;
    uint64_t frame;
    uint64_t serial;
    uint64_t generation;
    double now;
    SkListener routes[SK_MAX_LISTENERS];
    SkTask tasks[SK_MAX_TASKS];
    SkPackage loads[SK_MAX_PACKAGES];
};

/* One zero-initialized context per mod, alive for the entire session. All sk_* registration helpers use 1 for success. */
static inline int sk_init(SkContext* c, const HfApi* api, HfMod* mod) {
    if (!c || c->api || !mod || !api || api->version < 20) return 0;
    if (!SK_HAS(api, subscribe) || !SK_HAS(api, on_game_thread) || !SK_HAS(api, game_state)) return 0;
    c->api=api;
    c->mod=mod;
    return 1;
}

/* Loader thread. The SDK may immediately deliver a past event. Keep its data separate from game-thread state. */
static inline int sk_on_load(SkContext* c, HfEvent event, HfEventCallback fn, void* user) {
    return c && SK_HAS(c->api,on) && fn && c->api->on(c->mod,event,fn,user)==0;
}

/* Register during init. Event data is borrowed for this call only. Priorities apply within this mod. */
static inline int sk_listen(SkContext* c, uint32_t kind, uint32_t bytes, int32_t priority, SkEventFn fn, void* user) {
    if (!c || !c->api || c->started || !kind || !fn || bytes<sizeof(HfEventInfo) || c->listeners>=SK_MAX_LISTENERS) return 0;
    uint32_t i=c->listeners++;
    while (i && c->routes[i-1].priority<priority) {
        c->routes[i]=c->routes[i-1];
        --i;
    }
    SkListener entry={kind,bytes,priority,fn,user};
    c->routes[i]=entry;
    return 1;
}

static inline void sk_transition_(SkContext* c, int mission) {
    if (mission == c->mission) return;
    c->mission=mission;
    ++c->generation;
    c->now=0;
    for (unsigned i=0;i<SK_MAX_TASKS;++i) c->tasks[i].ticket=0;
}

/* Game thread only. A zero delay runs on the next tick. A zero ticket signals rejection. */
static inline uint64_t sk_after(SkContext* c, uint32_t owner, double delay, SkCallback fn, void* user) {
    if (!c || !c->active || !c->mission || !owner || !fn || !(delay>=0 && delay<=1.7976931348623157e308)) return 0;
    for (unsigned i=0;i<SK_MAX_TASKS;++i) {
        if (c->tasks[i].ticket) continue;
        if (c->serial==UINT64_MAX) return 0;
        SkTask task={++c->serial,owner,c->now+delay,fn,user};
        c->tasks[i]=task;
        return task.ticket;
    }
    return 0;
}

/* Invalidate one scheduled callback. A ticket never refers to a reused slot. */
static inline int sk_cancel(SkContext* c, uint64_t ticket) {
    if (!c || !ticket) return 0;
    for (unsigned i=0;i<SK_MAX_TASKS;++i) if (c->tasks[i].ticket==ticket) {
        c->tasks[i].ticket=0;
        return 1;
    }
    return 0;
}

/* Call on death, equipment removal or module shutdown before releasing its user data. */
static inline unsigned sk_cancel_owner(SkContext* c, uint32_t owner) {
    unsigned count=0;
    if (!c || !owner) return 0;
    for (unsigned i=0;i<SK_MAX_TASKS;++i) if (c->tasks[i].ticket && c->tasks[i].owner==owner) {
        c->tasks[i].ticket=0;
        ++count;
    }
    return count;
}

/* Game thread only. Poll loading entries. Resident and refused results are cached per session. -1 means local rejection. */
static inline int sk_package(SkContext* c, uint64_t id) {
    if (!c || !c->active || !id || !SK_HAS(c->api,load_package)) return -1;
    uint32_t i=0;
    while (i<c->packages && c->loads[i].id!=id) ++i;
    if (i==c->packages) {
        if (i==SK_MAX_PACKAGES) return -1;
        ++c->packages;
        c->loads[i].id=id;
    } else if (c->loads[i].state!=HF_PACKAGE_LOADING || c->loads[i].checked==c->frame) {
        return c->loads[i].state;
    }
    c->loads[i].checked=c->frame;
    c->loads[i].state=c->api->load_package(c->mod,id);
    return c->loads[i].state;
}

static inline void sk_dispatch_(HfMod* mod, const HfEventInfo* e, void* user) {
    SkContext* c=(SkContext*)user;
    if (!c->active || mod!=c->mod || !e || e->size<sizeof(*e)) return;
    if (e->kind==HF_ON_MISSION_START || e->kind==HF_ON_MISSION_END) {
        if (e->size<sizeof(HfStateEvent)) return;
        sk_transition_(c,e->kind==HF_ON_MISSION_START);
    }
    for (unsigned i=0;i<c->listeners && c->active;++i) {
        const SkListener* h=&c->routes[i];
        if (e->kind==h->kind && e->size>=h->bytes) h->fn(c,e,h->user);
    }
}

static inline void sk_tick_(HfMod* mod, float dt, void* user) {
    SkContext* c=(SkContext*)user;
    if (!c->active || mod!=c->mod) return;
    ++c->frame;
    sk_transition_(c,c->api->game_state(mod)==HF_STATE_MISSION);
    if (!c->mission || !(dt>=0 && dt<=3.402823466e38F)) return;
    c->now+=dt;
    uint64_t cutoff=c->serial;
    for (unsigned i=0;i<SK_MAX_TASKS && c->active;++i) {
        SkTask task=c->tasks[i];
        if (!task.ticket || task.ticket>cutoff || task.due>c->now) continue;
        c->tasks[i].ticket=0;
        task.fn(c,task.user);
    }
}

/* Call once from hellforge_mod_init. Partial SDK registrations stay inert on failure. */
static inline int sk_start(SkContext* c) {
    if (!c || !c->api || c->started) return 0;
    c->started=1;
    uint32_t kinds[SK_MAX_LISTENERS+2]={HF_ON_MISSION_START,HF_ON_MISSION_END};
    unsigned n=2;
    for (unsigned i=0;i<c->listeners;++i) {
        unsigned j=0;
        while (j<n && kinds[j]!=c->routes[i].kind) ++j;
        if (j==n) kinds[n++]=c->routes[i].kind;
    }
    for (unsigned i=0;i<n;++i)
        if (!c->api->subscribe(c->mod,kinds[i],sk_dispatch_,c,0)) return 0;
    if (!c->api->on_game_thread(c->mod,sk_tick_,c)) return 0;
    c->active=1;
    return 1;
}

/* Game thread. Stop dispatch and invalidate all mission tasks. SDK registrations belong to the loader. */
static inline void sk_stop(SkContext* c) {
    if (!c) return;
    c->active=0;
    sk_transition_(c,0);
}

/* Validate a resolved SDK row. Zero projectile IDs on native sprays are unrelated. */
static inline int sk_lifetime(const HfProjectileSettings* row, float* shortest) {
    if (shortest) *shortest=0;
    if (!row || !(row->lifetime>0 && row->lifetime<=3.402823466e38F) ||
        !(row->lifetime_variance>=0 && row->lifetime_variance<1)) return 0;
    float seconds=row->lifetime*(1-row->lifetime_variance);
    if (!(seconds>0)) return 0;
    if (shortest) *shortest=seconds;
    return 1;
}

/* Derive both HUD views from one authoritative read. This never writes the inventory. */
static inline int sk_ammo(SkAmmo* out, uint32_t units, uint32_t capacity, uint32_t cost) {
    if (!out || !cost || units>capacity) return 0;
    SkAmmo s={units,capacity,units/cost,units%cost,cost};
    *out=s;
    return 1;
}
#endif
