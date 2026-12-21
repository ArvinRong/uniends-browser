"""Resolve pinned Ubuntu source packages, including all .dsc sidecars."""
from pathlib import Path
import hashlib
import re


def pins():
    for row in Path(__file__).with_name('sources.sha256').read_text().splitlines():
        digest, name = row.split()
        yield name, digest


def check(file, expected):
    sha = hashlib.sha256()
    with file.open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            sha.update(chunk)
    if sha.hexdigest() != expected:
        raise ValueError('Wrong SHA256: ' + file.name)


def inputs(folder, obtain=None, *, verified=None):
    """Always verify the pinned .dsc before trusting its filenames and digests."""
    def require(package, name, digest):
        if not re.fullmatch(r'[a-zA-Z0-9][a-zA-Z0-9+_.~-]*', name):
            raise ValueError(name)
        file = folder / name
        if obtain and not file.exists():
            obtain(package, file, digest)
        check(file, digest)
        if verified:
            verified(file, digest)
        return file

    for name, digest in pins():
        package = name.partition('_')[0]
        file = require(package, name, digest)
        if not name.endswith('.dsc'):
            continue
        data = file.read_text().split('Checksums-Sha256:\n')[1].split('\n-----')[0]
        payloads = re.findall(r'^ ([a-f0-9]{64}) +\d+ +(\S+)$', data, re.M)
        if not payloads:
            raise ValueError('Missing checksums for ' + name)
        for asset_hash, asset in payloads:
            require(package, asset, asset_hash)
