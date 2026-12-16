-- Field Support 0.15.9, hud/mobility_view.lua. Extracted landing branches only.
-- In the original frame(), poll(1) is shared with other mobility commands.
local U,V=stingray.Unit,stingray.Vector3
local poll=assert(__liuli_mobility_poll)
-- On build 25480438 the jump and light landing transitions live on distinct layers.
-- The native side offers one ticket after the module stops and altitude settles.
local function settle(unit)
 if not unit or not U.alive(unit) or not U.has_animation_event or not U.animation_event then return 0 end
 local mask=0
 for i,event in ipairs({'jump_done','land_light'}) do
  local ok,has=pcall(U.has_animation_event,unit,event)
  if ok and has then
   local sent,value=pcall(U.animation_event,unit,event)
   if sent and value~=false then mask=mask+i end
  end
 end
 return mask
end
-- Two bounded samples, not a per-frame bone scan. 9 denotes unavailable.
local function armHeight(unit,side)
 local hand,shoulder=side..'_hand',side..'_shoulder'
 if not unit or not U.alive(unit) or not U.has_node(unit,hand) or not U.has_node(unit,shoulder) then return 9 end
 local z=V.z(U.world_position(unit,U.node(unit,hand)))
 return z-V.z(U.world_position(unit,U.node(unit,shoulder)))
end
local function sample(unit)
 local ok,r=pcall(armHeight,unit,'r')
 local good,l=pcall(armHeight,unit,'l')
 return ok and r or 9,good and l or 9
end
local settled,observed
local function handle_landing(serial,command,unit)
 if command==3 then
  if serial and serial~=settled then
   settled=serial
   local right,left=sample(unit)
   local ok,mask=pcall(settle,unit)
   poll(3,serial,ok and mask or 0,right,left)
  end
  return
 elseif command==4 then
  if serial and serial==settled and observed~=serial then
   observed=serial
   poll(4,serial,0,sample(unit))
  end
  return
 end
end
return handle_landing
