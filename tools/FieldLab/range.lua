local catalogue, choices, seen = {}, {}, {}
local base, pack = '1111111111111111', '2222222222222222'
local original = {kind=6,id=7,type=pack,package='9999999999999999'}
local donors = {[base]={kind=2,id=1,type=base}, [pack]=original}
local function hash(value) return #value==16 and not value:find('[^%x]') end
local options = {globals={__liuli_range_catalogue=function(index)
    if index==1 then return 'stock','3333333333333333',base,pack,pack end
    if index==2 then return 'custom','4444444444444444',base,'5555555555555555',pack end
    if index==3 then return 'missing','6666666666666666',base,pack,'8888888888888888' end
    if index==4 then return 'empty','7777777777777777',base,'0000000000000000','0000000000000000' end
end}}
catalogue_extension()
extend()
extend()
assert(#catalogue==3 and catalogue[1].backpack==original)
assert(catalogue[2].backpack.type=='5555555555555555' and catalogue[2].backpack.package==original.package)
assert(catalogue[3].name=='empty' and not catalogue[3].backpack)
