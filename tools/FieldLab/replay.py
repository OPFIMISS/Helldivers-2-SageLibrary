import re
from collections import Counter
from pathlib import Path

from catalog import ROOT

LOG = 'mod-liuli.field-support.log'
RANGE_LOG = 'mod-codex.firing-range.log'
SESSION_ROOT = ROOT/'logs/sessions'


def find_log(session):
    if not session:
        return max(SESSION_ROOT.glob('*/'+LOG),key=lambda path:path.stat().st_mtime_ns,default=None)
    path = Path(session)
    if path.is_file():
        return path
    if path.is_dir():
        return path/LOG
    return SESSION_ROOT/session/LOG


def summarize(lines, expected=0):
    result, facts, errors, issues = [], {}, [], {}
    channels, kills, submissions, phases = Counter(), Counter(), set(), Counter()
    shots, catalogue, missing = {}, {}, set()
    accepted, rejected, timeouts = Counter(), Counter(), 0
    invalid_life=[];hud=[];spray=[]
    total = 0
    def row(status, title, detail):
        result.append(dict(status=status,title=title,detail=detail))

    for number, line in enumerate(lines,1):
        if 'FieldLab ' in line:
            fields = dict(re.findall(r'(\w+)=([^\s]+)',line.partition('FieldLab ')[2]))
            if 'unavailable' in fields:
                missing.add(fields['unavailable'])
            if 'damage' in fields:
                channels[fields['damage']]+=1
            if 'kill' in fields:
                kills[fields['kill']]+=1
            if 'audio_submit' in fields:
                submissions.add(fields['audio_submit'])
            if 'invalid_life' in fields:invalid_life.append(f"#{number} {line.strip()[:175]}")
            if 'hud_kind' in fields:hud.append((number,fields))
            if 'spray_damage' in fields:spray.append(line.strip()[:180])
            facts.update(fields)
        if 'Nova ' in line:
            fields = dict(re.findall(r'(\w+)=([^\s]+)',line))
            serial = fields.get('serial')
            if 'Nova queue ' in line and serial:
                if fields.get('full')=='1':
                    issues['队列满']=number
                elif fields.get('visual')!='1':
                    shots[serial] = dict(kind=fields.get('kind'),line=number)
            elif 'Nova fire ' in line:
                if fields.get('result')=='accepted':
                    accepted[fields.get('kind','?')]+=1
                else:
                    rejected[fields.get('result','?')]+=1
            elif 'Nova probe serial=' in line and serial in shots:
                shots[serial]['native']=fields.get('native_damage','0')!='0'
            elif 'Nova trace ' in line and serial in shots:
                shots[serial]['trace']=True
                shots[serial]['well']=fields.get('well')=='1'
            elif 'Nova timeout ' in line:
                timeouts+=1
            elif 'Nova collapse ' in line:
                phases[fields.get('phase')]+=1
            elif 'Nova catalogue index=' in line and fields.get('total','').isdigit():
                total = int(fields['total'])
                catalogue[fields.get('index')] = fields.get('weapon')
                if '激电' in line and not fields.get('pack','').strip('0'):
                    issues['激电缺少背包映射']=number
            for message,label in [('SKY pitch node missing','天穹俯仰节点缺失'),
                                  ('native traits AM-6 unavailable','反物质原生词条不可用'),
                                  ('Nova no static query','Lua 未导出静态射线接口'),
                                  ('Nova probe unavailable','无法提交探针'),
                                  ('Nova missing unit','特效资源未加载'),
                                  ('Nova catalogue skipped','训练场目录跳过条目'),
                                  ('Nova catalogue bridge missing','训练场桥接缺失')]:
                if message in line:
                    issues.setdefault(label,number)
        if 'Field audio:' in line or 'Presentation script ' in line or 'registration incomplete:' in line:
            errors.append(f'#{number}  {line.strip()[:190]}')
    if facts.get('schema')=='1':
        failures=[name for name in ('loaded_hook','damage_hook','kill_hook') if facts.get(name)!='1']
        row('FAIL' if failures else 'SEEN','诊断已加载',
            f"SDK {facts.get('sdk')} · 构建 {facts.get('build')} · 事件订阅失败 {', '.join(failures) or '无'}")
        checked = facts.get('checked')
        if checked:
            bad = missing or facts.get('missing')!='0' or (expected and str(expected)!=checked)
            row('WARN' if bad else 'SEEN','SDK 可用性',
                f"会话检查 {checked} 项 · 当前清单 {expected} 项 · 缺失 {facts.get('missing','?')} 项  " + ' '.join(sorted(missing)))
        else:
            row('WAIT','SDK 可用性','尚无 game_loaded 检查记录')
    else:
        row('WAIT','诊断版本','该会话没有 FieldLab v1 记录，不能证明当前代码的运行效果')
    if invalid_life or 'projectile_audit' in facts:
        bad=invalid_life or facts.get('invalid')!='0'
        row('FAIL' if bad else 'SEEN','弹丸最终寿命',
            '登记行 '+facts.get('projectile_audit','?')+' · 异常 '+facts.get('invalid','?')+'\n'+'\n'.join(invalid_life[:12]))
    if spray:row('SEEN','射流伤害行配置，未证明实际位移',spray[-1])
    if hud:
        mismatch=[];samples=[]
        for n,f in hud:
            info=f"#{n} 类别 {f.get('hud_kind')} 上限查询 {f.get('maximum')} 库存 {f.get('stock')} 返回 {f.get('shown')}"
            samples.append(info)
            if f.get('hud_kind') in ('2','4') and f.get('maximum')=='0' and f.get('stock')!=f.get('shown'):
                mismatch.append(info)
        row('WARN' if mismatch else 'SEEN','原版 HUD 查询采样，未检查屏幕像素','\n'.join((mismatch or samples)[:8]))
    if errors:
        row('FAIL','加载异常', '\n'.join(errors[:8]))
    if 'audio_error' in facts:
        row('FAIL','音频设备',facts['audio_error'])
    if 'audio' in facts:
        row('SEEN' if facts['audio']==facts.get('expected') else 'FAIL','音频资源',
            f"加载 {facts['audio']}/{facts.get('expected','?')} · 已提交音效编号 " + (', '.join(sorted(submissions,key=int)) or '无'))
    elif not any('Field audio:' in line for line in errors):
        row('WAIT','音频资源','缺少加载计数')
    if catalogue:
        valid = len(set(catalogue.values()))==len(catalogue)==total
        row('SEEN' if valid else 'WARN','训练场目录',f'{len(catalogue)}/{total} 条，目录枚举不能证明模型显示正确')
    for name,number in issues.items():
        row('WARN',name,f'日志第 {number} 行')
    if timeouts:
        row('WARN','探针超时',f'{timeouts} 次')
    for kind,title in [('0','湮灭普通'),('1','湮灭危险'),('2','审判')]:
        group=[shot for shot in shots.values() if shot['kind']==kind]
        traced=sum(shot.get('trace',False) for shot in group)
        detail=f'本地接受 {accepted[kind]} · 非纯显示队列 {len(group)} · 有轨迹记录 {traced}'
        if kind=='0':
            detail+=f" · 原生伤害资源已指定 {sum(shot.get('native',False) for shot in group)}"
        if kind=='1':
            wells=sum(shot.get('well',False) for shot in group)
            detail+=f" · 生成奇点 {wells} · 两阶段请求 {phases['0']} / {phases['1']}"
        status='SEEN' if traced else 'WAIT'
        if len(group)>traced or (kind=='1' and phases['0']!=phases['1']):
            status='WARN'
        row(status,title,detail)
    if rejected:
        row('INFO','被拦截的输入',str(dict(rejected)))
    row('SEEN' if channels else 'WAIT','护甲结算前的伤害事件',
        (' · '.join(f'{key} × {count}' for key,count in channels.items()) or '没有采样')+'。每通道每 250 ms 最多一条，不能推算实际扣血。')
    row('SEEN' if kills else 'WAIT','归属匹配的击杀事件',
        ' · '.join(f'{key} × {count}' for key,count in kills.items()) or '无击杀证据')
    return result


def replay(path, expected):
    if not path or not path.exists():
        return [dict(status='WAIT',title='会话日志',detail='没有找到模组日志')]
    with path.open(encoding='utf-8-sig', errors='replace') as stream:
        rows=summarize(stream, expected)
    other = path.with_name(RANGE_LOG)
    if path.name==LOG and other.exists():
        with other.open(encoding='utf-8-sig',errors='replace') as stream:
            for number,line in enumerate(stream,1):
                if 'Nova catalogue ' in line and ('missing' in line or 'skipped ' in line or 'choices=' in line):
                    status='SEEN' if 'skipped=0' in line else 'WARN'
                    rows.append(dict(status=status,title='训练场侧日志',detail=f'#{number}  {line.strip()[:170]}'))
                    if sum(row['title']=='训练场侧日志' for row in rows)>=4:
                        break
    return rows
