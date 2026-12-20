-- Field Support 0.15.20, hud/advanced_view.lua, inside draw().
 local composite_alpha,module_alpha,hud_page,hud_pages=menu(40)
 local paging=(hud_pages or 0)>1 and not ship and not controlling and not wheel_open and not wheel_queued
 if not paging and not opened and not wheel_open and not wheel_queued and not jump_installed and not warp_installed and (not feeding and flags%4==0 and math.floor(flags/8)%2==0 and strikes==0 and (pickup or 0)==0 and composite==0 and supply==0 and extra_mode==0 or controlling) then reset_gui(true);return end
 if not ensure_gui() then return end
 local width,height=A.back_buffer_size()
 if not width or not height or height<240 then return end
 local k=height/1080
 used=0
 draw_alpha=1
 if paging then
  local x,y=width*.21,height-118*k
  rect(x,y,152*k,31*k,210,14,18,21)
  rect(x,y,3*k,31*k,255,255,222,90)
  label(string.format('Q  <  %d / %d  >  E',hud_page,hud_pages),x+12*k,y+7*k,k,255,222,90,135)
 end
