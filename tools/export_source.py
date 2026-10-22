"""Create an explicitly allowlisted source tree and ZIP, without private data."""
import hashlib
import json
from pathlib import Path
import zipfile

root = Path(__file__).resolve().parents[1]
version = (root / 'VERSION').read_text().strip()
destination = root / 'dist/source' / f'ico-nx-{version}'
allowed_extensions = {'', '.c', '.h', '.hlsli', '.cmake', '.py', '.ps1', '.sh', '.rs', '.txt', '.md', '.rst', '.json'}
files = {}
for line in (root / 'tools/source-files.txt').read_text().splitlines():
    line = line.strip()
    if not line or line.startswith('#'):
        continue
    original, separator, renamed = line.partition(' => ')
    source = root / original
    if separator and not source.exists():
        source = root / renamed  # The exported tree already has the public README.
    candidates = sorted(source.rglob('*')) if original.endswith('/') else [source]
    for file in candidates:
        if not file.is_file():
            continue
        relative = Path(renamed) if separator else file.relative_to(root)
        assert not relative.is_absolute() and '..' not in relative.parts, str(relative)
        assert file.resolve().is_relative_to(root) and not file.is_symlink(), str(file)
        assert relative.parts[0] not in ('build', 'dist', 'data', 'upstream', '.git'), str(relative)
        assert file.suffix in allowed_extensions, str(file)
        content = file.read_bytes()
        assert len(content) <= 256 * 1024, str(file)
        content.decode('utf-8-sig')  # text only; reject binary disguised by extension
        assert not content.startswith((b'\x7fELF', b'MZ', b'PK\x03\x04')), str(file)
        assert relative not in files, str(relative)
        files[relative] = file
    assert source.exists(), f'Missing allowed source: {original}'

destination.mkdir(parents=True, exist_ok=True)
expected = set(files) | {Path('SOURCE-MANIFEST.json')}
existing = {p.relative_to(destination) for p in destination.rglob('*') if p.is_file()}
assert existing <= expected, f'Unexpected files in source tree: {existing - expected}'
manifest = []
for relative, file in sorted(files.items()):
    target = destination / relative
    target.parent.mkdir(parents=True, exist_ok=True)
    # Git text blobs and checked-out scripts use LF on every host. Hash the
    # exported bytes so the manifest also verifies after a fresh clone.
    target.write_bytes(file.read_bytes().replace(b'\r\n', b'\n'))
    manifest.append({'file': relative.as_posix(), 'bytes': target.stat().st_size,
                     'sha256': hashlib.sha256(target.read_bytes()).hexdigest()})
(destination / 'SOURCE-MANIFEST.json').write_text(json.dumps({
    'version': version, 'source_only': True, 'files': manifest,
    'excluded': ['game data', 'disc images', 'NRO/ELF binaries', 'device logs', 'saves',
                 'shader caches', 'upstream checkout', 'historical preview/test apps'],
}, indent=2) + '\n', newline='\n')
archive = Path(str(destination) + '.zip')
with zipfile.ZipFile(archive, 'w', compression=zipfile.ZIP_DEFLATED) as output:
    for relative in sorted(expected):
        output.write(destination / relative, relative.as_posix())
with zipfile.ZipFile(archive) as output:
    assert output.testzip() is None
    assert set(output.namelist()) == {p.as_posix() for p in expected}
print(json.dumps({'source_directory': str(destination), 'zip': str(archive),
                  'files': len(expected), 'bytes': archive.stat().st_size,
                  'sha256': hashlib.sha256(archive.read_bytes()).hexdigest()}))
