"""Check the contents of a local BAR against the descriptor and staged inputs."""
import argparse
from hashlib import sha256
from pathlib import Path
import xml.etree.ElementTree as ET
from zipfile import ZipFile


def check(bar, repo):
    stage = repo / "out" / "stage"
    descriptor = ET.parse(repo / "packaging" / "bar-descriptor.xml")
    version = ".".join(descriptor.findtext("{*}" + key) for key in ("versionNumber", "buildId"))
    with ZipFile(bar) as package:
        entries = package.namelist()
        expected = {"META-INF/MANIFEST.MF", "native/bar-descriptor.xml", "native/assets/.assets.index"}
        for asset in descriptor.findall("{*}asset"):
            entry = "native/" + asset.text
            expected.add(entry)
            payload = package.read(entry)
            if payload != (stage / asset.attrib["path"]).read_bytes():
                raise ValueError(f"Staging mismatch for {entry}")
            if entry.endswith((".so", ".so.0", ".so.1")) or asset.get("type") == "Qnx/Elf":
                if not payload.startswith(b"\x7fELF\x01\x01") or payload[18:20] != b"\x28\x00":
                    raise ValueError(f"Expected ARM32 ELF for {entry}")
        if sorted(entries) != sorted(expected):
            raise ValueError("Unexpected, missing or duplicate package members")
        manifest = package.read("META-INF/MANIFEST.MF").decode().splitlines()
        if f"Application-Version: {version}" not in manifest:
            raise ValueError("Wrong application version")
        packaged = ET.fromstring(package.read("native/bar-descriptor.xml"))
        for tag in ("id", "name", "versionNumber", "buildId", "author"):
            if descriptor.findtext("{*}" + tag) != packaged.findtext("{*}" + tag):
                raise ValueError(f"Unexpected {tag} in packaged descriptor")
        bad_file = package.testzip()
        if bad_file:
            raise ValueError(f"CRC failed for {bad_file}")
    print(f"Verified {version}, {len(entries)} entries, SHA-256 {sha256(bar.read_bytes()).hexdigest()}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bar", type=Path)
    check(parser.parse_args().bar, Path(__file__).resolve().parents[1])
