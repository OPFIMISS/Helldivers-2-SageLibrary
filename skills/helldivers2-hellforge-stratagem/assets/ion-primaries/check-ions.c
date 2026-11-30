#include "../../../mods/Field-Support-0.7/src/field_support.c"
#include <assert.h>

static unsigned shots,forwarded;
static uint32_t shot_types[8];
static float directions[8][3];
static void fire(void* manager,uint32_t index,uint32_t type,const uint8_t* transform,
    uint32_t owner,float a6,uint32_t seed,uint8_t a8,float a9,float a10,float a11,uint8_t a12)
{
    assert(manager==(void*)123 && index==7 && owner==42 && a6==.5f && a8==1 && a12==1);
    assert(a9==2 && a10==3 && a11==4 && seed>=100 && seed<=106);
    assert(shots<8);shot_types[shots]=type;memcpy(directions[shots],(const float*)transform+4,12);++shots;
}
static bool next(void* m,uint32_t i,uint32_t t,const uint8_t* x,uint32_t o,float a,uint32_t s,
    uint8_t b,float c,float d,float e,uint8_t f)
{(void)m;(void)i;(void)t;(void)x;(void)o;(void)a;(void)s;(void)b;(void)c;(void)d;(void)e;(void)f;++forwarded;return false;}

int main(void)
{
    const float p[]={1,2,3},nearby[]={1.2f,2,3},distant[]={10,2,3};
    ion_mark(p,42,43,0,0,0);assert(ion_marks[0].stacks==1);
    ion_mark(nearby,42,43,0,0,0);assert(ion_marks[0].stacks==2);
    for(unsigned i=0;i<4;++i) ion_mark(p,42,43,0,0,0);
    assert(ion_marks[0].stacks==3 && ion_marks[0].remaining==ion_fuse);
    ion_mark(p,44,43,0,0,0);assert(ion_marks[1].source==44 && ion_marks[1].stacks==1);
    ion_mark(distant,42,43,0,0,0);assert(ion_marks[2].stacks==1);
    for(unsigned i=0;i<64;++i) ion_marks[i].serial=i+1;
    ion_mark(distant,999,43,0,0,0);assert(ion_marks[63].serial==64);
    ion_rounds[1]=701;ion_rounds[2]=702;ion_ready=true;
    rocket_pellet_next=fire;ion_fire_next=next;
    const float transform[]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    assert(ion_fire((void*)123,7,701,(const uint8_t*)transform,42,.5f,100,1,2,3,4,1));
    assert(shots==7 && shot_types[0]==701);
    for(unsigned i=1;i<7;++i) {
        assert(shot_types[i]==702 && directions[i][1]>.999f);
        assert(fabsf(rocket_length(directions[i])-1)<.00001f);
    }
    assert(!ion_fire(NULL,0,999,NULL,0,0,0,0,0,0,0,0) && forwarded==1);
    assert(ROCKET_BLAST_CAPACITY==441 && ion_values[ID_BURST3][0]==960);
    assert(ion_ap[ID_ATTACH]==4 && ion_ap[ID_BURST2]==5 && ion_ap[ID_BURST3]==5);
    assert(ion_ap[ID_CORE]==5 && ion_ap[ID_CONVERGE]==5);
    float invalid[16];memcpy(invalid,transform,sizeof(invalid));invalid[4]=NAN;
    assert(ion_fire((void*)123,7,701,(const uint8_t*)invalid,42,.5f,100,1,2,3,4,1) && shots==7);
    puts("PASS: bounded merging, source isolation, seven real rays, unchanged ABI arguments and unrelated shots");
    return 0;
}
