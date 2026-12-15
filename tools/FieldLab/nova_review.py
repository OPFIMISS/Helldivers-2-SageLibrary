"""Read only local SDK, donor skeleton, MOD source and relevant session evidence."""
import csv
import json
import re
import os
import sys
from datetime import datetime
from pathlib import Path
from catalog import LAB,MOD,ROOT,OUT,read

sys.path.insert(0,str(LAB.parent/'Helldivers-2-SageLibrary'))
os.environ['SAGELIB_HELLFORGE_ROOT']=str(ROOT)
from hf import query

def skeleton(unit):
    nodes={}
    offset=0
    while True:
        page=query('bone',unit=unit,limit=50,offset=offset)
        for x in page['matches']:
            if x['source']=='game': nodes[x['idx']]=x
        if page['next'] is None: return nodes
        offset=page['next']

def review():
    src=read(MOD/'src/gameplay/nova.h')
    lua=read(MOD/'hud/nova_view.lua')
    version=json.loads(read(MOD/'hellforge-mod.json'))['version']
    donor=re.search(r'\bstatic const HfRef donors\[\]\s*=\s*\{([^}]+)\}',src)
    if not donor: raise ValueError('未识别当前源码的基底表，需重新定位天穹')
    keys=re.findall(r'HF_ENTITY_\w+',donor[1])
    if len(keys)!=4 or keys[-1]!='HF_ENTITY_AMLS4X_ROCKET_SENTRY':
        raise ValueError('天穹基底已变化，旧对照不适用')
    unit=query('asset',keys[-1],kind='unit',limit=5)['matches']
    units={v['id'] for v in unit if v['source']=='game'}
    if len(units)!=1: raise ValueError('原版模型不唯一或缺失')
    uid=units.pop()
    bones=skeleton(uid)
    if not bones: raise ValueError('骨架索引为空，请先运行 hf.py build')
    known={x['name'] for x in bones.values() if x['name']}
    block=re.search(r'local\s+pitchNames\s*=\s*\{([^}]*)\}',lua)
    names=set(re.findall(r"""['"]([^'"]+)['"]""",block[1])) if block else set()
    muzzles=[v for v in bones.values() if re.fullmatch(r'muzzle_\d+',v['name'])]
    parents={x['parent'] for x in muzzles}
    chain=[]
    if len(parents)==1:
        i=parents.pop()
        seen=set()
        while i in bones and i not in seen:
            seen.add(i)
            b=bones[i]
            chain.append(b['name'] or b['hash'])
            i=b['parent']
    hits=sorted(known & names)
    api=query('sdk','trait',kind='api',limit=50)
    slots=query('sdk','HfLoadoutEntry.traits_',kind='field',limit=10)
    logs=sorted((ROOT/'logs/sessions').glob('*/mod-liuli.field-support.log'),key=lambda x:x.stat().st_mtime,reverse=True)
    rows=[]
    dll=MOD/'field_support.dll'
    for log in logs[:16]:
        text=log.read_text('utf-8-sig',errors='replace')
        if 'Nova native traits' not in text and 'SKY pitch node' not in text: continue
        arsenal=log.with_name('arsenal.tsv')
        entry=None
        if arsenal.exists():
            with arsenal.open(encoding='utf-8-sig') as f:
                entry=next((a for a in csv.DictReader(f,delimiter='\t') if a.get('designation')=='AM-6'),None)
        registration=re.search(r'adding stratagem [^\n]*?/nova/annihilation as type (\d+)',text)
        badge=re.search(r'/nova/trait/antimatter -> (\d+)',text)
        rows.append(dict(time=datetime.fromtimestamp(log.stat().st_mtime).isoformat(timespec='seconds'),
            historical=log.stat().st_mtime<dll.stat().st_mtime if dll.exists() else None,
            loadout=entry.get('loadout_id') if entry else None,
            stratagem=registration[1] if registration else None,local_label=badge[1] if badge else None,
            unavailable=text.count('Nova native traits AM-6 unavailable'),
            readable=len(re.findall(r'Nova native traits AM-6: [0-9a-fA-F]{8}',text)),
            missing=text.count('SKY pitch node missing'),found=len(re.findall(r'SKY pitch node (?!missing)\S+ unit=',text))))
    return dict(version=version,unit=uid,bones=len(bones),candidates=sorted(names),matched=hits,
        muzzles=len(muzzles),parent_chain=chain[::-1],slot_count=slots['total'],trait_apis=api['total'],sessions=rows)

def report(r):
    lines=[f"# 先进智能科技战备 {r['version']} 原生词条与炮塔检查",'','## 天穹',
           f"原版基底 {r['unit']}，共 {r['bones']} 个节点。脚本列出 {len(r['candidates'])} 个候选名，命中 {len(r['matched'])} 个。"]
    if r['matched']: lines.append('已命中 '+', '.join(r['matched']))
    if not r['candidates']: lines.append('未解析到脚本的节点列表，需检查源码是否改版。')
    if r['parent_chain']: lines.append(f"\n{r['muzzles']} 个炮口的父节点链为 "+' → '.join(r['parent_chain'])+'。')
    lines+=['','静态骨架不能证明旋转轴、动画覆盖顺序和实际开火表现。节点序号不能直接当 Lua 句柄。','',
        '## 反物质',f"\nSDK 中有 {r['slot_count']} 个 LoadoutEntry 特性槽。HfApi 名称含 trait 的入口数为 {r['trait_apis']}。按名称检索不排除其他实现路径。",
        '','战备编号、MOD 标签引用和原生词条编号分别核对。军械库出现 AM-6 只能证明已列出。','',
        '## 最近 16 份日志中的相关会话','','|日志时间|早于 DLL|军械库 ID|战备号|自定义标签指向|词条记录可读 / 不可读|俯仰节点命中 / 未命中|',
        '|---|---|---|---|---|---|---|']
    for s in r['sessions']:
        old={True:'是',False:'否',None:'未知'}[s['historical']]
        lines.append(f"|{s['time']}|{old}|{s['loadout'] or '—'}|{s['stratagem'] or '—'}|{s['local_label'] or '—'}|{s['readable']} / {s['unavailable']}|{s['found']} / {s['missing']}|")
    lines+=['','0 / 0 表示没有采样。日志时间只能排除旧构建，不能独立证明游戏加载了目标 DLL。']
    return '\n'.join(lines)+'\n'

if __name__=='__main__':
    data=review()
    OUT.mkdir(exist_ok=True)
    (OUT/'nova-review.json').write_text(json.dumps(data,ensure_ascii=False,indent=2),'utf-8')
    (OUT/'nova-review.md').write_text(report(data),'utf-8')
    print(report(data))
