"""Check the contents of a local BAR against the descriptor and staged inputs."""
import argparse
from hashlib import sha256
from pathlib import Path
import xml.etree.ElementTree as ET
from zipfile import ZipFile

IMF_MARKERS = (b'libinput_client.so', b'imf_client_init', b'ictrl_open_session',
               b'ictrl_close_session', b'ictrl_dispatch_event')
ENGINE = 'native/lib/libWPEWebKit-2.0.so.1'


def check(bar, repo, full=False, no_direct_imf=False):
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
            if no_direct_imf and any(s in payload for s in IMF_MARKERS):
                raise ValueError(f'Direct IMF reference in {entry}')
            if full and not no_direct_imf and entry == ENGINE:
                if not all(s in payload for s in IMF_MARKERS):
                    raise ValueError('Expected the regular engine with direct IMF. '
                                     'Use --no-direct-imf only for an intentional input experiment.')
            if payload != (stage / asset.attrib["path"]).read_bytes():
                raise ValueError(f"Staging mismatch for {entry}")
            if entry.endswith((".so", ".so.0", ".so.1")) or asset.get("type") == "Qnx/Elf":
                if not payload.startswith(b"\x7fELF\x01\x01") or payload[18:20] != b"\x28\x00":
                    raise ValueError(f"Expected ARM32 ELF for {entry}")
        if sorted(entries) != sorted(expected):
            raise ValueError("Unexpected, missing or duplicate package members")
        notices = package.read('native/assets/THIRD-PARTY-NOTICES.txt')
        for path in [repo / 'LICENSE', repo / 'packaging/credits.txt', *sorted((repo / 'licenses').glob('*.txt'))]:
            if path.read_bytes() not in notices:
                raise ValueError(f'Missing notice {path.name}')
        if full:
            digest, name = (repo / 'packaging/notices.sha256').read_text().split()
            upstream = (repo / 'out/runtime' / name).read_bytes()
            if sha256(upstream).hexdigest() != digest or not notices.endswith(upstream):
                raise ValueError('Missing or changed upstream notices')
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
    mode = 'experimental without direct IMF' if no_direct_imf else ('direct IMF' if full else 'IMF unchecked')
    print(f"Verified {version}, {len(entries)} entries, {mode}, SHA-256 {sha256(bar.read_bytes()).hexdigest()}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bar", type=Path)
    parser.add_argument('--full', action='store_true', help='Require the complete source-build notice inventory')
    parser.add_argument('--no-direct-imf', action='store_true', help='Reject references to the direct input service')
    args = parser.parse_args()
    check(args.bar, Path(__file__).resolve().parents[1], args.full, args.no_direct_imf)
