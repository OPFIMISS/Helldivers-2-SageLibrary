#pragma once
/* settings module. */

enum { FS_SG_DAMAGE,FS_SG_CHARGE,FS_SG_RADIUS,FS_SG_FULL_RADIUS,FS_SG_PULL,FS_SG_SPEED,
    FS_SG_STAY,FS_SG_RELOAD,FS_FX_QUALITY,FS_ION_DAMAGE,FS_COMPOSITE_DAMAGE,FS_COOLING,
    FS_ROCKET_DAMAGE,FS_CLOAK_KEY,FS_ROCKET_MODE_KEY,FS_MENU_KEY,FS_SG_NORMAL_STAY,
    FS_ARMOR_HEAD,FS_ARMOR_CHEST,FS_ARMOR_ARMS,FS_ARMOR_LEGS,FS_MODULE_LOADOUT,
    FS_WHEEL_ENABLE,FS_WHEEL_KEY,FS_JUMP_KEY,FS_WARP_KEY,FS_MOBILITY_INPUT,FS_MOBILITY_PRIORITY,FS_WHEEL_SENSITIVITY,
    FS_COMPOSITE_OPACITY,FS_MODULE_OPACITY,FS_SETTINGS_COUNT };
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
    {"ions.damage","离子、反物质、激光主武器 / 伤害倍率",1,.1f,3,.05f},
    {"composites.damage","复合兵装 / 伤害倍率",1,.1f,3,.05f},
    {"composites.cooling","复合兵装 / 每秒散热百分比",1.8f,.2f,10,.1f},
    {"rockets.damage","智能火箭系列 / 伤害倍率",1,.1f,3,.05f},
    {"cloak.key","光学迷彩 / 开关按键",72,0,254,1},
    {"rockets.key","智能火箭 / 锁定切换按键",117,0,254,1},
    {"loadout.key","额外选装 / 面板按键",45,0,254,1},
    {"singularity.ordinary_stay.v2","奇点 / 普通停留时间（秒）",6,1,20,.25f},
    {"armor.head","潜兵合理化 / 头部装甲等级（-1沿用原版）",-1,-1,10,1},
    {"armor.chest","潜兵合理化 / 胸部装甲等级（-1沿用原版）",-1,-1,10,1},
    {"armor.arms","潜兵合理化 / 手臂装甲等级（-1沿用原版）",-1,-1,10,1},
    {"armor.legs","潜兵合理化 / 腿部装甲等级（-1沿用原版）",-1,-1,10,1},
    {"modules.loadout","模块预选 / 启用（0关闭，1开启）",0,0,1,1},
    {"wheel.enabled","战备轮盘 / 启用（0关闭，1开启）",1,0,1,1},
    {"wheel.key","战备轮盘 / 按住按键",4,0,254,1},
    {"modules.jump_key","跳跃模块 / 独立快捷键",74,0,254,1},
    {"modules.warp_key","传送模块 / 独立快捷键",75,0,254,1},
    {"modules.mobility_input","位移模块 / 启动方式",0,0,1,1},
    {"modules.mobility_priority","位移模块 / 同时安装时优先启动",0,0,1,1},
    {"wheel.sensitivity","战备轮盘 / 鼠标移动灵敏度",.35f,.1f,1.5f,.05f},
    {"hud.composite_opacity","复合兵装 HUD / 不透明度（%）",100,0,100,5},
    {"hud.module_opacity","模块 HUD / 不透明度（%）",100,0,100,5}
};
static _Atomic float field_values[FS_SETTINGS_COUNT];
static _Atomic unsigned field_modifiers[FS_SETTINGS_COUNT];
static _Atomic bool field_settings_dirty;
static float field_value(unsigned i) {return atomic_load_explicit(&field_values[i],memory_order_relaxed);}
static bool field_binding_allowed(unsigned i)
{
    const unsigned mask=atomic_load(&field_modifiers[i]);
    unsigned down=((GetAsyncKeyState(VK_CONTROL)&0x8000)?1:0)|
        ((GetAsyncKeyState(VK_SHIFT)&0x8000)?2:0)|((GetAsyncKeyState(VK_MENU)&0x8000)?4:0)|
        (((GetAsyncKeyState(VK_LWIN)|GetAsyncKeyState(VK_RWIN))&0x8000)?8:0);
    const int key=(int)field_value(i);
    if (key==VK_CONTROL || key==VK_LCONTROL || key==VK_RCONTROL) down&=~1u;
    if (key==VK_SHIFT || key==VK_LSHIFT || key==VK_RSHIFT) down&=~2u;
    if (key==VK_MENU || key==VK_LMENU || key==VK_RMENU) down&=~4u;
    if (key==VK_LWIN || key==VK_RWIN) down&=~8u;
    return key>0 && mask==down;
}
static bool field_cloak_binding(void) {return field_binding_allowed(FS_CLOAK_KEY);}
static void field_settings_defaults(void)
{
    for (unsigned i=0;i<FS_SETTINGS_COUNT;++i) atomic_store(&field_values[i],field_options[i].value);
}
