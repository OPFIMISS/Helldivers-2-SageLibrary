#pragma once

typedef void (*TechFeedbackNote)(uint64_t,uint64_t,uint32_t,int32_t,const float*,float);
static ULONGLONG tech_feedback_retry;

static void tech_feedback(HfMod* mod,const char* name,uint32_t kind,int32_t amount,
    const float point[3],float radius)
{
    if (GetTickCount64()<tech_feedback_retry) return;
    const HMODULE module=GetModuleHandleW(L"bfv_hellforge.dll");
    const TechFeedbackNote note=module?(TechFeedbackNote)GetProcAddress(module,"liuli_bfv_note_source"):NULL;
    if (!note) {tech_feedback_retry=GetTickCount64()+1000;return;}
    const HfApi* api=HF_API(mod);
    const HfLocalUser* user=hf_global_LocalUser(mod);
    uint64_t peer=0;
    if (user && !api->read((uintptr_t)user+offsetof(HfLocalUser,peer),&peer,8) && peer)
        note(api->resource_hash(name),peer,kind,amount,point,radius);
}
