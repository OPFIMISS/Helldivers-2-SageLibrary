"""Read-only GMA inspection and offline Source weapon conversion helpers."""
import argparse
import io
import json
import re
from pathlib import Path
import struct

import numpy as np
from PIL import Image, ImageDraw, ImageFont


def u32(data, at):
    return struct.unpack_from('<I', data, at)[0]


def string(data, at):
    return data[at:data.index(b'\0', at)].decode('utf-8', 'replace')


class Gma:
    def __init__(self, path):
        self.file = Path(path).open('rb')
        f = self.file
        if f.read(4) != b'GMAD' or f.read(1) != b'\x03':
            raise ValueError('Expected GMA version 3')
        f.read(16)
        z = lambda: b''.join(iter(lambda: f.read(1), b'\0')).decode('utf-8')
        while z():
            pass
        self.title, self.description, self.author = z(), z(), z()
        f.read(4)
        entries = []
        while struct.unpack('<I', f.read(4))[0]:
            name = z()
            size, crc = struct.unpack('<QI', f.read(12))
            entries.append((name.lower(), size))
        offset = f.tell()
        self.entries = {}
        for name, size in entries:
            self.entries[name] = offset, size
            offset += size

    def read(self, name):
        offset, size = self.entries[name.lower()]
        self.file.seek(offset)
        return self.file.read(size)


def inspect(gma):
    print(gma.title)
    for path in gma.entries:
        if not path.endswith('.mdl') or '/w_' not in path:
            continue
        mdl = gma.read(path)
        bones = []
        for i in range(u32(mdl, 156)):
            at = u32(mdl, 160) + i * 216
            bones.append((string(mdl, at + u32(mdl, at)), struct.unpack_from('<3f', mdl, at + 32)))
        mats = []
        for i in range(u32(mdl, 204)):
            at = u32(mdl, 208) + i * 64
            mats.append(string(mdl, at + u32(mdl, at)))
        attachments = []
        for i in range(u32(mdl, 240)):
            at = u32(mdl, 244) + i * 92
            attachments.append((string(mdl, at + u32(mdl, at)), u32(mdl, at + 8), struct.unpack_from('<12f', mdl, at + 12)))
        vvd = gma.read(path[:-4] + '.vvd')
        vertices = np.frombuffer(vvd, dtype=np.dtype([('weights', '<f4', 3), ('bones', 'u1', 3), ('count', 'u1'),
            ('pos', '<f4', 3), ('normal', '<f4', 3), ('uv', '<f4', 2)]), count=u32(vvd, 16), offset=u32(vvd, 56))
        print(json.dumps(dict(path=path, version=u32(mdl, 4), verts=len(vertices),
            bounds=[vertices['pos'].min(axis=0).tolist(), vertices['pos'].max(axis=0).tolist()],
            bones=bones, materials=mats, attachments=attachments), ensure_ascii=False))
    print('VMTS', '\n'.join(n for n in gma.entries if n.endswith('.vmt')))


def vtf_image(data):
    if data[:4] != b'VTF\0':
        raise ValueError('Invalid VTF')
    minor, header = u32(data, 8), u32(data, 12)
    width, height = struct.unpack_from('<2H', data, 16)
    frames = struct.unpack_from('<H', data, 24)[0]
    fmt, mip_count = u32(data, 52), data[56]
    def size(w, h, f):
        if f in (13, 20):
            return max(1, (w + 3) // 4) * max(1, (h + 3) // 4) * 8
        if f in (14, 15, 37):
            return max(1, (w + 3) // 4) * max(1, (h + 3) // 4) * 16
        return w * h * {0: 4, 2: 3, 3: 3, 12: 4, 16: 4}[f]
    offset = header
    if minor >= 3:
        for i in range(u32(data, 68)):
            at = 80 + i * 8
            if data[at:at + 3] == b'\x30\0\0':
                offset = u32(data, at + 4)
                break
    elif data[61] and data[62]:
        offset += size(data[61], data[62], u32(data, 57))
    offset += sum(size(max(1, width >> mip), max(1, height >> mip), fmt) * frames
                  for mip in range(mip_count - 1, 0, -1))
    pixels = data[offset:offset + size(width, height, fmt)]
    if fmt in (13, 20, 14, 15):
        return Image.frombytes('RGBA', (width, height), pixels, 'bcn', ({13: 1, 20: 1, 14: 2, 15: 3}[fmt],))
    if fmt == 37:
        return Image.frombytes('RGB', (width, height), pixels, 'bcn', (5, 'BC5')).convert('RGBA')
    return Image.frombytes('RGBA' if fmt in (0, 12, 16) else 'RGB', (width, height), pixels,
                           'raw', {0: 'RGBA', 2: 'RGB', 3: 'BGR', 12: 'BGRA', 16: 'BGRX'}[fmt]).convert('RGBA')


def convert(gma, weapon, out):
    stem = f'models/weapons/iw_{weapon}/w_{weapon}_iw'
    mdl, vvd, vtx = (gma.read(stem + ext) for ext in ('.mdl', '.vvd', '.dx90.vtx'))
    assert u32(mdl, 8) == u32(vvd, 8) == u32(vtx, 16), 'Mismatched model components'
    dtype = np.dtype([('weights', '<f4', 3), ('bones', 'u1', 3), ('count', 'u1'),
                      ('pos', '<f4', 3), ('normal', '<f4', 3), ('uv', '<f4', 2)])
    vertices = np.frombuffer(vvd, dtype=dtype, count=u32(vvd, 16), offset=u32(vvd, 56))
    fixups = [struct.unpack_from('<3I', vvd, u32(vvd, 52) + i * 12) for i in range(u32(vvd, 48))]
    if fixups:
        vertices = np.concatenate([vertices[start:start + count] for lod, start, count in fixups])
    materials = []
    for i in range(u32(mdl, 204)):
        at = u32(mdl, 208) + i * 64
        materials.append(string(mdl, at + u32(mdl, at)))
    paths = [string(mdl, u32(mdl, u32(mdl, 216) + i * 4)).replace('\\', '/').lower()
             for i in range(u32(mdl, 212))]
    skin = struct.unpack_from('<' + 'H' * u32(mdl, 220), mdl, u32(mdl, 228))
    out.mkdir(parents=True, exist_ok=True)
    Image.new('RGBA', (4, 4), (128, 128, 255, 255)).save(out / 'flat-normal.png')
    Image.new('RGBA', (4, 4), (100, 155, 255, 255)).save(out / 'surface-mra.png')
    parts = []
    for bi in range(u32(mdl, 232)):
        bp = u32(mdl, 236) + bi * 16
        body_name = string(mdl, bp + u32(mdl, bp))
        vp = u32(vtx, 32) + bi * 8
        # Bodygroup model zero is the addon's default; do not combine alternate guns/magazines.
        model = bp + u32(mdl, bp + 12)
        vm = vp + u32(vtx, vp + 4)
        lod = vm + u32(vtx, vm + 4)
        vmesh = lod + u32(vtx, lod + 4)
        if not u32(mdl, model + 80):
            continue
        assert u32(vtx, lod) == u32(mdl, model + 72)
        for mi in range(u32(mdl, model + 72)):
            mesh = model + u32(mdl, model + 76) + mi * 116
            mat = materials[skin[u32(mdl, mesh)]]
            if any(s in mat.lower() for s in ('stencil', 'outline', 'sightglass', 'glass_ads', '_holo', 'scopescreen', 'mag_alpha')):
                continue
            vmsh = vmesh + mi * 9
            sgstart = vmsh + u32(vtx, vmsh + 4)
            indices = []
            for gi in range(u32(vtx, vmsh)):
                sg = sgstart + gi * 25
                vc, vo, ic, io, sc, so = struct.unpack_from('<6I', vtx, sg)
                sgverts = np.frombuffer(vtx, dtype=np.dtype([('pad', 'u1', 4), ('id', '<u2'), ('b', 'u1', 3)]), count=vc, offset=sg + vo)
                sgindices = np.frombuffer(vtx, dtype='<u2', count=ic, offset=sg + io)
                for si in range(sc):
                    strip = sg + so + si * 27
                    count, start = struct.unpack_from('<2I', vtx, strip)
                    mapped = sgverts['id'][sgindices[start:start + count]].astype(np.int64)
                    if vtx[strip + 18] & 1:
                        assert count % 3 == 0
                        indices.extend(mapped.tolist())
                    else:
                        for ti in range(count - 2):
                            tri = mapped[ti:ti + 3].tolist()
                            if ti % 2:
                                tri[0], tri[1] = tri[1], tri[0]
                            if len(set(tri)) == 3:
                                indices.extend(tri)
            if not indices:
                continue
            ids, remap = np.unique(indices, return_inverse=True)
            src = vertices[ids + u32(mdl, model + 84) // 48 + u32(mdl, mesh + 12)]
            assert np.isfinite(src['pos']).all()
            material_file = next((f'materials/{p.rstrip("/")}/{mat.lower()}.vmt' for p in paths
                                  if f'materials/{p.rstrip("/")}/{mat.lower()}.vmt' in gma.entries), None)
            if material_file is None:
                raise ValueError(f'Missing material {mat}')
            text = re.sub(r'//[^\r\n]*', '', gma.read(material_file).decode('utf-8', 'replace'))
            values = dict((a.lower(), b.replace('\\', '/').lower()) for a, b in re.findall(r'"([^"\r\n]+)"\s+"([^"\r\n]*)"', text))
            files = {}
            for slot, key in [('albedo', '$basetexture'), ('normal', '$bumpmap')]:
                path = 'materials/' + values.get(key, '') + '.vtf'
                if path not in gma.entries:
                    continue
                image = vtf_image(gma.read(path))
                image.thumbnail((1024, 1024), Image.Resampling.LANCZOS)
                if slot == 'albedo':
                    image.putalpha(255)
                filename = mat + '-' + slot + '.png'
                image.save(out / filename)
                files[slot] = filename
            if 'albedo' not in files:
                # Some sight elements use a flat white texture and an emissive tint.
                filename = mat + '-albedo.png'
                Image.new('RGBA', (4, 4), (80, 180, 195, 255)).save(out / filename)
                files['albedo'] = filename
            files.setdefault('normal', 'flat-normal.png')
            files['mra'] = 'surface-mra.png'
            bone_names = []
            for vert in src:
                bone = int(vert['bones'][int(np.argmax(vert['weights']))])
                at = u32(mdl, 160) + bone * 216
                bone_names.append(string(mdl, at + u32(mdl, at)))
            parts.append(dict(material=mat, positions=src['pos'].astype(float).tolist(),
                normals=src['normal'].astype(float).tolist(), uvs=src['uv'].astype(float).tolist(),
                bones=bone_names, indices=remap.tolist(), textures=files, bodygroup=body_name))
    result = dict(source=stem, weapon=weapon, parts=parts)
    all_pos = np.concatenate([np.asarray(p['positions']) for p in parts])
    front = all_pos[all_pos[:, 0] > all_pos[:, 0].max() - .5]
    result['sourceMuzzle'] = [float(all_pos[:, 0].max()), float(np.median(front[:, 1])), float(np.median(front[:, 2]))]
    (out / 'model.json').write_text(json.dumps(result, separators=(',', ':')), encoding='utf-8')
    preview = Image.new('RGB', (1200, 440), '#202831')
    draw = ImageDraw.Draw(preview)
    lo, hi = all_pos.min(axis=0), all_pos.max(axis=0)
    scale = min(1100 / (hi[0] - lo[0]), 370 / (hi[2] - lo[2]))
    triangles = []
    for part in parts:
        pos, uv = np.asarray(part['positions']), np.asarray(part['uvs'])
        tex = np.asarray(Image.open(out / part['textures']['albedo']).convert('RGB'))
        for tri in np.asarray(part['indices']).reshape(-1, 3):
            p = pos[tri]
            t = uv[tri].mean(axis=0) % 1
            colour = tuple(int(c) for c in tex[int(t[1] * (tex.shape[0] - 1)), int(t[0] * (tex.shape[1] - 1))])
            screen = [(50 + (q[0] - lo[0]) * scale, 410 - (q[2] - lo[2]) * scale) for q in p]
            triangles.append((float(p[:, 1].mean()), screen, colour))
    for _, polygon, colour in sorted(triangles):
        draw.polygon(polygon, fill=colour)
    preview.save(out / 'side-preview.png')
    print(f'{weapon}: {sum(len(p["indices"]) // 3 for p in parts)} triangles, {len(parts)} surfaces')
    return result


def thumbnails(gma, out):
    out.mkdir(parents=True, exist_ok=True)
    sheet = Image.new('RGB', (1000, 5 * 180), '#171d23')
    draw = ImageDraw.Draw(sheet)
    font = ImageFont.truetype('C:/Windows/Fonts/arial.ttf', 20)
    for i, name in enumerate(('banshee', 'dcm8', 'erad', 'rprevo', 'mauler')):
        im = vtf_image(gma.read(f'materials/vgui/entities/iw_{name}.vtf'))
        im.thumbnail((730, 160))
        sheet.paste(im, (240, i * 180), im)
        draw.text((25, i * 180 + 65), name, font=font, fill='white')
    sheet.save(out / 'source-weapons.png')


def deployment_preview(out):
    mapping = [('日珥 / RPR Evo', 'rprevo'), ('潮汐 / DCM-8', 'dcm8'),
               ('奇点 / Banshee', 'banshee'), ('视点 / Mauler', 'mauler'), ('棱镜 / ERAD', 'erad')]
    if not all((out / source / 'side-preview.png').is_file() for _, source in mapping):
        return
    sheet = Image.new('RGB', (1200, 1740), '#202831')
    draw = ImageDraw.Draw(sheet)
    font = ImageFont.truetype('C:/Windows/Fonts/msyh.ttc', 27)
    small = ImageFont.truetype('C:/Windows/Fonts/msyh.ttc', 19)
    draw.text((35, 20), 'COD13 素材实装 / 五把主武器', font=font, fill='#f3d877')
    draw.text((35, 65), '离线网格与贴图预览，非游戏内截图。动作与光照仍需实测。', font=small, fill='#b2bcc6')
    for i, (title, source) in enumerate(mapping):
        y = 110 + i * 325
        draw.text((35, y), title, font=font, fill='#ebeff3')
        image = Image.open(out / source / 'side-preview.png').resize((1000, 265), Image.Resampling.LANCZOS)
        sheet.paste(image, (100, y + 42))
    sheet.save(out / 'hellforge-weapons-preview.png')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('gma')
    parser.add_argument('--inspect', action='store_true')
    parser.add_argument('--convert', nargs='+')
    parser.add_argument('--out', type=Path)
    args = parser.parse_args()
    gma = Gma(args.gma)
    if args.inspect:
        inspect(gma)
    if args.out:
        thumbnails(gma, args.out)
    for weapon in args.convert or []:
        convert(gma, weapon, args.out / weapon)
    if args.out:
        deployment_preview(args.out)
