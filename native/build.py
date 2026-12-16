"""Build the native PS3 application with the verified Windows PS3DK archive."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
from xml.etree import ElementTree

from PIL import Image, ImageDraw, ImageFont

from validar_catalogo import validate

ROOT = Path(__file__).resolve().parent
TITLE_ID = "BOLD00001"
CONTENT_ID = "UP0001-BOLD00001_00-PS3BOLADAO000001"


def assets(build, package):
    catalog = validate((ROOT / 'catalogo-inicial.json').read_bytes())
    literal = lambda value: json.dumps(value, ensure_ascii=False)
    items = ['{' + ', '.join(literal(item.get(key) or '') for key in (
        'id', 'title_id', 'name', 'author', 'category', 'description', 'version',
        'download_url', 'source_url', 'notice',
    )) + f', {item.get("download_size_bytes") or 0}ULL, "ALL", {literal(item.get("sha256") or "")}' + '}' for item in catalog]
    (build / 'catalog.h').write_text(',\n'.join(items), encoding='utf-8')
    commercial = json.loads((ROOT.parent / 'site/catalogo-comercial.json').read_text(encoding='utf-8'))
    entries = [
        '{' + literal(item['id']) + ',' + literal(item['name']) + '}'
        for item in commercial['items']
    ]
    (build / 'commercial.h').write_text(',\n'.join(entries), encoding='utf-8')
    artwork = ROOT.parent / 'site/assets/catalogo'
    covers = package / 'USRDIR/covers'
    covers.mkdir(exist_ok=True)
    for item in catalog:
        title = item.get('title_id')
        if not title:
            continue
        icon_path = artwork / (title + '.png')
        if not icon_path.is_file():
            continue
        with Image.open(icon_path) as image:
            image = image.convert('RGBA')
            image.thumbnail((160, 88), Image.Resampling.LANCZOS)
            tile = Image.new('RGBA', (160, 88), (17, 25, 50, 255))
            tile.alpha_composite(image, ((160-image.width)//2, (88-image.height)//2))
            red, green, blue, alpha = tile.split()
            (covers / (title + '.argb')).write_bytes(
                Image.merge('RGBA', (alpha, red, green, blue)).tobytes())
    font = ImageFont.load_default(size=23)
    glyphs = bytearray()
    for code in range(32, 256):
        glyph = Image.new('L', (16, 32))
        glyph_draw = ImageDraw.Draw(glyph)
        glyph_draw.text((8, 23), chr(code), font=font, anchor='ms', fill=255)
        glyphs.extend(glyph.tobytes())
    with (build / 'font.h').open('w', encoding='ascii') as file:
        for start in range(0, len(glyphs), 32):
            file.write(','.join(str(v) for v in glyphs[start:start + 32]) + ',\n')
    icon = Image.new('RGB', (320, 176))
    draw = ImageDraw.Draw(icon)
    for y in range(176):
        draw.line((0, y, 319, y), fill=(13 + y // 7, 20 - y // 16, 40 + y // 5))
    portrait = Image.open(ROOT.parent / 'site/assets/fundo-ps3.webp').convert('RGBA')
    portrait.thumbnail((132, 176), Image.Resampling.LANCZOS)
    icon.paste(portrait, (0, 176 - portrait.height), portrait)
    draw.text((121, 48), 'PS3', fill='#a4e9ff', font=ImageFont.load_default(size=25))
    draw.text((121, 77), 'BOLADAO', fill='white', font=ImageFont.load_default(size=35))
    draw.text((122, 122), 'Jogos no PS3', fill='#9fa8e4',
              font=ImageFont.load_default(size=12))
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
    bin_dir = sdk / 'bin'
    cross = sdk / 'ppu/bin'
    run(cross / 'powerpc64-ps3-elf-gcc.exe', '-std=gnu17', '-O2', '-Wall', '-Wextra',
        '-Werror', '-mcpu=cell', '-mstrict-align', '-ffunction-sections', '-fdata-sections',
        '-Wl,--gc-sections', '-I', build, '-I', sdk / 'portlibs/ppu/include',
        ROOT / 'main.c', ROOT / 'transfer.c', ROOT / 'library.c', ROOT / 'pkgi.c', ROOT / 'artwork.c',
        '-L', sdk / 'portlibs/ppu/lib',
        '-Wl,--start-group', '-lfont3d', '-ltiny3d', '-lrsx', '-lgcm_sys',
        '-lio', '-lsysutil', '-lsysmodule', '-lhttp', '-lhttputil', '-lssl',
        '-lnet', '-lfs_stub', '-lsha256', '-ljpgdec', '-lpng', '-lz', '-lrt', '-llv2', '-lm', '-Wl,--end-group', '-o', raw)
    run(cross / 'powerpc64-ps3-elf-strip.exe', raw, '-o', elf)
    run(bin_dir / 'sprxlinker.exe', elf)
    run(bin_dir / 'make_self_npdrm.exe', elf, package / 'USRDIR/EBOOT.BIN', CONTENT_ID)
    sfo = ElementTree.parse(bin_dir / 'sfo.xml')
    for field in ('APP_VER', 'VERSION'):
        sfo.find(f"value[@name='{field}']").text = '04.03'
    template = build / 'sfo.xml'
    sfo.write(template, encoding='utf-8', xml_declaration=True)
    run(bin_dir / 'sfo.exe', '--title', 'PS3 BOLADÃO', '--appid', TITLE_ID,
        '-f', template, package / 'PARAM.SFO')
    pkg = output / 'PS3_BOLADAO_preview.pkg'
    run(bin_dir / 'pkg.exe', '--contentid=' + CONTENT_ID, str(package) + '/', pkg)
    run(bin_dir / 'pkg.exe', '-l', pkg)
    run(bin_dir / 'fself.exe', elf, build / 'boladao.fake.self')
    digest = hashlib.sha256(pkg.read_bytes()).hexdigest()
    pkg.with_suffix('.sha256').write_text(f'{digest}  {pkg.name}\n', encoding='ascii')


if __name__ == '__main__':
    main()
