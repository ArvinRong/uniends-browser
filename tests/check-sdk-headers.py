"""Check the whole SDK include tree, allowing unrelated files added by binutils."""
from pathlib import Path
import sys


def check(source, staged):
    if not source.is_dir() or not staged.is_dir() or source.samefile(staged):
        raise SystemExit("Expected separate SDK and staged include directories")
    count = 0
    for path in source.rglob('*'):
        if not path.is_file():
            continue
        relative = path.relative_to(source)
        target = staged / relative
        if not target.is_file() or path.samefile(target) or path.read_bytes() != target.read_bytes():
            raise SystemExit(f"Missing, linked or modified SDK header: {relative}")
        count += 1
    if not count:
        raise SystemExit("Empty SDK include tree")
    print(f"Checked {count} unmodified SDK files")


if __name__ == '__main__':
    check(*(Path(arg) for arg in sys.argv[1:]))
