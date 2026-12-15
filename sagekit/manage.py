"""Create an independent SDK20 project or run the local SageKit checks."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import zipfile

KIT=Path(__file__).resolve().parent
def create(path,mod_id,title):
    if not re.fullmatch(r'[a-z][a-z0-9-]*(?:\.[a-z][a-z0-9-]*)+',mod_id):
        raise ValueError('Use a lowercase dotted MOD id, e.g. studio.sample')
    path.mkdir(parents=True,exist_ok=False)
    shutil.copytree(KIT/'example/src',path/'src')
    shutil.copy2(KIT/'include/sagekit.h',path/'src/sagekit.h')
    manifest=json.loads((KIT/'example/hellforge-mod.json').read_text('utf-8-sig'))
    manifest.update(id=mod_id,name=title or mod_id)
    manifest['code']['dll']=mod_id.replace('.','_').replace('-','_')+'.dll'
    (path/'hellforge-mod.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n','utf-8')
    print(path.resolve(),flush=True)

def check(root):
    sdk=root/'app/sdk'
    cli=root/'app/cli/HellForge.Cli.exe'
    zig=root/'tools/zig/zig.exe'
    work=KIT.parent/'.sagelib'
    work.mkdir(exist_ok=True)
    env=dict(os.environ,ZIG_GLOBAL_CACHE_DIR=str(root/'tools/zig-cache'))
    with tempfile.TemporaryDirectory(dir=work) as tmp:
        test=Path(tmp)/'check.exe'
        subprocess.run([zig,'cc','-std=gnu17','-O0','-g0','-I',sdk,'-I',KIT/'include',
                        KIT/'tests/smoke.c','-o',test],env=env,check=True)
        subprocess.run([test],check=True,timeout=12)
        project=Path(tmp)/'example'
        create(project,'sagekit.lifecycle-example','SageKit Lifecycle Example')
        result=subprocess.run([cli,'build-mod','--mod',project],cwd=root,check=True,stdout=subprocess.PIPE)
        text=result.stdout.decode('utf-8-sig')
        dll=Path(json.loads(text[text.index('{'):])['dll'])
        if not dll.is_file(): raise ValueError('No compiled example DLL')
        print('PASS HellForge.Cli build-mod',dll.name)

def pack(out):
    with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED) as z:
        for name in ['README.md','manage.py','include/sagekit.h','tests/smoke.c','example/hellforge-mod.json','example/src/main.c']:
            z.write(KIT/name,'SageKit/'+name)
    print(out.resolve())

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    sub=p.add_subparsers(dest='action',required=True)
    new=sub.add_parser('new')
    new.add_argument('id')
    new.add_argument('folder',type=Path)
    new.add_argument('--title')
    test=sub.add_parser('check')
    test.add_argument('--install',type=Path,default=os.getenv('SAGELIB_HELLFORGE_ROOT') or KIT.parent.parent.parent)
    sub.add_parser('pack').add_argument('output',type=Path)
    a=p.parse_args()
    try:
        if a.action=='new': create(a.folder,a.id,a.title)
        elif a.action=='check': check(a.install.resolve())
        else: pack(a.output)
    except (ValueError,OSError) as err:
        p.error(str(err))
