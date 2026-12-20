"""Offline pre-publication checks. Print categories and object IDs, never matched data."""
import argparse
from pathlib import Path
import re
import subprocess
from zipfile import ZipFile

REPO = Path(__file__).resolve().parents[1]
RULES = {
    "private key": rb"-----BEGIN [A-Z0-9 ]*PRIVATE KEY-----",
    "access token": rb"(?:gh[pousr]_[\w]{30}|github_pat_[\w]{30}|AKIA[A-Z0-9]{16}|sk-[a-zA-Z0-9_-]{36})",
    "credential literal": rb"""(?i)\b(?:password|passwd|secret|api[_-]?key|access[_-]?token)\s*[:=]\s*["'][^"'\r\n]{5,}["']""",
    # Exclude only the reserved example.com rejection test and the documented SDK layout.
    "URL credentials": rb"(?i)https?://(?!user:pass@example\.com/)[^\s/:@]+:[^\s/@]+@",
    "developer path": rb"(?:[a-zA-Z]:[\\/](?:Users|BlackBerry10)[\\/]|/root[/]|/home/[\w.-]+/|/mnt/(?!d/bbndk/)[a-z]/)",
}
BINARY = re.compile(rb"^(?:\x7fELF|MZ|PK\x03\x04|\x00asm)")
RISKY_NAME = re.compile(r"(?i)(?:^|/)(?:\.env(?:\..+)?|id_(?:rsa|ed25519)|.+\.(?:bar|csk|p12|pem|ppk|pfx|key|log|dmp|db|core))$")
PATTERNS = {k: re.compile(v) for k, v in RULES.items()}


def git(*args):
    return subprocess.check_output(["git", *args], cwd=REPO)


def scan(data, label, package=False):
    hits = []
    if not package and BINARY.match(data):
        hits.append("generated binary")
    for rule, pattern in PATTERNS.items():
        # A TLS library can contain the literal PEM marker as parsing code.
        if package and rule == "private key":
            if not re.search(pattern.pattern + rb"\s+[A-Za-z0-9+/]{48}", data):
                continue
        if pattern.search(data):
            hits.append(rule)
    if hits:
        print(label, ", ".join(hits))
    return len(hits)


def check(bar):
    files = git("ls-files", "-z", "-c", "-o", "--exclude-standard").decode().split("\0")[:-1]
    inventory = (REPO / "FILES.txt").read_text(encoding="utf8").splitlines()
    if sorted(files) != sorted(inventory):
        raise SystemExit("Inventory mismatch. Inspect git status and FILES.txt.")
    failures = 0
    for name in files:
        path = REPO / name
        if path.is_symlink() or not path.is_file() or RISKY_NAME.search(name):
            raise SystemExit("Unexpected type or sensitive filename in checkout")
        failures += scan(path.read_bytes(), name)

    objects = {}
    for row in git("rev-list", "--objects", "--all").splitlines():
        oid, _, name = row.partition(b" ")
        if RISKY_NAME.search(name.decode("utf8", "replace")):
            print(oid[:12].decode(), "sensitive filename in history")
            failures += 1
        objects[oid] = True
    batch = subprocess.run(["git", "cat-file", "--batch"], cwd=REPO,
                           input=b"\n".join(objects) + b"\n", stdout=subprocess.PIPE, check=True)
    offset = 0
    counts = {"blob": 0, "commit": 0, "tag": 0}
    for oid in objects:
        line = batch.stdout.index(b"\n", offset)
        actual, kind, size = batch.stdout[offset:line].split()
        if actual != oid:
            raise ValueError("Unexpected Git object order")
        offset = line + 1 + int(size) + 1
        kind = kind.decode()
        if kind in counts:
            counts[kind] += 1
            failures += scan(batch.stdout[line+1:offset-1], oid[:12].decode())
    print(f"Checked {len(files)} files and reachable Git objects {counts}")
    if bar:
        with ZipFile(bar) as package:
            for entry in package.infolist():
                failures += scan(package.read(entry), entry.filename, package=True)
            print(f"Checked {len(package.infolist())} package entries")
    if failures:
        raise SystemExit(f"Review {failures} findings before publication")
    print("No matches for configured patterns. Review third-party notices and identities manually.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bar", type=Path, help="Local, trusted BAR produced by this checkout")
    check(parser.parse_args().bar)
