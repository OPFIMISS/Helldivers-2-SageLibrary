"""Map a user description to targeted local checks. Never execute text from the query."""
import argparse
from datetime import datetime
import json
import sys
from catalog import ROOT,MOD,OUT,LAB
import checks

sys.path.insert(0,str(LAB.parent/'Helldivers-2-SageLibrary'))
from playbook import brief

def run(text,execute=False):
    result=brief(ROOT,text,limit=50)
    if not result.get('matches'):
        print('没有匹配的历史场景，未执行测试。')
        return 2
    OUT.mkdir(exist_ok=True)
    lines=['# 本次开发与验证清单','',datetime.now().isoformat(timespec='seconds'),'']
    for c in result['matches']:
        lines+=['## '+c['title'],'',c['goal'],'','过去容易漏掉的环节','',c['avoid'],'',
                '需要实机观察的结果','',c['live'],'','源码位置','']
        for hit in c['sources']:
            if hit.get('missing'): lines.append('- 未定位 '+hit.get('anchor',hit.get('symbol','')))
            else: lines.append(f"- {hit['file']} 第 {hit['line']} 行 · {hit['symbol']}")
        lines+=['','关联检查  '+('、'.join(c['checks']) or '暂无专用夹具，需要另行取证'),'']
    rows=[]
    def check(name,fn,*args):
        try:
            detail=fn(*args)
            rows.append(('PASS',name,detail))
            return True
        except Exception as exc:
            rows.append(('FAIL',name,str(exc)[:500]))
            return False
    if execute:
        native=[k for k in result['checks'] if k in checks.CASES]
        if native:
            if check('编译模拟环境',checks.compile_runtime,MOD):
                for key in native: check(checks.CASES[key],checks.native_case,key,MOD)
            else:
                rows.extend(('SKIP',k,'编译未通过') for k in native)
        if 'archive' in result['checks']: check('训练场补丁与目录',checks.range_check)
        if 'hud' in result['checks']:
            for active in (True,False): check('HUD Lua 静态查询 '+str(active),checks.hud,active,MOD)
        if 'nova' in result['checks']:
            try:
                import nova_review
                evidence=nova_review.review()
                (OUT/'nova-review.md').write_text(nova_review.report(evidence),'utf8')
                if any(c['id']=='tower' for c in result['matches']):
                    rows.append(('SEEN' if evidence['matched'] else 'REVIEW','天穹模型节点',
                                 f"命中 {len(evidence['matched'])} 个候选名，仅检查静态骨架"))
                if any(c['id']=='trait' for c in result['matches']):
                    rows.append(('REVIEW','原版词条','依据原版面板与独立记录核对，详见 nova-review.md'))
            except Exception as exc: rows.append(('FAIL','原生记录与模型对照',str(exc)[:500]))
    lines+=['## 本次离线结果','']
    lines+=['- '+status+' · '+name+'  '+detail for status,name,detail in rows]
    if not rows: lines+=['没有运行适用的测试。' if execute else '仅生成清单。']
    lines+=['','结果只覆盖列出的检查。未执行的情形和游戏内效果保持待核对。']
    result['offline']=rows
    (OUT/'brief.md').write_text('\n'.join(lines)+'\n','utf8')
    (OUT/'brief.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),'utf8')
    print('\n'.join(lines))
    if any(x[0]=='FAIL' for x in rows): return 1
    if execute and (result['no_fixture'] or not rows or any(x[0] in ('SKIP','REVIEW') for x in rows)): return 2
    return 0

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('text',nargs='?')
    parser.add_argument('--run',action='store_true',help='只运行匹配到的定向测试')
    args=parser.parse_args()
    text=args.text or input('请描述需求或遇到的现象 > ').strip()
    if not text: parser.error('请输入一条需求')
    sys.exit(run(text,args.run))
