"""Check the release container and the runtime-loaded table definitions.

These are build-content checks, not a legal opinion or a general asset detector.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
devkitpro = Path(os.environ.get(
    'DEVKITPRO',
    'C:/devkitPro' if os.name == 'nt' else '/opt/devkitpro',
))
exe_suffix = '.exe' if os.name == 'nt' else ''

parser.add_argument(
    '--nm',
    default=str(devkitpro / 'devkitA64/bin' / f'aarch64-none-elf-nm{exe_suffix}'),
)
parser.add_argument(
    '--default-icon',
    type=Path,
    default=devkitpro / 'libnx/default_icon.jpg',
)
args = parser.parse_args()
binary = root / 'build/gpu-game-switch/ico-nx.nro'
elf = binary.with_name('ico_pc.elf')
data = binary.read_bytes()
assert data[0x10:0x14] == b'NRO0', 'Not an NRO'
asset_offset = struct.unpack_from('<I', data, 0x18)[0]
assert data[asset_offset:asset_offset + 4] == b'ASET', 'Missing NRO asset header'
icon_size = struct.unpack_from('<Q', data, asset_offset + 0x10)[0]
romfs_size = struct.unpack_from('<Q', data, asset_offset + 0x30)[0]
assert romfs_size == 0, 'Release unexpectedly embeds a RomFS'
icon_offset = struct.unpack_from('<Q', data, asset_offset + 0x08)[0]
icon = data[asset_offset + icon_offset:asset_offset + icon_offset + icon_size]
assert icon == args.default_icon.read_bytes(), 'Icon must match the libnx SDK default'

definitions = (root / 'upstream/ico-pc/port/data/gen/table_defs.c').read_text()
tables = re.findall(r'^[\w *]+[ *](\w+)\[[^;]+\];$', definitions, re.MULTILINE)
assert len(tables) == 75, 'Unexpected upstream table definitions: review the audit'
symbols = {}
for line in subprocess.check_output([args.nm, '-S', '--defined-only', '--format=posix', str(elf)],
                                    text=True).splitlines():
    fields = line.split()
    if len(fields) >= 4:
        symbols[fields[0]] = fields[1]
for name in tables:
    assert symbols.get(name) in ('B', 'b'), f'{name} must be uninitialised BSS'
report = {
    'version': (root / 'VERSION').read_text().strip(),
    'nro_bytes': len(data),
    'nro_sha256': hashlib.sha256(data).hexdigest(),
    'embedded_romfs_bytes': romfs_size,
    'embedded_icon_bytes': icon_size,
    'embedded_icon_source': 'Verified byte-for-byte against libnx/default_icon.jpg',
    'runtime_loaded_table_arrays_in_bss': len(tables),
    'data_source': 'External private ico.o2r; game/boot.c calls ico_tables_load_vfs',
    'scope': 'NRO container and table-symbol checks; preserve dependency licences separately',
}
(root / 'build/nro-content-audit.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report))
