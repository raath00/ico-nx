#!/usr/bin/env python3

import hashlib
import json
import platform
import subprocess
import tempfile
from pathlib import Path
from urllib.parse import urlparse


ROOT = Path(__file__).resolve().parents[1]
LOCK = json.loads((ROOT / "gpu/dependencies.json").read_text())


def run(*args, **kwargs):
    subprocess.run(args, check=True, **kwargs)


def github_repo(url):
    return urlparse(url).path.strip("/")


def verify(path, expected):
    digest = hashlib.sha256()

    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            digest.update(chunk)

    if digest.hexdigest() != expected:
        raise SystemExit(f"SHA256 mismatch: {path}")

    print(f"Verified SHA256: {path.name}")


def ensure_archive(path, expected, download):
    path.parent.mkdir(parents=True, exist_ok=True)

    if path.exists():
        verify(path, expected)
        return

    with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
        partial = Path(tmp) / path.name
        download(partial)
        verify(partial, expected)
        partial.replace(path)


def setup_mesa():
    mesa = LOCK["mesa_switch"]
    archive = ROOT / "build/mesa-switch-audit/mesa.zip"
    destination = ROOT / "build/mesa-switch-audit/artifact"

    def download(path):
        endpoint = (
            f"repos/{github_repo(mesa['repository'])}"
            f"/actions/artifacts/{mesa['artifact_id']}/zip"
        )

        with path.open("wb") as output:
            run("gh", "api", endpoint, stdout=output)

    ensure_archive(archive, mesa["artifact_sha256"], download)

    destination.mkdir(parents=True, exist_ok=True)
    run("unzip", "-oq", archive, "-d", destination)

    sdk = ROOT / mesa["local_sdk"]

    if not (sdk / "lib/libvulkan.a").is_file():
        raise SystemExit("Mesa Switch SDK extraction failed")


def setup_dxc():
    dxc = LOCK["dxc_build_tool"]
    archive = ROOT / "build/dxc" / dxc["linux_archive"]
    destination = ROOT / "build/dxc/sdk"

    def download(path):
        run(
            "gh", "release", "download", dxc["tag"],
            "-R", github_repo(dxc["repository"]),
            "-p", dxc["linux_archive"],
            "-D", path.parent,
        )

    ensure_archive(archive, dxc["linux_sha256"], download)

    destination.mkdir(parents=True, exist_ok=True)
    run("tar", "-xzf", archive, "-C", destination)

    executable = ROOT / dxc["linux_executable"]
    run(executable, "--version")


def setup_rust():
    rust = LOCK["rust"]
    toolchain = f"nightly-{rust['distribution_date']}"
    destination = ROOT / "build/rust-nvk"

    run(
        "rustup", "toolchain", "install", toolchain,
        "--profile", "minimal",
        "--target", rust["target"],
    )

    actual = subprocess.check_output(
        ["rustc", f"+{toolchain}", "--version"],
        text=True,
    ).strip()

    if actual != f"rustc {rust['version']}":
        raise SystemExit(f"Unexpected Rust version: {actual}")

    destination.mkdir(parents=True, exist_ok=True)

    run(
        "rustc", f"+{toolchain}",
        "--target", rust["target"],
        "--crate-type", "staticlib",
        "--crate-name", "ico_nx_rust_runtime",
        "-C", "opt-level=2",
        ROOT / rust["runtime_source"],
        "-o", destination / "libico_nx_rust_runtime.a",
    )


def main():
    if platform.system() != "Linux":
        raise SystemExit("This setup script requires Linux")

    if platform.machine() != "x86_64":
        raise SystemExit("The pinned Linux DXC requires an x86-64 host")

    setup_mesa()
    setup_dxc()
    setup_rust()

    print("Linux GPU dependencies are ready.")


if __name__ == "__main__":
    main()
