"""Map player descriptions to specific checks. No conversation or game logs are read."""
from pathlib import Path
import re

# Every case separates the observable outcome, the misleading shortcut, and the remaining live check.
CASES = []
def case(key,title,signals,goal,trap,anchors,offline,live):
    CASES.append(dict(id=key,title=title,signals=signals.split('|'),goal=goal,avoid=trap,
                      anchors=anchors.split(),checks=offline.split(),live=live))

case('preview','军械库预览与手持模型','军械库|军械库模型|预览模型|模型不显示|模型还是没有|看不到模型|只剩配件|只显示配件|武器隐形|潮汐',
     '军械库预览、任务内手持和地面掉落分别出现正确主体与配件。','条目、图标或手持可见不能证明预览模型存在。对照同一构建中已验证的双 Unit 和资源覆盖顺序。',
     'armory_preview_trace.h:preview_spawn armory_preview_trace.h:preview_group','',
     '预览切换两件装备再切回，比较主体、材质、配件和手持。')
case('wheel','战备轮盘与图标','轮盘|战备图标|增援图标|信标图标|图标不显示|光标锁|右上角无法|鼠标卡',
     '原版与新增战备都有图标，开关后鼠标恢复，内外圈选择一致。','不要只按中文显示名或固定 MOD 列表匹配。分别核对枚举、资源标识、贴图和焦点释放。',
     'stratagem_wheel.h:wheel_collect stratagem_wheel.h:wheel_release_control optical_hud.h:wheel_lua_poll','',
     '同一局检查增援、信标、第三方战备，开关菜单后复查焦点与选择。')
case('jump','跳包落地与动作恢复','跳包|跳跃背包|落地抬枪|常驻手臂|抬枪口|手臂往上|跳完|落地前|起跳|跳不起|炮弹起飞',
     '起跳、落地和被打断后恢复原姿势，普通背包保持原状态。','起飞不证明落地清理完成。单独检查原生动作结束、借用槽归还、死亡和重新部署。',
     'mobility_native_jump.h:mobility_native_leave mobility_native_jump.h:mobility_return_pack mobility_view.lua:execute','',
     '空手、持物、落地前再次触发各观察一次，落地后重新瞄准和换包。')
case('carry','携带物与模块共存','拿着炮弹|拿着超级地球炮弹|手持炮弹|扛着|抱着|搬运|携带物|持物|背包优化',
     '持有任务物品时模块可用，物品无丢失或复制。','单测空手起跳会漏掉携带态。分辨手中物品、装备槽与独立模块。',
     'backpack_carry.h:backpack_carry_activate mobility_native_jump.h:mobility_native_takeoff','',
     '同一角色空手和持物各用一次，检查着陆、放下及再次拾取。')
case('supply','补给来源与库存结算','野生|小弹药|弹药盒|重新补给|补给模块|补给箱|补给背包|补满|b-400|扩容者|自动供弹|供给背包',
     '按来源分别核对背包、手持、支援槽、针和手雷的前后库存。','野外弹药、重新补给、背包模块和训练场服务是不同来源。比例分支测试不能确认实机拾取物身份。先确认各自规则与舰船加成，不复用同一补满路径。',
     'expander.h:feed_refill expander.h:feed_all expander.h:feed_change','supply',
     '从相同缺额开始，分别拾取小盒和重新补给，再用模块。记录每个库存的变化。')
case('ammo','原版 HUD 与实际库存','左下角|原版hud|像素hud|弹量|显示红|背包是满的|进度条|余量|热量|空仓|不同步|换弹|不供弹|不装填|弹夹|弹匣|背包没弹',
     '关闭自制 HUD 仍能读到正确余量，区分库存单位、可用次数与热量。','不能把显示值写回库存。某个模块的换匣用例不能证明所有背包都能补给。','composite_weapons.h:composite_display_amount optical_hud.h:pixel_lua_equipment twins.h:twin_magazine','ammo',
     '依次核对满仓、消耗、空仓、取消装填、换包和补给后的原版数字或进度条。')
case('range-list','实弹训练场支援武器目录','支援武器面板|支援武器目录|支援武器看不到|训练场搜索|只有原版|三号位|训练场武器|搜不到|搜索不到|训练场目录',
     '在实际支援武器页能搜到新增条目、选中并生成正确本体和配套背包。','轮盘能查到或 C 回调返回条目数，不能证明玩家打开的那一页使用了新目录。核对实际加载的补丁脚本。',
     'optical_hud.h:field_lua_range_catalogue slot_compat.h:field_register_support','archive range',
     '在训练场支援武器页用中文和代号各搜一次，取出有包和无包装备。')
case('range-service','训练场补给点','射击位置|不补针|不能补针|拾捡补给|拾取补给|训练场补给|补给点|拾捡按键|补不了针',
     '进入交互范围有提示，按键成功后分别检查弹药、手雷与治疗针。','交互提示、能按键和补足每类库存是三项独立结果。目录测试不覆盖补给。','optical_hud.h:field_lua_range_service','',
     '先消耗不同库存，再在指定补给点操作一次，分别看增量。')
case('range-state','舰船训练场与任务状态','实弹训练场|训练场|落地才|舰船失效|训练场失效',
     '任务内能触发的逻辑在训练场按设计运行，离开后正确清理。','训练场仍可能被识别成舰船。核对场景判定、每帧门禁与清理回调。','coop_guards.h:field_combat_active session_lifecycle.h:field_session_tick','',
     '先进入再离开训练场，检查触发、停止和二次进入。')
case('freeze','冰华与寒霜的冻结','冻结|冻住|冻不住|冰华|寒霜|只有踉跄|冰片|冰花|不减速',
     '分辨直击、范围、状态持续、解除和视觉表现。','冰片、减速、踉跄和冻结分别取证。特殊目标需要独立检查实体身份、抗性和恢复。','ice_cannon.h:ice_damage_event frost.h:frost_control frost.h:frost_speed_restore','',
     '比较直击与范围内目标，观察移动和攻击是否停止以及结束后能否恢复。')
case('spray','炎息原生射流','炎息|射流|推怪|推力|击退|踉跄|拆毁|拆巢|喷火器|喷火没伤害',
     '保留玩家原生射流，分别观察直击、点燃、推移、踉跄和结构效果。','不得用附加弹丸或强制移动替代射流。喷射器 projectile 为零与弹丸寿命为零分开判断。','flame_jet.h:composite_jet_contact composite_weapons.h:composite_jet_contact','flame',
     '同类目标短喷后松开，分开记录直击、位移、反应和持续伤害，普通可毁物与洞口分开。')
case('fire-zone','落地持续火场','地火|火地板|火焰地板|地面燃烧|火场|燃烧地面|烈焰弹|焚身|地上着火|地上烧',
     '命中后地面保留有效区域，后来进入的目标也会受影响。','参考原版焚身。粒子和最初目标持续燃烧均不能证明地面效果。离线只核对继承载荷。','composite_weapons.h:composite_entities','flame',
     '空地触发后，让此前未被命中的目标经过，观察进入和离开时的状态。')
case('gravity','奇点与黑洞引力','黑洞|奇点|吸不动|吸力|引力|外圈不吸|外圈吸不进|反而伤到自己',
     '分开核对外圈进入、中心停留、自身排除和结束清理。','扩大视觉半径或只测中心目标会掩盖外圈无效。特效池测试不检查目标物理。','singularity.h:singularity_choose_pull singularity.h:singularity_motion nova.h:nova_pull','gravity',
     '记录外圈、中圈和中心各一个目标的位置变化，检查施放者及效果结束后的状态。')
case('rays','湮灭与审判触发链','湮灭|审判|射线|蓄满|蓄力|松手|无限射击|没有伤害|远程无效|近距离才|打出去就没|子弹寿命|弹丸寿命',
     '分别核对输入、扣费、队列、轨迹、命中事件、最终结果与表现。','队列接受或出现光束不代表目标实际受影响。检查最终寿命、触发次数和有效距离，不把队列号当成伤害证据。','nova.h:nova_fire nova.h:nova_trace lab_projectiles.h:lab_flight_valid field_lab.h:field_lab_damage','life rows probe',
     '普通和蓄力各做一次近远对照，查看消耗、持续时间、命中及目标结果。')
case('audio','音效加载与听感','音效|没声音|没有声音|听不到|声音|爆炸声|太响|空灵',
     '分离文件加载、设备提交、距离衰减、同时播放和实际听感。','WAV 有效或模拟设备接收不能证明实机可听。现有音频测试只覆盖战备音频槽。','field_lab.h:field_lab_install nova.h:nova_update_effects','audio',
     '在同一音量下听触发、持续、结束和远近过渡，核对重复播放与突然切断。')
case('shield','反冲护盾与定向护盾','护盾|反冲盾|盾没了|盾不显示|霸体|挡不住',
     '分别验证存在、阻挡、受击反馈、血量显示、破盾和恢复。','界面隐藏、实体失效、装备识别失败需要分开定位。模拟恢复不能证明实机阻挡。','nova.h:recoil_absorb nova.h:recoil_regenerate defense_modules.h:defense_active','state hud',
     '关掉自制 HUD 观察阻挡，再开启检查血量。卸下、重装并等待恢复。')
case('fx','特效资源与实际渲染','特效|颜色不对|纸面贴图|光束|遮挡|透明度|看不见特效|切割者|变色|射线中间|激光颜色',
     '分别核对资源生效、显示位置、视角、遮挡、生命周期。','资源已打包不等于屏幕上看得见。着色器检查限定于已安装的 Nova，不能外推其他效果。','nova_view.lua:beam cutter.h:cutter_bind_color weapon_muzzle.h:field_weapon_muzzle','',
     '近远各看一次，正面和侧面切换，确认遮挡、切换模式及结束后无残留。')
case('coop','联机与权限','联机|队友|主机|房主|客机|加入房间|群友|别人看不到|不同步',
     '区分本地表现、主机判定、远端接收和晚加入状态。','单人成功不能代表多人成功。探针测试只覆盖部分事件权限。','coop_guards.h:field_world_authority coop_guards.h:field_local_player','probe',
     '记录房主和加入者各自能看到什么、谁完成结算、是否重复。')
case('trait','原版反物质词条','词条|反物质特性|原版特性|特性面板|反物质注册|反物质标签',
     '原版物品面板显示独立的中文特性，基底和其他装备不变。','MOD 自有标签、战备标志位、军械库条目及物品特性槽分开。缺少映射时不填猜测编号。','nova.h:trait_sources nova.h:nova_antimatter optical_hud.h:nova_antimatter','nova',
     '关闭自制 HUD，在同一原版面板对照新增装备与基底。')
case('tower','天穹模型与攻击行为','天穹|仰头|抬头射击|炮口朝天|炮塔抬头|炮塔仰角|仰头不开火',
     '模型朝上，同时保持原有索敌与发射行为。','只改跟踪角度会改变攻击条件。先对照实际骨架，不能从节点名称推断旋转轴。','nova_view.lua:elevateTowers nova.h:nova_tower_spawn nova_bridge.h:nova_towers','nova',
     '同一段观察中核对真实模型、索敌和发射，确认不影响原版炮塔。')
case('pickup','模块拾取与复原','不能拾捡|不能拾取|捡不起来|捡不了|不能拿|无法拾取|不可以拿|仓打爆|模块掉落',
     '正常投送与投送装置提前损坏两种情况下均有预期交互，且只授予一次。','地面有模型不代表交互实体存在。核对拾取归属、确认回收及重生清理。','advanced_pickup.h:tech_pickup_spawn advanced_pickup.h:tech_pickup_tick','',
     '两种路径各试一次拾取，检查交互提示、重复拾取与角色重生。')
case('registration','注册与依赖容量','注册失败|注册不了|0次|次数为0|零次|容量不够|扩容补丁|战备消失|没有注册|组件表满',
     '分开检查清单、注册返回、组件容量、载荷、目录和实际调用。','本机有扩容不代表其他安装也有。不能凭一个返回值推断所有资源已完成注册。','slot_compat.h:field_register_support field_lab.h:field_lab_loaded','refusal',
     '在目标安装组合中核对新增条目可见、可选、次数和实际可用性。')
case('crash','崩溃与回归隔离','闪退|崩溃|黑屏|卡死|进不去|崩了|炸游戏',
     '先确定准确版本、加载组合、最后操作与首个异常阶段。','末条日志不一定是原因。先隔离触发条件，再比较上次可用版本，不同时改变多条路径。','field_lab.h:field_lab_loaded session_lifecycle.h:field_session_tick','',
     '只复核曾经触发问题的最短路径。缺失日志时保留未知。')

def normalize(s):
    return re.sub(r'[^a-z0-9一-鿿]','',s.casefold())

def select(text,limit=5):
    key=normalize(text)
    if not key: raise ValueError('请描述实际现象或给出一个功能名')
    ranked=[]
    for c in CASES:
        matches=[word for word in c['signals'] if normalize(word) in key]
        if key==normalize(c['id']): matches=[c['id']]
        if c['id']=='spray' and set(matches)<=set(['踉跄','击退','推力','拆毁','拆巢']) and any(t in key for t in ['冻结','冰华','寒霜','冰片','冻住']): continue
        if c['id']=='coop' and matches==['不同步']: continue
        if c['id']=='ammo' and matches==['不同步'] and not any(t in key for t in ['库存','hud','弹药','数字']): continue
        if not matches: continue
        score=max(len(normalize(w)) for w in matches)+min(3,len(matches)-1)
        if c['id']=='crash': score+=10
        if c['id']=='range-state' and len(matches)==1: score-=2
        ranked.append((score,{**{k:v for k,v in c.items() if k!='signals'},'matched':matches}))
    return [item for _,item in sorted(ranked,key=lambda x:-x[0])[:limit]]

def brief(root,text,limit=5,offset=0):
    if not 1<=limit<=50 or offset<0: raise ValueError('limit 1..50, offset >= 0')
    if not text.strip():
        return {'topics':[{k:v for k,v in c.items() if k in ('id','title')} for c in CASES]}
    found=select(text,len(CASES))
    cases=found[offset:offset+limit]
    base=(root/'mods/Field-Support-0.12').resolve()
    index={}
    for sub in ['src/gameplay','src/hud','hud']:
        folder=base/sub
        if folder.is_dir() and folder.resolve().is_relative_to(base):
            for p in folder.iterdir():
                if p.suffix in ('.h','.c','.lua') and p.is_file() and p.resolve().is_relative_to(base):
                    index[p.name]=p
    cache={}
    for c in cases:
        c['sources']=[]
        for anchor in c.pop('anchors'):
            filename,token=anchor.split(':')
            path=index.get(filename)
            if not path or path.stat().st_size>8000000:
                c['sources'].append(dict(anchor=anchor,missing=True))
                continue
            if path not in cache: cache[path]=path.read_text('utf-8-sig',errors='replace').splitlines()
            lines=cache[path]
            pattern=re.compile(r'\b'+re.escape(token)+r'\b')
            hits=[i for i,line in enumerate(lines) if pattern.search(line)]
            at=next((i for i in hits if lines[i].lstrip().startswith(('static ','local function ')) and not lines[i].strip().endswith(';')),next(iter(hits),None))
            item=dict(file=path.relative_to(base).as_posix(),symbol=token)
            if at is None: item['missing']=True
            else: item.update(line=at+1,snippet=lines[at].strip()[:200])
            c['sources'].append(item)
    checks=list(dict.fromkeys(k for c in cases for k in c['checks']))
    return dict(query=text,scope='当前战备的历史排查经验。命中只代表相关性，检查仅覆盖标出的部分。空白表示缺少对应夹具。',
        total=len(found),next=offset+limit if offset+limit<len(found) else None,matches=cases,
        checks=checks,no_fixture=[c['title'] for c in cases if not c['checks']],
        action='核对需求、需要保留的行为与可观察结果，再选相关源码。' if cases else '没有匹配场景，请按原文查 sdk、find、refs 或已有案例，保留未知。')
