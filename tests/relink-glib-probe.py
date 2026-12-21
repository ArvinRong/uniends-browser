"""Build a marked, ABI-compatible GLib archive for an offline relink test only."""
import argparse
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess

MARK = "UNIENDS_GLIB_RELINK_PROBE_V1"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="New, empty destination outside the dependency build")
    out = parser.parse_args().output.resolve()
    deps = Path(os.environ["BB10_DEPS"]).resolve()
    build = deps / "build/glib-qnx"
    archive = deps / "sysroot/lib/libglib-2.0.a"
    ar = Path(os.environ["BB10_TOOLCHAIN"]).resolve() / "bin/arm-blackberry-qnx8eabi-ar"
    rows = json.loads((build / "compile_commands.json").read_text())
    [row] = [item for item in rows if Path(item["output"]).name == "gstrfuncs.c.o"]
    source = (build / row["file"]).resolve()
    source.relative_to(deps / "deps")
    args = shlex.split(row["command"])
    # Only reuse flags from a trusted local Meson build. Drop all writes to
    # the original output and dependency files, even for a repeated test.
    if (Path(row["directory"]).resolve() != build or Path(args[1]).name != "qnx-compiler.py"
            or args[2] != "c" or args[-4:] != ["-o", row["output"], "-c", row["file"]]):
        raise ValueError("Unexpected GLib recipe")
    flags = args[3:args.index("-MD")]
    out.mkdir(parents=True, exist_ok=False)
    modified = out / source.name
    modified.write_bytes(source.read_bytes() + (
        '\n/* Local relink test only. */\n'
        'static const char probe[] __attribute__((used,retain)) = "' + MARK + '";\n'
    ).encode())
    obj = out / Path(row["output"]).name
    compiler = Path(__file__).resolve().parents[1] / "deps/recipes/qnx-compiler.py"
    subprocess.run(["python3", compiler, "c", *flags, f"-ffile-prefix-map={out}=/build/relink-test",
                    "-iquote", source.parent,
                    "-o", obj, "-c", modified], cwd=build, check=True)
    dest = out / archive.name
    shutil.copyfile(archive, dest)
    before = subprocess.check_output([ar, "t", dest]).splitlines()
    if before.count(obj.name.encode()) != 1:
        raise ValueError("Expected a single GLib member")
    subprocess.run([ar, "rsD", dest, obj], check=True)
    if subprocess.check_output([ar, "t", dest]).splitlines() != before:
        raise ValueError("Unexpected archive changes")
    if MARK.encode() not in subprocess.check_output([ar, "p", dest, obj.name]):
        raise ValueError("Missing marker")
    print(f"Local test only. Look for {MARK} in the modified engine and exclude it from releases.")


if __name__ == "__main__":
    main()
