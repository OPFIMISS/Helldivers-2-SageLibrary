-- Bounded presentation only. Native code owns ammunition, collision and damage.
local S=assert(stingray)
local A,W,U,G,V,Q,M=S.Application,S.World,S.Unit,S.Gui,S.Vector3,S.Quaternion,S.Matrix4x4
local poll,weapon,muzzle,option=assert(__liuli_singularity_poll),assert(__liuli_field_weapon),assert(__liuli_field_muzzle),assert(__liuli_field_option)
local notice=assert(__liuli_optical_notice)
local prefix='liuli/field_support/singularity/'
local world,fx,bursts,gui,gui_world=nil,{},{},nil,nil
local ids,shapes,used={},{},0
local next_fx,next_menu,next_muzzle,last_frame=0,0,0,-10000
local last_weapon,last_unit,muzzle_node=nil,nil,nil
local mine,warned=setmetatable({},{__mode='k'}),{}
local registered,registered_api={},nil
local unpack=unpack or table.unpack
local function warn(tag,err)
 if not warned[tag] then warned[tag]=true;notice('SG-12 '..tag..': '..tostring(err)) end
end
local function valid_world(w)
 if not w then return false end
 for _,v in ipairs(A.worlds() or {}) do if w==v then return true end end
 return false
end
local function clear(f)
 if valid_world(world) then
  for _,u in pairs(f.units or {}) do if U.alive(u) then W.destroy_unit(world,u) end end
  for _,h in ipairs(f.particles or {}) do W.destroy_particles(world,h) end
 end
end
local function settings(now)
 if now<next_menu then return end
 next_menu=now+1000
 local api=rawget(_G,'ModOptionsMenu')
 if not api or type(api.register_option)~='function' or type(api.on_change)~='function' or type(api.get)~='function' then return end
 if registered_api~=api then registered={};registered_api=api end
 for index=1,option(0) do
  if not registered[index] then
   local key,label,default,min,max,step,current=option(index)
   local id='liuli.field-support.'..key
   local ok,result=pcall(api.register_option,id,{type='slider',label=label,
    mod='先进智能科技战备',mod_id='liuli.field-support',default=current or default,
    min=min,max=max,step=step})
   if ok and result then
    local at=index
    local bound,accepted=pcall(api.on_change,id,function(value) if type(value)=='number' then option(at,value) end end)
    if bound and accepted~=false then
     registered[index]=true
     local got,value=pcall(api.get,id)
     if got and type(value)=='number' then option(at,value) end
    end
   elseif not ok then warn('settings',result) end
  end
 end
end
local function update_muzzle(now)
 if now<next_muzzle then return end
 next_muzzle=now+16
 local source,unit,ox,oy,oz,dx,dy,dz,_,uid,camera_at=weapon()
 if not camera_at or now-camera_at>200 or dx*dx+dy*dy+dz*dz<.5 then return end
 if not unit or not U.alive(unit) then muzzle_node=nil;return end
 if last_unit~=unit or source~=last_weapon then
  last_unit,last_weapon,muzzle_node=unit,source,nil
  if U.has_node and U.node then
   for _,name in ipairs({'muzzle','attach_muzzle','a_muzzle','a_fire','barrel_end'}) do
    local ok,found=pcall(U.has_node,unit,name)
    if ok and found then
     local got,node=pcall(U.node,unit,name)
     if got and type(node)=='number' and node>0 then muzzle_node=node;break end
    end
   end
  end
 end
 if not muzzle_node or not U.world_pose then return end
 local pose=U.world_pose(unit,muzzle_node)
 local p=U.world_position(unit,muzzle_node)
 local f=M.forward(pose)
 local aim=V(ox+dx*200,oy+dy*200,oz+dz*200)
 muzzle(source,uid,V.x(p),V.y(p),V.z(p),V.x(f),V.y(f),V.z(f),V.x(aim),V.y(aim),V.z(aim))
end
local function spawn(name)
 local resource=prefix..name
 if not A.can_get('unit',resource) then return nil end
 return W.spawn_unit(world,resource,V(0,0,-2000))
end
local function pose(unit,x,y,z,scale,q,flat)
 if not unit or not U.alive(unit) then return end
 U.set_local_position(unit,1,V(x,y,z))
 if q then U.set_local_rotation(unit,1,q) end
 U.set_local_scale(unit,1,V(scale,scale,flat or scale))
 if W.update_unit then W.update_unit(world,unit) end
end
local function remove(f,key)
 local unit=f.units[key]
 if unit and U.alive(unit) then W.destroy_unit(world,unit) end
 f.units[key]=nil
end
local function face(x,y,z,cx,cy,cz)
 local dx,dy,dz=cx-x,cy-y,cz-z
 if dx*dx+dy*dy+dz*dz<.0001 then return Q.look(V(0,-1,0),V(0,0,1)) end
 -- Keep the look/up pair independent when looking almost vertically down.
 local up=dx*dx+dy*dy<.001 and V(0,1,0) or V(0,0,1)
 return Q.look(V(dx,dy,dz),up)
end
local lens_names={[0]='lens_low',[1]='lens_medium',[2]='lens_high'}
local function effect(f,o,detail,cx,cy,cz,now)
 local x,y,z,age=o.x,o.y,o.z,o.age
 local grow=math.min(1,age/2.5);grow=grow*grow*(3-2*grow)
 local scale=(.18+.82*grow)*math.min(1.35,o.radius*.24)
 if o.stopped and o.remaining<.28 then
  local phase=math.max(0,o.remaining/.28)
  scale=scale*math.max(.008,phase*phase)
 end
 local q=face(x,y,z,cx,cy,cz)
 if f.detail~=detail or not f.units.lens then
  if now>=(f.retry_at or 0) then
   local replacement=spawn(lens_names[detail])
   f.retry_at=now+250
   if replacement then remove(f,'lens');f.units.lens=replacement;f.detail=detail end
  end
 end
 pose(f.units.lens,x,y,z,scale,q)
 if detail>0 then
  if not f.units.dust and now>=(f.dust_at or 0) then f.units.dust=spawn('dust');f.dust_at=now+500 end
  pose(f.units.dust,x,y,z,scale,q)
 elseif f.units.dust then remove(f,'dust') end
 -- A short birth flash, not a continuously restarting emitter.
 if age<.12 then
  if not f.birth then f.birth=true;f.units.flash=spawn('burst') end
  pose(f.units.flash,x,y,z,.035+age*1.2,q)
 elseif f.units.flash then remove(f,'flash') end
 f.x,f.y,f.z,f.scale,f.remaining,f.stopped=x,y,z,scale,o.remaining,o.stopped
end
local function update_effects(now,quality)
 local current=A.main_world()
 if current~=world then
  for _,f in pairs(fx) do clear(f) end
  for _,f in ipairs(bursts) do clear(f) end
  fx,bursts={},{};world=current
 end
 if not world then return end
 local _,_,cx,cy,cz=weapon()
 local near=0
 local living,active,candidates={},{},{}
 for i=1,12 do
  local serial,x,y,z,age,radius,remaining,stopped,charged=poll(i)
  if serial and serial>0 then
   local distance=(x-cx)^2+(y-cy)^2+(z-cz)^2
   active[serial]=true
   if distance<180^2 then candidates[#candidates+1]={serial=serial,x=x,y=y,z=z,age=age,
    radius=radius,remaining=remaining,stopped=stopped,distance=distance} end
  end
 end
 -- Spend the screen-space distortion budget on the nearest orbs, not slot order.
 table.sort(candidates,function(a,b) return a.distance<b.distance end)
 for i=1,math.min(6,#candidates) do
  local o=candidates[i]
  local detail=o.distance<65^2 and near<2 and quality or 0
  if detail>0 then near=near+1 end
  living[o.serial]=true
  local f=fx[o.serial]
  if not f then f={units={},particles={}};fx[o.serial]=f end
  effect(f,o,detail,cx,cy,cz,now)
 end
 for serial,f in pairs(fx) do if not living[serial] then
  if not active[serial] and f.stopped and f.remaining and f.remaining<.45 and #bursts<4 then
   local burst=spawn('burst')
   if burst then bursts[#bursts+1]={units={burst},particles={},x=f.x,y=f.y,z=f.z,started=now} end
  end
  clear(f);fx[serial]=nil
 end end
 for i=#bursts,1,-1 do
  local f=bursts[i];local age=(now-f.started)/1000
  if age>.65 then clear(f);table.remove(bursts,i)
  else pose(f.units[1],f.x,f.y,f.z,.035+1.765*(age/.65)^.65,face(f.x,f.y,f.z,cx,cy,cz)) end
 end
end
local digits={['0']='111101101101111',['1']='010110010010111',['2']='111001111100111',
 ['3']='111001111001111',['4']='101101111001001',['5']='111100111001111',
 ['6']='111100111101111',['7']='111001001001001',['8']='111101111101111',['9']='111101111001111',
 ['%']='101001010100101',['S']='111100111001111',['G']='111100101101111',['-']='000000111000000'}
local function rect(x,y,w,h,a,r,g,b)
 used=used+1
 local p=shapes[used]
 if p and p[1]==x and p[2]==y and p[3]==w and p[4]==h and p[5]==a and p[6]==r and p[7]==g and p[8]==b then return end
 if ids[used] then G.update_rect(gui,ids[used],V(x,y,-23),S.Vector2(w,h),S.Color(a,r,g,b))
 else ids[used]=G.rect(gui,V(x,y,-23),S.Vector2(w,h),S.Color(a,r,g,b)) end
 shapes[used]={x,y,w,h,a,r,g,b}
end
local function text(value,x,y,k)
 for i=1,#value do
  local bits=digits[value:sub(i,i)]
  if bits then for j=1,15 do if bits:sub(j,j)=='1' then
   rect(x+((i-1)*4+(j-1)%3)*k,y+(4-math.floor((j-1)/3))*k,k,k,245,158,231,255)
  end end end
 end
end
local function hud(held,charge)
 if not held or held==0 then
  if gui and valid_world(gui_world) then for i,id in ipairs(ids) do
   if shapes[i] and shapes[i][5]~=0 then G.update_rect(gui,id,V(0,0,-23),S.Vector2(0,0),S.Color(0,0,0,0));shapes[i]=nil end
  end end
  return
 end
 if not gui or not valid_world(gui_world) then
  local worlds=A.worlds() or {};local overlay=worlds[#worlds]
  if not overlay then return end
  gui=W.create_screen_gui(overlay,'scale',1,1);gui_world=overlay;ids,shapes={},{}
 end
 local width,height=A.back_buffer_size();if not width or not height then return end
 local k=height/1080;local x,y=width*.5+54*k,height*.5-52*k
 used=0
 rect(x-7*k,y-7*k,168*k,39*k,160,9,14,20)
 rect(x,y,150*k,4*k,230,43,60,74)
 if charge>0 then rect(x,y,150*k*charge,4*k,255,158,231,255) end
 text('SG-12',x,y+13*k,2*k)
 text(tostring(math.floor(charge*100+.5))..'%',x+112*k,y+13*k,2*k)
 for i=used+1,#ids do if shapes[i] then
  G.update_rect(gui,ids[i],V(0,0,-23),S.Vector2(0,0),S.Color(0,0,0,0));shapes[i]=nil
 end end
end
local function frame()
 local held,charge,now,quality=poll(0)
 last_frame=now
 settings(now)
 local ok,err=pcall(update_muzzle,now);if not ok then warn('muzzle',err) end
 if now<next_fx then return end
 next_fx=now+16
 ok,err=pcall(update_effects,now,quality);if not ok then warn('effects',err) end
 ok,err=pcall(hud,held,charge);if not ok then warn('HUD',err) end
end
local function pack(...) return {n=select('#',...),...} end
local function wrap()
 local original=rawget(_G,'update')
 if type(original)=='function' and not mine[original] then
  local wrapped=function(...)
   local out=pack(original(...));local ok,err=pcall(frame)
   if not ok then warn('frame',err) end
   return unpack(out,1,out.n)
  end
  mine[wrapped]=true;rawset(_G,'update',wrapped)
 end
end
local previous=assert(__liuli_optical_check)
__liuli_optical_check=function()
 previous()
 local _,_,now=poll(0)
 if now-last_frame>1500 then wrap() end
end
wrap()
notice('SG-12: private gravitational lens shader, white-gold accretion disc; bounded six-orb rendering')
