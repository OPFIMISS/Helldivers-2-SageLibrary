#pragma once

static bool (*field_projectile_ignore)(void*,uint32_t,uint32_t);

static struct {uint32_t entity,unit;float point[3],forward[3],aim[3];ULONGLONG stamp;} field_muzzle;
static SRWLOCK field_muzzle_lock=SRWLOCK_INIT;

static bool field_weapon_muzzle(uint32_t source,float point[3],float direction[3])
{
    bool valid=false;
    AcquireSRWLockShared(&field_muzzle_lock);
    if (source && field_muzzle.entity==source && GetTickCount64()-field_muzzle.stamp<=180 &&
        optical_entity_unit(HF_API(tech_mod),(uintptr_t)hf_global_EntityManager(tech_mod),source,NULL)==field_muzzle.unit) {
        memcpy(point,field_muzzle.point,12);
        float aim[3];
        const bool camera=GetTickCount64()-atomic_load(&rocket_camera_at)<=100;
        for (unsigned j=0;j<3;++j) aim[j]=camera?
            atomic_load(&rocket_camera[j])+atomic_load(&rocket_camera[j+3])*200:field_muzzle.aim[j];
        for (unsigned j=0;j<3;++j) direction[j]=aim[j]-point[j];
        if (!rocket_normalize(direction)) memcpy(direction,field_muzzle.forward,12);
        valid=rocket_normalize(direction);
    }
    ReleaseSRWLockShared(&field_muzzle_lock);
    return valid;
}
