#include "hellforge_mod.h"
#include "hellforge_components.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdbool.h>
#include <stdatomic.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct OpticalLua OpticalLua;
typedef int (*OpticalLuaFunction)(OpticalLua*);
static HfMod* optical_gui_mod;
static _Atomic uint32_t rocket_weapon;
static struct {
    int (*top)(OpticalLua*);
    void (*restore)(OpticalLua*,int);
    void (*get)(OpticalLua*,int,const char*);
    void (*set)(OpticalLua*,int,const char*);
    int (*type)(OpticalLua*,int);
    void (*push)(OpticalLua*,double);
    void (*closure)(OpticalLua*,OpticalLuaFunction,int);
    void (*boolean)(OpticalLua*,int);
    double (*number)(OpticalLua*,int);
    void (*pointer)(OpticalLua*,void*);
    void (*nil)(OpticalLua*);
    void (*pushstring)(OpticalLua*,const char*);
} optical_lua;
static void tech_lua_unit(OpticalLua* lua,uint32_t unit)
{
    if (unit) optical_lua.pointer(lua,(void*)((uintptr_t)unit<<2));else optical_lua.nil(lua);
}
static uintptr_t optical_ptr(const HfApi* api, uintptr_t address)
{
    uintptr_t value;
    return api->read(address, &value, sizeof(value)) || value < 0x10000 ? 0 : value;
}

/* The game's entity-to-record map, as used by HellForge's equipment actions. */
static bool optical_index(const HfApi* api, uintptr_t map, uint32_t id, uint32_t* index)
{
    struct { uintptr_t buckets; uint32_t capacity, empty, multiplier; } table;
    if (!id || api->read(map, &table, 20) || table.buckets < 0x10000 ||
        !table.capacity || table.capacity > 1048576)
        return false;
    uint32_t first = id * table.multiplier;
    for (uint32_t i = 0; i < table.capacity && i < 4096; ++i) {
        uint32_t entry[2];
        uintptr_t slot = table.buckets + (uintptr_t)((first + i) % table.capacity) * sizeof(entry);
        if (api->read(slot, entry, sizeof(entry)) || entry[0] == table.empty)
            break;
        if (entry[0] == id) {
            *index = entry[1];
            return true;
        }
    }
    return false;
}

static uint32_t optical_peer_avatar(HfMod* mod, uintptr_t game, uint64_t peer)
{
    const HfApi* api = HF_API(mod);
    uintptr_t players = optical_ptr(api, game + 0x3326468u);
    uint32_t count;
    if (!players || !peer || api->read(players + 0x84, &count, sizeof(count)) || count > 4)
        return 0;
    for (uint32_t i = 0; i < count; ++i) {
        uint64_t owner;
        uint32_t life, network;
        if (!api->read(players + 0x2C8 + i * 0x38, &owner, sizeof(owner)) && owner == peer &&
            !api->read(players + 0x2E0 + i * 0x38, &life, sizeof(life)) && life == 3 &&
            !api->read(players + 0x3A8 + i * 0x20, &network, sizeof(network)) && network < 0x7FFF) {
            const uint32_t entity = api->entity_of_network(mod, network);
            return entity == UINT32_MAX ? 0 : entity;
        }
    }
    return 0;
}

static uint32_t optical_avatar(HfMod* mod, uintptr_t game)
{
    const HfApi* api = HF_API(mod);
    const uintptr_t peer_record = optical_ptr(api, game + 0x347CEF0u);
    uint64_t peer = 0;
    if (!peer_record || api->read(peer_record + 0xB398, &peer, sizeof(peer))) return 0;
    return optical_peer_avatar(mod, game, peer);
}

static uint32_t optical_entity_unit(const HfApi* api, uintptr_t entities, uint32_t entity, HfRef* resource)
{
    uint32_t index;
    struct { HfRef resource; uint32_t entity, unit; } descriptor;
    if (!entities || !optical_index(api, entities + 0xF1AEB0, entity, &index) || index >= 0x100000 ||
        api->read(entities + 0xF32F18 + (uintptr_t)index * 24, &descriptor, sizeof(descriptor)) ||
        descriptor.entity != entity)
        return 0;
    if (resource) *resource = descriptor.resource;
    return descriptor.unit;
}

static uint32_t tech_inventory(HfMod* mod,uint32_t wearer,unsigned slot)
{
    const HfApi* api=HF_API(mod);
    const uintptr_t manager=(uintptr_t)hf_global_InventoryManager(mod);
    uint32_t index=0,item=0;
    if (!manager || slot>6 || !optical_index(api,manager+0x28,wearer,&index) || index>=65536) return 0;
    const uintptr_t records=optical_ptr(api,manager+0x50);
    const unsigned offsets[]={0,0,4,8,0x10,0x14,0xC};
    if (records) api->read(records+index*0x30+offsets[slot],&item,4);
    return item;
}

static HfStratagemSettings* tech_stratagem_row(HfMod* mod,uint32_t type)
{
    const HfApi* api=HF_API(mod);
    if (!type || type>=246) return NULL;
    if (type>=150) return (HfStratagemSettings*)api->stratagem_row(type);
    const uintptr_t game=api->module_base("game.dll",NULL);
    int32_t displacement=0;
    if (!game || !api->code_matches(game+0x582C6E,"48 8D 0D") ||
        api->read(game+0x582C71,&displacement,4)) return NULL;
    const uintptr_t table=game+0x582C75+(intptr_t)displacement;
    const uintptr_t row=optical_ptr(api,table+type*8);
    uint32_t id=0;
    return row && !api->read(row,&id,4) && id==type?(HfStratagemSettings*)row:NULL;
}

static uint32_t rocket_network_id(uint32_t entity)
{
    const HfApi* api=HF_API(optical_gui_mod);
    const uintptr_t entities=(uintptr_t)hf_global_EntityManager(optical_gui_mod);
    uint32_t index,network=UINT32_MAX;
    if (entities && optical_index(api,entities+0xF1AEB0,entity,&index) && index<1048576)
        api->read(entities+0xF32F18+(uintptr_t)index*24+16,&network,4);
    return network;
}
static bool composite_ammo(uint32_t entity,uint32_t* amount)
{
    const HfApi* api=HF_API(optical_gui_mod);uint32_t index=0;
    const uintptr_t game=api->module_base("game.dll",NULL),manager=optical_ptr(api,game+0x33265E8);
    if (!manager || !optical_index(api,manager+0x20,entity,&index) || index>=65536) return false;
    const uintptr_t counts=optical_ptr(api,manager+0x50);
    return counts && !api->read(counts+index*8,amount,4) && *amount<=65535;
}
static void* pixel_optional_record(HfRef resource,const char* component,uint32_t expected)
{
    uint32_t stride=0;
    const uintptr_t row=resource?HF_API(optical_gui_mod)->component_record(component,resource,&stride):0;
    return row && stride==expected?(void*)row:NULL;
}

static int pixel_lua_player(OpticalLua* lua)
{
    const HfApi* api=HF_API(optical_gui_mod);
    const bool mission=api->game_state(optical_gui_mod)==HF_STATE_MISSION;
    const uintptr_t game=api->module_base("game.dll",NULL);
    const uint32_t avatar=mission?optical_avatar(optical_gui_mod,game):0;
    const HfHealthManager* h=hf_global_HealthManager(optical_gui_mod);
    uint32_t index=0,net=UINT32_MAX,wnet=UINT32_MAX,slot=0;int32_t hp=-1,maximum=0;
    if (avatar && h && optical_index(api,(uintptr_t)h+0x1030,avatar,&index) && index<h->count) {
        const uintptr_t descriptor=optical_ptr(api,(uintptr_t)h->descriptors+index*8);
        uint32_t entity=0;
        if (descriptor && !api->read(descriptor+8,&entity,4) && entity==avatar) {
            api->read(descriptor+16,&net,4);
            api->read((uintptr_t)h->records+index*0x1B8+0x14,&hp,4);
            api->read((uintptr_t)h->ext+index*0x1C+0x14,&maximum,4);
        }
    }
    const uintptr_t entities=(uintptr_t)hf_global_EntityManager(optical_gui_mod);
    HfRef resource=0;const uint32_t unit=optical_entity_unit(api,entities,avatar,NULL);
    const uint32_t wunit=optical_entity_unit(api,entities,rocket_weapon,&resource);
    if (wunit && optical_index(api,entities+0xF1AEB0,rocket_weapon,&index))
        api->read(entities+0xF32F18+(uintptr_t)index*24+16,&wnet,4);
    for (unsigned i=1;avatar && i<=3;++i) if (tech_inventory(optical_gui_mod,avatar,i)==rocket_weapon) slot=i;
    optical_lua.boolean(lua,mission);optical_lua.push(lua,net);tech_lua_unit(lua,unit);
    optical_lua.push(lua,hp);optical_lua.push(lua,maximum);optical_lua.push(lua,wnet);
    tech_lua_unit(lua,wunit);optical_lua.push(lua,slot);
    optical_lua.nil(lua);
    const HfWeaponMagazine* magazine=slot?pixel_optional_record(resource,"WeaponMagazineComponentData",sizeof(HfWeaponMagazine)):NULL;
    const HfWeaponHeat* heat=slot?pixel_optional_record(resource,"WeaponHeatComponentData",sizeof(HfWeaponHeat)):NULL;
    optical_lua.push(lua,magazine?magazine->capacity:heat?heat->capacity:0);
    return 10;
}

/* Flat read-only tuples keep this private bridge independent of MDL3. */
static int pixel_lua_equipment(OpticalLua* lua)
{
    const double raw=optical_lua.number(lua,1);
    if (!isfinite(raw) || raw!=floor(raw) || raw<1 || raw>6 ||
        HF_API(optical_gui_mod)->game_state(optical_gui_mod)!=HF_STATE_MISSION) return 0;
    const HfApi* api=HF_API(optical_gui_mod);
    const uintptr_t game=api->module_base("game.dll",NULL);
    const uint32_t wearer=optical_avatar(optical_gui_mod,game);
    const uint32_t entity=wearer?tech_inventory(optical_gui_mod,wearer,(unsigned)raw):0;
    HfRef resource=0;
    const uint32_t unit=optical_entity_unit(api,(uintptr_t)hf_global_EntityManager(optical_gui_mod),entity,&resource);
    if (!unit || !resource) return 0;
    char hash[24];snprintf(hash,sizeof(hash),"%016llX",(unsigned long long)resource);
    optical_lua.push(lua,rocket_network_id(entity));tech_lua_unit(lua,unit);optical_lua.pushstring(lua,hash);
    const HfWeaponMagazine* magazine=raw!=6?pixel_optional_record(resource,"WeaponMagazineComponentData",sizeof(HfWeaponMagazine)):NULL;
    const HfWeaponHeat* heat=raw!=6?pixel_optional_record(resource,"WeaponHeatComponentData",sizeof(HfWeaponHeat)):NULL;
    const HfDeposit* deposit=raw==6?pixel_optional_record(resource,"DepositComponentData",sizeof(HfDeposit)):NULL;
    optical_lua.push(lua,magazine?magazine->capacity:0);
    optical_lua.push(lua,magazine?magazine->max_magazines:heat?heat->spare:0);
    optical_lua.push(lua,heat?heat->capacity:0);
    optical_lua.push(lua,heat?heat->overheat_release_threshold:0);
    uint32_t count=0;
    if (deposit && composite_ammo(entity,&count)) optical_lua.push(lua,count);else optical_lua.nil(lua);
    optical_lua.push(lua,deposit?deposit->capacity:0);
    optical_lua.push(lua,0);
    optical_lua.nil(lua);optical_lua.nil(lua);optical_lua.nil(lua);
    return 13;
}

static int pixel_lua_catalog(OpticalLua* lua)
{
    const double raw=optical_lua.number(lua,1);
    if (!isfinite(raw) || raw!=floor(raw) || raw<1 || raw>=246) return 0;
    HfStratagemSettings* row=tech_stratagem_row(optical_gui_mod,(unsigned)raw);
    if (!row || row->type!=(uint32_t)raw || row->code_length>16) return 0;
    const char* title=NULL;
    if (!title) switch ((unsigned)raw) {
        case 7:title="撤离信标";break;
        case 11:title="升起旗帜";break;
        case 19:title="地震探查";break;
        case 42:title="地狱火";break;
        case 49:title="飞鹰重新装填";break;
        case 70:title="地质勘探钻机";break;
        case 94:title="毒剂钻机";break;
        case 111:title="紧急撤离信标";break;
        case 122:title="尖塔消毒器";break;
        case 123:title="召唤超级驱逐舰";break;
        case 124:title="增援";break;
        case 128:title="上传发现";break;
        case 129:title="钻探炸药";break;
        case 132:title="核弹";break;
        case 138:title="特殊货物容器";break;
        case 145:title="求救信标";break;
        case 148:title="撤离";break;
    }
    if (title) optical_lua.pushstring(lua,title);else optical_lua.nil(lua);
    optical_lua.push(lua,row->cooldown);optical_lua.push(lua,row->uses);
    optical_lua.push(lua,row->call_in_time);optical_lua.push(lua,row->linger);
    char code[17]={0};uint32_t dirs[16]={0};
    if (row->code && row->code_length &&
        !HF_API(optical_gui_mod)->read((uintptr_t)row->code,dirs,row->code_length*4))
        for (unsigned i=0;i<row->code_length;++i) code[i]=dirs[i]>=1 && dirs[i]<=4?"URDL"[dirs[i]-1]:'?';
    optical_lua.pushstring(lua,code);return 6;
}

static int pixel_lua_peer(OpticalLua* lua)
{
    const HfLocalUser* local=hf_global_LocalUser(optical_gui_mod);
    if (!local || !local->peer) return 0;
    char peer[32];snprintf(peer,sizeof(peer),"%llu",(unsigned long long)local->peer);
    optical_lua.pushstring(lua,peer);return 1;
}

static int pixel_lua_stratagem(OpticalLua* lua)
{
    const double raw=optical_lua.number(lua,1);
    if (!isfinite(raw) || raw!=floor(raw) || raw<0 || raw>32 ||
        HF_API(optical_gui_mod)->game_state(optical_gui_mod)!=HF_STATE_MISSION) return 0;
    const HfApi* api=HF_API(optical_gui_mod);
    const uintptr_t game=api->module_base("game.dll",NULL);
    static int checked;
    if (!checked && game) checked=
        api->code_matches(game+0x66D964,"4C 8B 0D E5 F4 E0 02") &&
        api->code_matches(game+0x66D9F0,"4D 8D 79 38 48 69 C8 90 16 00 00") &&
        api->code_matches(game+0x183A95A,"48 8B 05 E7 B9 AE 01") &&
        api->code_matches(game+0x183A975,"F3 0F 5E 05 43 D5 B8 00")?1:-1;
    if (checked!=1) return 0;
    const uintptr_t manager=optical_ptr(api,game+0x347CE50),clock=optical_ptr(api,game+0x3326348);
    const HfLocalUser* local=hf_global_LocalUser(optical_gui_mod);
    uint32_t players=0,count=0;uint64_t now=0;
    if (!manager || !clock || !local || !local->peer ||
        api->read(manager+0x2D200,&players,4) || players>32 || api->read(clock+0x18,&now,8)) return 0;
    uintptr_t player=0;
    for (unsigned i=0;i<players;++i) {
        uint64_t peer=0;const uintptr_t row=manager+0x38+(uintptr_t)i*0x1690;
        if (!api->read(row+0x9E8,&peer,8) && peer==local->peer) {player=row;break;}
    }
    if (!player || api->read(player+0x788,&count,4) || count>32) return 0;
    if (!raw) {optical_lua.push(lua,count);return 1;}
    if ((unsigned)raw>count) return 0;
    /* Native getters 66D3D0/66D470 and HUD 183A8A1/183A914 use these fields.
     * Engine timestamps are microseconds, not seconds or a local UI timer. */
    const uintptr_t entry=player+0x188+((unsigned)raw-1)*0x30;
    uint32_t type=0,uses=0;uint64_t cooldown=0,arrival=0;
    if (api->read(entry,&type,4) || api->read(entry+4,&uses,4) ||
        api->read(entry+0x18,&cooldown,8) || api->read(entry+0x20,&arrival,8) || !tech_stratagem_row(optical_gui_mod,type)) return 0;
    HfStratagemSettings* def=tech_stratagem_row(optical_gui_mod,type);
    if (def->cooldown_type && def->uses!=UINT32_MAX) for (unsigned i=0;i<16;++i) {
        uint32_t shared[2]={0};
        if (!api->read(manager+0x46F10+i*8,shared,8) && shared[0]==type) {uses=shared[1];break;}
    }
    if (type==124) {
        const uintptr_t reinforce=optical_ptr(api,game+0x33266A0);uint32_t active=0;
        if (reinforce && !api->read(reinforce+8,&active,4) && active) api->read(reinforce+0x50,&cooldown,8);
        else cooldown=0;
    }
    const double left=cooldown>now?(double)(cooldown-now)/1000000.0:0;
    const double incoming=arrival>now?(double)(arrival-now)/1000000.0:0;
    if (left>86400 || incoming>86400) return 0;
    optical_lua.push(lua,type);optical_lua.push(lua,uses);optical_lua.push(lua,left);
    optical_lua.push(lua,incoming);optical_lua.boolean(lua,!left && !incoming && uses!=0);return 5;
}


static int (*next_call)(OpticalLua*,int,int,int);
static _Thread_local bool busy;
static atomic_flag gate=ATOMIC_FLAG_INIT;
static ULONGLONG next_register;
static int pixel_call(OpticalLua* lua,int args,int results,int error)
{
    if (!busy && !atomic_flag_test_and_set_explicit(&gate,memory_order_acquire)) {
        busy=true;
        if (GetTickCount64()>=next_register) {
            const int top=optical_lua.top(lua);
            optical_lua.get(lua,-10002,"stingray");
            const bool engine=optical_lua.type(lua,-1)==5;
            optical_lua.restore(lua,top);
            optical_lua.get(lua,-10002,"update");
            const bool update=optical_lua.type(lua,-1)==6;
            optical_lua.restore(lua,top);
            if (engine && update) {
                static const struct {const char* name;OpticalLuaFunction fn;} callbacks[]={
                    {"__pixelhf_player",pixel_lua_player},{"__pixelhf_equipment",pixel_lua_equipment},
                    {"__pixelhf_catalog",pixel_lua_catalog},{"__pixelhf_peer",pixel_lua_peer},
                    {"__pixelhf_stratagem",pixel_lua_stratagem}};
                for (unsigned i=0;i<sizeof(callbacks)/sizeof(*callbacks);++i) {
                    optical_lua.closure(lua,callbacks[i].fn,0);
                    optical_lua.set(lua,-10002,callbacks[i].name);
                }
                next_register=GetTickCount64()+1000;
            }
            optical_lua.restore(lua,top);
        }
        busy=false;atomic_flag_clear_explicit(&gate,memory_order_release);
    }
    return next_call(lua,args,results,error);
}
static void pixel_weapon(HfMod* mod,const HfWeaponEvent* event,void* user)
{
    (void)mod;(void)user;atomic_store(&rocket_weapon,event->entity);
}
static void pixel_tick(HfMod* mod,float dt,void* user)
{
    (void)dt;(void)user;static bool installed,failed;
    if (installed || failed) return;
    HMODULE lua=GetModuleHandleW(L"lua51.dll");if (!lua) return;
#define SYMBOL(field,name) *(FARPROC*)&optical_lua.field=GetProcAddress(lua,name)
    SYMBOL(top,"lua_gettop");SYMBOL(restore,"lua_settop");SYMBOL(get,"lua_getfield");
    SYMBOL(set,"lua_setfield");SYMBOL(type,"lua_type");SYMBOL(push,"lua_pushnumber");
    SYMBOL(closure,"lua_pushcclosure");SYMBOL(boolean,"lua_pushboolean");SYMBOL(number,"lua_tonumber");
    SYMBOL(pointer,"lua_pushlightuserdata");SYMBOL(nil,"lua_pushnil");SYMBOL(pushstring,"lua_pushstring");
#undef SYMBOL
    if (!optical_lua.top || !optical_lua.restore || !optical_lua.get || !optical_lua.set ||
        !optical_lua.type || !optical_lua.push || !optical_lua.closure || !optical_lua.boolean ||
        !optical_lua.number || !optical_lua.pointer || !optical_lua.nil || !optical_lua.pushstring) {failed=true;return;}
    const uintptr_t target=(uintptr_t)GetProcAddress(lua,"lua_pcall");
    installed=target && !HF_API(mod)->hook_ex(mod,target,(void*)pixel_call,(void**)&next_call,0);
    failed=!installed;
    HF_API(mod)->log(mod,"Pixel HUD standalone data bridge: %s",installed?"ready":"hook refused");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api,HfMod* mod)
{
    if (!api || api->version<16 || !api->build_id || strcmp(api->build_id(),"25480438") ||
        !api->read || !api->global || !api->module_base || !api->entity_of_network ||
        !api->component_record || !api->stratagem_row || !api->hook_ex || !api->subscribe ||
        !api->on_game_thread || !api->game_state || !api->code_matches) return 1;
    optical_gui_mod=mod;
    return hf_on_weapon(mod,pixel_weapon,NULL,0) || hf_on_game_thread(mod,pixel_tick,NULL);
}

