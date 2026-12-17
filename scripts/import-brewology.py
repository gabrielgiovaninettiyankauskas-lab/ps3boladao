"""Import reviewed, standalone homebrew PKGs; no inferred links or downloads
from unreviewed listings. Confirm store hash fingerprint AND full PKG bytes."""
from concurrent.futures import ThreadPoolExecutor
from importlib.machinery import SourceFileLoader
import json
import re
import unicodedata
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
reader = SourceFileLoader("pkg_reader", str(ROOT / "scripts/import-ps3-world.py")).load_module()
CATALOG = ROOT / "native/catalogo-inicial.json"
BASE = "https://store.brewology.com"
# slug, title, author, version, category, file path, published SHA prefix/suffix
CANDIDATES = [
("ufo-racer","UFO Racer","ThatOtherPerson","3.4","Corrida","12375/UFORacer_v3.4_brewology_com.pkg","a2732146","5ee7"),
("hero-city-2","Hero City 2","ThatOtherPerson","1.3","Ação","12402/HeroCity2_v1.3_brewology_com.pkg","1479a9d4","e0fb"),
("they-do-not-die-2","They Do Not Die 2","ThatOtherPerson","0.8","Ação","12100/TheyDoNotDie2_v0.8_brewology_com.pkg","704c198c","b498"),
("cubicle-shooter-city","Cubicle Shooter City","ThatOtherPerson","0.1","Ação","12376/CubicleShooterCity_v0.1_brewology_com.pkg","00816f2e","96ec"),
("the-catachthonic","The Catachthonic","ThatOtherPerson","0.95","Exploração","12370/TheCatachthonic_v0.95_brewology_com.pkg","377e5a48","d567"),
("elongated-reptile","Elongated Reptile","ThatOtherPerson","0.1","Arcade","12352/ElongatedReptile_v0.1_brewology_com.pkg","bc232cec","b1d9"),
("cherophobe","Cherophobe","ThatOtherPerson","1.1","Ação","12107/Cherophobe_v1.1_brewology_com.pkg","1e358e1b","3983"),
("cylinder-dodge","Cylinder Dodge","ThatOtherPerson","1.1","Arcade","12109/CylinderDodge_v1.1_brewology_com.pkg","ece2b8a0","c255"),
("roll-boss-rush","Roll Boss Rush","isufje","1.08a","Ação","13515/ROLL_BOSS_RUSH_%28PS1%29_brewology_com.pkg","c5de3471","4588"),
("espionage","Espionage","Fredrik Brundin","1.0","Ação","13480/ESPIONAGE_-_Homebrew_Game_brewology_com.pkg","7df17837","2e12"),
("superpixeljumper","SuperPixelJumper","ThatOtherDev","1.2","Plataforma","13712/Super_Pixel_Jumper_brewology_com.pkg","042f53bb","f448"),
("danceclone","DanceClone","ThatOtherPerson","0.6","Ritmo","13005/DanceClone_v0.6_for_4.xx_CFW_brewology_com.pkg","b50f7620","7fca"),
("avoidance","Avoidance","ThatOtherPerson","1.3","Arcade","12988/Avoidance_v1.3_brewology_com.pkg","4df8da76","1511"),
("scogger-hd","Scogger HD","Scognito","0.1","Puzzle","12563/scogger-hd_brewology_com.pkg","75990578","5f02"),
("sgt-puzzles","SGT Puzzles","KaKaRoTo","1.0","Puzzle","12564/SGTPZL010_4xx_brewology_com.pkg","d3625711","493d"),
("pongus","Pongus","CodeZombie","1.0","Arcade","11948/pongusv1.0_brewology_com.pkg","467e00d7","a184"),
("spinpong","SpinPong","apanloco","1.0","Arcade","11944/up0001-spnp12345_00-1000111122223333v1.0_brewology_com.pkg","10d9af40","bbca"),
("the-world-drowns","The World Drowns","ThatOtherPerson","0.1","RPG","11957/the_world_drowns_v0v0.1_brewology_com.pkg","1b38d871","ba7a"),
("celeste-classic-ps3","Celeste Classic PS3","darekus","1.2.1","Plataforma","30141/celeste-classic-ps3.pkg","e6c0bfb5","55c8"),
("rano-saltarin","Rano Saltarin","camilogiga","latest","Plataforma","16744/rano.pkg","4549abc8","865b"),
("novuss-baltic-billiards","Novuss","kaspars1985","1.2","Esporte","14268/NOVUSS.pkg","5ecefc89","3e46"),
("hexahedron","Hexahedron","Xma1","0.1","Puzzle","11481/HEXAHEDRON-ps3.pkg","decb3166","74a4"),
]

def key(name):
    s=unicodedata.normalize("NFKD", name.casefold())
    return "".join(c for c in s if c.isalnum())

def verify(row):
    slug,name,author,version,category,path,prefix,suffix=row
    url=BASE+"/dl/"+path
    try:
        title,size,digest=reader.read_package(url)
        if not digest.startswith(prefix) or not digest.endswith(suffix):
            raise ValueError("SHA não corresponde à impressão publicada")
        if title.startswith(("NP", "BL", "BC", "SL", "SC", "BOLD")):
            raise ValueError("identificador reservado para evitar conflito com jogos comerciais ou Boladão")
        return dict(id=slug,title_id=title,name=name,author=author,category=category,
            description=("Homebrew original de PS1 empacotado para PS3." if slug=="roll-boss-rush" else "Jogo homebrew distribuído pelo autor."),
            notice="Pacote verificado; execução no console ainda não homologada.",
            version=version,download_url=url,source_url=BASE+"/ps3/"+slug+"/",
            download_size_bytes=size,installed_size_bytes=None,sha256=digest,cover_url=None)
    except (OSError,ValueError) as exc:
        print(f"IGNORADO {slug}: {exc}",flush=True)
        return None

def main():
    doc=json.loads(CATALOG.read_text(encoding="utf-8"))
    ids={i["title_id"] for i in doc["items"]}
    names={key(i["name"]) for i in doc["items"]}
    slugs={i["id"] for i in doc["items"]}
    rows=[r for r in CANDIDATES if r[0] not in slugs and key(r[1]) not in names]
    added=0
    with ThreadPoolExecutor(max_workers=4) as pool:
        for item in pool.map(verify,rows):
            if item is None or item["title_id"] in ids or key(item["name"]) in names:
                continue
            ids.add(item["title_id"]); names.add(key(item["name"]))
            doc["items"].append(item)
            added+=1
            print("VERIFICADO", item["title_id"], item["name"], item["download_size_bytes"], flush=True)
    if not added:
        raise SystemExit("Nenhum novo pacote aprovado; catálogo original preservado")
    CATALOG.write_text(json.dumps(doc,indent=2,ensure_ascii=False)+"\n",encoding="utf-8")
    print(f"Novos: {added}; total: {len(doc['items'])}",flush=True)

if __name__=="__main__":
    main()
