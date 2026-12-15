"""Build and query a local, read-only snapshot of HellForge declarations, source and assets."""
import argparse
import json
import os
from pathlib import Path
import re
import sqlite3
import subprocess
import sys
import tempfile
from contextlib import closing
from datetime import datetime, timezone

from sdk_library import environment, installation

BASE = Path(__file__).resolve().parent
CACHE = BASE / ".sagelib"
DB = CACHE / "hellforge.sqlite3"
READER = BASE / "tools/hf_index/reader"
ALIASES = {"击退力":"push_force", "推力":"push_force", "踉跄":"stagger", "拆毁":"demolition", "子弹寿命":"lifetime", "寿命":"lifetime", "焚身":"immolation", "火焰射流":"spray", "激光大炮":"laser_cannon", "激光炮":"laser_cannon", "切割者":"cutter", "枪口":"muzzle",
           "激光":"laser", "光束":"beam", "炮塔":"turret", "骨骼":"bone", "挂点":"attach",
           "左手":"ik_left", "右手":"ik_right", "瞄具":"optic", "材质":"material", "粒子":"particles",
           "伤害":"damage", "击杀":"kill", "护盾":"shield", "射线":"raycast", "射线检测":"raycast",
           "背包":"backpack", "装填":"reload", "战备":"stratagem", "热量":"heat", "动画":"animation",
           "角色":"avatar", "投射物":"projectile", "渲染":"render", "颜色":"color", "特效":"effect"}
SCHEMA = """
CREATE TABLE meta(k PRIMARY KEY,v);
CREATE TABLE asset(id TEXT, type TEXT, type_id TEXT, path TEXT, archives TEXT, main INTEGER, gpu INTEGER, stream INTEGER, source TEXT);
CREATE TABLE bone(unit TEXT, skeleton TEXT, idx INTEGER, parent INTEGER, hash TEXT, name TEXT, local_xyz TEXT, evidence TEXT, source TEXT);
CREATE TABLE edge(src TEXT, type TEXT, dst TEXT, relation TEXT, offset INTEGER, source TEXT);
CREATE TABLE symbol(kind TEXT, name TEXT, file TEXT, line INTEGER, detail TEXT);
CREATE TABLE alias(name TEXT COLLATE NOCASE,id TEXT);
CREATE TABLE files(path TEXT PRIMARY KEY,mtime INTEGER,size INTEGER);
CREATE VIRTUAL TABLE lines USING fts5(body,file UNINDEXED,line UNINDEXED, tokenize="unicode61 tokenchars '_'");
"""
INDEXES = """
CREATE INDEX aid ON asset(id,type);
CREATE INDEX atype ON asset(type);
CREATE INDEX bid ON bone(unit,idx);
CREATE INDEX bname ON bone(name COLLATE NOCASE);
CREATE INDEX src ON edge(src);
CREATE INDEX dst ON edge(dst);
CREATE INDEX sn ON symbol(name COLLATE NOCASE);
CREATE INDEX sk ON symbol(kind);
CREATE INDEX ai ON alias(id);
"""
def root_path(value=None):
    return installation(value or os.getenv("SAGELIB_HELLFORGE_ROOT") or BASE.parents[1])

def files(root):
    for base in [root/"app/sdk", root/"mods"]:
        for parent, dirs, names in os.walk(base):
            dirs[:] = [d for d in dirs if d.lower() not in {".git","bin","obj","node_modules","logs","backup","vendor"}]
            for name in names:
                p=Path(parent)/name
                if not p.resolve().is_relative_to(base.resolve()): continue
                if p.suffix.lower() in {".c",".cpp",".h",".hpp",".lua",".hlsl",".hlsli",".md",".cs",".cxx",".inl"}:
                    if p.stat().st_size <= 8000000: yield p

def symbols(lines,sdk):
    owner=""
    for number,line in enumerate(lines,1):
        s=line.strip()
        if not s or s.startswith(("//","/*","*","--")): continue
        def row(kind,name):
            return kind,name,number,s[:600]
        if m:=re.match(r"typedef\s+(?:struct|enum|union)\s+(\w+)",s):
            owner=m[1]
            yield row("type",owner)
        elif s.startswith("}"): owner=""
        elif m:=re.match(r"#\s*define\s+(\w+)",s):
            yield row("rpc" if m[1].startswith("HF_RPC_") else "macro",m[1])
        elif m:=re.search(r"\(\s*\*\s*(\w+)\s*\)\s*\(",s):
            yield row("native" if m[1].startswith("HfFn_") else "api" if sdk else "callback",m[1])
        elif m:=re.match(r"(?:local\s+)?function\s+([\w.:]+)\s*\(",s):
            yield row("lua",m[1])
        elif m:=re.match(r"(?:(?:static|inline|const|extern|HF_LUA_API|__declspec\(\w+\)|unsigned)\s+)*[\w:]+[\s*]+(\w+)\s*\(",s):
            if s.split()[0] not in {"return","else","if","while","switch","for","case"}:
                yield row("api" if sdk else "function",m[1])
        elif owner and (m:=re.match(r"(?:const\s+)?[\w*]+[\s*]+(\w+)(?:\[.*?\])?\s*;",s)):
            yield row("field",owner+"."+m[1])
        elif owner and (m:=re.match(r"(HF_\w+)\s*[,=]",s)): yield row("enum",m[1])

def sources(c,root,selected=None):
    for file in (files(root) if selected is None else selected):
        rel=file.relative_to(root).as_posix()
        stat=file.stat()
        lines=file.read_text("utf-8-sig",errors="replace").splitlines()
        c.execute("INSERT INTO files VALUES(?,?,?)",(rel,stat.st_mtime_ns,stat.st_size))
        c.executemany("INSERT INTO lines VALUES(?,?,?)",((x[:2000],rel,i) for i,x in enumerate(lines,1) if x.strip()))
        if file.suffix==".md":continue
        for kind,name,line,detail in symbols(lines,rel.startswith("app/sdk/")):
            c.execute("INSERT INTO symbol VALUES(?,?,?,?,?)",(kind,name,rel,line,detail))
            if name.startswith("HF_ENTITY_") and (m:=re.search(r"0x([a-fA-F0-9]{16})",detail)):
                c.execute("INSERT INTO alias VALUES(?,?)",(name[10:],m[1].lower()))

def rows(path):
    with path.open(encoding="utf-8-sig") as f:
        for line in f:yield line.rstrip("\n").split("\t")

def build(root,hashes=None,code_only=False,zips=()):
    CACHE.mkdir(exist_ok=True)
    env=environment(root)
    with tempfile.TemporaryDirectory(dir=CACHE) as temp:
        work=Path(temp)
        if not code_only:
            subprocess.run(["dotnet","build",str(READER),"-c","Release","-v:q","--nologo",f"-p:HFRoot={root}"],check=True,stdout=sys.stderr)
            subprocess.run(["dotnet",str(READER/"bin/Release/net10.0/Reader.dll"),str(root/"game/data"),str(work),str(hashes or work),*zips],check=True)
        db=work/"index.sqlite3"
        with closing(sqlite3.connect(db)) as c:
            c.executescript("PRAGMA journal_mode=OFF; PRAGMA synchronous=OFF;"+SCHEMA)
            if not code_only:
                c.executemany("INSERT INTO asset VALUES(?,?,?,?,?,?,?,?,?)",rows(work/"resources.tsv"))
                c.executemany("INSERT INTO bone VALUES(?,?,?,?,?,?,?,?,?)",rows(work/"joints.tsv"))
                c.executemany("INSERT INTO edge VALUES(?,?,?,?,?,?)",rows(work/"edges.tsv"))
                issues=list(rows(work/"issues.tsv"))
                env["issue_count"]=len(issues)
                env["issues"]=issues[:10]
                env["hashes"]=str(hashes or "")
                env["zip_sources"]=[Path(x).name for x in zips]
            sources(c,root)
            c.executescript(INDEXES)
            env["built"]=datetime.now(timezone.utc).isoformat()
            env["counts"]={t:c.execute("SELECT count(*) FROM "+t).fetchone()[0] for t in ("files","symbol","asset","bone","edge")}
            env["kinds"]=dict(c.execute("SELECT kind,count(*) FROM symbol GROUP BY kind"))
            env["game_assets"]=c.execute("SELECT count(*) FROM asset WHERE source='game'").fetchone()[0]
            env["named_bones"]=c.execute("SELECT count(*) FROM bone WHERE name<>''").fetchone()[0]
            c.execute("INSERT INTO meta VALUES('environment',?)",(json.dumps(env),))
            c.commit()
        db.replace(DB)
    return env

def refresh(root):
    """Refresh only changed source files. Keep assets and explicitly indexed ZIPs."""
    if not DB.exists():raise ValueError("Run hf.py build first")
    with closing(sqlite3.connect(DB)) as c, c:
        env=json.loads(c.execute("SELECT v FROM meta WHERE k='environment'").fetchone()[0])
        current=environment(root)
        if any(current[k]!=env[k] for k in ("install","framework","app_commit","engine_commit","sdk","game_build")):
            raise ValueError("Installation changed. Run a full build.")
        old={f:(m,n) for f,m,n in c.execute("SELECT * FROM files")}
        paths={f.relative_to(root).as_posix():f for f in files(root)}
        changed={k for k,f in paths.items() if old.get(k)!=(f.stat().st_mtime_ns,f.stat().st_size)}
        removed=old.keys()-paths.keys()
        if not changed and not removed:return {"updated":0,"removed":0}
        c.execute("CREATE TEMP TABLE changed(file PRIMARY KEY)")
        c.executemany("INSERT INTO changed VALUES(?)",((k,) for k in changed|removed))
        c.execute("DELETE FROM lines WHERE file IN (SELECT file FROM changed)")
        c.execute("DELETE FROM symbol WHERE file IN (SELECT file FROM changed)")
        c.execute("DELETE FROM files WHERE path IN (SELECT file FROM changed)")
        sources(c,root,[paths[k] for k in changed])
        c.execute("DELETE FROM alias")
        for name,detail in c.execute("SELECT name,detail FROM symbol WHERE name GLOB 'HF_ENTITY_*'"):
            if m:=re.search(r"0x([a-fA-F0-9]{16})",detail):
                c.execute("INSERT INTO alias VALUES(?,?)",(name[10:],m[1].lower()))
        env["source_update"]=datetime.now(timezone.utc).isoformat()
        env["counts"]["files"]=len(paths)
        env["counts"]["symbol"]=c.execute("SELECT count(*) FROM symbol").fetchone()[0]
        env["kinds"]=dict(c.execute("SELECT kind,count(*) FROM symbol GROUP BY kind"))
        c.execute("UPDATE meta SET v=? WHERE k='environment'",(json.dumps(env),))
        return {"updated":len(changed),"removed":len(removed),"source_update":env["source_update"]}

def terms(q):
    s=q.casefold()
    for k in sorted(ALIASES,key=len,reverse=True):s=s.replace(k," "+ALIASES[k]+" ")
    return re.findall(r"[a-z0-9_]+|[\u4e00-\u9fff]+",re.sub(r"(?<=[a-z])-(?=\d)","",s))

def identifier(q):
    return q.lower().strip().removeprefix("0x")

def resolve(c,q):
    raw=identifier(q)
    if re.fullmatch("[0-9a-f]{16}",raw):return [raw]
    if raw.isdecimal() and 0<int(raw)<2**64:return [f"{int(raw):016x}"]
    key="_".join(terms(raw.removeprefix("hf_entity_")))
    if not key:return []
    exact=[x[0] for x in c.execute("SELECT DISTINCT id FROM alias WHERE name=? OR instr(lower(name),?)=1",(key,key+"_"))]
    if exact:return exact
    return [x[0] for x in c.execute("SELECT DISTINCT id FROM alias WHERE instr(lower(name),?) UNION SELECT id FROM asset WHERE type='unit' AND instr(lower(path),?) LIMIT 101",(key,key))]

def excerpt(c,root,file,line,radius=5):
    stat=c.execute("SELECT mtime,size FROM files WHERE path=?",(file,)).fetchone()
    p=(root/file).resolve()
    if not stat or not p.is_relative_to(root) or not p.is_file():raise ValueError("Choose an indexed source path")
    st=p.stat()
    if (st.st_mtime_ns,st.st_size)!=tuple(stat):raise ValueError("Source changed. Refresh the index before reading.")
    data=p.read_text("utf-8-sig",errors="replace").splitlines()
    if not 1<=line<=len(data):raise ValueError("Line outside file")
    return [{"line":i+1,"text":data[i][:1000]} for i in range(max(0,line-radius-1),min(len(data),line+radius))]

def query(action,q="",kind="",unit="",limit=8,offset=0,file="",line=1):
    if action=="brief":
        from playbook import brief
        return brief(root_path(),q,limit,offset)
    if action=="needs":
        from sdk_contracts import needs
        return needs(root_path(),q,kind,limit,offset,file)
    if action=="sdk":
        from sdk_contracts import lookup
        return lookup(root_path(),q,kind,limit,offset,file)
    if action=="compare":
        from combat_library import compare
        return compare(q,kind,limit,offset)
    if action=="report":
        if q not in ("","report","session","live"):raise ValueError("Choose report, session or live")
        root=root_path()
        path=(root/"development/FieldLab/out"/((q or "report")+".json")).resolve()
        if not path.is_relative_to(root) or not path.is_file():raise ValueError("No FieldLab report")
        report=json.loads(path.read_text("utf-8-sig"))
        return {k:report.get(k) for k in ("time","source","sdk","build","offline","session","runtime","historical_session")}
    if action in ("combat","audit"):
        from combat_library import lookup,audit
        root=root_path()
        if action=="combat":return lookup(q,root)
        path=(root/"mods"/q).resolve()
        if not q or not path.is_relative_to((root/"mods").resolve()):raise ValueError("Use a MOD folder name")
        return audit(path)
    if not 1<=limit<=50 or offset<0:raise ValueError("limit 1..50, offset >= 0")
    if not DB.exists():raise ValueError("Run hf.py build first")
    with closing(sqlite3.connect(DB.as_uri()+"?mode=ro",uri=True)) as c:
        c.row_factory=sqlite3.Row
        env=json.loads(c.execute("SELECT v FROM meta WHERE k='environment'").fetchone()[0])
        root=root_path()
        current=environment(root)
        stale=any(current[k]!=env[k] for k in ("install","framework","app_commit","engine_commit","sdk","game_build"))
        if action=="status":return {**env,"stale":stale}
        if stale:raise ValueError("Installation changed. Rebuild the HellForge index.")
        if action=="read":return {"file":file,"context":excerpt(c,root,file,line,limit)}
        args=[]
        where=[]
        order=""
        raw=identifier(q)
        words=terms(q)
        if action in ("find","symbol"):
            table="symbol"
            for w in words:
                if re.fullmatch(r"(?:0x)?[a-f0-9]{8,16}",w):
                    where.append("(instr(lower(name),?) OR instr(lower(detail),?))");args.extend([w,w])
                else:
                    where.append("instr(lower(name),?)");args.append(w)
            if kind:where.append("kind=?");args.append(kind)
            order="(lower(name)=?) DESC,(lower(name) LIKE ?) DESC,(file LIKE 'app/sdk/%') DESC,length(name),name,file,line"
            tail=[raw,"%."+raw]
        elif action=="refs":
            table="lines"
            # FTS operators never come from the query.
            tokens=re.findall(r"\w+",q)
            if not tokens:raise ValueError("Missing symbol")
            where.append("lines MATCH ?");args.append(" AND ".join('"'+x+'"' for x in tokens))
            order="(file LIKE 'mods/%') DESC,(instr(body,? || '(')>0) DESC,rank,file,line"
            tail=[q]
        elif action=="asset":
            table="asset"
            if kind:where.append("type=?");args.append(kind)
            if raw.isdecimal() and 16<len(raw)<=20 and int(raw)<2**64:words=[f"{int(raw):016x}"]
            if raw.startswith("hf_entity_"):words=[raw[10:]]
            if len(words)==1 and re.fullmatch(r"(?:0x)?[0-9a-f]{16}",words[0]):
                where.append("(id=? OR instr(archives,?) OR type_id=?)")
                args.extend([words[0].removeprefix("0x")]*3)
                words=[]
            for w in words:
                w=w.removeprefix("0x")
                where.append("(instr(lower(path),?) OR instr(id,?) OR instr(archives,?) OR instr(type_id,?) OR instr(lower(source),?) OR id IN (SELECT id FROM alias WHERE instr(lower(name),?)))")
                args.extend([w]*6)
            order="(id=?) DESC,(type='unit') DESC,(source='game') DESC,length(path),id,type,source"
            tail=[raw]
        elif action=="bone":
            table="bone"
            if unit:
                ids=resolve(c,unit)
                if len(ids)>100:raise ValueError("Too many units. Use a more specific unit or ID.")
                where.append("unit IN ("+",".join("?" for _ in ids)+")");args.extend(ids)
            for w in words:
                where.append("(instr(lower(name),?) OR hash=?)");args.extend([w,w.removeprefix("0x")])
            order="(lower(name)=?) DESC,(source='game') DESC,unit,source,idx";tail=[raw]
        elif action in ("links","used-by"):
            ids=resolve(c,q)
            if len(ids)!=1:return {"candidates":ids,"hint":"Use a single resource ID from asset search"}
            table="edge"
            where.append(("src" if action=="links" else "dst")+"=?");args.append(ids[0])
            if kind:where.append("type=?");args.append(kind)
            order="src,type,offset,source";tail=[]
        else:raise ValueError("Unknown action")
        if file:
            where.append("instr(file,?)" if table in ("lines","symbol") else "instr(source,?)");args.append(file)
        sql="SELECT * FROM "+table+(" WHERE "+" AND ".join(where) if where else "")+" ORDER BY "+order+" LIMIT ? OFFSET ?"
        hits=[dict(x) for x in c.execute(sql,args+tail+[limit+1,offset])]
        result={"query":q,"action":action,"sdk":env["sdk"],"game_build":env["game_build"],"snapshot":env["built"],
                "next":offset+limit if len(hits)>limit else None,"matches":hits[:limit]}
        if table in ("symbol","lines"):
            result["snapshot"]=env.get("source_update",env["built"])
            for row in result["matches"]:
                path=root/row["file"]
                stored=c.execute("SELECT mtime,size FROM files WHERE path=?",(row["file"],)).fetchone()
                if not path.is_file() or tuple(stored)!=(path.stat().st_mtime_ns,path.stat().st_size):
                    row["stale"]="Run hf.py refresh"
        if action=="bone":
            for row in result["matches"]:
                row["parent_name"]=next((x[0] for x in c.execute("SELECT name FROM bone WHERE unit=? AND idx=? AND source=?",(row["unit"],row["parent"],row["source"]))),None)
                row["unit_path"]=next((x[0] for x in c.execute("SELECT path FROM asset WHERE id=? AND type='unit' AND source='game'",(row["unit"],))),None)
        if action in ("links","used-by"):
            for row in result["matches"]:
                other=row["dst" if action=="links" else "src"]
                row["target_types"]=[v[0] for v in c.execute("SELECT DISTINCT type FROM asset WHERE id=?",(other,))]
        if action=="find":
            result["references"]=query("refs",q,limit=min(4,limit))["matches"] if re.search(r"\w",q) else []
            target=unit
            bone_query=q
            parts=q.split(maxsplit=1)
            if not unit and len(parts)==2 and len(resolve(c,parts[0]))==1:
                target,bone_query=parts
            if not result["references"] and result["matches"]:
                result["references"]=query("refs",result["matches"][0]["name"].split(".")[-1],limit=min(4,limit))["matches"]
            result["assets"]=query("asset",target or q,limit=min(3,limit))["matches"] if words else []
            result["bones"]=query("bone",bone_query,unit=target,limit=min(3,limit))["matches"] if words else []
        return result

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices="build refresh brief sdk sdk-build needs combat compare audit report status find symbol refs read asset bone links used-by".split())
    p.add_argument("q",nargs="?",default="")
    for flag in ("kind","unit","file","install","hashes"):p.add_argument("--"+flag,default="")
    p.add_argument("--code-only",action="store_true")
    p.add_argument("--zip",action="append",default=[])
    for flag,n in (("line",1),("limit",8),("offset",0)):p.add_argument("--"+flag,type=int,default=n)
    a=vars(p.parse_args())
    install=a.pop("install")
    if install:os.environ["SAGELIB_HELLFORGE_ROOT"]=install
    hashes=a.pop("hashes") or os.getenv("SAGELIB_HASHES")
    code_only=a.pop("code_only")
    zips=a.pop("zip")
    if a["action"]=="sdk-build":
        from sdk_contracts import build as build_contracts
        result=build_contracts(root_path())
    elif a["action"]=="build":
        if not hashes and DB.exists():
            with closing(sqlite3.connect(DB.as_uri()+"?mode=ro",uri=True)) as old:
                saved=json.loads(old.execute("SELECT v FROM meta WHERE k='environment'").fetchone()[0])
                previous=saved.get("hashes")
                if previous and Path(previous).is_dir():hashes=previous
        if hashes and not Path(hashes).is_dir():p.error("Missing hash dictionary directory")
        result=build(root_path(),hashes,code_only,zips)
    elif a["action"]=="refresh":result=refresh(root_path())
    else:result=query(**a)
    print(json.dumps(result,ensure_ascii=False,indent=2))
    if a["action"]=="audit" and result["errors"]:sys.exit(2)

if __name__=="__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    try:main()
    except (ValueError,OSError,sqlite3.Error,subprocess.CalledProcessError) as e:
        print(json.dumps({"error":str(e)},ensure_ascii=False))
        sys.exit(1)
