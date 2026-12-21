"""Collect upstream license evidence from the pinned source build, for review."""
import argparse
from hashlib import sha256
import os
from pathlib import Path
import sys

repo = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(repo / "deps"))
from sources import pins

# Include the distribution's per-file copyright inventory for each .dsc.
# Additional upstream files preserve wording, exceptions and attribution rules.
extra = {
    "brotli": "LICENSE", "expat": "COPYING", "fontconfig": "COPYING",
    "freetype": "LICENSE.TXT docs/FTL.TXT docs/GPLv2.TXT",
    "glib-networking": "COPYING LICENSE_EXCEPTION", "glib2.0": "COPYING",
    "gmp": "COPYING COPYING.LESSERv3 COPYINGv2 COPYINGv3",
    "gnutls28": "LICENSE doc/COPYING.LESSER", "harfbuzz": "COPYING",
    # The ICU archive's LICENSE points outside its tree. Its distribution
    # copyright file carries the text. Do not follow that symlink.
    "icu": "", "libepoxy": "COPYING", "libffi": "LICENSE",
    "libgcrypt20": "COPYING.LIB LICENSES", "libgpg-error": "COPYING.LIB",
    "libidn2": "COPYING.LESSERv3 COPYING.unicode COPYINGv2",
    "libjpeg-turbo": "LICENSE.md README.ijg", "libpng1.6": "LICENSE",
    "libpsl": "LICENSE", "libsoup3": "COPYING", "libtasn1-6": "COPYING doc/COPYING.LESSER",
    "libunistring": "COPYING COPYING.LIB", "libwebp": "COPYING PATENTS",
    "libxkbcommon": "LICENSE", "libxml2": "Copyright",
    "nettle": "COPYING.LESSERv3 COPYINGv2 COPYINGv3", "nghttp2": "COPYING",
    "p11-kit": "COPYING", "pcre2": "LICENCE", "sqlite3": "LICENSE.md", "zlib": "LICENSE",
}


def package_notices(records):
    # The Windows step adds the project's own license and licenses/ for
    # both build routes. Keep every upstream path, sharing identical texts.
    groups = {}
    for name, data in sorted(records.items()):
        if name.startswith("project/"):
            continue
        data.decode("utf8")
        if b"\0" in data:
            raise ValueError(name)
        groups.setdefault(data, []).append(name)
    output = repo / "out/runtime/upstream-notices.txt"
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("wb") as stream:
        for data, names in groups.items():
            stream.write(("\n===== " + "\n      ".join(names) + " =====\n").encode())
            stream.write(data + b"\n")
    print(f"Upstream notice digest {sha256(output.read_bytes()).hexdigest()}")


def collect(directory=None, package=False):
    deps = Path(os.environ["BB10_DEPS"]) / "deps"
    wpe = Path(os.environ["BB10_WORK"]) / "wpewebkit-2.54.2"
    gcc = Path(os.environ["BB10_TOOLCHAIN"]).parent / "builder/src/gcc-9.3.0"
    records = {}

    def add(name, content):
        if not content.strip() or name in records:
            raise ValueError(name)
        records[name] = content

    def include(root, names):
        for name in names.split():
            path = (root / name).resolve(strict=True)
            path.relative_to(root.resolve())
            add(root.name + "/" + name, path.read_bytes())

    for entry in (repo / "licenses/SOURCES.sha256").read_text().splitlines():
        expected, filename, _ = entry.split("  ")
        data = (repo / "licenses" / filename).read_bytes()
        if sha256(data).hexdigest() != expected:
            raise ValueError(filename)
        add("project/licenses/" + filename, data)
    add("project/LICENSE", (repo / "LICENSE").read_bytes())
    include(wpe, "Source/WebCore/LICENSE-APPLE Source/JavaScriptCore/COPYING.LIB Source/ThirdParty/skia/LICENSE")
    for path in sorted((wpe / "Source").rglob("*")):
        if path.is_file() and path.name.upper().startswith(("LICENSE", "COPYING", "NOTICE", "PATENTS")):
            name = wpe.name + "/" + path.relative_to(wpe).as_posix()
            if name not in records:
                path.resolve(strict=True).relative_to(wpe.resolve())
                add(name, path.read_bytes())
    for path in sorted((wpe / "Source/ThirdParty/xdgmime/src").glob("*.[ch]")):
        # Several files begin with a separate editor-mode comment.
        path.resolve(strict=True).relative_to(wpe.resolve())
        blocks = path.read_bytes().split(b"*/")
        for block in blocks[:-1]:
            block = block.strip()
            if not block.startswith(b"/*"):
                break
            if b"Copyright" in block:
                add("xdgmime/" + path.name, block + b"*/")
                break
    include(gcc, "COPYING.RUNTIME COPYING3")
    covered = set()
    for name, digest in pins():
        if name.endswith(".dsc"):
            package, version = name.split("_")
            root = deps / (package + "-" + version.rsplit("-", 1)[0])
            include(root, "debian/copyright " + extra[package])
            covered.add(package)
        elif name.startswith("llvm-") and name.endswith(".orig.tar.xz"):
            root = deps / name.split(".orig")[0]
            for part in ("compiler-rt", "libcxx", "libcxxabi", "libunwind", "llvm"):
                include(root, part + "/LICENSE.TXT")
        elif name == "public-suffix-list-current.dat":
            data = (deps / name).read_bytes()
            if sha256(data).hexdigest() != digest:
                raise ValueError(name)
            add(name, b"\n".join(line for line in data.splitlines()[:12] if line.startswith(b"//")))
            add("MPL-2.0", Path("/usr/share/common-licenses/MPL-2.0").read_bytes())
        else:
            raise ValueError("Review new source: " + name)
    if covered != extra.keys():
        raise ValueError("Review source inventory: " + str(covered ^ extra.keys()))
    if package:
        package_notices(records)
    if directory is not None:
        directory.mkdir(parents=True, exist_ok=False)
        index = []
        for name, data in sorted(records.items()):
            path = directory / name
            path.resolve().relative_to(directory.resolve())
            path.parent.mkdir(parents=True, exist_ok=True)
            with path.open("xb") as stream:
                stream.write(data)
            index.append(f"{sha256(data).hexdigest()}  {name}\n")
        (directory / "SHA256SUMS").write_text("".join(index), encoding="utf8")
    output = repo / "out/third-party-evidence.txt"
    output.parent.mkdir(exist_ok=True)
    with output.open("wb") as stream:
        stream.write(b"Review material only. Includes optional code and build tools. See THIRD_PARTY_NOTICES.md.\n")
        for name, data in sorted(records.items()):
            stream.write(("\n===== " + name + "  " + sha256(data).hexdigest() + " =====\n").encode())
            stream.write(data + b"\n")
    print(f"Collected {len(records)} records including {len(covered)} distribution inventories into {output.name}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, help="Also save individual review records in a new directory")
    parser.add_argument("--package", action="store_true", help="Prepare the source build's upstream notice file")
    args = parser.parse_args()
    collect(args.directory, args.package)
