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
    assert b"01.03\0" in (contents / "PARAM.SFO").read_bytes()
    assert (contents / "USRDIR/EBOOT.BIN").read_bytes().startswith(b"SCE\0")
    assert len(list((contents / "USRDIR/covers").glob("*.argb"))) >= 3
archive = out / "PS3_BOLADAO_preview.zip"
with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as zip_out:
    for file in (pkg, pkg.with_suffix(".sha256"), root / "README.md", root / "CHANGELOG.md"):
        zip_out.write(file, file.name)
with zipfile.ZipFile(archive) as zipped:
    assert zipped.testzip() is None and zipped.read(pkg.name) == data
(root / "site/release.json").write_text(json.dumps({
    "version": "0.1.3", "public": True, "tag": "v0.1.3-preview",
    "pkg": pkg.name, "zip": archive.name, "sha256": checksum,
}, indent=2) + "\n", encoding="utf-8")
