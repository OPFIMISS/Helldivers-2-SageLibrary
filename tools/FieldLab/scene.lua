local function vector(...) return {...} end
local function noop() end
local world, units, clock, serial = {}, {}, 0, 0
local kind, phase, shield, hits, warnings = nil, 0, nil, 0, {}
local function count(name)
    local number = 0
    for _, resource in pairs(units) do
        if not name or resource == 'liuli/field_support/nova/'..name then number = number + 1 end
    end
    return number
end
local function spawn(current, name)
    assert(current == world)
    serial = serial + 1
    units[serial] = name
    return serial
end
local function destroy(current, unit)
    assert(current == world and units[unit])
    units[unit] = nil
end
local function scale(unit, node, value)
    for _, axis in ipairs(value) do assert(axis > 0 and axis < math.huge) end
end
stingray = {
    Application = {
        main_world=function() return world end, worlds=function() return {world} end,
        can_get=function() return true end, back_buffer_size=function() return 1920,1080 end
    },
    World = {spawn_unit=spawn, destroy_unit=destroy, update_unit=noop, create_screen_gui=function() return {} end},
    Gui = {rect=function() return 1 end, update_rect=noop},
    Unit = {
        alive=function(unit) return unit == 6000 or units[unit] ~= nil end,
        world_position=function() return vector(0,1,0) end,
        set_local_position=noop, set_local_rotation=noop, set_local_scale=scale
    },
    Vector3 = setmetatable({
        x=function(value) return value[1] end, y=function(value) return value[2] end,
        z=function(value) return value[3] end
    }, {__call=function(_, ...) return vector(...) end}),
    Vector2=vector, Color=vector, Quaternion={look=vector}
}
if ray_available then
    stingray.World.raycast = function(current, origin, axis, length, mode, key, value)
        assert(current == world and key == 'types' and value == 'statics')
        return true,nil,36
    end
end
function __liuli_nova(slot, request, distance)
    if slot == 0 then return clock,125,2,4,0 end
    if slot == 1 then
        if request then
            assert(request == 7 and distance == 36)
            hits = hits + 1
            return
        end
        return 7,0,0,1,0,1,0,1600
    end
    if slot == 80 and shield then return 6000,.25,shield,0,0,1,0 end
    if slot == 101 and kind then return 45,kind,phase,0,36,1,0,0,1 end
end
function __liuli_optical_notice(message) warnings[#warnings+1] = message end
function __liuli_field_weapon() return 1,1,2,-2,3 end
function __liuli_optical_check() end
function update() return 1,nil,3 end
local function frame(effect, age)
    kind, phase, clock = effect, age, clock+16
    local first, second, third = update()
    assert(first==1 and second==nil and third==3)
    for _, message in ipairs(warnings) do
        assert(message:match('Nova query active:') or message:match('Nova query candidates:') or
               message:match('Nova no static query;'), message)
    end
end
function verify_scene()
    frame(4,.2)
    assert(count('well')==1 and count('shatter')==5, 'well + debris')
    frame(4,2)
    assert(count('impact')==1 and count()==1, 'collapse transition')
    frame(4,2.2)
    assert(count('blast')==1 and count('shatter')==5, 'blast + debris')
    frame(2,.05)
    assert(count('las')==32 and count('core')>1, 'judgement cylinder')
    local previous=serial
    frame(2,.08)
    assert(previous==serial, 'effect reallocated every frame')
    frame(0,.1)
    assert(count('am')==32 and count('las')==0 and count('core')>1, 'normal beam')
    frame(1,.1)
    assert(count('am')==32 and count('core')>1, 'heavy beam')
    shield=350
    frame(nil,0)
    assert(count('guard')==1 and count()==1, 'shield')
    shield=20
    frame(nil,0)
    assert(count('warning')==1 and count()==1, 'warning')
    shield=nil
    frame(nil,0)
    assert(count()==0, 'unit leak')
    assert(hits==(ray_available and 10 or 0), 'ray callback')
end
