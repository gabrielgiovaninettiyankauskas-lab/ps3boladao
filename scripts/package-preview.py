"""Check the installer produced by PS3DK and stage public release metadata."""
import hashlib
import json
from pathlib import Path
import os
import struct
import subprocess
import tempfile
import zipfile

root = Path(__file__).resolve().parents[1]
out = root / "release-out"
pkg = out / "PS3_BOLADAO_preview.pkg"
data = pkg.read_bytes()
assert data[:4] == b"\x7fPKG" and struct.unpack_from(">Q", data, 24)[0] == len(data)
checksum = hashlib.sha256(data).hexdigest()
assert pkg.with_suffix(".sha256").read_text().split()[0] == checksum
with tempfile.TemporaryDirectory() as work:
    tool = Path(os.environ["PS3_SDK_PATH"]) / "bin/pkg.exe"
    subprocess.run([str(tool), "-x", str(pkg)], cwd=work, check=True)
    contents = Path(work) / "UP0001-BOLD00001_00-PS3BOLADAO000001"
    assert b"04.03\0" in (contents / "PARAM.SFO").read_bytes()
    assert (contents / "ICON0.PNG").read_bytes() == (root / "native/build/package/ICON0.PNG").read_bytes()
    assert (contents / "USRDIR/EBOOT.BIN").read_bytes().startswith(b"SCE\0")
    assert len(list((contents / "USRDIR/covers").glob("*.argb"))) >= 3
versioned = out / "PS3_BOLADAO_0_4_3_preview.pkg"
versioned.write_bytes(data)
checksum_file = versioned.with_suffix(".sha256")
checksum_file.write_text(f"{checksum}  {versioned.name}\n", encoding="ascii")
archive = versioned.with_suffix(".zip")
with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as zip_out:
    for file in (versioned, checksum_file, root / "README.md", root / "CHANGELOG.md"):
        zip_out.write(file, file.name)
    zip_out.write(root / "native/README.md", "GUIA_PS3.md")
with zipfile.ZipFile(archive) as zipped:
    assert zipped.testzip() is None and zipped.read(versioned.name) == data
(root / "site/release.json").write_text(json.dumps({
    "version": "0.4.3", "public": True, "tag": "v0.4.3-preview",
    "pkg": versioned.name, "zip": archive.name, "sha256": checksum, "direct": True,
}, indent=2) + "\n", encoding="utf-8")
