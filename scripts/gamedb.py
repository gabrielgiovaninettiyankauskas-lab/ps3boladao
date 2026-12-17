"""GameDB disc-title metadata only. No package URLs are generated."""
import argparse
import json
import re
import unicodedata
from pathlib import Path
from urllib.request import urlopen

ROOT=Path(__file__).resolve().parents[1]
PLATFORMS={"PS1":"PSX", "PS2":"PS2", "PS3":"PS3"}
SERIAL=re.compile(r"^[A-Z]{4}-[0-9]{5}$")
# Only remove explicit release packaging labels; retain sequels and subtitles.
EDITION=re.compile(r"\s*\[(?:Limited Edition|Deluxe Pack|Collector's Edition|Special Edition|Greatest Hits|Platinum)\]\s*$",re.I)
def key(name):
    s=unicodedata.normalize("NFKD",EDITION.sub("",name).casefold())
    return "".join(ch for ch in s if ch.isalnum())

def group(data):
    if not isinstance(data,dict) or not 1000<=len(data)<=50000:
        raise ValueError("Formato ou tamanho GameDB inesperado")
    titles={}
    for serial,name in sorted(data.items()):
        # Exclude unidentifiable records and non-game tools by conservative rule.
        if not SERIAL.fullmatch(serial) or not isinstance(name,str):
            continue
        name=" ".join(name.split())
        if not name or len(name)>220 or re.search(r"(^|\b)(demo disc|sampler|action replay|gameshark|codebreaker|bonus disc)(\b|$)",name,re.I):
            continue
        k=key(name)
        if not k: continue
        row=titles.setdefault(k,{"name":EDITION.sub("",name),"serials":[]})
        row["serials"].append(serial)
    return sorted(titles.values(),key=lambda row:(key(row["name"]),row["name"]))

def load(source,code):
    if source:
        return json.loads((source/(code+".json")).read_text(encoding="utf8"))
    url=f"https://github.com/niemasd/GameDB-{code}/releases/latest/download/{code}.titles.json"
    with urlopen(url,timeout=60) as r: b=r.read(4*1024*1024+1)
    if len(b)>4*1024*1024: raise ValueError("GameDB acima do limite")
    return json.loads(b)

def main():
    p=argparse.ArgumentParser(); p.add_argument("--local-dir",type=Path)
    a=p.parse_args()
    result={"schema":1,"availability":"metadata-only","source":"https://github.com/niemasd/GameDB",
        "attribution":"GameDB (Niema Moshiri); fontes originais listadas nos repositórios GameDB de cada plataforma, incluindo Redump; sem arquivos de jogos.","platforms":{}}
    for platform,code in PLATFORMS.items():
        rows=group(load(a.local_dir,code))
        result["platforms"][platform]=rows
        print(platform,len(rows),"títulos normalizados",sum(len(r["serials"]) for r in rows),"seriais")
    out=ROOT/"site/catalogo-gamedb.json"
    tmp=out.with_suffix(".tmp")
    tmp.write_text(json.dumps(result,ensure_ascii=False,separators=(",",":"))+"\n",encoding="utf8")
    tmp.replace(out)

if __name__=="__main__":main()
