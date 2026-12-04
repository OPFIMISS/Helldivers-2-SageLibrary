#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>
typedef struct HfMod { int unused; } HfMod;
typedef int HfEvent;
typedef struct HfApi {
 int (*read)(uintptr_t,void*,size_t);
 uintptr_t (*module_base)(const char*,void*);
 bool (*code_matches)(uintptr_t,const char*);
 int (*hook)(HfMod*,uintptr_t,void*,void**);
 void (*log)(HfMod*,const char*,...);
} HfApi;
static HfApi test_api;
#define HF_API(mod) (&test_api)
static uintptr_t optical_ptr(const HfApi* a,uintptr_t p) { (void)a;(void)p;return 1; }
static void* tech_stratagem_row(HfMod* mod,unsigned type) { (void)mod;return type>0 && type<246?(void*)1:NULL; }
#include "loadout_restore.h"
static unsigned char player[0x1690];
static unsigned expected;
static int read_mem(uintptr_t p,void* out,size_t n)
{
 if (p==1+0x18 && n==8) {uint64_t now=1000;memcpy(out,&now,8);return 0;}
 assert(p>=(uintptr_t)player && p+n<=(uintptr_t)player+sizeof(player));
 memcpy(out,(void*)p,n);return 0;
}
static uintptr_t module(const char* name,void* size) { (void)name;(void)size;return 0x10000000; }
static void log_line(HfMod* mod,const char* fmt,...) { (void)mod;(void)fmt; }
static uintptr_t restored(void* p,const FieldRestoreU32* types,const FieldRestoreU32* uses,
 const FieldRestoreU64* times,void* extra,const FieldRestoreU8* flags)
{
 (void)p;(void)extra;assert(types->count==expected);
 for (unsigned i=0;i<expected;++i) {
  assert(types->items[i]==i+1);assert(uses->items[i]==i+10);
  assert(times->items[i]==500+i);assert(flags->items[i]==i%2);
 }
 return 123;
}
int main(void)
{
 struct {uint32_t count,items[16];uintptr_t poison;} types={.count=19,.poison=0x262c3fa3920ULL};
 struct {uint32_t count,items[16];} uses={.count=19};
 struct {uint64_t count,items[16];} times={.count=19};
 struct {uint32_t count;uint8_t items[16];} flags={.count=19};
 test_api.read=read_mem;test_api.module_base=module;test_api.log=log_line;field_restore_next=restored;
 uint32_t count=19;memcpy(player+0x788,&count,4);
 for (unsigned i=0;i<19;++i) {
  uint32_t ty=i+1,stock=i+10;uint64_t due=1500+i;uint8_t flag=i%2;
  memcpy(player+0x188+i*0x30,&ty,4);memcpy(player+0x18c+i*0x30,&stock,4);
  memcpy(player+0x191+i*0x30,&flag,1);memcpy(player+0x1a0+i*0x30,&due,8);
  if (i<16) {types.items[i]=ty;uses.items[i]=stock;times.items[i]=500+i;flags.items[i]=flag;}
 }
 expected=19;
 assert(field_restore(player,(void*)&types,(void*)&uses,(void*)&times,NULL,(void*)&flags)==123);
 player[0x188]=99;expected=16;
 assert(field_restore(player,(void*)&types,(void*)&uses,(void*)&times,NULL,(void*)&flags)==123);
 types.count=33;
 assert(field_restore(player,(void*)&types,(void*)&uses,(void*)&times,NULL,(void*)&flags)==123);
 types.count=4;expected=4;
 assert(field_restore(player,(void*)&types,(void*)&uses,(void*)&times,NULL,(void*)&flags)==123);
 puts("19-entry tail recovery, mismatched/oversize fallback and native short-list path OK");
 return 0;
}
