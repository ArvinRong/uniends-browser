"""Verify the ARM runtime and the symbols resolved by the Cascades host."""
import argparse
from pathlib import Path
import re
import subprocess

ENGINE = 'libWPEWebKit-2.0.so.1'
CHILDREN = ('WPEWebProcess', 'WPENetworkProcess', 'libWPEInjectedBundle.so')
# System libraries in the BB10 10.3.3 runtime plus our two packaged libraries.
ALLOWED = {'libintl.so.1', 'libiconv.so.1', 'libclipboard.so.1', 'libscreen.so.1',
           'libm.so.2', 'libsocket.so.3', 'libc.so.3', 'libp11-kit.so.0', ENGINE}


def check(directory, direct_imf=None):
    for name in (ENGINE, *CHILDREN):
        file = directory / name
        with file.open('rb') as stream:
            header = stream.read(20)
        if header[:6] != b'\x7fELF\x01\x01' or header[18:20] != b'\x28\x00':
            raise ValueError(f'{file} is not an ARM32 little-endian ELF')
        if name in ('WPEWebProcess', 'WPENetworkProcess'):
            segments = subprocess.check_output(['readelf', '-lW', file], text=True)
            if header[16:18] != b'\x02\x00' or '[Requesting program interpreter: /usr/lib/ldqnx.so.2]' not in segments:
                raise ValueError(f'{file} needs a BB10 executable and QNX loader')
        dynamic = subprocess.check_output(['readelf', '-dW', file], text=True)
        deps = set(re.findall(r'\(NEEDED\).*?\[(.*?)\]', dynamic))
        required = {ENGINE} if name in CHILDREN else {'libp11-kit.so.0', 'libscreen.so.1'}
        if deps - ALLOWED or required - deps:
            raise ValueError(f'{name} unexpected {deps - ALLOWED}, missing {required - deps}')
        if '(RPATH)' in dynamic or '(RUNPATH)' in dynamic:
            raise ValueError(f'{name} contains a library search path')
    source = Path(__file__).resolve().parents[1] / 'src' / 'modern-cascades-host.cpp'
    imports = set(re.findall(r'dlsym\(\s*library\s*,\s*"(bb10_\w+)"', source.read_text()))
    symbols = subprocess.check_output(['nm', '-D', '--defined-only', directory / ENGINE], text=True)
    exports = {line.split()[-1].split('@')[0] for line in symbols.splitlines() if line.strip()}
    if not imports or imports - exports:
        raise ValueError(f'Check browser bridge exports {sorted(imports - exports)}')
    if direct_imf:
        markers = (b'libinput_client.so', b'imf_client_init', b'ictrl_open_session',
                   b'ictrl_close_session', b'ictrl_dispatch_event')
        data = (directory / ENGINE).read_bytes()
        if any((item in data) != (direct_imf == 'ON') for item in markers):
            raise ValueError(f'Engine does not match BB10_DIRECT_IMF={direct_imf}')
        print(f'Checked direct IMF references for {direct_imf}')
    print(f'Checked four ARM32 ELFs and {len(imports)} dynamic browser interfaces')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    parser.add_argument('--direct-imf', choices=('ON', 'OFF'))
    args = parser.parse_args()
    check(args.directory, args.direct_imf)
