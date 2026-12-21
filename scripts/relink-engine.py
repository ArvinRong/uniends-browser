"""Replay the trusted local WPE link with replacement archives in a new directory."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="New directory outside the build")
    parser.add_argument("archives", type=Path, nargs="+", help="Replacement .a files with original basenames")
    args = parser.parse_args()
    build = Path(os.environ["BB10_WORK"]).resolve() / "build"
    compiler = Path(os.environ["BB10_TOOLCHAIN"]).resolve() / "bin/arm-blackberry-qnx8eabi-gcc"
    rule = "CXX_SHARED_LIBRARY_LINKER__WebKit_Release"
    result = subprocess.check_output(["ninja", "-t", "compdb", "-x", rule], cwd=build)
    [row] = [entry for entry in json.loads(result) if entry["output"].startswith("lib/libWPEWebKit-2.0.so.")]
    command = shlex.split(row["command"])
    if (command[:3] != [":", "&&", str(compiler)] or
            command[-4:] != ["-o", row["output"], "&&", ":"]):
        raise SystemExit("Unexpected WPE link rule. Inspect the local Ninja build.")
    flags = command[3:-4]
    replacements = {}
    for file in args.archives:
        if not file.is_file() or file.suffix != ".a" or file.name in replacements:
            raise SystemExit(f"Expected unique archive names: {file}")
        indexes = [i for i, flag in enumerate(flags) if Path(flag).name == file.name and flag.startswith("/")]
        if not indexes:
            raise SystemExit(f"Archive is not an explicit input: {file.name}")
        for index in indexes:
            flags[index] = str(file.resolve())
        replacements[file.name] = hashlib.sha256(file.read_bytes()).hexdigest()
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=False)
    target = out / "libWPEWebKit-2.0.so.1"
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        work = Path(tmp)
        rsp = work / "link.rsp"
        rsp.write_text("\n".join(shlex.quote(flag) for flag in flags) + "\n")
        link_map = work / "link.map"
        subprocess.run([compiler, "@" + str(rsp), "-Wl,-Map=" + str(link_map),
                        "-o", work / "engine.so"], cwd=build, check=True)
        members = set()
        with link_map.open(errors="replace") as stream:
            for line in stream:
                if ".a(" not in line or "):(" not in line:
                    continue
                match = re.search(r"([^/\s()]+\.a)\(([^)]+)\):\(", line)
                if match:
                    members.add(match.groups())
        used = {lib for lib, obj in members}
        if not replacements.keys() <= used:
            raise SystemExit(f"No retained member for {replacements.keys() - used}")
        if "libcS.a" in used:
            raise SystemExit("SDK libcS.a still contributes sections. Review link inputs.")
        subprocess.run([compiler.with_name("arm-blackberry-qnx8eabi-strip"),
                        "--strip-unneeded", "-o", target, work / "engine.so"], check=True)
    (out / "members.tsv").write_text("".join(f"{a}\t{b}\n" for a, b in sorted(members)))
    (out / "replacements.sha256").write_text("".join(f"{h}  {n}\n" for n, h in replacements.items()))
    print(hashlib.sha256(target.read_bytes()).hexdigest(), target.name)


if __name__ == "__main__":
    main()
