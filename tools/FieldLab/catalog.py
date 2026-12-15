import re
from collections import defaultdict
from pathlib import Path

LAB = Path(__file__).resolve().parent
ROOT = LAB.parents[1]
SDK = ROOT / 'app/sdk'
MOD = ROOT / 'mods/Field-Support-0.12'
WORK = LAB / 'work'
RANGE = ROOT / 'mods/HellForge-Firing-Range-1.2.9-zh-CN'
OUT = LAB / 'out'
BINDINGS = 'gameplay/field_lab_bindings.h'


def read(path):
    return path.read_text(encoding='utf-8-sig')


def strip_comments(source):
    return re.sub(r'/\*.*?\*/|//[^\n]*', lambda match: '\n' * match[0].count('\n'), source, flags=re.S)


def catalog(source):
    uses = defaultdict(list)
    for path in sorted((source / 'src').rglob('*')):
        if path.suffix not in ('.h', '.c') or path.name.startswith('field_lab'):
            continue
        clean_source = strip_comments(read(path))
        handles = set(re.findall(r'\bHfApi\s*(?:const\s*)?\*\s*(\w+)', clean_source))
        for number, line in enumerate(clean_source.splitlines(), 1):
            tokens = re.findall(r'\b(hf_\w+)\s*\(', line)
            for match in re.finditer(r'(HF_API\s*\([^()]*\)|\b\w+)\s*->\s*(\w+)\b', line):
                if match[1] in handles or match[1].startswith('HF_API(') or line[match.end():].lstrip().startswith('('):
                    tokens.append('HfApi.' + match[2])
            tokens += ['Hf' + component + '.' + field for component, field in
                       re.findall(r'\bHF_FIELD(?:_AT)?\(\s*(\w+)\s*,\s*(\w+)', line)]
            tokens += ['Hf' + component + '.' + field for component, field in
                       re.findall(r'\bhf_set\([^,]*,[^,]*,\s*(\w+)\s*,\s*(\w+)', line)]
            for token in set(tokens):
                uses[token].append(f'{path.relative_to(source).as_posix()}:{number}')

    entries = {}
    for path in sorted(SDK.glob('hellforge_*.h')):
        raw = read(path)
        clean = strip_comments(raw)
        lines = raw.splitlines()
        def add(kind, name, match, offset=0):
            number = clean.count('\n', 0, offset + match.start()) + 1
            signature = ' '.join(match[0].strip().split())
            line = lines[number-1]
            entries[name] = dict(kind=kind, name=name, file=path.name, line=number,
                                 signature=signature, uses=uses[name],
                                 note=line.partition('/*')[2].split('*/')[0].strip())

        for struct in re.finditer(r'typedef\s+struct\s+(Hf\w+)\s*\{([^{}]*)\}\s*\1\s*;', clean):
            name, body = struct.groups()
            if name == 'HfApi':
                for field in re.finditer(r'(?m)^[ \t]*[\w *]+\(\*(\w+)\)\s*\([^;]*\);', body):
                    add('API', name + '.' + field[1], field, struct.start(2))
            elif path.name == 'hellforge_components.h' or name.endswith('Event'):
                for field in re.finditer(r'(?m)^[ \t]*[\w *]+?\s+\*?(\w+)(?:\[[^\]]+\])?\s*;', body):
                    if not field[1].startswith('_unknown'):
                        add('组件' if not name.endswith('Event') else '事件字段',
                            name + '.' + field[1], field, struct.start(2))
        for function in re.finditer(r'(?m)^static inline\s+[\w *]+?\b(hf_\w+)\s*\([^;{}]*\)', clean):
            name = function[1]
            kind = next((title for prefix, title in [('hf_fn_', '函数'), ('hf_global_', '全局对象'),
                        ('hf_on_', '回调'), ('hf_hook_', '挂接')] if name.startswith(prefix)), '辅助')
            add(kind, name, function)
        for signature in re.finditer(r'(?m)^typedef [\w *]+\(\*HfFn_(\w+)\)\s*\([^;]*\);', clean):
            name = 'hf_fn_' + signature[1]
            if name in entries:
                entries[name]['signature'] = ' '.join(signature[0].split())
    sdk = int(re.search(r'#define HF_MOD_SDK_VERSION\s+(\d+)', read(SDK / 'hellforge_mod.h'))[1])
    build = re.search(r'game build (\d+)', read(SDK / 'hellforge_components.h'))[1]
    probes = source / 'src' / BINDINGS
    if probes.is_file():
        for member in re.findall(r'^LAB_API\((\w+)\);', read(probes), re.M):
            entry = entries.get('HfApi.' + member)
            if entry and not entry['uses']:
                entry['probe_only'] = True
    return dict(sdk=sdk, build=build, entries=list(entries.values()))


def bindings(index):
    names = set()
    for entry in index['entries']:
        if not entry['uses'] and not entry.get('probe_only'):
            continue
        name = entry['name']
        if entry['kind'] == 'API':
            names.add('LAB_API(' + name.split('.')[1] + ');')
        if entry['kind'] == '函数':
            names.add('LAB_FUNCTION(' + name.removeprefix('hf_fn_') + ');')
    return '\n'.join(sorted(names)) + '\n'
