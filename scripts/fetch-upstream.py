#!/usr/bin/env python3

import json
import subprocess
from pathlib import Path

root = Path(__file__).resolve().parents[1]
lock = json.loads((root / "upstream.lock.json").read_text())

for name, entry in lock.items():
    checkout = root / "upstream" / name
    commit = entry["commit"]

    if checkout.exists():
        actual = subprocess.check_output(
            ["git", "-C", str(checkout), "rev-parse", "HEAD"],
            text=True,
        ).strip()

        if actual != commit:
            raise SystemExit(
                f"Unexpected checkout in {checkout}. "
                f"Expected {commit}, got {actual}."
            )

        continue

    checkout.parent.mkdir(parents=True, exist_ok=True)

    subprocess.run(
        ["git", "clone", "--no-checkout", entry["url"], str(checkout)],
        check=True,
    )

    subprocess.run(
        ["git", "-C", str(checkout), "checkout", "--detach", commit],
        check=True,
    )
