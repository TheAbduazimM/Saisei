"""Download and extract official VideoLAN libVLC (Windows x64) binaries.

Fetches the latest stable `VideoLAN.LibVLC.Windows` package from NuGet so the
video player runs out of the box with full format & codec support without
requiring a separate system-wide VLC installation.
"""

from __future__ import annotations

import json
import os
import platform
import shutil
import sys
import tempfile
import urllib.request
import zipfile
from pathlib import Path

NUGET_INDEX_URL = (
    "https://api.nuget.org/v3-flatcontainer/videolan.libvlc.windows/index.json"
)
NUGET_PKG_URL_TEMPLATE = (
    "https://api.nuget.org/v3-flatcontainer/videolan.libvlc.windows/"
    "{version}/videolan.libvlc.windows.{version}.nupkg"
)


def get_target_arch() -> str:
    machine = platform.machine().lower()
    if machine in ("amd64", "x86_64"):
        return "x64"
    if machine in ("x86", "i386", "i686"):
        return "x86"
    return "x64"


def fetch_latest_stable_version() -> str:
    with urllib.request.urlopen(NUGET_INDEX_URL, timeout=30) as resp:
        data = json.loads(resp.read().decode("utf-8"))
    versions: list[str] = data.get("versions", [])
    stable = [v for v in versions if "-" not in v]
    if not stable:
        if not versions:
            raise RuntimeError("No versions found for VideoLAN.LibVLC.Windows")
        return versions[-1]
    return stable[-1]


def install_libvlc(target_dir: Path, force: bool = False) -> Path:
    libvlc_dll = target_dir / "libvlc.dll"
    plugins_dir = target_dir / "plugins"
    if libvlc_dll.exists() and plugins_dir.exists() and not force:
        print(f"libVLC already installed at: {target_dir}")
        return target_dir

    arch = get_target_arch()
    version = fetch_latest_stable_version()
    url = NUGET_PKG_URL_TEMPLATE.format(version=version)
    print(f"Downloading VideoLAN.LibVLC.Windows {version} ({arch})...")

    with tempfile.TemporaryDirectory() as tmp:
        nupkg_path = Path(tmp) / f"libvlc-{version}.nupkg"
        urllib.request.urlretrieve(url, nupkg_path)

        prefix = f"build/{arch}/"
        if target_dir.exists():
            shutil.rmtree(target_dir)
        target_dir.mkdir(parents=True, exist_ok=True)

        extracted = 0
        with zipfile.ZipFile(nupkg_path, "r") as zf:
            for member in zf.infolist():
                name = member.filename.replace("\\", "/")
                if not name.startswith(prefix) or member.is_dir():
                    continue
                rel_path = name[len(prefix) :]
                if not rel_path or rel_path.startswith("/") or ".." in rel_path.split("/"):
                    continue
                dest = target_dir / rel_path
                dest.parent.mkdir(parents=True, exist_ok=True)
                with zf.open(member, "r") as src, open(dest, "wb") as dst:
                    shutil.copyfileobj(src, dst)
                extracted += 1

    if not libvlc_dll.exists():
        raise RuntimeError(f"Extraction finished but {libvlc_dll} was not found.")

    print(f"Successfully extracted {extracted} libVLC files to: {target_dir}")
    return target_dir


def main() -> int:
    force = "--force" in sys.argv
    project_root = Path(__file__).resolve().parent
    target_dir = project_root / "libvlc"
    try:
        install_libvlc(target_dir, force=force)
        return 0
    except Exception as exc:
        print(f"Error installing libVLC: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
