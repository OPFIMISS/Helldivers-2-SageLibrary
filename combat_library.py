"""Search vanilla precedents and inspect local MOD source without executing it."""
import json
import math
import re
from pathlib import Path

DATA=Path(__file__).parent/'docs/combat-data.json'
FIELDS=[
    ('推力 击退 击退强度 击退力 push push_force', 'HfDamageInfo.push_force','命中推动强度，和速度、后坐力分开。'),
    ('踉跄 踉跄力 硬直 stagger','HfDamageInfo.stagger','命中反应强度。不能用移动目标或直接赋予眩晕替代。'),
    ('拆毁 拆毁强度 拆毁力 封巢 demolition','HfDamageInfo.demolition','独立结构阈值。部分生成点还要求开口接触及爆炸属性。'),
    ('子弹寿命 寿命 存活时间 lifetime','HfProjectileSettings.lifetime','秒。检查最终行和方差，未填写可能继承原版。'),
    ('寿命 浮动 lifetime_variance','HfProjectileSettings.lifetime_variance','相对幅度。最短寿命为 lifetime × (1 - variance)。'),
    ('火焰射流 炎息 喷火器 spray','HfSprayWeapon.damage','玩家喷射直击读取此伤害编号。'),
    ('火焰射流 炎息 喷火器 spray','HfSprayWeapon.projectile','本机构建的原版玩家喷射为 0。这里的 0 与弹丸寿命为 0 含义不同。'),
    ('烈焰弹 焚身 火焰地板 撞击 落地 impact','HfProjectileSettings.impact_explosion','先查原版撞击爆炸及其依赖，分开验证持续火场与目标点燃。'),
    ('弹药 弹量 HUD 背包 供弹','HfDeposit.capacity','容量不等于实时余量。以原生库存或背包为准，核对单发消耗、装填、换包与空仓。'),
    ('弹药 弹量 HUD 弹匣 装填','HfWeaponMagazine','首发、后续弹种和计数来源都要检查。'),
    ('初速 速度 射程','HfProjectileSettings.velocity','速度乘以最短寿命仅为无阻力近似，受重力、碰撞和阻力影响。'),
    ('耐久伤害','HfDamageInfo.durable_damage','耐久伤害独立于标准伤害。'),
    ('标准伤害','HfDamageInfo.standard_damage','按攻击层分别读取。'),
    ('穿甲 护甲穿透','HfDamageInfo.armor_penetration','区分正面、小角度、大角度与极端角度。')]
def compact(q):return re.sub(r'[^a-z0-9一-鿿]','',q.lower())

def compare(q, kind='', limit=8, offset=0):
    """Filter individual Wiki attacks without combining different damage layers."""
    import operator
    if not 1 <= limit <= 50 or offset < 0:
        raise ValueError('limit 1..50, offset >= 0')
    table = json.loads(DATA.with_name('wiki-attacks.json').read_text('utf-8-sig'))
    layers = {'射流':'spray', '弹丸':'projectile', '爆炸':'explosion',
              '光束':'beam', '电弧':'arc', '伤害':'damage'}
    kind = layers.get(kind, kind.lower())
    if kind and kind not in layers.values():
        raise ValueError('kind 可选 spray, projectile, explosion, beam, arc, damage')
    names = {'推力':'push_force', '击退':'push_force', '击退力':'push_force',
             '踉跄':'stagger', '拆毁':'demolition', '拆毁力':'demolition',
             '标准伤害':'standard', '伤害':'standard', '耐久伤害':'durable'}
    ops = {'>=':operator.ge, '<=':operator.le, '>':operator.gt,
           '<':operator.lt, '=':operator.eq, '==':operator.eq}
    words = {'火焰':'fire','燃烧':'fire','喷火':'fire','焚身':'g8',
             '穿甲解放者':'ar23p','毒气':'gas','眩晕':'stun', **layers}
    filters, terms = [], []
    for token in re.sub(r'\s*([<>]=?|==?)\s*',r'\1',q.lower()).split():
        match = re.fullmatch(r'([^<>=]+)(>=|<=|==|=|<|>)(\d+(?:\.\d+)?)',token)
        if match:
            field, op, value = match.groups()
            field = names.get(field,field)
            if field not in (*names.values(),'dps'):
                raise ValueError('不支持的数值字段 '+field)
            filters.append((field,ops[op],float(value)))
        elif any(c in token for c in '<>=') or not compact(token):
            raise ValueError('筛选示例为 推力>=5 踉跄>=5 拆毁=10')
        else:
            terms.append(words.get(token,compact(token)))
    matches = []
    for values in table['rows']:
        row = dict(zip(table['columns'],values,strict=True))
        if kind and row['kind'] != kind:
            continue
        if not all(op(row[k],v) for k,op,v in filters):
            continue
        labels = [compact(row[k] or '') for k in ('equipment','kind','attack_key','status')]
        def matches_term(term):
            if re.search(r'[0-9]',term):
                code = compact((row['equipment'] or row['attack_key']).split('_')[0])
                return term == code or term == labels[0] or (
                    term == labels[2] and '_' in q)
            return any(term in label for label in labels)
        if not all(matches_term(term) for term in terms):
            continue
        row['armor'] = ['无甲','轻甲','中甲','重甲','反坦克 I','反坦克 II',
                        '反坦克 III','反坦克 IV','反坦克 V','反坦克 VI'][row['armor']]
        matches.append(row)
    end = offset + limit
    return dict(source=table['source'], date=table['date'], indexed=len(table['rows']),
                total=len(matches), matches=matches[offset:end], next=end if end<len(matches) else None,
                scope='Wiki 伤害对照表节选。equipment 为空表示未确认归属。attack_key 是检索简码，不能作为游戏 ID。寿命和实际命中效果需另查。')

def lookup(q,root):
    from hf import query
    data=json.loads(DATA.read_text('utf-8-sig'))
    key=compact(q)
    def hit(s):
        v=compact(s)
        return bool(v and key and (key in v or v in key))
    data['fields']=[]
    for terms,name,meaning in FIELDS:
        if any(hit(t) for t in terms.split()) or hit(name):
            rows=query('symbol',name,limit=3)['matches']
            data['fields'].append(dict(field=name,meaning=meaning,declaration=next((x for x in rows if x['name']==name),None)))
    if any(x['field'].endswith('.demolition') for x in data['fields']):
        data['demolition_source']='https://helldivers.wiki.gg/zh/wiki/拆毁力?variant=zh-cn'
    selected=[]
    for profile in data['profiles']:
        if key and not any(hit(x) for x in [profile['name'],*profile['aliases']]) and not any(
            any(f['field'].split('.')[-1] in profile.get(layer,{}) for layer in ['spray','direct','explosion']) for f in data['fields']):continue
        profile['sdk']=query('symbol',profile['sdk_key'],kind='macro',limit=14)['matches']
        profile['units']=query('asset',profile['sdk_key'],kind='unit',limit=2)['matches']
        selected.append(profile)
    data['profiles']=selected
    if key and not any(c in q for c in '<>='):
        examples = compare(q,limit=4)
        if examples['total']:
            data['comparison'] = examples
    # All named items from the installed SDK remain discoverable even without a Wiki profile.
    if not selected and key:
        data['sdk_candidates']=[]
        for i,s in enumerate((root/'app/sdk/hellforge_content.h').read_text('utf-8-sig').splitlines(),1):
            if s.startswith('#define HF_') and key in compact(s):
                data['sdk_candidates'].append({'line':i,'declaration':s[:300]})
                if len(data['sdk_candidates'])>=20:break
    data['scope']='Wiki 参考，null 表示未列出。SDK 声明、静态资料、运行时结果分开使用。'
    return data

def audit(folder):
    folder=Path(folder).resolve()
    if not (folder/'hellforge-mod.json').is_file():raise ValueError('请选择包含 hellforge-mod.json 的 MOD 目录')
    results=[]; registrations=[];count=0
    def add(level,rule,path,line,text):
        results.append(dict(level=level,rule=rule,file=path,line=line,detail=text))
    for p in sorted(folder.rglob('*')):
        if p.suffix.lower() not in ('.c','.h','.cpp','.hpp','.lua','.inl') or not p.is_file() or not p.resolve().is_relative_to(folder) or p.stat().st_size>8000000:continue
        count+=1
        path=p.relative_to(folder).as_posix()
        s=p.read_text('utf-8-sig',errors='replace')
        if p.suffix=='.lua':s=re.sub(r'--[^\n]*','',s)
        else:s=re.sub(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\])*"',lambda m:'\n'*m[0].count('\n'),s,flags=re.S)
        for m in re.finditer(r'\badd_projectile\s*\(',s):
            registrations.append(dict(file=path,line=1+s.count('\n',0,m.start())))
        for m in re.finditer(r'(?:->|\.)\s*(lifetime(?:_variance)?)\s*=\s*([^;,\n}]+)',s):
            field,expr=m.groups();lit=expr.strip().strip('()').rstrip('fF')
            line=1+s.count('\n',0,m.start())
            try:x=float(lit)
            except ValueError:
                if re.search(r'(?:\?|:)\s*0(?:\.0*)?f?\s*(?::|$)',expr):
                    add('review','zero_branch',path,line,expr)
                continue
            if not math.isfinite(x) or (x<=0 if field=='lifetime' else not 0<=x<1):
                add('error' if 'HfProjectileSettings' in s else 'review',field,path,line,expr)
        for m in re.finditer(r'\b(?:hf_set|HF_FIELD)\s*\([^;\n]*?\bSprayWeapon\s*,\s*projectile\s*[,)]|\bwrite\s*\(\s*spray\s*\+\s*(?:0x[cC]4|196)\b',s):
            add('review','spray_projectile',path,1+s.count('\n',0,m.start()),'确认玩家喷射器仍采用原生喷射伤害，检查是否写入了敌方弹丸字段。')
        for m in re.finditer(r'\b(?:hf_set|HF_FIELD)\s*\([^;\n]*?ProjectileSettings\s*,\s*lifetime\b[^;\n]*?HF_F32\(\s*0(?:\.0*)?f?\s*\)',s):
            add('error','lifetime',path,1+s.count('\n',0,m.start()),'显式设置寿命为零')
    return dict(mod=folder.name,files=count,registration_sites=registrations,issues=results,
                errors=sum(x['level']=='error' for x in results),reviews=sum(x['level']=='review' for x in results),
                scope='静态筛查，不能解析全部宏、间接写入和继承值。零命中不代表已测试。请结合最终行快照。')
