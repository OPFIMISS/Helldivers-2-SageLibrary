-- Reviewed HF05 instruction operands; successful layouts are cached.
do
 local ffi=require('ffi')
 pcall(ffi.cdef,[[void* GetModuleHandleA(const char*);void* GetCurrentProcess(void);
 int ReadProcessMemory(void*,const void*,void*,size_t,size_t*);]])
 local kernel=ffi.load('kernel32')
 local cache={}
 local function read(at,size)
  assert(at and at>=65536,'HF05: manager unavailable')
  local bytes=ffi.new('uint8_t[?]',size);local got=ffi.new('size_t[1]')
  assert(kernel.ReadProcessMemory(kernel.GetCurrentProcess(),ffi.cast('const void*',at),bytes,size,got)~=0
   and tonumber(got[0])==size,'HF05: runtime field unreadable')
  return ffi.string(bytes,size)
 end
 local function value(at,kind)
  local out=ffi.new(kind..'[1]');local bytes=read(at,ffi.sizeof(out));ffi.copy(out,bytes,#bytes)
  return out[0]
 end
 local function game()
  local base=kernel.GetModuleHandleA('game.dll')
  assert(base~=nil,'HF05: game module unavailable')
  return tonumber(ffi.cast('uintptr_t',base))
 end
 local function operand(key,site,pin,scale)
  if cache[key] then return cache[key] end
  local at=game()+site
  assert(read(at,#pin)==pin,'HF05: runtime instruction mismatch ('..key..')')
  local n=tonumber(value(at+#pin,'int32_t'))*(scale or 1)
  assert(n~=0 and math.abs(n)<0x10000000,'HF05: runtime displacement invalid')
  cache[key]=n;return n
 end
 function _hf05_entity_map_off()
  return operand('entity_map',0xFD9D83,'\x49\x8B\x9A')
 end
 function _hf05_unit_map_off()
  return operand('network_map',0xFD9BF9,'\x49\x8B\xBB')
 end
 function _hf05_rec_off()
  return operand('entity_records',0xFD9DDB,'\x48\x8D\x80',8)
 end
 function _hf05_rec_qword_off() return _hf05_rec_off()/8 end
 function _hf05_local_network_addr(players)
  local base=game()
  local count_off=operand('player_count',0x62C721,'\x41\x8B\xC0\x44\x8B\x91')
  local peers_off=operand('player_peers',0x62C72B,'\x45\x85\xD2\x74\x17\x4C\x8D\x89')
  local network_off=operand('player_network',0xACC665,'\x48\xC1\xE0\x05\x4D\x03\xE6\x42\x8B\x94\x30')
  local count=tonumber(value(players+count_off,'uint32_t'))
  assert(count>0 and count<=16,'HF05: no active player')
  local peer_manager=tonumber(value(base+0x347CEF0,'uintptr_t'))
  local peer=value(peer_manager+0xB398,'uint64_t')
  assert(peer~=0,'HF05: local peer unavailable')
  for i=0,count-1 do
   if value(players+peers_off+i*0x38,'uint64_t')==peer then return players+network_off+i*0x20 end
  end
  error('HF05: local player is not in the active roster')
 end
end
