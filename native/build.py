"""Build the native PS3 application with the verified Windows PS3DK archive."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import re
import unicodedata
from xml.etree import ElementTree

from PIL import Image, ImageDraw, ImageFont


ROOT = Path(__file__).resolve().parent
TITLE_ID = "BOLD00001"
CONTENT_ID = "UP0001-BOLD00001_00-PS3BOLADAO000001"


def assets(build, package):
    # 0.5.4: sem jogos iniciais embutidos nem capas deles no pacote.
    # catalog.h fica vazio; a vitrine vem do catalogo lido no console.
    (build / 'catalog.h').write_text('', encoding='utf-8')
    literal = lambda value: json.dumps(value, ensure_ascii=False)
    entries = []
    # GameDB disc serials are metadata only; never create a download URL.
    database = json.loads((ROOT.parent / 'site/catalogo-gamedb.json').read_text(encoding='utf-8'))
    if database.get('availability') != 'metadata-only' or database.get('schema') != 1:
        raise ValueError('GameDB inválido')
    def name_key(name):
        return ''.join(c for c in unicodedata.normalize('NFKD', name.casefold()) if c.isalnum())
    for platform, filename in ((1, 'catalogo-ps1.json'), (2, 'catalogo-ps2.json'), (3, 'catalogo-comercial.json')):
        catalog_path = ROOT.parent / 'site' / filename
        if catalog_path.is_file():
            data = json.loads(catalog_path.read_text(encoding='utf-8'))
            if data.get('license') != 'CC0-1.0' or data.get('schema') != 1 or not 500 <= len(data['items']) <= 10000:
                raise ValueError(f'Invalid public metadata: {filename}')
            public_items = data['items']
        elif platform in (1, 2):
            # The optional Wikidata catalogs are not shipped in this branch.
            # The GameDB metadata below supplies the PS1/PS2 titles instead.
            public_items = []
            print(f'{filename} ausente; usando GameDB para PS{platform}')
        else:
            raise FileNotFoundError(f'Catálogo PS3 obrigatório ausente: {catalog_path}')
        seen = set()
        for item in public_items:
            key = name_key(item['name'])
            if not key or key in seen:
                continue
            seen.add(key)
            entries.append('{' + literal(item['id']) + ',' + literal(item['name']) + ',' + str(platform) + '}')
        rows = database['platforms'][f'PS{platform}']
        if not 1000 <= len(rows) <= 20000:
            raise ValueError('GameDB fora do limite')
        for item in rows:
            name = item['name']
            serial = item['serials'][0]
            key = name_key(name)
            if not key or key in seen:
                continue
            if not isinstance(name, str) or len(name) > 220 or not re.fullmatch(r'[A-Z]{4}-[0-9]{5}', serial):
                raise ValueError('Ficha GameDB inválida')
            seen.add(key)
            entries.append('{' + literal(serial) + ',' + literal(name) + ',' + str(platform) + '}')
        print(f'PS{platform}: {len(seen)} fichas únicas por título normalizado')
    (build / 'commercial.h').write_text(',\n'.join(entries), encoding='utf-8')
    # Exact title -> disc ID candidates from GameDB (no fuzzy matches).
    maps = {}
    for item in database['platforms']['PS3']:
        key = ''.join(c for c in name_key(item['name']) if c.isascii())
        if not key or len(key) >= 96: continue
        us = next((v.replace('-','') for v in item['serials'] if re.fullmatch(r'B[LC]US-[0-9]{5}', v)), '')
        eu = next((v.replace('-','') for v in item['serials'] if re.fullmatch(r'B[LC]ES-[0-9]{5}', v)), '')
        if us or eu:
            if key in maps and maps[key] != (us,eu): maps[key] = ('','')
            else: maps[key] = (us,eu)
    (build / 'cover-map.h').write_text(',\n'.join(
        '{'+literal(key)+','+literal(us)+','+literal(eu)+'}'
        for key,(us,eu) in sorted(maps.items()) if us or eu), encoding='utf8')
    # Existing external-source files on the console are untouched; this
    # new package does not ship any external download list.
    for source in (1,2):
        stale = package / 'USRDIR' / f'catalogo-padrao-{source}.json'
        if stale.exists(): stale.unlink()
    covers = package / 'USRDIR/covers'
    covers.mkdir(exist_ok=True)
    for stale in covers.glob('*.argb'):
        stale.unlink()
    # Fonte vendorada com cobertura Latin-1 real: a fonte padrao do Pillow
    # (Aileron) nao tem glifos acentuados e desenhava caixinhas .notdef
    # identicas para Ã/ç/õ/etc. (defeito visto na foto fisica da 0.4.7).
    # 0.5.4: Noto Sans SemiBold LARGA (a Condensed ficou feia/estreita na
    # TV, pedido do usuario), subset Latin-1 (OFL, ver assets/OFL.txt),
    # celula 24x36 renderizada em 26px, baseline em y=28: glifo claro,
    # peso adequado e respiro dentro da celula.
    font_path = ROOT / 'assets/NotoSans-SemiBold-latin.ttf'
    font = ImageFont.truetype(str(font_path), size=26, layout_engine=ImageFont.Layout.BASIC)
    rendered = {}
    glyphs = bytearray()
    advances = []
    for code in range(32, 256):
        glyph = Image.new('L', (24, 36))
        glyph_draw = ImageDraw.Draw(glyph)
        # Proportional pen advance, left aligned inside the original 24x36
        # texture (the RSX quads/texture allocation stay unchanged).
        char = chr(code)
        bbox = font.getbbox(char, anchor='ls')
        ink = bbox[2] - bbox[0]
        if ink <= 22:
            glyph_draw.text((1 - bbox[0], 28), char, font=font, anchor='ls', fill=255)
        else:
            wide = Image.new('L', (ink + 2, 36))
            ImageDraw.Draw(wide).text((1-bbox[0], 28), char, font=font, anchor='ls', fill=255)
            glyph.paste(wide.resize((24,36), Image.Resampling.LANCZOS))
        advance = 9 if not char.strip() else min(24, max(5, ink + 3))
        advances.append(advance)
        rendered[code] = glyph.tobytes()
        glyphs.extend(rendered[code])
    # Trava de regressao: acentos pt-BR precisam ser glifos reais,
    # distintos entre si e da caixinha .notdef.
    probe = Image.new('L', (24, 36))
    bbox = font.getbbox('\ufffd', anchor='ls')
    ImageDraw.Draw(probe).text((1-bbox[0], 28), '\ufffd', font=font, anchor='ls', fill=255)
    notdef = probe.tobytes()
    for char in 'ÃÕÇÁÉÍÓÚÂÊÔÀÜãõçáéíóúâêôàü':
        bitmap = rendered[ord(char)]
        if sum(1 for v in bitmap if v) < 20 or bitmap == notdef:
            raise SystemExit(f'glifo acentuado ausente na fonte: {char!r}')
    if len({rendered[ord(c)] for c in 'ÃÕÇÁÉÍÓÚ'}) != 8:
        raise SystemExit('glifos acentuados maiusculos nao sao distintos')
    with (build / 'font.h').open('w', encoding='ascii') as file:
        for start in range(0, len(glyphs), 32):
            file.write(','.join(str(v) for v in glyphs[start:start + 32]) + ',\n')
    (build / 'font-advance.h').write_text(','.join(map(str, advances)) + ',\n', encoding='ascii')
    assert len(advances) == 224 and max(advances) <= 24 and min(advances) >= 1
    # The user's portrait, original aspect preserved; static texture only.
    portrait = Image.open(ROOT / 'assets/boot-portrait.webp').convert('RGB')
    portrait.thumbnail((320, 320), Image.Resampling.LANCZOS)
    art = Image.new('RGB', (320,320), '#ad8050')
    art.paste(portrait, ((320-portrait.width)//2, (320-portrait.height)//2))
    pixels = bytearray()
    for r,g,b in art.getdata():
        pixels.extend((255,r,g,b))
    assert len(pixels) == 320*320*4
    (package / 'USRDIR/boot-art.argb').write_bytes(pixels)
    icon = Image.new('RGB', (320, 176))
    draw = ImageDraw.Draw(icon)
    for y in range(176):
        draw.line((0, y, 319, y), fill=(13 + y // 7, 20 - y // 16, 40 + y // 5))
    portrait = Image.open(ROOT.parent / 'site/assets/fundo-ps3.webp').convert('RGBA')
    portrait.thumbnail((132, 176), Image.Resampling.LANCZOS)
    icon.paste(portrait, (0, 176 - portrait.height), portrait)
    draw.text((121, 48), 'PS3', fill='#a4e9ff', font=ImageFont.truetype(str(font_path), size=25))
    draw.text((121, 77), 'BOLADÃO', fill='white', font=ImageFont.truetype(str(font_path), size=35))
    draw.text((122, 122), 'Jogos no PS3', fill='#9fa8e4',
              font=ImageFont.truetype(str(font_path), size=14))
    icon.save(package / 'ICON0.PNG')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('sdk', type=Path)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    sdk = args.sdk.resolve(strict=True)
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    build = ROOT / 'build'
    package = build / 'package'
    (package / 'USRDIR').mkdir(parents=True, exist_ok=True)
    assets(build, package)
    env = dict(os.environ, PS3DEV=str(sdk), PS3DK=str(sdk), PSL1GHT=str(sdk))
    env['PATH'] = os.pathsep.join((str(sdk / 'bin'), str(sdk / 'ppu/bin'), env['PATH']))

    def run(executable, *arguments):
        subprocess.run([str(executable), *map(str, arguments)], env=env, check=True)

    raw, elf = build / 'boladao.raw.elf', build / 'boladao.elf'
    exe = '.exe' if os.name == 'nt' else ''
    bin_dir = sdk / 'bin'
    cross = sdk / 'ppu/bin'
    # tiny3d/libfont sao compilados da fonte vendorada em native/tiny3d
    # (correcao de stores desalinhados no buffer de vertices do RSX);
    # a libtiny3d.a pre-compilada do PS3DK v0.38.31 congela o PS3 real
    # no primeiro quad. Ver native/tiny3d/README.md.
    tiny3d = ROOT / 'tiny3d'
    tiny3d_sources = sorted((tiny3d / 'source').glob('*.c')) + [
        tiny3d / 'source/vshader_text_normal.vcg.S', tiny3d / 'libfont/libfont.c']
    tiny3d_objects = []
    for source in tiny3d_sources:
        obj = build / ('tiny3d-' + source.name.rsplit('.', 1)[0] + '.o')
        run(cross / ('powerpc64-ps3-elf-gcc' + exe), '-std=gnu17', '-O2', '-w',
            '-mcpu=cell', '-mstrict-align', '-ffunction-sections', '-fdata-sections',
            '-fgnu89-inline', '-DBIGENDIAN', '-fno-strict-aliasing',
            '-I', tiny3d / 'include', '-I', tiny3d / 'libfont', '-I', tiny3d / 'source',
            '-I', sdk / 'portlibs/ppu/include', '-c', source, '-o', obj)
        tiny3d_objects.append(obj)
    run(cross / ('powerpc64-ps3-elf-gcc' + exe), '-std=gnu17', '-O2', '-Wall', '-Wextra',
        '-Werror', '-mcpu=cell', '-mstrict-align', '-ffunction-sections', '-fdata-sections',
        '-Wl,--gc-sections', '-I', build, '-I', tiny3d / 'include', '-I', tiny3d / 'libfont',
        '-I', sdk / 'portlibs/ppu/include',
        ROOT / 'main.c', ROOT / 'background.c', ROOT / 'transfer.c', ROOT / 'library.c', ROOT / 'pkgi.c', ROOT / 'artwork.c',
        *tiny3d_objects,
        '-L', sdk / 'portlibs/ppu/lib',
        '-Wl,--start-group', '-lrsx', '-lgcm_sys',
        '-lio', '-lsysutil', '-lsysmodule', '-lhttp', '-lhttputil', '-lssl',
        '-lnet', '-lfs_stub', '-lsha256', '-ljpgdec', '-lpng', '-lz', '-lrt', '-llv2', '-lm', '-Wl,--end-group', '-o', raw)
    run(cross / ('powerpc64-ps3-elf-strip' + exe), raw, '-o', elf)
    run(bin_dir / ('sprxlinker' + exe), elf)
    run(bin_dir / ('make_self_npdrm' + exe), elf, package / 'USRDIR/EBOOT.BIN', CONTENT_ID)
    sfo = ElementTree.parse(bin_dir / 'sfo.xml')
    for field in ('APP_VER', 'VERSION'):
        sfo.find(f"value[@name='{field}']").text = '04.35'
    template = build / 'sfo.xml'
    sfo.write(template, encoding='utf-8', xml_declaration=True)
    run(bin_dir / ('sfo' + exe), '--title', 'PS3 BOLADÃO', '--appid', TITLE_ID,
        '-f', template, package / 'PARAM.SFO')
    pkg = output / 'PS3_BOLADAO_preview.pkg'
    run(bin_dir / ('pkg' + exe), '--contentid=' + CONTENT_ID, str(package) + '/', pkg)
    run(bin_dir / ('pkg' + exe), '-l', pkg)
    run(bin_dir / ('fself' + exe), elf, build / 'boladao.fake.self')
    digest = hashlib.sha256(pkg.read_bytes()).hexdigest()
    pkg.with_suffix('.sha256').write_text(f'{digest}  {pkg.name}\n', encoding='ascii')


if __name__ == '__main__':
    main()
