"""Collect upstream license evidence from the pinned source build, for review."""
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


def collect():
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

    include(wpe, "Source/WebCore/LICENSE-APPLE Source/JavaScriptCore/COPYING.LIB Source/ThirdParty/skia/LICENSE")
    for path in sorted((wpe / "Source").rglob("*")):
        if path.is_file() and path.name.upper().startswith(("LICENSE", "COPYING", "NOTICE", "PATENTS")):
            name = wpe.name + "/" + path.relative_to(wpe).as_posix()
            if name not in records:
                add(name, path.read_bytes())
    for path in sorted((wpe / "Source/ThirdParty/xdgmime/src").glob("*.[ch]")):
        header = path.read_bytes().split(b"*/", 1)[0]
        if b"Copyright" in header:
            add("xdgmime/" + path.name, header + b"*/")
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
    output = repo / "out/third-party-evidence.txt"
    output.parent.mkdir(exist_ok=True)
    with output.open("wb") as stream:
        stream.write(b"Review material only. Includes optional code and build tools. See THIRD_PARTY_NOTICES.md.\n")
        for name, data in sorted(records.items()):
            stream.write(("\n===== " + name + "  " + sha256(data).hexdigest() + " =====\n").encode())
            stream.write(data + b"\n")
    print(f"Collected {len(records)} records including {len(covered)} distribution inventories into {output.name}")


if __name__ == "__main__":
    collect()
