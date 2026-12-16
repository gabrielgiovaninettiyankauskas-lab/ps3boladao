"""Import an allowlist of author-distributed PKGs after checking actual bytes."""
import hashlib
import argparse
import json
import struct
from pathlib import Path
from urllib.request import HTTPRedirectHandler, build_opener
from urllib.parse import unquote

ROOT = Path(__file__).resolve().parents[1]
CATALOG = ROOT / "native" / "catalogo-inicial.json"
BASE = "https://dl.ps3.world/homebrewgames/"
SOURCE = "https://ps3.world/homebrew-games"
CANDIDATES = (
    ("grid-siege", "Grid Siege", "daedra000", "Ação", "2.7.2", "gridsiege%20%28v2.7.2%29.pkg", "Sobrevivência em arenas.", ""),
    ("ps3sweeperplus", "PS3Sweeper+", "AcidNT3.1", "Puzzle", "0.51", "ps3sweeperplus-v0.51.pkg", "Campo minado com campanha e modo livre.", ""),
    ("what-remains", "What Remains", "Iodine Dynamics", "Aventura", "NES", "NS0001-RXWHR8040_00-What%20Remains.pkg", "Homebrew original de NES.", "Inclui emulador no PKG."),
    ("miner-mole", "Miner Mole", "Geri", "Plataforma", "Mega Drive", "SG0001-RXMML8045_00-Miner%20Mole-A0100-V0100.pkg", "Plataforma homebrew original de Mega Drive.", "Inclui emulador no PKG."),
)
LIMIT = 512 * 1024 * 1024


class DirectDownload(HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        return None


def read_package(url, local=None):
    name = unquote(url.rsplit("/", 1)[-1])
    with ((local / name).open("rb") if local else build_opener(DirectDownload()).open(url, timeout=35)) as stream:
        header = stream.read(96)
        if len(header) != 96 or header[:4] != b"\x7fPKG":
            raise ValueError("cabeçalho incorreto")
        size, offset, payload = struct.unpack_from(">QQQ", header, 24)
        if not 128 <= offset <= size <= LIMIT or not 0 < payload <= size - offset:
            raise ValueError("estrutura inválida")
        title = header[55:64].decode("ascii")
        if not (title.isalnum() and title.isupper() and header[54:55] == b"-" and header[64:65] == b"_"):
            raise ValueError("identificador inválido")
        digest = hashlib.sha256(header)
        received = len(header)
        while block := stream.read(256 * 1024):
            received += len(block)
            if received > size:
                raise ValueError("resposta maior que o cabeçalho")
            digest.update(block)
        if received != size:
            raise ValueError("transferência incompleta")
    return title, size, digest.hexdigest()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--local-dir", type=Path)
    args = parser.parse_args()
    catalog = json.loads(CATALOG.read_text(encoding="utf-8"))
    ids = {item["title_id"] for item in catalog["items"]}
    slugs = {item["id"] for item in catalog["items"]}
    for slug, name, author, category, version, asset, description, notice in CANDIDATES:
        if slug in slugs:
            continue
        url = BASE + asset
        try:
            title, size, digest = read_package(url, args.local_dir)
            if title in ids:
                raise ValueError("identificador duplicado")
        except (OSError, ValueError) as exc:
            print(f"IGNORADO {slug}: {exc}", flush=True)
            continue
        catalog["items"].append(dict(id=slug, title_id=title, name=name, author=author,
            category=category, description=description, notice=notice or None,
            version=version, download_url=url, source_url=SOURCE,
            download_size_bytes=size, sha256=digest))
        ids.add(title)
        print(f"VERIFICADO {slug} {title} {size} {digest}", flush=True)
    if len(catalog["items"]) <= 3:
        raise SystemExit("Nenhum novo pacote entregue integralmente")
    CATALOG.write_text(json.dumps(catalog, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
