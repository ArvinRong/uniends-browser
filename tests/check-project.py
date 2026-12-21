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
patch = (root / "patches/wpewebkit-2.54.2-bb10.patch").read_text(encoding="utf8")
names = re.findall(r"^diff --git a/(\S+) b/", patch, re.M)
notices = (root / "licenses/WebKit-patch-notices.txt").read_text(encoding="utf8")
index = notices.split("\n----- H", 1)[0].split("Additional notice\n", 1)[1]
rows = [line.split("\t") for line in index.strip().splitlines()]
if sorted(names) != sorted(row[0] for row in rows):
    raise SystemExit("Update the per-file WebKit patch inventory")
headers = set(re.findall(r"^----- (H\d+) -----$", notices, re.M))
for path, label, dates, *changes in rows:
    if label not in headers | {"simdutf.txt", "upstream build rules", "project addition"} or not dates:
        raise SystemExit("Missing source attribution or snapshot date for " + path)
    if changes:
        section = patch.split("diff --git a/" + path + " b/", 1)[1].split("\ndiff --git ", 1)[0]
        if "+/* Modified for the Uniends Browser" not in section:
            raise SystemExit("Missing change notice for " + path)
print(f"Checked {len(names)} WebKit patch paths and {len(headers)} distinct source headers")
print(f"Checked project links, Python syntax, version {version} and {len(checked)} license texts")
