#ifdef LAB_COMBAT
static uint64_t lab_supply_next(void* mgr,uint32_t actor,uint64_t arg,float fraction,uint64_t tail)
{
    (void)mgr;(void)actor;(void)arg;(void)fraction;(void)tail;
    return 123;
}
static void lab_supply(void)
{
    feed_all_next=lab_supply_next;
    feed_active=&feed_packs[0];feed_owner=7;
    tech_supply_self=false;
    atomic_store(&feed_pending,0);
    CHECK(feed_all(NULL,8,0,1.f,0)==123 && !atomic_load(&feed_pending));
    feed_all(NULL,7,0,NAN,0);feed_all(NULL,7,0,0.f,0);
    CHECK(!atomic_load(&feed_pending));
    feed_all(NULL,7,0,.5f,0);
    CHECK(atomic_exchange(&feed_pending,0)==1);
    feed_all(NULL,7,0,1.f,0);
    CHECK(atomic_exchange(&feed_pending,0)==2);
    tech_supply_self=true;
    feed_all(NULL,7,0,1.f,0);
    CHECK(!atomic_load(&feed_pending));
    feed_refill(7,4u);
    CHECK(atomic_exchange(&feed_pending,0)==4);
    feed_active=NULL;
    feed_refill(7,2u);
    CHECK(!atomic_load(&feed_pending));
}
static void lab_gravity(void)
{
    SingularityOrb orb={.radius=20.f,.serial=3,.stopped=true};
    orb.velocity[0]=500.f;
    const float distances[]={.5f,10.f,19.9f,20.f,20.1f};
    const float steps[]={1.f/30,1.f/60,1.f/144};
    for (unsigned i=0;i<5;i++) {
        const float d=distances[i];
        SingularityPull pull={0};
        singularity_choose_pull(&pull,&orb,d,1,true);
        if (d>=orb.radius) {CHECK(!pull.orb);continue;}
        CHECK(pull.orb==&orb && pull.slow);
        for (unsigned s=0;s<3;s++) for (unsigned rank=0;rank<2;rank++) {
            const float root[3]={d,0,-.65f};
            float v[3]={0};
            singularity_pull_velocity(&pull,root,rank,1,steps[s],v);
            CHECK(isfinite(v[0]) && v[0]<0 && fabsf(d+v[0]*steps[s])<d);
            CHECK(fabsf(v[1])<.001f && fabsf(v[2])<.001f);
        }
    }
    SingularityOrb other=orb;other.serial=1;
    SingularityPull pair={0};
    singularity_choose_pull(&pair,&orb,4,1,false);
    singularity_choose_pull(&pair,&other,6,1,false); CHECK(pair.orb==&orb);
    singularity_choose_pull(&pair,&other,4,1,false); CHECK(pair.orb==&other);
    singularity_choose_pull(&pair,&orb,4,1,false); CHECK(pair.orb==&other);
}
#endif
