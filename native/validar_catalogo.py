"""Validate the bundled PS3 BOLADÃO catalog before packaging."""
import json
import re
import sys
from pathlib import Path
from urllib.parse import urlsplit

SOURCES = {"store.brewology.com", "ps3.world", "dl.ps3.world", "github.com"}
MAX_CATALOG_BYTES = 1024 * 1024


def url(value, field, allowed_hosts=None):
    if not isinstance(value, str) or not re.fullmatch(r"[\x21-\x7e]{9,2048}", value):
        raise ValueError(f"{field}: URL inválida")
    if "\\" in value:
        raise ValueError(f"{field}: URL inválida")
    parsed = urlsplit(value)
    if (parsed.scheme != "https" or parsed.username is not None
            or parsed.password is not None or parsed.port is not None
            or not parsed.hostname or parsed.fragment
            or (allowed_hosts is not None and parsed.hostname not in allowed_hosts)):
        raise ValueError(f"{field}: origem inválida")
    return parsed


def validate(payload):
    if len(payload) > MAX_CATALOG_BYTES:
        raise ValueError("Catálogo acima do limite")
    doc = json.loads(payload)
    if not isinstance(doc, dict) or type(doc.get("schema")) is not int or doc["schema"] != 1:
        raise ValueError("Versão de catálogo inválida")
    items = doc.get("items")
    if not isinstance(items, list) or not 1 <= len(items) <= 4096:
        raise ValueError("Quantidade de itens inválida")
    ids, titles, downloads = set(), set(), set()
    for item in items:
        if not isinstance(item, dict):
            raise ValueError("Item inválido")
        item_id = item.get("id")
        if not isinstance(item_id, str) or not re.fullmatch(r"[a-z0-9-]{1,64}", item_id):
            raise ValueError("Identificador inválido")
        title_id = item.get("title_id")
        if title_id is not None and (
            not isinstance(title_id, str) or not re.fullmatch(r"[A-Z0-9]{9}", title_id)
        ):
            raise ValueError(f"{item_id}: identificador PS3 inválido")
        for field, limit in {"name": 128, "author": 128, "category": 64,
                             "description": 1024, "version": 48, "notice": 160}.items():
            value = item.get(field)
            if field == "notice" and value is None:
                continue
            if (not isinstance(value, str) or not value.strip()
                    or len(value.encode("utf-8")) > limit
                    or any(ord(char) < 32 or ord(char) == 127 for char in value)):
                raise ValueError(f"{item_id}: {field} inválido")
        download = url(item.get("download_url"), "download_url", SOURCES)
        if not download.path.lower().endswith(".pkg") or download.query:
            raise ValueError(f"{item_id}: link direto para PKG obrigatório")
        source = url(item.get("source_url"), "source_url", SOURCES - {"github.com"})
        if download.hostname == "github.com" and (source.hostname != "store.brewology.com" or not re.fullmatch(r"/[^/]+/[^/]+/releases/download/[^/]+/[^/]+[.]pkg", download.path, re.I) or not item.get("sha256")):
            raise ValueError("Release de autor não verificado")
        if item.get("cover_url") is not None:
            url(item["cover_url"], "cover_url", SOURCES)
        for field in ("download_size_bytes", "installed_size_bytes"):
            value = item.get(field)
            if value is not None and (type(value) is not int or not 0 < value < 2**63):
                raise ValueError(f"{item_id}: tamanho inválido")
        digest = item.get("sha256")
        if digest is not None and (
            not isinstance(digest, str) or not re.fullmatch(r"[a-f0-9]{64}", digest)
        ):
            raise ValueError(f"{item_id}: SHA-256 inválido")
        identity = (download.hostname, download.path)
        if item_id in ids or identity in downloads or (
            title_id is not None and title_id in titles
        ):
            raise ValueError(f"{item_id}: entrada duplicada")
        ids.add(item_id)
        downloads.add(identity)
        if title_id is not None:
            titles.add(title_id)
    return items


if __name__ == "__main__":
    with Path(sys.argv[1]).open("rb") as catalog:
        print(f"{len(validate(catalog.read(MAX_CATALOG_BYTES + 1)))} entradas validadas")
