"""Inspect and stage PS3 Boladão's 0.7.5 preview without publishing it."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "release-out"
TITLE_ID = "BOLD00001"
CONTENT_ID = "UP0001-BOLD00001_00-PS3BOLADAO000001"
NAME = "PS3_BOLADAO_0_7_5_preview"
ROLLBACK_HASH = "db4f04ed10cfbd3153119d80d9c16abe777c66ef0eee8e43224297a18cea0b30"


def sfo_fields(data):
    magic, _, keys, values, count = struct.unpack_from("<4s4I", data)
    assert magic == b"\0PSF" and 20 + count * 16 <= keys < values <= len(data)
    fields = {}
    for index in range(count):
        key, kind, length, _, value = struct.unpack_from("<HHIII", data, 20 + index * 16)
        if kind == 0x0204:
            assert keys + key < values and values + value + length <= len(data)
            name = data[keys + key:data.index(0, keys + key, values)].decode("ascii")
            fields[name] = data[values + value:values + value + length].rstrip(b"\0").decode("utf-8")
    return fields


def inspect(pkg, sdk):
    data = pkg.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    assert data[:4] == b"\x7fPKG" and struct.unpack_from(">Q", data, 24)[0] == len(data)
    assert data[48:96].split(b"\0")[0].decode("ascii") == CONTENT_ID
    assert pkg.with_suffix(".sha256").read_text(encoding="ascii").split()[0] == digest
    tool = sdk / "bin" / ("pkg.exe" if os.name == "nt" else "pkg")
    with tempfile.TemporaryDirectory() as directory:
        subprocess.run([str(tool), "-x", str(pkg)], cwd=directory, check=True)
        contents = Path(directory) / CONTENT_ID
        fields = sfo_fields((contents / "PARAM.SFO").read_bytes())
        assert fields["TITLE_ID"] == TITLE_ID and fields["APP_VER"] == fields["VERSION"] == "04.35"
        assert (contents / "ICON0.PNG").read_bytes() == (ROOT / "native/build/package/ICON0.PNG").read_bytes()
        executable = contents / "USRDIR/EBOOT.BIN"
        assert executable.stat().st_size > 4096 and executable.read_bytes().startswith(b"SCE\0")
        assert not list((contents / "USRDIR/covers").glob("*.argb"))
        for source in (1,2):
            assert not (contents / "USRDIR" / f"catalogo-padrao-{source}.json").exists()
        assert hashlib.sha256((ROOT / "native/assets/boot-portrait.webp").read_bytes()).hexdigest() == (
            "c8fd15a23e1df6c75a74da9309d6334fbb26607a0b86f922c21d01cdc52d52a1")
        artwork = contents / "USRDIR/boot-art.argb"
        assert artwork.stat().st_size == 320*320*4
        assert artwork.read_bytes() == (ROOT / "native/build/package/USRDIR/boot-art.argb").read_bytes()
    return digest


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--rollback", type=Path)
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    original = OUT / "PS3_BOLADAO_preview.pkg"
    digest = inspect(original, Path(os.environ["PS3_SDK_PATH"]).resolve(strict=True))
    pkg = OUT / f"{NAME}.pkg"
    shutil.copyfile(original, pkg)
    checksum = pkg.with_suffix(".sha256")
    checksum.write_text(f"{digest}  {pkg.name}\n", encoding="ascii")
    archive = OUT / "PS3_BOLADAO_0_7_5_COMPLETO.zip"
    tracked = subprocess.check_output(["git", "ls-files", "-z"], cwd=ROOT).decode().split("\0")
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as bundle:
        for file in (pkg, checksum):
            bundle.write(file, file.name)
        for relative in sorted(filter(None, tracked)):
            bundle.write(ROOT / relative, f"codigo-fonte/{relative}")
        bundle.write(ROOT / "docs/instalar-056.md", "INSTALACAO_E_LIMITACOES.md")
        bundle.write(ROOT / "docs/historico-056.txt", "LEIA-ME_HISTORICO_0.5.6.txt")
        bundle.write(ROOT / "docs/hotfix-057.md", "LEIA-ME_HOTFIX_0.5.7.md")
        bundle.write(ROOT / "docs/filtro-058.md", "LEIA-ME_FILTRO_0.5.8.md")
        bundle.write(ROOT / "docs/biblioteca-059.md", "LEIA-ME_BIBLIOTECA_0.5.9.md")
        bundle.write(ROOT / "docs/catalogo-060.md", "LEIA-ME_CATALOGO_0.6.0.md")
        bundle.write(ROOT / "docs/catalogo-061.md", "LEIA-ME_CATALOGO_0.6.1.md")
        bundle.write(ROOT / "docs/catalogo-062.md", "LEIA-ME_CATALOGO_0.6.2.md")
        bundle.write(ROOT / "docs/fluxo-063.md", "LEIA-ME_FLUXO_0.6.3.md")
        bundle.write(ROOT / "docs/vitrine-064.md", "LEIA-ME_VITRINE_0.6.4.md")
        bundle.write(ROOT / "docs/recuperacao-065.md", "LEIA-ME_RECUPERACAO_0.6.5.md")
        bundle.write(ROOT / "docs/diagnostico-066.md", "LEIA-ME_DIAGNOSTICO_0.6.6.md")
        bundle.write(ROOT / "docs/selecao-067.md", "LEIA-ME_SELECAO_0.6.7.md")
        bundle.write(ROOT / "docs/instalador-068.md", "LEIA-ME_INSTALADOR_0.6.8.md")
        bundle.write(ROOT / "docs/saida-069.md", "LEIA-ME_SAIDA_0.6.9.md")
        bundle.write(ROOT / "docs/pkgi-070.md", "LEIA-ME_PKGI_0.7.0.md")
        bundle.write(ROOT / "docs/fila-071.md", "LEIA-ME_FILA_0.7.1.md")
        bundle.write(ROOT / "docs/fluxo-072.md", "LEIA-ME_FLUXO_0.7.2.md")
        bundle.write(ROOT / "docs/interface-073.md", "LEIA-ME_INTERFACE_0.7.3.md")
        bundle.write(ROOT / "docs/fluxo-075.md", "LEIA-ME_FLUXO_0.7.5.md")
        for filename in ("catalogo-ps1.json", "catalogo-ps2.json", "catalogo-gamedb.json"):
            catalog = ROOT / "site" / filename
            if catalog.is_file():
                bundle.write(catalog, f"codigo-fonte/site/{filename}")
        if args.report:
            bundle.write(args.report, "RELATORIO_TESTES_0.5.7.txt")
        if args.rollback:
            previous = args.rollback.read_bytes()
            assert hashlib.sha256(previous).hexdigest() == ROLLBACK_HASH
            bundle.writestr(f"rollback/{args.rollback.name}", previous)
            bundle.writestr(
                f"rollback/{args.rollback.stem}.sha256",
                f"{ROLLBACK_HASH}  {args.rollback.name}\n",
            )
    with zipfile.ZipFile(archive) as bundle:
        assert bundle.testzip() is None
        assert hashlib.sha256(bundle.read(pkg.name)).hexdigest() == digest
    print(f"{pkg.name} | {pkg.stat().st_size} bytes | SHA-256 {digest}")


if __name__ == "__main__":
    main()
