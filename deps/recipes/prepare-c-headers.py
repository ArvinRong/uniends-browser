"""Read-only preflight for the QNX headers used with the Clang compatibility layer."""
from hashlib import sha256
from pathlib import Path
import os

deps = Path(__file__).resolve().parents[1]
include = Path(os.environ['BB10_TOOLCHAIN']) / 'include'
if (Path(os.environ['BB10_DEPS']) / 'c-overlay').exists():
    raise SystemExit("Choose a fresh BB10_DEPS without an old c-overlay directory")
for line in (deps / 'sdk-headers.sha256').read_text(encoding='ascii').splitlines():
    expected, name = line.split()
    header = include / name
    if not header.is_file() or sha256(header.read_bytes()).hexdigest() != expected:
        raise SystemExit(f"Expected original BB10 SDK 10.3.1.995 header {name}. "
                         "Rebuild in a fresh BB10_TOOLCHAIN prefix.")
