"""Validate documentation links, pinned notice files and release metadata offline."""
import ast
from hashlib import sha256
from pathlib import Path
import re
import struct
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[1]
manifest = ET.parse(root / "packaging/bar-descriptor.xml")
version = ".".join(manifest.findtext("{*}" + tag) for tag in ("versionNumber", "buildId"))
files = set((root / "FILES.txt").read_text(encoding="utf8").splitlines())
for name in sorted(files):
    path = root / name
    if name.startswith("docs/screenshots/") and name.endswith(".png"):
        data = path.read_bytes()
        if not data.startswith(b"\x89PNG\r\n\x1a\n"):
            raise SystemExit(f"Invalid PNG header in {name}")
        offset = 8
        while offset < len(data):
            length, kind = struct.unpack_from(">I4s", data, offset)
            if kind in (b"eXIf", b"tEXt", b"zTXt", b"iTXt"):
                raise SystemExit(f"Review screenshot metadata in {name}")
            offset += length + 12
        if offset != len(data) or not data.endswith(b"IEND\xaeB`\x82"):
            raise SystemExit(f"Incomplete screenshot in {name}")
    if path.suffix == ".py":
        ast.parse(path.read_text(encoding="utf8"), filename=name)
    if path.suffix == ".md":
        body = path.read_text(encoding="utf8")
        if name in {"README.md", "README.zh-CN.md", "docs/BUILD.md"} and version not in body:
            raise SystemExit(f"Update {name} for {version}")
        for link in re.findall(r"\]\(([^)\s]+)\)", body):
            link = link.split("#", 1)[0]
            if not link or link.startswith(("https://", "http://")):
                continue
            target = (path.parent / link).resolve().relative_to(root).as_posix()
            if target not in files and not any(s.startswith(target + "/") for s in files):
                raise SystemExit(f"Missing tracked target {target} from {name}")

checked = set()
for line in (root / "licenses/SOURCES.sha256").read_text().splitlines():
    digest, name, source = line.split("  ")
    target = "licenses/" + name
    if target not in files or not source or target in checked:
        raise SystemExit(f"Check license inventory for {name}")
    if sha256((root / target).read_bytes()).hexdigest() != digest:
        raise SystemExit(f"License text changed for {name}")
    checked.add(target)
if not checked or checked != {s for s in files if s.startswith("licenses/") and s.endswith(".txt")}:
    raise SystemExit("License inventory is incomplete")
print(f"Checked project links, Python syntax, version {version} and {len(checked)} license texts")
