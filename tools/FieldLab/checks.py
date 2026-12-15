import json
import os
import re
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

from catalog import LAB, ROOT, MOD, SDK, OUT, RANGE, BINDINGS, read, bindings
from replay import summarize

CASES = {
    'supply': 'B-400 比例分支、归属、模块去重，未识别游戏内拾取物',
    'gravity': '奇点内外圈、重叠选择和向心速度，未验证实机位移',
    'life': '弹丸有效寿命、寿命浮动及探测距离',
    'flame': '原生射流、三项作用力和 G-8 落地效果引用',
    'ammo': '原版弹量数值、背包切换和散热读数',
    'rows': '注册、普通与危险模式、伤害资源关联',
    'refusal': 'SDK 拒绝注册时停止初始化',
    'probe': '回调归属、重复事件和主客机权限',
    'state': '六档帧率下的爆发总量与护盾恢复',
    'fx': '特效池满载、复用和任务清理',
    'range': '原版背包与自定义背包映射',
    'audio': '12 段黑洞音效加载和模拟提交',
    'telemetry': '接口缺失、事件归类与采样限频',
}
SHADERS = 'am las well impact blast shatter shield guard warning spectrum'.split()


def require(condition, message):
    if not condition:
        raise ValueError(message)


def run(args, timeout=120):
    env = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=str(ROOT/'tools/zig-cache'))
    result = subprocess.run([str(arg) for arg in args], cwd=ROOT, env=env, capture_output=True,
                            encoding='utf-8', errors='replace', timeout=timeout)
    if result.returncode:
        detail = (result.stdout + '\n' + result.stderr).strip()
        raise RuntimeError(f'退出码 {result.returncode}  {detail[:1800]}')
    return result.stdout


def source_audit(source):
    from importlib.util import spec_from_file_location,module_from_spec
    path=ROOT/'development/Helldivers-2-SageLibrary/combat_library.py'
    if not path.exists():
        return '未安装可选的 SageLibrary，已跳过跨 MOD 源码扫描'
    spec=spec_from_file_location("local_combat_library",path)
    module=module_from_spec(spec);spec.loader.exec_module(module)
    data=module.audit(source)
    (OUT/'source-audit.json').write_text(json.dumps(data,ensure_ascii=False,indent=2),encoding='utf8')
    require(not data['errors'],str(data['issues'][:4]))
    return f"{data['files']} 份文件 · {len(data['registration_sites'])} 个弹丸登记位置 · {data['reviews']} 个待核对项"

def check_sdk(source, index):
    manifest = json.loads(read(source/'hellforge-mod.json'))
    require(index['sdk'] == manifest['code']['sdk'], 'SDK 版本和模组声明不一致')
    init = read(source/'src/field_support.c')
    pinned = re.search(r'strcmp\(api->build_id\(\),\s*"(\d+)"', init)
    require(pinned and pinned[1] == index['build'], '模组与 SDK 目标游戏构建不一致')
    expected = bindings(index)
    require(expected and 'LAB_FUNCTION(FireProjectile);' in expected, '未识别关键 SDK 声明')
    (OUT/'bindings.generated.h').write_text(expected, encoding='utf-8')
    require(read(source/'src'/BINDINGS).strip() == expected.strip(),
            '运行时检查列表有变化，请对照 out/bindings.generated.h 更新 ' + BINDINGS)
    return f"SDK {index['sdk']} · 构建 {index['build']} · {len(index['entries'])} 条声明 · {len(expected.splitlines())} 个运行时检查项"


def evidence_check():
    session = ['Nova queue serial=5 kind=0 visual=0 full=0',
               'Nova probe serial=5 native_damage=756',
               'Nova trace serial=5 damage_calls=0 well=0',
               'Field audio: missing or invalid PCM cue 11']
    def states():
        return {row['title']:row['status'] for row in summarize(session,69)}
    old = states()
    require(old['加载异常']=='FAIL' and old['护甲结算前的伤害事件']=='WAIT' and old['湮灭普通']=='SEEN',
            '旧版日志判定有误')
    session.extend(['FieldLab schema=1 sdk=20 build=25480438 loaded_hook=1 damage_hook=1 kill_hook=1',
                    'FieldLab unavailable=hf_fn_FireProjectile','FieldLab checked=69 missing=1',
                    'FieldLab damage=am_direct amount=2000 element=422'])
    new = states()
    require(new['SDK 可用性']=='WARN' and new['护甲结算前的伤害事件']=='SEEN' and new['归属匹配的击杀事件']=='WAIT',
            '缺失接口、伤害事件、击杀证据未正确区分')
    return '旧会话、缺失接口、事件采样与击杀证据分离'


def build(source):
    with tempfile.TemporaryDirectory(prefix='build-',dir=OUT) as folder:
        stage = Path(folder)
        shutil.copytree(source/'src', stage/'src')
        shutil.copy2(source/'hellforge-mod.json', stage)
        output = run([ROOT/'app/cli/HellForge.Cli.exe', 'build-mod', '--mod', stage], 240)
        result = json.loads(output[output.index('{'):])
        dll = Path(result['dll'])
        require(dll.is_file() and dll.stat().st_size>0 and result['id']=='liuli.field-support', '构建输出无效')
        shutil.copy2(dll, OUT/'field_support.dll')
        return f"隔离构建  {dll.stat().st_size:,} 字节，未覆盖已安装的 DLL"


def compile_runtime(source):
    run([ROOT/'tools/zig/zig.exe', 'cc', '-std=gnu17', '-O0', '-g0', '-DLAB_TELEMETRY', *(['-DLAB_COMBAT'] if (source/'src/gameplay/lab_projectiles.h').exists() else []), '-I', SDK, '-I', source/'src',
         LAB/'runtime.c', '-o', OUT/'runtime.exe', '-luser32', '-lgdi32', '-lshell32',
         '-lole32', '-luuid', '-lwinmm', '-lpsapi', '-ld3d11', '-ldxgi'], 240)
    return '使用本机 Zig、SDK 和当前 field_support.c 编译'


def native_case(case,source=MOD):
    result = run([OUT/'runtime.exe',case,source if (source/'audio').exists() else MOD], 15)
    if case == 'telemetry':
        require('FieldLab unavailable=hf_fn_FireProjectile' in result and result.count('FieldLab damage=am_direct ')==1,
                '缺失接口未报告或采样重复')
    if case == 'audio':
        submissions = re.findall(r'FieldLab audio_submit=(\d+)',result)
        require(submissions == list(map(str,[*range(5,12),12,13,2,3,4])), f'音频提交顺序异常 {submissions}')
        return '14 个文件加载成功，模拟设备收到全部 12 段黑洞音效'
    return '独立进程执行通过'


def hud(available,source=MOD):
    from lupa.lua51 import LuaRuntime
    lua = LuaRuntime(register_eval=False,register_builtins=False)
    folder=source if (source/'hud').exists() else MOD
    files = sorted((folder/'hud').glob('*.lua'))
    for path in files:
        lua.compile(read(path),name=path.name)
    lua.globals().ray_available = available
    lua.execute(read(LAB/'scene.lua'),name='scene.lua')
    lua.execute(read(folder/'hud/nova_view.lua'),name='nova_view.lua')
    lua.globals().verify_scene()
    return f'{len(files)} 份脚本编译，10 帧切换、对象回收及查询回调通过'


def range_lua(folder=RANGE):
    archive = (folder/'data/9ba626afa44a3aa3.patch_0').read_bytes()
    groups, count = struct.unpack_from('<II', archive,4)
    first = 72+groups*32
    require(first+count*80 <= len(archive), '训练场补丁资源表越界')
    bodies = {}
    for row in range(first,first+count*80,80):
        name,kind,offset = struct.unpack_from('<QQQ',archive,row)
        if kind != 0xA14E8DFA2CD117E2:
            continue
        size = struct.unpack_from('<I',archive,row+56)[0]
        require(size>=9 and offset+size<=len(archive),f'{name:016x} 资源边界错误')
        length,version = struct.unpack_from('<II',archive,offset)
        require(version==2 and length+9<=size,f'{name:016x} 脚本头错误')
        bodies[f'{name:016x}.lua'] = archive[offset+8:offset+8+length]
    paths = sorted((folder/'Source').glob('*.lua'))
    differences = [path.name for path in paths if bodies.get(path.name)!=path.read_bytes().rstrip(b'\0\r\n')+b'\n']
    require(paths and not differences, '训练场源码与补丁不一致  ' + ', '.join(differences))
    return bodies


def range_check():
    from lupa.lua51 import LuaRuntime
    bodies = range_lua()
    source = bodies['a1d04a607b9cd95e.lua'].decode('utf-8-sig')
    start = source.index('local last_catalogue_status')
    stop = source.index('for i,row in ipairs(catalogue)do valid(row,2)',start)
    lua = LuaRuntime(register_eval=False, register_builtins=False)
    lua.execute(read(LAB/'range.lua').replace('catalogue_extension()',source[start:stop]),name='range.lua')
    return f'{len(bodies)} 份打包 Lua 与源码一致，执行包内目录扩展和背包选择'


def executable_chunk(data):
    require(data[:4]==b'DXBC', '无效 DXBC')
    length, count = struct.unpack_from('<II',data,24)
    require(length==len(data) and 32+4*count<=length,'DXBC 表异常')
    for index in range(count):
        offset = struct.unpack_from('<I',data,32+4*index)[0]
        if data[offset:offset+4] in (b'SHEX',b'SHDR'):
            end = offset+8+struct.unpack_from('<I',data,offset+4)[0]
            require(offset+8<end<=length,'DXBC 指令长度错误')
            return data[offset:end]
    raise ValueError('缺少像素着色器指令')


def shader_check():
    kits = Path(os.environ.get('ProgramFiles(x86)','C:/Program Files (x86)'))/'Windows Kits/10/bin'
    compilers = sorted(kits.glob('*/x64/fxc.exe'))
    require(compilers,'缺少 Windows SDK x64 fxc.exe')
    archives = [MOD/'data'/(name+'.patch_18.gpu_resources') for name in
                ('007e093ca718ca1a','9ba626afa44a3aa3','c51f160470b34ae3')]
    packed = {path.name:path.read_bytes() for path in archives}
    problems = []
    for index,name in enumerate(SHADERS):
        file = f'nova_{name}.dxbc'
        run([compilers[-1],'/nologo','/T','ps_5_0','/E','main','/O3','/I',SDK/'shaders',
             '/D',f'NOVA_PASS={index}','/Fo',OUT/file,MOD/'shaders/nova.hlsl'])
        chunk = executable_chunk((OUT/file).read_bytes())
        if chunk!=executable_chunk((MOD/'shaders'/file).read_bytes()):
            problems.append(file+' 与源码不同')
        for archive,body in packed.items():
            expected = 1 if index in (2,3,4,7,8) else 4
            if body.count(chunk)<expected:
                problems.append(archive+' 缺少 '+name)
    require(not problems, '，'.join(problems))
    return '10 个像素着色器重新编译，逐一比对 DXBC 与 3 份补丁内的指令'
