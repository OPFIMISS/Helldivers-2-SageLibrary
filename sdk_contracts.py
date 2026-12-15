"""Build a local Clang declaration index. Queries only require Python and SQLite."""
import json
import re
import sqlite3
import sys
import tempfile
from contextlib import closing
from pathlib import Path
from sdk_library import environment

BASE = Path(__file__).resolve().parent
CACHE = BASE / '.sagelib'
INDEX = CACHE / 'contracts.sqlite3'
KIT = BASE / 'sagekit/include/sagekit.h'
TERMS = {
    '游戏线程':'on_game_thread', '每帧':'on_game_thread', '资源包加载':'load_package',
    '加载资源包':'load_package', '加载包':'load_package', '资源包':'package',
    '任务开始':'mission_start', '任务结束':'mission_end', '订阅':'subscribe',
    '受伤事件':'hf_on_damage', '伤害事件':'hf_on_damage', '玩家出生':'player_spawn',
    '任务状态':'game_state', '组件记录':'hf_record', '弹丸寿命':'HfProjectileSettings.lifetime',
    '喷射伤害':'HfSprayWeapon.damage', '火焰射流':'HfSprayWeapon', '原版HUD':'magazine',
    '计时器':'sk_after', '延迟执行':'sk_after', '弹量快照':'sk_ammo', '前置库':'sk_',
    '事件分发':'sk_listen', '包驻留':'sk_package', '寿命检查':'sk_lifetime',
    '界面':'ui_', '屏幕':'ui_', '粒子':'particle', '音效':'sound', '实体':'entity',
    '回调':'callback', '弹匣':'magazine', '弹药':'ammo', '生成':'spawn', '事件':'event',
}
# Normalized notes are used only for contracts reviewed against SDK 20.
NOTES = {
    'HfApi.on':'加载事件，成功返回 0。可能在注册时立即回调，注意加载线程。',
    'HfApi.subscribe':'初始化时订阅，成功返回 1。游戏线程按优先级调用，事件指针仅在回调内有效。',
    'HfApi.on_game_thread':'注册成功返回 1。每次游戏更新前执行，dt 单位为秒。',
    'HfApi.load_package':'游戏线程请求。0 表示失败，1 加载中，2 已驻留。客户端各自加载。',
    'HfApi.game_state':'读取当前游戏状态。尚未进入状态时返回 HF_STATE_NONE。',
    'HfSprayWeapon.projectile':'玩家原生喷射器可为 0。此字段不是寿命。',
    'HfProjectileSettings.lifetime':'单位为秒。检查最终继承值和 lifetime_variance，缺失不等于零。',
}
LINKS = {
    'HfApi.on':['HfEvent','HfEventCallback','sk_on_load'],
    'HfApi.subscribe':['HfListener','HfEventInfo','sk_listen'],
    'HfApi.on_game_thread':['HfTickCallback','sk_start','sk_after'],
    'HfApi.load_package':['HF_PACKAGE_LOADING','HF_PACKAGE_RESIDENT','sk_package'],
    'HfProjectileSettings.lifetime':['HfProjectileSettings.lifetime_variance','sk_lifetime'],
    'HfSprayWeapon.damage':['HfSprayWeapon.projectile','HfDamageInfo'],
}
def stamp(root):
    paths = sorted((root/'app/sdk').glob('hellforge_*.h')) + [KIT]
    env = environment(root)
    return {'env':{k:env[k] for k in ('install','framework','engine','sdk','game_build','app_commit','engine_commit')},
            'files':{p.name:[p.stat().st_mtime_ns,p.stat().st_size] for p in paths}}

def build(root):
    CACHE.mkdir(exist_ok=True)
    sys.path.insert(0,str(CACHE/'clang-python'))
    try:
        from clang import cindex as ci
    except ImportError as exc:
        raise ValueError('Build dependency missing. Run python -m pip install --target .sagelib/clang-python libclang==18.1.1') from exc
    sdk = root/'app/sdk'
    snapshot = stamp(root)
    paths = {p.name:p for p in [*sdk.glob('hellforge_*.h'),KIT]}
    sources = {k:p.read_bytes() for k,p in paths.items()}
    code = ''.join('#include "'+f+'"\n' for f in ['hellforge_mod.h','hellforge_lua.h','hellforge_rpcs.h','sagekit.h'])
    flags = ['-I'+str(sdk),'-I'+str(KIT.parent),'-isystem',str(root/'tools/zig/lib/include'),
             '-target','x86_64-windows-gnu','-std=c11','-ffreestanding','-DWCHAR_MIN=0','-fparse-all-comments']
    tu = ci.Index.create().parse('sage.c',args=flags,unsaved_files=[('sage.c',code)],
        options=ci.TranslationUnit.PARSE_SKIP_FUNCTION_BODIES|ci.TranslationUnit.PARSE_DETAILED_PROCESSING_RECORD)
    bad = [str(x) for x in tu.diagnostics if x.severity >= ci.Diagnostic.Error]
    if bad: raise ValueError('Clang: '+'\n'.join(bad[:6]))
    K = ci.CursorKind
    entries = []
    def add(n, file, kind, owner=''):
        name = n.spelling
        if not name or name.startswith('_unknown'): return
        if owner: name=owner+'.'+name
        data = sources[file]
        start, end = n.extent.start.offset,n.extent.end.offset
        sig = data[start:end].decode('utf8','replace')
        if kind in ('struct','enum','union'): sig = kind+' '+name
        if kind=='macro': sig = '#define '+sig
        if owner and n.kind==K.FIELD_DECL and '(*' not in sig:
            sig = n.type.spelling+' '+n.spelling
        note = n.raw_comment or ''
        if kind=='macro' or owner:
            trail=data[end:end+3500].decode('utf8','replace')
            if match:=re.match(r'[ \t;,]*(/\*.*?\*/)',trail,re.S): note=match[1]
        note=re.sub(r'\s+',' ',re.sub(r'/\*+|\*/|^\s*\* ?', ' ',note,flags=re.M)).strip()
        info = {'kind':kind,'name':name,'file':('sagekit/include/' if file==KIT.name else 'app/sdk/')+file,
                'line':n.location.line,'signature':' '.join(sig.split())[:1800]}
        if note: info['comment']=re.sub(r'-{6,}',' ',note)[:2400]
        if n.kind==K.FIELD_DECL:
            offset=n.get_field_offsetof()
            if offset>=0: info['offset_bytes']=offset//8
        if n.kind in (K.STRUCT_DECL,K.UNION_DECL,K.FIELD_DECL):
            size=n.type.get_size()
            if size>=0: info['size_bytes']=size
        if n.kind==K.ENUM_CONSTANT_DECL: info['value']=n.enum_value
        if file==KIT.name: info['library']='SageKit'
        entries.append((kind,name,file,info['line'],json.dumps(info,ensure_ascii=False)))
    for n in tu.cursor.get_children():
        loc=n.location.file
        if not loc: continue
        file=Path(loc.name).name
        if file not in sources: continue
        k=n.kind
        if k in (K.STRUCT_DECL,K.UNION_DECL,K.ENUM_DECL) and n.is_definition():
            add(n,file,{K.STRUCT_DECL:'struct',K.UNION_DECL:'union',K.ENUM_DECL:'enum'}[k])
            for f in n.get_children():
                if f.kind==K.FIELD_DECL:
                    kind='api' if n.spelling=='HfApi' and f.type.kind==ci.TypeKind.POINTER else 'field'
                    add(f,file,kind,n.spelling)
                elif f.kind==K.ENUM_CONSTANT_DECL: add(f,file,'constant')
        elif k==K.MACRO_DEFINITION: add(n,file,'macro')
        elif k==K.FUNCTION_DECL:
            if file==KIT.name and n.spelling.endswith('_'): continue
            kind=next((v for p,v in [('sk_','kit'),('hf_on_','event'),('hf_fn_','resolver'),('hf_global_','global'),
                  ('hf_hook_','hook'),('hf_rpc_','rpc'),('hellforge_lua_','lua')] if n.spelling.startswith(p)),'helper')
            add(n,file,kind)
        elif k==K.TYPEDEF_DECL and n.underlying_typedef_type.spelling not in [p+n.spelling for p in ('struct ','enum ','union ')]:
            add(n,file,'native' if n.spelling.startswith('HfFn_') else
                'callback' if '(*' in n.underlying_typedef_type.spelling else 'typedef')
    seen={e[2] for e in entries}
    if set(paths)-seen: raise ValueError('Missing headers: '+str(set(paths)-seen))
    with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
        path=Path(tmp)/'contracts.db'
        with closing(sqlite3.connect(path)) as db:
            db.executescript('CREATE TABLE decl(kind,name COLLATE NOCASE,file,line,info); CREATE TABLE meta(snapshot);')
            db.executemany('INSERT INTO decl VALUES(?,?,?,?,?)',entries)
            db.execute('CREATE INDEX names ON decl(name)')
            counts=dict(db.execute('SELECT kind,count(*) FROM decl GROUP BY kind'))
            snapshot['counts']=counts
            db.execute('INSERT INTO meta VALUES(?)',(json.dumps(snapshot),))
            db.commit()
        path.replace(INDEX)
    return dict(environment=snapshot['env'],headers=len(seen),counts=counts,total=len(entries))

def _links(db, row):
    name = row['name']
    links = list(LINKS.get(name, ()))
    if row['kind'] in ('native','resolver','hook'):
        stem = re.sub(r'^(HfFn_|hf_fn_|hf_hook_)','',name)
        links += [p+stem for p in ('HfFn_','hf_fn_','hf_hook_')]
    if name.lower().startswith('hf_on_'):
        links += [name.lower(),name.upper(),'HfApi.subscribe']
    if '.' in name: links.append(name.split('.')[0])
    links += re.findall(r'\b(?:Hf|Sk)[A-Z]\w*',row['signature']+' '+row.get('comment','')[:150])
    linked=[]
    for key in dict.fromkeys(links):
        if key==name: continue
        hit=db.execute('SELECT name,kind,file,line FROM decl WHERE name=? AND name=? COLLATE BINARY LIMIT 1',(key,key)).fetchone()
        if hit: linked.append(dict(hit))
        if len(linked)==9: break
    return linked

def _examples(source, root, row):
    if not source: return []
    key=row['name'].split('.')[-1]
    if not re.fullmatch(r'\w+',key): return []
    token='"'+key+'"'
    if row['kind']=='native':
        token+=' OR "hf_fn_'+key[5:]+'" OR "hf_hook_'+key[5:]+'"'
    examples=[]
    for path,number,body in source.execute(
        "SELECT file,line,body FROM lines WHERE lines MATCH ? AND file LIKE 'mods/%' LIMIT 70",(token,)):
        if not path.endswith(('.c','.cpp','.h','.lua','.inl')): continue
        if body.strip().startswith(('//','/*','*','--')): continue
        if row['kind']=='api' and not re.search(r'(?:->|\.)\s*'+re.escape(key)+r'\b',body): continue
        if any(x['file']==path for x in examples): continue
        hit=dict(file=path,line=number,snippet=body.strip()[:330])
        p=(root/path).resolve()
        if not p.is_relative_to(root) or not p.is_file(): continue
        s=p.stat()
        if source.execute('SELECT 1 FROM files WHERE path=? AND mtime=? AND size=?',(path,s.st_mtime_ns,s.st_size)).fetchone() is None:
            hit['stale']='hf.py refresh'
        examples.append(hit)
        if len(examples)==3: break
    return examples

def lookup(root,q,kind='',limit=8,offset=0,file=''):
    from hf import ALIASES,DB
    if not 1<=limit<=50 or offset<0: raise ValueError('limit 1..50, offset >= 0')
    if not INDEX.exists(): raise ValueError('Run python hf.py sdk-build')
    with closing(sqlite3.connect(INDEX.as_uri()+'?mode=ro',uri=True)) as db:
        db.row_factory=sqlite3.Row
        meta=json.loads(db.execute('SELECT snapshot FROM meta').fetchone()[0])
        if any(meta[k]!=v for k,v in stamp(root).items()):
            raise ValueError('SDK or SageKit changed. Run python hf.py sdk-build')
        result=dict(environment=meta['env'],counts=meta['counts'],query=q,
                    scope='本机头文件声明。调用示例由索引按名称匹配，可能同名。运行时可用性需另查。')
        if not q.strip() and not kind and not file: return result
        alias={**ALIASES,**TERMS}
        text=q.strip().replace('->','.')
        for key in sorted(alias,key=len,reverse=True): text=text.replace(key,' '+alias[key]+' ')
        text=text.strip().removesuffix('()')
        words=re.findall(r'[\w.]+',text)
        if q and not words: raise ValueError('请提供符号或中文关键词')
        args=[]
        conditions=[]
        for term in words:
            conditions.append('instr(lower(name),lower(?))>0')
            args.append(term)
        if file:
            conditions.append('instr(lower(file),lower(?))>0')
            args.append(Path(file).name)
        if kind:
            if kind not in meta['counts']: raise ValueError('kind 选项为 '+', '.join(meta['counts']))
            conditions.append('kind=?')
            args.append(kind)
        where=' AND '.join(conditions) or '1'
        total=db.execute('SELECT count(*) FROM decl WHERE '+where,args).fetchone()[0]
        order=""" ORDER BY (name=? COLLATE BINARY) DESC,(name=?) DESC,
            (name='HfApi.'||? COLLATE NOCASE) DESC,(name='HfFn_'||? COLLATE NOCASE) DESC,
            (substr(name,-length(?)-1)='.'||? COLLATE NOCASE) DESC,
            (kind IN ('api','event','kit','field','native')) DESC,length(name),name,file,line"""
        if not words: order=' ORDER BY file,line'
        rows=[json.loads(x[0]) for x in db.execute('SELECT info FROM decl WHERE '+where+order+' LIMIT ? OFFSET ?',
              args+([text]*6 if words else [])+[limit,offset])]
        result.update(total=total,matches=rows,next=offset+limit if offset+limit<total else None)
        source=sqlite3.connect(DB.as_uri()+'?mode=ro',uri=True) if DB.exists() else None
        try:
            if source:
                env=json.loads(source.execute('SELECT v FROM meta WHERE k=?',('environment',)).fetchone()[0])
                if any(env.get(k)!=v for k,v in meta['env'].items()):
                    source.close()
                    source=None
                    result['examples_warning']='环境已变化，请更新源码索引'
            for idx,row in enumerate(rows):
                name=row['name']
                if meta['env']['sdk']==20 and name in NOTES: row['usage']=NOTES[name]
                if 'offset_bytes' in row: row['offset_hex']=hex(row['offset_bytes'])
                if row['kind']=='api': row['guard']='SK_HAS(api, '+name.split('.')[1]+')'
                row['related']=_links(db,row)
                if idx<3 and words: row['examples']=_examples(source,root,row)
                if row['kind'] in ('struct','union'):
                    row['members']=[x[0].split('.',1)[1] for x in db.execute(
                        'SELECT name FROM decl WHERE name LIKE ? ORDER BY line',(name+'.%',))]
        finally:
            if source: source.close()
        if not rows:
            from difflib import get_close_matches
            choices=[x[0] for x in db.execute("SELECT name FROM decl WHERE kind IN ('api','event','kit','native','field','helper')")]
            result['similar_only']=get_close_matches(text,choices,n=5,cutoff=.55)
        return result

def needs(root,folder,kind='',limit=8,offset=0,file=''):
    """Read directly referenced SDK names without executing source or loading a MOD."""
    from collections import Counter,defaultdict
    if not 1<=limit<=50 or offset<0: raise ValueError('limit 1..50, offset >= 0')
    if not folder or Path(folder).name!=folder or folder in ('.','..') or ':' in folder:
        raise ValueError('请指定已安装 MOD 的文件夹名称')
    base=(root/'mods'/folder).resolve()
    if not base.is_relative_to((root/'mods').resolve()): raise ValueError('Invalid MOD path')
    manifest=(base/'hellforge-mod.json').resolve()
    if not manifest.is_relative_to(base) or not manifest.is_file(): raise ValueError('找不到 MOD 清单')
    data=json.loads(manifest.read_text('utf-8-sig'))
    meta=lookup(root,'')
    with closing(sqlite3.connect(INDEX.as_uri()+'?mode=ro',uri=True)) as db:
        defs={name:(k,f,n) for name,k,f,n in db.execute(
            "SELECT name,kind,file,line FROM decl WHERE kind IN ('api','event','native','resolver','hook','global','lua','rpc','helper','kit','field','struct','callback')")}
    refs=defaultdict(list)
    unknown=defaultdict(list)
    count=0
    named=re.compile(r'\b(?:hf_\w+|hellforge_lua_\w+|Hf[A-Z]\w*|sk_\w+)\b')
    member=re.compile(r'(?P<base>HF_API\s*\([^()]*\)|\b\w+)\s*->\s*(?P<member>\w+)\b')
    called=set()
    component=re.compile(r'\b(?:HF_FIELD(?:_AT)?\(\s*|hf_set\([^,\n]+,[^,\n]+,\s*)(\w+)\s*,\s*(\w+)')
    clean=re.compile(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\])*"',re.S)
    for path in sorted(base.rglob('*')):
        if path.suffix.lower() not in ('.c','.h','.cpp','.hpp','.inl') or path.name=='sagekit.h': continue
        if not path.resolve().is_relative_to(base) or not path.is_file() or path.stat().st_size>8000000: continue
        rel=path.relative_to(base).as_posix()
        if file and file.casefold() not in rel.casefold(): continue
        count+=1
        text=clean.sub(lambda m:'\n'*m[0].count('\n'),path.read_text('utf-8-sig',errors='replace'))
        handles=set(re.findall(r'\bHfApi\s*(?:const\s*)?\*\s*(\w+)',text))
        for line,s in enumerate(text.splitlines(),1):
            found={w for w in named.findall(s) if w in defs}
            for m in member.finditer(s):
                key='HfApi.'+m['member']
                is_api=m['base'].startswith('HF_API(') or m['base'] in handles
                call=s[m.end():].lstrip().startswith('(')
                if key in defs and defs[key][0]=='api' and (is_api or call):
                    found.add(key)
                    if call: called.add(key)
                elif is_api and key not in defs and call:
                    unknown[key].append((rel,line))
            for owner,field in component.findall(s):
                key='Hf'+owner+'.'+field
                if key in defs: found.add(key)
                elif 'Hf'+owner in defs: unknown[key].append((rel,line))
            for key in found: refs[key].append((rel,line))
    ordered=sorted(refs,key=lambda x:(defs[x][0],-len(refs[x]),x))
    hits=[key for key in ordered if not kind or defs[key][0]==kind]
    def entry(key,uses):
        return dict(name=key,lines=len(uses),examples=[dict(file=f,line=n) for f,n in uses[:3]])
    declared=(data.get('code') or {}).get('sdk')
    return dict(mod=data.get('id'),mod_version=data.get('version'),declared_sdk=declared,
                installed_sdk=meta['environment']['sdk'],files=count,counts=dict(Counter(defs[x][0] for x in refs)),
                api_calls=len(called),api_reference_only=sorted(k for k in refs if defs[k][0]=='api' and k not in called),
                unresolved=[entry(k,v) for k,v in list(unknown.items())[:30]],unresolved_total=len(unknown),
                total=len(hits),next=offset+limit if offset+limit<len(hits) else None,
                matches=[dict(**entry(k,refs[k]),kind=defs[k][0],header=defs[k][1],line=defs[k][2]) for k in hits[offset:offset+limit]],
                scope='按 C/C++ 源码中的名称、成员调用和字段宏筛查。条件编译与同名成员可能误报，间接调用可能遗漏。未确认项需要回看源码，不能据此认定兼容。')
