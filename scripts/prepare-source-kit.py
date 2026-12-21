"""Assemble an offline source review kit from a clean, trusted Git checkout."""
from hashlib import sha256
import io
import os
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile

repo = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(repo / "deps"))
import sources


def git(*args):
    return subprocess.check_output(["git", *args], cwd=repo)


def main():
    rev = git("rev-parse", "HEAD").decode().strip()
    if git("status", "--porcelain"):
        raise SystemExit("Commit or isolate changes before preparing corresponding source.")
    subprocess.run([sys.executable, "tests/check-project.py"], cwd=repo, check=True)
    subprocess.run([sys.executable, "tests/check-public-tree.py"], cwd=repo, check=True)
    dist = Path(os.environ["BB10_SOURCES"])
    gnu = Path(os.environ["BB10_GNU_SOURCES"])
    inputs = {}

    def collect(file, digest):
        inputs["dist/ubuntu/" + file.name] = (file, digest)

    sources.inputs(dist, verified=collect)
    digest, name = (repo / "patches/upstream.sha256").read_text().split()
    inputs["dist/" + name] = (Path(os.environ["WPE_ARCHIVE"]), digest)
    for line in (repo / "deps/gnu.sha256").read_text().splitlines():
        digest, name = line.split()
        inputs["dist/gnu/" + name] = (gnu / name, digest)
    ca = next(row.split()[0] for row in (repo / "packaging/runtime.sha256").read_text().splitlines()
              if row.endswith("  native/assets/test-ca.pem"))
    inputs["dist/cacert-2026-10-20.pem"] = (Path(os.environ["BB10_CA_BUNDLE"]), ca)
    # Never recurse into the SDK, compiler prefix, sysroot, source cache or output directory.
    out = repo / "out"
    out.mkdir(exist_ok=True)
    dest = out / ("source-review-" + rev[:12] + ".tar")
    if dest.exists():
        raise SystemExit("Output already exists: " + dest.name)
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        archive = Path(tmp) / "review.tar"
        # Read project bytes from the commit even on a host with Git line-ending conversion.
        members = {}
        with tarfile.open(archive, "w") as tar:
            def append(label, data, mode=0o644):
                info = tarfile.TarInfo(label)
                info.size = len(data)
                info.mode = mode
                tar.addfile(info, io.BytesIO(data))
                members[label] = sha256(data).hexdigest()

            with tarfile.open(fileobj=io.BytesIO(git("archive", "--format=tar", rev))) as project:
                for f in project:
                    if f.isdir():
                        continue
                    if not f.isfile():
                        raise ValueError(f.name)
                    append("project/" + f.name, project.extractfile(f).read(), f.mode & 0o755)
            expected = {"project/" + s for s in (repo / "FILES.txt").read_text().splitlines()}
            if expected != members.keys():
                raise ValueError("Project inventory mismatch")
            append("REVISION", (rev + "\n").encode())
            for label, (file, digest) in sorted(inputs.items()):
                if file.is_symlink() or not file.is_file():
                    raise ValueError(label)
                sources.check(file, digest)
                info = tarfile.TarInfo(label)
                info.size = file.stat().st_size
                with file.open("rb") as stream:
                    tar.addfile(info, stream)
                members[label] = digest
            append("SHA256SUMS", "".join(f"{h}  {n}\n" for n, h in sorted(members.items())).encode())
        with tarfile.open(archive) as tar:
            for entry in tar:
                h = sha256()
                with tar.extractfile(entry) as stream:
                    for chunk in iter(lambda: stream.read(1024 * 1024), b""):
                        h.update(chunk)
                if h.hexdigest() != members.pop(entry.name):
                    raise ValueError(entry.name)
        if members or git("rev-parse", "HEAD").decode().strip() != rev:
            raise ValueError("Archive incomplete or revision changed")
        archive.rename(dest)
    print(f"Local review only: {dest.name}, {len(inputs)} external inputs. See docs/RELINKING.md.")


if __name__ == "__main__":
    main()
