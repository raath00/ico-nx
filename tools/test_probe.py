"""Verify that the reader rejects missing files, broken ZIPs and forged metadata.

Fixtures contain no game data. Their accepted-source metadata deliberately
claims a retail image, so the boot ELF test must inspect the actual bytes.
"""
import json
from pathlib import Path
import subprocess
import sys
import zipfile

tool = str(Path(sys.argv[1]).resolve())
fixtures = Path(sys.argv[2]).resolve()
fixtures.mkdir(parents=True, exist_ok=True)


def rejected(path, reason=None):
    run = subprocess.run([tool, "probe", str(path)], capture_output=True, text=True)
    assert run.returncode == 1, (run.returncode, run.stdout, run.stderr)
    assert "Probe failed:" in run.stderr, run.stderr
    if reason:
        assert reason in run.stderr, run.stderr


rejected(fixtures / "missing.o2r")
broken = fixtures / "broken.o2r"
broken.write_bytes(b"PK\x03\x04truncated")
rejected(broken)

payload = b"\x7fELFsynthetic-invalid-game-data"
meta = {
    "format": "ico.o2r", "version": 1, "extractor": "ico-pc extract 1",
    "disc_id": "SCES-50760", "volume_sectors": 443216,
    "source": {
        "sha1": "1017b53f6e80f41f823369b0be1d8c69f7e16dc6", "size": 907706368,
        "accepted_by": "iso-sha1",
        "elf_sha1": "da3644c54c26fe760f3b6a591a5fc2eab396ed2b"
    },
    "entries": [{
        "path": "SCES_507.60", "name": "SCES_507.60;1", "lsn": 762,
        "size": len(payload), "date": [102, 1, 17, 6, 46, 18, 36],
        "data": "disc/SCES_507.60"
    }]
}
forged = fixtures / "forged.o2r"
with zipfile.ZipFile(forged, "w", compression=zipfile.ZIP_STORED) as archive:
    archive.writestr("meta.json", json.dumps(meta))
    archive.writestr("disc/SCES_507.60", payload)
rejected(forged, "Boot ELF SHA-1 mismatch")
print("Missing archive, truncated ZIP and forged ELF rejected")
