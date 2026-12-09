-- Private HellForge adapter. Shared MDL3/HD2Data globals are not replaced.
local H={clock=0,epoch=0,mission=false,frames=0,canvases={},subs={}}
do
 local loader=rawget(_G,'CowboyBingusModLoader')
 if type(loader)=='table' and type(loader.open_log)=='function' then
  local ok,log=pcall(loader.open_log,'PixelHUD-HellForge.log')
  if ok and log then H.log=log end
 end
end
function H.notice(message)
 if H.log then pcall(function() H.log:write(tostring(message)..'\n');H.log:flush() end) end
 if type(__liuli_optical_notice)=='function' then pcall(__liuli_optical_notice,'Pixel HUD: '..tostring(message)) end
 print('[PixelHF] '..tostring(message))
end
local S=assert(stingray)
local A,W,U,G,V,V2,C=S.Application,S.World,S.Unit,S.Gui,S.Vector3,S.Vector2,S.Color
local function finite(v) return type(v)=='number' and v==v and math.abs(v)<100000 end
local function live(w)
 for _,v in ipairs(A.worlds() or {}) do if w==v then return true end end
 return false
end
local function color(c) c=c or {255,255,255,255};return C(c[4] or 255,c[1] or 255,c[2] or 255,c[3] or 255) end
local CV={};CV.__index=CV
function CV:screen()
 local w,h=A.back_buffer_size();if not h or h<1 then return nil end
 local scale=h/1080;return {w=w/scale,h=1080,scale=scale}
end
function CV:begin() self.pending={};return true end
function CV:finish() self.commands=self.pending or {};self.pending=nil;return true end
function CV:clear() self.commands={};return true end
function CV:show(v) self.visible=v~=false;return true end
function CV:destroy()
 if self.gui and live(self.world) then W.destroy_gui(self.world,self.gui) end
 self.gui,self.world,self.commands=nil,nil,{};self.dead=true;return true
end
function CV:status() return {active=not self.dead,items=#self.commands} end
function CV:push(kind,...)
 local list=self.pending or self.commands;if #list>=4096 then return false end
 list[#list+1]={kind=kind,args={...}};return true
end
function CV:rect(x,y,w,h,c) return self:push('rect',x,y,w,h,c) end
function CV:triangle(x,y,x2,y2,x3,y3,c) return self:push('triangle',x,y,x2,y2,x3,y3,c) end
function CV:line(x,y,x2,y2,width,c)
 local dx,dy=x2-x,y2-y;local length=math.sqrt(dx*dx+dy*dy)
 if length<.001 then return self:rect(x,y,width,width,c) end
 local nx,ny=-dy/length*width*.5,dx/length*width*.5
 self:triangle(x+nx,y+ny,x-nx,y-ny,x2+nx,y2+ny,c)
 return self:triangle(x-nx,y-ny,x2-nx,y2-ny,x2+nx,y2+ny,c)
end
function CV:frame(x,y,w,h,t,c)
 self:rect(x,y,w,t,c);self:rect(x,y+h-t,w,t,c)
 self:rect(x,y,t,h,c);return self:rect(x+w-t,y,t,h,c)
end
function CV:circle(x,y,r,c,o)
 o=o or {};local n=math.min(40,math.max(12,math.floor(r*.7)))
 for i=1,n do
  local a,b=(i-1)*math.pi*2/n,i*math.pi*2/n
  local ax,ay,bx,by=x+math.cos(a)*r,y+math.sin(a)*r,x+math.cos(b)*r,y+math.sin(b)*r
  if o.filled or o.fill then self:triangle(x,y,ax,ay,bx,by,c)
  else self:line(ax,ay,bx,by,o.width or o.thickness or 1,c) end
 end
 return true
end
function CV:image(name,x,y,w,h,o)
 if not A.can_get('material',name) then error('image material unavailable: '..tostring(name)) end
 return self:push('image',name,x,y,w,h,o or {})
end
function CV:measure(text,o) return #tostring(text)*(o and o.size or 16)*.5,o and o.size or 16 end
function CV:text() return false end -- Replaced by the HUD's Fusion Pixel renderer.
H.gui={api=1}
function H.gui.canvas(opts)
 local cv=setmetatable({layer=opts and opts.layer or 1,commands={},visible=true},CV)
 H.canvases[#H.canvases+1]=cv;return cv
end
local function emit(cv,cmd,height)
 local a=cmd.args;local k=height/1080;local layer=-40-cv.layer*.01
 if cmd.kind=='rect' then
  local x,y,w,h,c=unpack(a)
  if not finite(x) or not finite(y) or not finite(w) or not finite(h) or w<=0 or h<=0 or c and c[4]==0 then return end
  G.rect(cv.gui,V(x*k,height-(y+h)*k,layer),V2(w*k,h*k),color(c))
 elseif cmd.kind=='triangle' then
  for i=1,6 do if not finite(a[i]) then return end end
  if a[7] and a[7][4]==0 then return end
  G.triangle(cv.gui,V(a[1]*k,0,height-a[2]*k),V(a[3]*k,0,height-a[4]*k),V(a[5]*k,0,height-a[6]*k),layer,color(a[7]))
 elseif cmd.kind=='image' then
  local name,x,y,w,h,o=unpack(a)
  if not finite(x) or not finite(y) or not finite(w) or not finite(h) or w<=0 or h<=0 then return end
  G.bitmap(cv.gui,name,V(x*k,height-(y+h)*k,layer),V2(w*k,h*k),color(o.color))
 end
end
function H.flush()
 local worlds=A.worlds() or {};local main=A.main_world();local overlay
 -- Screen GUI depth is relative to the UI world, never the mission world.
 if main then
  for _,world in ipairs(worlds) do if world~=main then overlay=world;break end end
 end
 local visible,queued,drawn=0,0,0
 local _,h=A.back_buffer_size()
 if not overlay or not h or h<1 then
  if H.clock>=(H.wait_notice_at or 0) then
   H.wait_notice_at=H.clock+10
   H.notice('Render waiting: worlds='..#worlds..' main_world='..tostring(main)..' ui_world='..tostring(overlay)..' height='..tostring(h))
  end
  return
 end
 local kept={}
 for _,cv in ipairs(H.canvases) do
  if not cv.dead then
   kept[#kept+1]=cv
   if cv.world~=overlay or not cv.gui then
    if cv.gui and live(cv.world) then W.destroy_gui(cv.world,cv.gui) end
    cv.gui=W.create_screen_gui(overlay,'immediate');cv.world=overlay
   end
   if cv.visible and cv.gui and H.mission then
    visible=visible+1;queued=queued+#cv.commands
    for _,command in ipairs(cv.commands) do
     local ok,err=pcall(emit,cv,command,h)
     if not ok then
      if H.last_draw_error~=tostring(err) then H.notice(tostring(err));H.last_draw_error=tostring(err) end
      break
     end
     drawn=drawn+1
    end
   end
  end
 end
 H.canvases=kept
 if H.clock>=(H.draw_notice_at or 0) then
  H.draw_notice_at=H.clock+5
  local status=string.format('mission=%s player=%s canvases=%d visible=%d commands=%d emitted=%d ui_world=%s main_world=%s',
   tostring(H.mission),tostring(H.player~=nil),#kept,visible,queued,drawn,tostring(overlay),tostring(main))
  if H.draw_status~=status then H.draw_status=status;H.notice('Render: '..status) end
 end
end
local function bridge(name)
 return rawget(_G,'__liuli_pixel_'..name) or rawget(_G,'__pixelhf_'..name)
end
local D={api=1,version='HellForge-0.4'};H.data=D
function D.ready() return type(bridge('player'))=='function' end
function D.state() return D.ready() and 'ready' or 'waiting','Pixel HUD' end
function D.diagnostics() return {frames=H.frames,state=D.state(),bridge={frames=H.frames}} end
function D.mission() return {in_mission=H.mission,now=H.clock,epoch=H.epoch} end
function D.player() return H.player,0 end
function D.player_ammo() return H.player end
function D.players() return H.player and {H.player} or {} end
function D.aim() return H.aim end
function D.stratagems() return H.stratagems or {} end
function D.stratagem_catalog() return H.stratagem_catalog or {} end
function D.strikes() return {} end
function D.backpacks() return H.backpacks or {} end
function D.buffs() return {} end
function D.set_rate() return false end
function D.build() return {build='25480438',status=D.state()} end
function D.describe() return {status=D.state(),phase=D.state()} end
function D.event_status()
 return {status=type(LiuliBFVBridge)=='table' and type(LiuliBFVBridge.hud_poll)=='function' and 'ready' or 'waiting'}
end
function D.on(name,fn,opts)
 local sub={enabled=type(fn)=='function',priority=opts and opts.priority or 0}
 function sub:unsubscribe() self.enabled=false;self.removed=true end
 function sub:active() return self.enabled end
 function sub:disable() self.enabled=false end
 function sub:enable() self.enabled=true end
 sub.name,sub.fn=name,fn;H.subs[#H.subs+1]=sub;return sub
end
local schema_cache={}
local function norm(v)
 if type(v)=='number' then v=string.format('%x',v) end
 return type(v)=='string' and v:lower():gsub('^0x',''):gsub('^0+','') or nil
end
local function schema(name)
 if schema_cache[name]~=nil then return schema_cache[name] end
 local ok,info=pcall(S.Network.object_info,name);local found={}
 if ok and type(info)=='table' and type(info.fields)=='table' then
  for _,f in pairs(info.fields) do
   local id=type(f)=='table' and norm(f.id)
   if id then found[id]=true end
  end
 end
 if next(found) then schema_cache[name]=found end
 return found
end
local function field(session,id,type_name,name,hash)
 if not session or not id or id<0 or id>=32768 or not schema(type_name)[hash] then return nil end
 local F=S.GameSession
 if not F.game_object_exists(session,id) or not F.game_object_is_type(session,id,type_name) then return nil end
 local ok,v=pcall(F.game_object_field,session,id,name);if ok then return v end
end
local catalog=require('mods/hd2demo/ds2_wm_catalog')
local function hex(v)
 if type(v)~='string' then return nil end
 v=v:upper():gsub('^0X','');return string.rep('0',math.max(0,16-#v))..v
end
local Position={};Position.__index=Position
function Position:distance(other)
 local dx,dy,dz=self.x-other.x,self.y-other.y,self.z-other.z
 return math.sqrt(dx*dx+dy*dy+dz*dz)
end
local function position(p)
 return type(p)=='table' and finite(p.x) and finite(p.y) and finite(p.z) and setmetatable(p,Position) or nil
end
local function dispatch(e)
 local pending,kept={},{}
 for _,sub in ipairs(H.subs) do
  if not sub.removed then kept[#kept+1]=sub end
  if sub.enabled and not sub.removed and sub.name==e.event then pending[#pending+1]=sub end
 end
 H.subs=kept
 table.sort(pending,function(a,b) return a.priority>b.priority end)
 for _,sub in ipairs(pending) do
  local ok,err=pcall(sub.fn,e)
  if not ok and sub.error~=tostring(err) then sub.error=tostring(err);print('[PixelHF] '..e.event..': '..sub.error) end
 end
end
local function events()
 local B=LiuliBFVBridge
 if type(B)~='table' or type(B.hud_poll)~='function' then return end
 local batch,lost=B.hud_poll()
 if lost and lost>0 then print('[PixelHF] HUD event queue dropped '..lost) end
 for _,e in ipairs(batch or {}) do
  if e.event~='mission_started' and e.event~='mission_ended' and H.mission then
   e.type,e.source_type=hex(e.type),hex(e.source_type)
   e.time=H.clock;e.local_player=e.local_attacker==true or e.local_killer==true or
    H.player and e.peer~=nil and tostring(e.peer)==H.player.peer or false
   e.position=position(e.position)
   if e.position then
    e.entity={id=e.entity_id,pos=e.position}
    function e.entity:position() return self.pos end
   end
   local P=H.context
   local row=P and P.ENEMY_BY_HEX and P.ENEMY_BY_HEX[e.type]
   e.enemy=row~=nil
   if row then e.name,e.display_name=row[1],row[2] end
   e.stratagem=e.stratagem_type
   if e.local_player then e.player=H.player end
   for _,src in ipairs(e.sources or {}) do src.type=hex(src.type) end
   dispatch(e)
  end
 end
end
local function equipment(session,slot)
 if type(bridge('equipment'))~='function' then return end
 local id,unit,resource,capacity,mags_max,heat_max,unlock,count,pack_max,kind,heat,fed,ammo=bridge('equipment')(slot)
 if not id or id>=32768 or not unit or not U.alive(unit) then return end
 if slot==6 then
  return {entity=id,unit=unit,hex=resource,owned=true,type='deposit',count=count,max=pack_max,
   fill=count and pack_max>0 and math.min(1,count/pack_max) or nil,low=count==0}
 end
 local cache=H.types or {};H.types=cache
 local entry=cache[id]
 if not entry or entry.resource~=resource or not entry.type then
  entry={resource=resource};cache[id]=entry
  if session and S.GameSession.game_object_exists(session,id) then
   for _,t in pairs(catalog.TYPES) do
    if S.GameSession.game_object_is_type(session,id,t[1]) then entry.type=t[1];break end
   end
  end
 end
 local t=entry.type
 local w={entity=id,unit=unit,type=resource,slot=({'primary','secondary','support'})[slot],capacity=capacity,mags_max=mags_max}
 local P=H.context;local row=P and P.SRC_BY_HEX and P.SRC_BY_HEX[resource]
 if row then w.name=row[2] or row[1] end
 w.rounds=t and field(session,id,t,'hhrfiqc','d7a5d63e')
 w.mags=t and field(session,id,t,'w5kykv','ec64918b')
 w.spare=t and field(session,id,t,'mra3dwb','9a34c336')
 local value=t and field(session,id,t,'v0zaf3','a5023836')
 local overheated=t and field(session,id,t,'bybgjfa','f6275c53')
 if kind==1 or kind==3 then
  w.ammo_type='heat';w.capacity=100
  w.heat={value=heat or 0,max=100,overheat=100,warn=80,unlock=0,locked=not fed or heat and heat>=100,sinks_max=0}
 elseif kind and kind>0 then
  w.ammo_type='rounds';w.rounds=fed and ammo or 0;w.capacity=kind==2 and 400 or 200
 elseif heat_max and heat_max>0 then
  w.ammo_type='heat';w.heat={value=value,max=heat_max,overheat=heat_max,warn=heat_max*.8,
   unlock=unlock,locked=overheated==true or overheated==1,sinks_max=mags_max}
 elseif w.spare~=nil and w.mags==nil then w.ammo_type='rounds'
 else w.ammo_type='magazine' end
 return w
end
local function read_catalog()
 if type(bridge('catalog'))~='function' or H.clock<(H.catalog_at or 0) then return end
 H.catalog_at=H.clock+5;H.stratagem_catalog={}
 local dirs={U='up',R='right',D='down',L='left'}
 for i=1,245 do
  local name,cd,uses,callin,linger,code=bridge('catalog')(i)
  if cd then
   local keys={};for key in (code or ''):gmatch('.') do keys[#keys+1]=dirs[key] end
   H.stratagem_catalog[i]={type=i,name=name,cooldown=cd,uses=uses,call_in=callin,linger=linger,code=keys}
  end
 end
end
local function read_stratagems(me)
 H.stratagems={}
 if type(bridge('stratagem'))~='function' then return end
 local count=bridge('stratagem')(0)
 if type(count)~='number' then return end
 local items={}
 for i=1,math.min(32,count) do
  local ty,uses,left,incoming,ready=bridge('stratagem')(i)
  if ty then items[#items+1]={type=ty,uses=uses,unlimited=uses==4294967295,
   cooldown_left=left,call_in_left=incoming,ready=ready} end
 end
 H.stratagems={{is_local=true,peer=me.peer,stratagems=items}}
end
function H.step(dt)
 H.clock=H.clock+math.min(.25,math.max(0,tonumber(dt) or .016));H.frames=H.frames+1
 local official=rawget(_G,'HD2Data')
 if type(official)=='table' and type(official.ready)=='function' then
  local ok,ready=pcall(official.ready)
  if ok and ready then
   local state=official.mission();H.mission=state and state.in_mission==true
   H.player=official.player();return
  end
 end
 if not D.ready() then
  if not H.wait_logged then H.notice('Waiting for native player bridge');H.wait_logged=true end
  return
 end
 if not H.started then H.notice('Frame driver ready; native player bridge connected');H.started=true end
 local mission,avatar,unit,hp,maximum,weapon,wunit,slot,name,capacity=bridge('player')()
 if mission~=H.mission then
  H.mission=mission;if mission then H.epoch=H.epoch+1 end
  H.player=nil;H.types={};H.backpacks={};H.stratagems={};H.aim=nil
  dispatch({event=mission and 'mission_started' or 'mission_ended',time=H.clock})
 end
 if not mission or not unit or not U.alive(unit) then H.player=nil;H.aim=nil;events();return end
 events()
 if H.clock<(H.next_read or 0) then return end
 H.next_read=H.clock+.033
 local session=S.Network.game_session()
 local me={entity=avatar,unit=unit,is_local=true,alive=hp>0,health=hp,health_max=maximum,
  peer=type(bridge('peer'))=='function' and bridge('peer')() or nil}
 if maximum>0 and hp>=0 then me.health_frac=math.min(1,hp/maximum) end
 me.grenades=field(session,avatar,'vvhx8ga','du7kbt','d92082f9')
 me.stims=field(session,avatar,'vvhx8ga','ei6_t2','5f8eb478')
 local p=U.world_position(unit,1);me.position=position({x=V.x(p),y=V.y(p),z=V.z(p)});me.pos=me.position
 local slots={'primary','secondary','support'}
 me.loadout={}
 for i=1,3 do me.loadout[slots[i]]=equipment(session,i) end
 me.weapon=me.loadout[slots[slot]]
 if me.weapon and name then me.weapon.name=name end
 me.backpack=equipment(session,6)
 H.backpacks=me.backpack and {{is_local=true,peer=me.peer,backpack=me.backpack}} or {}
 H.player=me
 read_catalog()
 read_stratagems(me)
 if __liuli_field_weapon then
  local _,_,x,y,z,fx,fy,fz=__liuli_field_weapon()
  local w,h=A.back_buffer_size()
  local flags=field(session,avatar,'vvhx8ga','gz3n3yj','6ff0e58a')
  local word=type(flags)=='table' and flags[2]
  local digit=type(word)=='string' and #word==16 and tonumber(word:sub(12,12),16)
  H.aim={avatar=avatar,position={x=x,y=y,z=z},origin={x=x,y=y,z=z},camera={x=x,y=y,z=z},
   forward={x=fx,y=fy,z=fz},screen={x=w*.5,y=h*.5},weapon=weapon,frozen=false,
   aiming=digit and math.floor(digit/4)%2==1 or false}
 end
end
function H.stop() for _,cv in ipairs(H.canvases) do cv:destroy() end;H.canvases={} end
return H
