"""Check archived Ubuntu source bundles before extracting them into a new tree."""
from sources import inputs, pins
import os
from pathlib import Path
import subprocess
import tempfile

archives = Path(os.environ['BB10_SOURCES']).resolve()
dest = Path(os.environ['BB10_DEPS']).resolve() / 'deps'
dest.mkdir(parents=True, exist_ok=True)
inputs(archives)

for name, _ in pins():
    if name.endswith('.dat'):
        (dest / name).write_bytes((archives / name).read_bytes())
    elif name.startswith('llvm-') and name.endswith('.tar.xz'):
        llvm = name.split('.orig')[0]
        if not (dest / llvm).exists():
            with tempfile.TemporaryDirectory(dir=dest) as tmp:
                subprocess.run(['tar', '-xJf', archives / name, '-C', tmp,
                                *(llvm + '/' + part for part in
                                  ('cmake', 'compiler-rt', 'libcxx', 'libcxxabi',
                                   'libunwind', 'llvm', 'runtimes'))], check=True)
                (Path(tmp) / llvm).rename(dest / llvm)
    elif name.endswith('.dsc'):
        directory = name.split('_')[0] + '-' + name.split('_')[1].rsplit('-', 1)[0]
        if not (dest / directory).exists():
            with tempfile.TemporaryDirectory(dir=dest) as tmp:
                subprocess.run(['dpkg-source', '--no-check', '-x', archives / name,
                                directory], cwd=tmp, check=True)
                (Path(tmp) / directory).rename(dest / directory)
