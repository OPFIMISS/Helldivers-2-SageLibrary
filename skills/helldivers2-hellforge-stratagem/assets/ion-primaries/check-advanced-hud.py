"""Focused offline Lua 5.1 checks; never starts or attaches to the game."""
import ctypes as c
from pathlib import Path

root = Path(__file__).resolve().parents[3]
mod = root / 'mods/Field-Support-0.6'
lua = c.CDLL(str(root / 'game/bin/lua51.dll'))
lua.luaL_newstate.restype = c.c_void_p
lua.luaL_openlibs.argtypes = [c.c_void_p]
lua.luaL_loadbuffer.argtypes = [c.c_void_p, c.c_char_p, c.c_size_t, c.c_char_p]
lua.lua_pcall.argtypes = [c.c_void_p, c.c_int, c.c_int, c.c_int]
lua.lua_tolstring.argtypes = [c.c_void_p, c.c_int, c.c_void_p]
lua.lua_tolstring.restype = c.c_char_p
lua.lua_settop.argtypes = [c.c_void_p, c.c_int]
lua.lua_close.argtypes = [c.c_void_p]
state = lua.luaL_newstate()


def run(source, execute=True):
    data = source.encode('utf-8')
    error = lua.luaL_loadbuffer(state, data, len(data), b'=advanced_check')
    if not error and execute:
        error = lua.lua_pcall(state, 0, 0, 0)
    if error:
        raise RuntimeError(lua.lua_tolstring(state, -1, None).decode('utf-8'))
    lua.lua_settop(state, 0)


try:
    lua.luaL_openlibs(state)
    parts = [(mod / name).read_text(encoding='utf-8') for name in
             ('optical_view.lua', 'rocket_view.lua', 'rocket_terminal.lua', 'advanced_view.lua')]
    run(parts[0] + ''.join('\ndo\n' + part + '\nend\n' for part in parts[1:]), False)
    run('''
now,flags,drone_state,strikes,opened,ship,cloaked=0,0,0,0,false,true,false
created,destroyed,spawned,retired=0,0,0,0
current_world=1
composite,supply,flame_charge,weapon_unit=0,0,0,77
particles,moved,removed=0,0,0
units={[99]={},[88]={},[77]={},[66]={generated=true}}
notices={}
function __liuli_tech_poll() return flags,drone_state,strikes,wearer,spare,current,36,35,45,false,now,10,20,30 end
function __liuli_tech_menu(i)
 if i==0 then return opened,1,0,ship,5 end
 return '智能清剿打击',1,150
end
function __liuli_tech_drone(i) return 10+i*2,20,33,35,20,30,nil,1,false end
function __liuli_tech_ack(u,models,cloak) last_ack={u,models,cloak} end
function __liuli_optical_notice(s) notices[#notices+1]=s end
function __liuli_composite_poll() return composite,20,flame_charge,280,118,supply,54,weapon_unit end
function __liuli_composite_burn() return 0 end
function __liuli_optical_check() end
function __liuli_optical_poll() return now,-1,false end
function __liuli_module_poll() return now,1,cloaked end
function update() return 'kept',nil,42 end
local V=setmetatable({x=function(p) return p[1] end,y=function(p) return p[2] end,z=function(p) return p[3] end},
 {__call=function(_,...) return {...} end})
stingray={Vector3=V,Vector2=function(...) return {...} end,Color=function(...) return {...} end,
 Application={main_world=function() return current_world end,worlds=function() return {current_world,2} end,
  back_buffer_size=function() return 1920,1080 end,
  can_get=function(_,resource) return resource~='generated' end},
 World={create_screen_gui=function() created=created+1;return created end,
  destroy_gui=function() destroyed=destroyed+1 end,
  spawn_unit=function(w,resource,p) spawned=spawned+1;local id=100+spawned;units[id]={position=p};return id end,
  destroy_unit=function(w,u) units[u]=nil;retired=retired+1 end},
 Unit={alive=function(u) return units[u]~=nil end,
  resource_name=function(u) return units[u].generated and 'generated' or 'file_unit' end,
  num_actors=function(u) assert(not units[u].generated);return 1 end,
  actor=function(u) return u end,
  set_local_position=function(u,node,p) assert(not units[u].generated);units[u].position=p end,
  set_unit_visibility=function(u,value) units[u].visible=value end},
 Actor={is_dynamic=function() return true end,is_kinematic=function(u) return units[u].kinematic==true end,
  is_collision_enabled=function(u) return units[u].collision~=false end,
  set_collision_enabled=function(u,value) units[u].collision=value end,
  set_kinematic=function(u,value) units[u].kinematic=value end,
  set_velocity=function() end},
 Gui={set_visible=function() end,
  rect=function(gui,p,size,color)
   assert(p[1]>=0 and p[2]>=0 and p[1]+size[1]<=1920 and p[2]+size[2]<=1080,'HUD outside display')
   return {}
  end,update_rect=function() end}}
''')
    run(parts[3] + '''
local before=used
label('  ',10,10,1,255,255,255)
assert(used==before,'spaces must advance text without drawing question marks')
''')
    run('''
local a,b,d=update();assert(a=='kept' and b==nil and d==42)
assert(created==0 and spawned==0,'unowned module HUD/models must stay absent')
opened=true;now=150;update();assert(created==1)
opened=false;now=300;update();assert(destroyed==1)
ship=false;flags=3+4;drone_state=65536+100;wearer=99;spare=88;current=77
now=450;update();assert(spawned==2 and created==2)
assert(units[88].visible==false and units[88].kinematic and last_ack[1]==88 and last_ack[2]==1)
assert(units[88].position[1]==10 and units[88].position[3]==31.1)
units[88].kinematic='native-equipped';spare=77;current=88
now=600;update();assert(units[88].kinematic=='native-equipped','Lua must not undo the native equip physics')
assert(units[77].visible==false and units[88].visible==true and spawned==2)
cloaked=true;now=750;update();assert(last_ack[3]==1 and not units[101].visible and not units[102].visible)
flags=0;spare=nil;wearer=nil;current=nil;now=900;update()
assert(retired==2 and units[77].visible and units[77].kinematic==false and units[77].collision)
assert(destroyed==2)
flags=1+4;wearer=99;spare=66;now=1050;update()
assert(last_ack[1]==nil and units[66].position==nil,'generated units must never receive regular transforms')
stingray.Actor=nil
stingray.Unit.disable_physics=function(u) units[u].physics=false end
stingray.Unit.enable_physics=function(u) units[u].physics=true end
spare=88;current=77;now=1200;update()
assert(last_ack[1]==88 and units[88].physics==false and units[88].visible==false)
spare=77;current=88;now=1350;update()
assert(units[88].physics==true and units[77].physics==false and last_ack[1]==77)
spare=nil;flags=0;wearer=nil;current=nil;now=1500;update()
assert(units[77].physics==true and units[77].visible==true,'release must restore Unit physics')
stingray.Unit.disable_physics=nil;stingray.Unit.enable_physics=nil
stingray.Unit.teleport_local_position=stingray.Unit.set_local_position
stingray.Unit.world_position=function(u) return units[u].position end
flags=1+4;wearer=99;spare=88;current=77;now=1650;update()
assert(last_ack[1]==88 and units[88].position[3]==130 and units[88].visible==false)
now=3750;update();assert(last_ack[1]==88,'API-free storage must keep renewing its acknowledgement')
units[88].position={11,22,33};spare=77;current=88;now=3900;update()
assert(units[88].position[3]==33 and units[88].visible,'native equip position must not be undone')
assert(units[77].position[3]==130 and last_ack[1]==77)
spare=nil;wearer=nil;current=nil;flags=0;now=4050;update()
assert(units[77].visible and units[77].position[3]==30.4,'released weapon must return beside wearer')
stingray.Unit.disable_physics=function(u) units[u].physics=false end
stingray.Unit.enable_physics=function(u) units[u].physics=true end
wearer=99;supply=258;local before=spawned
now=4200;update();assert(spawned==before+1 and units[100+spawned].physics==false)
local pouch=100+spawned
assert(units[pouch].position[3]==30.78,'supply pouch must sit below the belt, not occupy the pack')
cloaked=true;now=4350;update();assert(units[pouch].visible==false)
supply=0;wearer=nil;cloaked=false;now=4500;update();assert(units[pouch]==nil)
composite=769;now=4650;update();assert(created>0,'held composite weapon must show its panel')
for kind=1,4 do
 composite=1792+kind;now=now+150;update()
 composite=1792+kind+16;now=now+150;update()
end
composite=0;now=4800;update()
local vector_meta={}
local function vec(x,y,z) return setmetatable({x,y,z},vector_meta) end
vector_meta.__add=function(a,b) return vec(a[1]+b[1],a[2]+b[2],a[3]+b[3]) end
vector_meta.__mul=function(a,b) return vec(a[1]*b,a[2]*b,a[3]*b) end
stingray.Matrix4x4={translation=function() return vec(1,2,3) end,
 forward=function() return vec(0,1,0) end,right=function() return vec(1,0,0) end,up=function() return vec(0,0,1) end}
stingray.Unit.world_pose=function(u,node) assert(u==77);return {} end
stingray.World.create_particles=function(w,r,p) particles=particles+1;return particles end
stingray.World.move_particles=function(w,h,p) moved=moved+1 end
stingray.World.destroy_particles=function(w,h) removed=removed+1 end
composite=786;flame_charge=.2;now=4950;update()
assert(particles==0,'continuous burst must not create retired charge effects')
flame_charge=.8;now=5100;update();assert(particles==0 and moved==0)
flame_charge=0;now=5250;update();assert(removed==0)
composite=0;now=5550;update();assert(removed==0)
stingray.Quaternion={look=function() return {} end}
local ion_count=1
function __liuli_ion_fx(i)
 if i==0 then return ion_count end
 return 501,2,1,2,3,.2,1,0,1,0
end
now=7000;update();assert(particles==12 and moved==12,'ion ring '..particles..'/'..moved..': '..table.concat(notices,'; '))
ion_count=0;now=7040;update();assert(removed==12,'spent ion ring must release particles')
function __liuli_ion_fx(i)
 if i==0 then return 1 end
 return 502,1,1,2,3,.3,2,0,0,1
end
now=7080;update();assert(particles==18,'attached ion cloud needs six nodes')
stingray.Application.worlds=function() return {1,2,3} end
current_world=3
function __liuli_ion_fx() return 0 end
now=7120;update();assert(removed==18,'world change must clear ion particles')
for _,message in ipairs(notices) do
 assert(not message:find('Advanced HUD:') and not message:find('Advanced frame:') and
  not message:find('Advanced drone models:') and not message:find('Advanced flame charge:'))
end
''')
    print('PASS: Lua 5.1; conditional HUD; module presentation; ion ring/cloud creation and cleanup')
finally:
    lua.lua_close(state)
