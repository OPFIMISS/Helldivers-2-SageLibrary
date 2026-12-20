/* Field Support 0.15.20, src/gameplay/stratagem_wheel.h, collection only. */
typedef struct WheelEntry {
    uint32_t type,uses,code[16],length,tone;
    uint64_t icon;
    float cooldown;
    char title[160];
    bool ready;
} WheelEntry;
static WheelEntry wheel_entries[32],wheel_call;
static unsigned wheel_count,wheel_selected,wheel_sent;

static void wheel_collect(HfMod* mod,uint32_t wearer)
{
    const HfApi* api=HF_API(mod);const uintptr_t state=field_stratagem_state(wearer);
    const uintptr_t clock=optical_ptr(api,field_runtime_game+0x3326348);
    const uintptr_t shared_manager=optical_ptr(api,field_runtime_game+0x347CE50);
    uint32_t count=0;uint64_t now=0;wheel_count=0;
    if (!state || !clock || api->read(clock+0x18,&now,8) || api->read(state+0x788,&count,4) || count>32) return;
    for (unsigned i=0;i<count && wheel_count<32;++i) {
        const uintptr_t at=state+0x188+i*0x30;uint32_t type=0,uses=0;uint64_t cool=0,arrival=0;
        if (api->read(at,&type,4) || api->read(at+4,&uses,4) || api->read(at+0x18,&cool,8) || api->read(at+0x20,&arrival,8)) continue;
        const HfStratagemSettings* def=tech_stratagem_row(mod,type);
        if (!def) continue;
        const bool objective=field_objective(type,def);
        bool duplicate=false;for (unsigned j=0;j<wheel_count;++j) duplicate|=wheel_entries[j].type==type;
        if (duplicate) continue;
        uses=field_uses(api,shared_manager,def,uses);
        if (objective && !field_mission_ready(mod,wearer,state,i,def,uses,cool,arrival,now)) continue;
        WheelEntry entry={.type=type,.uses=uses,.length=def->code_length,.icon=def->icon,.tone=def->hud_type};
        bool valid=def->code && entry.length && entry.length<=16 && !api->read(def->code,entry.code,entry.length*4);
        for (unsigned j=0;valid && j<entry.length;++j) valid=entry.code[j]>=1 && entry.code[j]<=4;
        if (!valid) {
            static uint32_t noted[32];
            if (objective && noted[i]!=type) {
                noted[i]=type;
                api->log(mod,"Mission wheel: row=%u type=%u has no valid direction sequence (length=%u)",i,type,entry.length);
            }
            continue;
        }
        if (type==HF_STRATAGEM_REINFORCEMENT_BEACON) {
            const uintptr_t reinforce=optical_ptr(api,field_runtime_game+0x33266A0);uint32_t active=0;
            if (reinforce && !api->read(reinforce+8,&active,4) && active) api->read(reinforce+0x50,&cool,8);
            else cool=0;
        }
        entry.uses=uses;
        entry.cooldown=cool>now?(float)((cool-now)/1000000.0):0;
        entry.ready=uses && cool<=now && arrival<=now;
        const unsigned choice=tech_choice(def->stable_id);
        if (choice && tech_choices[choice].icon) entry.icon=tech_choices[choice].icon;
        snprintf(entry.title,sizeof(entry.title),"%s",choice?tech_choices[choice].title:
            type==124?"增援":type==145?"SOS信标":type==33?"重新补给":type==49?"飞鹰重新装填":
            type==HF_STRATAGEM_DROPOFF_HELLBOMB?"地狱火炸弹":type==HF_STRATAGEM_SEISMIC_PROBE?"地震探测仪":
            type==HF_STRATAGEM_DATA_JACK?"数据接入":type==HF_STRATAGEM_EXTRACTION_BEACON?"撤离信标":"任务战备");
        if (def->stable_id==0xe2662f27u) snprintf(entry.title,sizeof(entry.title),"切割者");
        if (!choice) switch (type) {
            case 11:snprintf(entry.title,sizeof(entry.title),"升起旗帜");break;
            case HF_STRATAGEM_SEAF_GUN:snprintf(entry.title,sizeof(entry.title),"超级地球大炮");break;
            case 70:snprintf(entry.title,sizeof(entry.title),"地质勘探钻机");break;
            case 94:snprintf(entry.title,sizeof(entry.title),"毒剂钻机");break;
            case 111:snprintf(entry.title,sizeof(entry.title),"紧急撤离信标");break;
            case 122:snprintf(entry.title,sizeof(entry.title),"尖塔消毒器");break;
            case 123:snprintf(entry.title,sizeof(entry.title),"召唤超级驱逐舰");break;
            case 128:snprintf(entry.title,sizeof(entry.title),"上传发现");break;
            case 129:snprintf(entry.title,sizeof(entry.title),"钻探炸药");break;
            case 132:snprintf(entry.title,sizeof(entry.title),"核弹");break;
            case 138:snprintf(entry.title,sizeof(entry.title),"特殊货物容器");break;
        }
        wheel_entries[wheel_count++]=entry;
    }
}
