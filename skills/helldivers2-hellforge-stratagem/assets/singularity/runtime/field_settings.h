#pragma once

enum { FS_SG_DAMAGE,FS_SG_CHARGE,FS_SG_RADIUS,FS_SG_FULL_RADIUS,FS_SG_PULL,FS_SG_SPEED,
    FS_SG_STAY,FS_SG_RELOAD,FS_FX_QUALITY,FS_ION_DAMAGE,FS_COMPOSITE_DAMAGE,FS_COOLING,
    FS_ROCKET_DAMAGE,FS_CLOAK_KEY,FS_ROCKET_MODE_KEY,FS_MENU_KEY,FS_SG_NORMAL_STAY,FS_SETTINGS_COUNT };
typedef struct FieldOption { const char* key;const char* label;float value,min,max,step; } FieldOption;
static const FieldOption field_options[]={
    {"singularity.damage","奇点 / 伤害倍率",1,.1f,3,.05f},
    {"singularity.charge","奇点 / 满蓄力时间（秒）",2.5f,.25f,5,.05f},
    {"singularity.radius.v2","奇点 / 普通引力半径（米）",7.5f,1,20,.25f},
    {"singularity.full_radius.v2","奇点 / 满蓄力引力半径（米）",14,1,25,.25f},
    {"singularity.pull","奇点 / 引力强度倍率",1,0,2,.1f},
    {"singularity.speed","奇点 / 弹速（米每秒）",12,4,30,1},
    {"singularity.stay.v2","奇点 / 满蓄力停留时间（秒）",10,1,20,.25f},
    {"singularity.reload","奇点 / 装填时间（秒）",1.65f,.5f,4,.05f},
    {"effects.quality","黑洞 / 特效细节（低、中、高）",2,0,2,1},
    {"ions.damage","日珥、潮汐 / 伤害倍率",1,.1f,3,.05f},
    {"composites.damage","复合兵装 / 伤害倍率",1,.1f,3,.05f},
    {"composites.cooling","复合兵装 / 每秒散热百分比",1.8f,.2f,10,.1f},
    {"rockets.damage","智能火箭系列 / 伤害倍率",1,.1f,3,.05f},
    {"cloak.key","迷彩背包 / 按键代码（H=72）",72,8,254,1},
    {"rockets.key","智能火箭锁定切换 / 按键代码",117,8,254,1},
    {"loadout.key","额外选装面板 / 按键代码",45,8,254,1},
    {"singularity.ordinary_stay.v2","奇点 / 普通停留时间（秒）",6,1,20,.25f}
};
static _Atomic float field_values[FS_SETTINGS_COUNT];
static _Atomic bool field_settings_dirty;
static float field_value(unsigned i) {return atomic_load_explicit(&field_values[i],memory_order_relaxed);}
static void field_settings_defaults(void)
{
    for (unsigned i=0;i<FS_SETTINGS_COUNT;++i) atomic_store(&field_values[i],field_options[i].value);
}
