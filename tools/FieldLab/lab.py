import argparse
import json
import os
import sys
import time
from collections import Counter
from datetime import datetime
from pathlib import Path

import checks
from catalog import LAB, MOD, OUT, WORK, bindings, catalog, read
from replay import find_log, replay, RANGE_LOG


def write(path, data):
    pending = path.with_suffix(path.suffix+'.tmp')
    pending.write_text(data,encoding='utf-8')
    os.replace(pending,path)


def save_report(name,source,index,results,session,history,live=False):
    report = dict(time=datetime.now().astimezone().isoformat(timespec='seconds'),
                  source=str(source), session=str(session or ''), offline=results, runtime=history,
                  sdk=index.get('sdk'), build=index.get('build'), live=live)
    build_file=source/'field_support.dll'
    historical=bool(session and session.is_file() and build_file.exists() and session.stat().st_mtime<build_file.stat().st_mtime)
    report['historical_session']=historical
    if historical:
        report['runtime']=[dict(status="WAIT",title="历史日志早于当前 DLL",detail="以下记录属于旧会话，不能作为本次离线检查或新版本运行结果。"),*history]
    write(OUT/(name+'.json'),json.dumps(report,ensure_ascii=False,indent=2))
    report['entries']=index['entries']
    payload = json.dumps(report,ensure_ascii=False,separators=(',',':')).replace('<',r'\u003c')
    page = read(LAB/'report.html').replace('FIELDLAB_DATA',payload)
    write(OUT/(name+'.html'),page)


def offline(source,index,only):
    rows = []
    def test(key, title, function, *args):
        start=time.monotonic()
        try:
            detail=function(*args)
            status='PASS'
        except Exception as error:
            detail=f'{type(error).__name__}  {error}'
            status='FAIL'
        rows.append(dict(id=key,status=status,title=title,detail=detail,seconds=round(time.monotonic()-start,3)))
        print(f'[{status}] {title}  {detail}',flush=True)
        return status=='PASS'
    if only in ('all','combat','audit'):
        test('audit','MOD 源码静态筛查',checks.source_audit,source)
    if only in ('all','sdk'):
        test('sdk','接口清单与版本',checks.check_sdk,source,index)
        test('evidence','日志判定回归',checks.evidence_check)
    if only in ('all','native','combat') or only in checks.CASES:
        ready=test('native','C 运行环境',checks.compile_runtime,source)
        for case,title in checks.CASES.items():
            combat=case in {'flame','life','ammo','gravity','supply'}
            if only=='combat' and case not in ('flame','life','ammo','audio'):continue
            if only not in ('all','native','combat',case):
                continue
            if combat and not (source/'src/gameplay/lab_projectiles.h').exists():
                if only in ('combat',case):
                    test(case,title,checks.require,False,'此源码缺少战斗测试入口，请指定 0.15.3 或更新的源码目录')
                continue
            if ready:
                test(case,title,checks.native_case,case,source)
            else:
                rows.append(dict(id=case,status='SKIP',title=title,detail='C 编译失败，本场景未执行'))
    if only in ('all','hud'):
        for available in (False,True):
            test('hud-'+str(int(available)), 'HUD · '+('有静态查询' if available else '无静态查询'),checks.hud,available,source)
    if only in ('all','range','archive'):
        test('archive','训练场实际补丁',checks.range_check)
    if only in ('all','shader'):
        test('shader','着色器指令与资源包',checks.shader_check)
    if only in ('all','build'):
        test('build','HellForge CLI',checks.build,source)
    return rows


def main():
    parser=argparse.ArgumentParser(description='FieldLab · HellForge 本地开发检查')
    parser.add_argument('action',nargs='?',default='check',choices=['check','search','replay','watch'])
    parser.add_argument('keyword',nargs='?')
    parser.add_argument('--only',default='all',choices=['all','sdk','native','audit','combat','hud','archive','shader','build',*checks.CASES])
    parser.add_argument('--session',help='会话目录名、完整路径或单个日志文件')
    parser.add_argument('--mod',type=Path,help='指定 FieldSupport 开发目录，可单独核对候选版')
    parser.add_argument('--candidate',action='store_true',help='以开发副本为源码，资源仍取本地 MOD')
    parser.add_argument('--strict',action='store_true',help='实机异常、警告或缺证据时也返回非零')
    parser.add_argument('--open',action='store_true',help='用默认浏览器打开本地报告')
    args=parser.parse_args()
    if args.action=='search' and not args.keyword:
        parser.error('请提供接口名称或关键词')
    if args.keyword and args.action!='search':
        parser.error('使用 --session 指定日志')
    if args.session and not find_log(args.session).is_file():
        parser.error('指定的会话日志不存在')
    source=args.mod.resolve() if args.mod else WORK if args.candidate else MOD
    OUT.mkdir(parents=True,exist_ok=True)
    index=catalog(source)
    write(OUT/'sdk.json',json.dumps(index,ensure_ascii=False,indent=2))
    if args.action=='search':
        matches=[entry for entry in index['entries'] if args.keyword.casefold() in
                 ' '.join([entry['name'],entry['signature'],entry['note']]).casefold()]
        matches.sort(key=lambda entry:(not entry['uses'],args.keyword.casefold() not in entry['name'].casefold()))
        for entry in matches[:30]:
            print(f"{entry['name']}   {entry['file']}:{entry['line']}\n  {entry['signature']}  {entry['note']}")
            if entry['uses']:
                print('  调用处  '+' · '.join(entry['uses'][:4]))
        print(f'共 {len(matches)} 条 · 完整索引 {OUT / "sdk.json"}')
        return 0 if matches else 1
    results=offline(source,index,args.only) if args.action=='check' else []
    failed=any(row['status']!='PASS' for row in results)
    watching=args.action=='watch'
    name='live' if watching else 'session' if args.action=='replay' else 'report'
    last=None
    while True:
        log=find_log(args.session)
        paths=[log,log.with_name(RANGE_LOG)] if log else []
        try:
            current=tuple((path,path.stat().st_mtime_ns,path.stat().st_size) for path in paths if path.is_file())
            if current!=last:
                history=replay(log,len(bindings(index).splitlines()))
                save_report(name,source,index,results,log,history,watching)
                print(f'会话 {log.parent.name if log else "未找到"}  {dict(Counter(row["status"] for row in history))}')
                if not watching or last is None:
                    print('报告',OUT/(name+'.html'))
                    if args.open:
                        os.startfile(OUT/(name+'.html'))
                last=current
        except OSError as error:
            if not watching:
                raise
            print('等待日志可读',error,flush=True)
        if not watching:
            if failed:
                return 1
            if args.strict and any(row['status'] in ('FAIL','WARN','WAIT') for row in history):
                return 2
            return 0
        time.sleep(3)


if __name__=='__main__':
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit(0)
