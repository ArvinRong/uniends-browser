"""Optional download step. Existing archives are checked and never overwritten."""
import argparse
from pathlib import Path
import shutil
import tempfile
from urllib.error import HTTPError
from urllib.request import urlopen

from sources import check, inputs


def obtain(package, file, digest):
    if file.suffix == '.dat':
        raise FileNotFoundError('Supply the pinned public suffix list first. See docs/DEPENDENCIES.md')
    prefix = package[:4] if package.startswith('lib') else package[0]
    for base in mirrors:
        for component in ('main', 'universe'):
            url = f'{base.rstrip("/")}/pool/{component}/{prefix}/{package}/{file.name}'
            print(url, flush=True)
            try:
                with tempfile.TemporaryDirectory(dir=file.parent) as tmp:
                    part = Path(tmp) / file.name
                    with urlopen(url, timeout=120) as response, part.open('wb') as out:
                        shutil.copyfileobj(response, out)
                    check(part, digest)
                    part.rename(file)
                    return
            except HTTPError as exc:
                if exc.code != 404:
                    raise
    raise FileNotFoundError(f'{file.name} missing from the mirror. Supply a matching snapshot via --mirror.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    parser.add_argument('--mirror', action='append', help='Ubuntu archive root, repeat to add fallback snapshots')
    parser.add_argument('--offline', action='store_true', help='Verify the complete local archive cache without downloading')
    args = parser.parse_args()
    # Ubuntu retires superseded source packages from the live pool. The
    # November snapshot still carries the pinned Expat revision, for example.
    # An explicit mirror list must stay exclusive for offline/private mirrors.
    mirrors = args.mirror or [
        'https://archive.ubuntu.com/ubuntu',
        'https://snapshot.ubuntu.com/ubuntu/20261101T000000Z',
    ]
    args.directory.mkdir(parents=True, exist_ok=True)
    inputs(args.directory, None if args.offline else obtain)
    print('Source cache verified')
