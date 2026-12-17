"""Refresh the metadata-only PS3 bibliography from the Wikidata platform report."""
import argparse
import json
import re
from html.parser import HTMLParser
from pathlib import Path
from urllib.request import Request, urlopen

REPORT = "https://www.wikidata.org/wiki/Wikidata:WikiProject_Video_games/Reports/Platform/PlayStation_3"
OUTPUT = Path(__file__).resolve().parents[1] / "site" / "catalogo-comercial.json"
ITEM = re.compile(r"/(?:wiki/(?:Special:EntityPage/)?|entity/)(Q[1-9][0-9]*)$")


class Report(HTMLParser):
    def __init__(self):
        super().__init__()
        self.column = 0
        self.active = None
        self.label = []
        self.items = {}

    def handle_starttag(self, tag, attrs):
        if tag == "tr":
            self.column = 0
        elif tag == "td":
            self.column += 1
        elif tag == "a" and self.column == 1:
            link = dict(attrs).get("href") or ""
            match = ITEM.fullmatch(link)
            if match:
                self.active = match[1]
                self.label = []

    def handle_data(self, data):
        if self.active:
            self.label.append(data)

    def handle_endtag(self, tag):
        if tag == "a" and self.active:
            label = " ".join("".join(self.label).split())
            if label and len(label) <= 220 and label != self.active:
                self.items.setdefault(self.active, label)
            self.active = None


def refresh(report_url, output):
    req = Request(report_url, headers={"User-Agent": "PS3BoladaoCatalog/1.0 (https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao)"})
    with urlopen(req, timeout=30) as response:
        html = response.read(16 * 1024 * 1024 + 1)
    if len(html) > 16 * 1024 * 1024:
        raise ValueError("Relatório maior que o limite")
    report = Report()
    report.feed(html.decode("utf-8"))
    if not 500 <= len(report.items) <= 10000:
        raise ValueError(f"Quantidade inesperada de registros: {len(report.items)}")
    rows = [{"id": id_, "name": title} for id_, title in sorted(report.items.items(), key=lambda pair: (pair[1].casefold(), pair[0]))]
    temporary = output.with_suffix(".tmp")
    temporary.write_text(json.dumps({"schema": 1, "source": report_url, "license": "CC0-1.0", "items": rows}, ensure_ascii=False, indent=2) + "\n", encoding="utf8")
    temporary.replace(output)
    print(f"{len(rows)} registros informativos do Wikidata: {output.name}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--retro", action="store_true")
    args = parser.parse_args()
    if args.retro:
        for suffix, filename in (("PlayStation", "catalogo-ps1.json"), ("PlayStation_2", "catalogo-ps2.json")):
            refresh(REPORT.rsplit("/", 1)[0] + "/" + suffix, OUTPUT.parent / filename)
    else:
        refresh(REPORT, OUTPUT)


if __name__ == "__main__":
    main()
