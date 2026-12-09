#pragma once
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include "hellforge_mod.h"
typedef struct Hf05Players {uint32_t count,peers,life,network,descriptors,capacity;} Hf05Players;
typedef struct Hf05Customization {uint32_t count,map,descriptors,applied,capacity;} Hf05Customization;
static inline bool hf05_field(HfMod* mod,uintptr_t game,uint32_t site,const char* pin,uint32_t length,uint32_t* out)
{
    const HfApi* api=HF_API(mod);int32_t value=0;
    if (!api->code_matches(game+site,pin) || api->read(game+site+length,&value,4) || value<16 || value>=0x4000000) return false;
    *out=(uint32_t)value;return true;
}
static inline bool hf05_players(HfMod* mod,Hf05Players* out)
{
    static SRWLOCK lock=SRWLOCK_INIT;static Hf05Players saved;static bool ready;static ULONGLONG retry;
    const HfApi* api=HF_API(mod);AcquireSRWLockExclusive(&lock);
    if(!ready && GetTickCount64()>=retry) {
        Hf05Players p={0};uintptr_t g=api->module_base("game.dll",NULL);uint8_t capacity=0;
        retry=GetTickCount64()+1000;
        ready=g && hf05_field(mod,g,0x62C721,"41 8B C0 44 8B 91",6,&p.count) &&
            hf05_field(mod,g,0x62C72B,"45 85 D2 74 17 4C 8D 89",8,&p.peers) &&
            hf05_field(mod,g,0x6094D7,"48 6B C2 38 42 83 BC 20",8,&p.life) &&
            hf05_field(mod,g,0xACC665,"48 C1 E0 05 4D 03 E6 42 8B 94 30",11,&p.network) &&
            hf05_field(mod,g,0x62C751,"48 8B 8C C1",4,&p.descriptors) &&
            api->code_matches(g+0x54086A,"41 8D 40 01 83 F8") &&
            !api->read(g+0x540870,&capacity,1) && capacity>=1 && capacity<=16;
        if(ready) {p.capacity=capacity;saved=p;api->log(mod,"HF05 player layout ready: count=%X peer=%X network=%X capacity=%u",p.count,p.peers,p.network,capacity);}
    }
    if(ready)*out=saved;bool result=ready;ReleaseSRWLockExclusive(&lock);return result;
}
static inline bool hf05_customization(HfMod* mod,Hf05Customization* out)
{
    static SRWLOCK lock=SRWLOCK_INIT;static Hf05Customization saved;static bool ready;static ULONGLONG retry;
    const HfApi* api=HF_API(mod);AcquireSRWLockExclusive(&lock);
    if(!ready && GetTickCount64()>=retry) {
        Hf05Customization p={0};uintptr_t g=api->module_base("game.dll",NULL);uint8_t capacity=0;
        retry=GetTickCount64()+1000;
        ready=g && hf05_field(mod,g,0x54068C,"80 3A 00 8B 83",5,&p.count) &&
            hf05_field(mod,g,0x540719,"48 8D 8B",3,&p.map) &&
            hf05_field(mod,g,0x540720,"48 89 BC D3",4,&p.descriptors) &&
            hf05_field(mod,g,0x5406C8,"48 6B C2 44 0F 57 C0 0F 11 84 18",11,&p.applied) &&
            api->code_matches(g+0x5405E7,"41 8D 40 01 83 F8") &&
            !api->read(g+0x5405ED,&capacity,1) && capacity>=1 && capacity<=16;
        if(ready){p.capacity=capacity;saved=p;api->log(mod,"HF05 customization layout ready: map=%X applied=%X capacity=%u",p.map,p.applied,capacity);}
    }
    if(ready)*out=saved;bool result=ready;ReleaseSRWLockExclusive(&lock);return result;
}
