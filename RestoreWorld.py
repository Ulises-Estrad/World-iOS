"""Restore the private Windows build or assemble the complete unsigned iPhone app."""
import argparse
import hashlib
import json
import os
import plistlib
from pathlib import Path, PurePosixPath
import shutil
import tempfile
import zipfile

import Restore73
from tools import inject_userdata_into_ipa as package

HERE = Path(__file__).resolve().parent
WINDOWS_BASE = "World Adventure - Windows"


def digest(path):
    with path.open("rb") as fp:
        return hashlib.file_digest(fp, "sha256").hexdigest()


def child(folder, name):
    p = PurePosixPath(name)
    if not p.parts or p.is_absolute() or ".." in p.parts or ":" in name or "\\" in name:
        raise ValueError(f"Unsafe file name {name}")
    result = folder / name
    if not result.resolve().is_relative_to(folder.resolve()):
        raise ValueError(f"Path outside {folder}")
    return result


def stage(source, folder, name, expected, *, temporary=False):
    dest = child(folder, name)
    dest.parent.mkdir(parents=True, exist_ok=True)
    if temporary:
        try:
            os.link(source, dest)
        except OSError:
            shutil.copyfile(source, dest)
    else:
        shutil.copyfile(source, dest)
    if digest(dest) != expected:
        raise ValueError(f"Hash mismatch for {name}")


def check_runtime(code):
    package.validate_standard_zip(code)
    with zipfile.ZipFile(code) as archive:
        prefix = package.validate_ios_bundle(archive)
        info = plistlib.loads(archive.read(prefix + "Info.plist"))
        if info["CFBundleIdentifier"] != "hedge-dev.UnleashedRecomp":
            raise ValueError("Unexpected bundle identifier")
        binary = archive.read(prefix + info["CFBundleExecutable"])
        if binary[:8] != bytes.fromhex("cffaedfe0c000001"):
            raise ValueError("Expected an arm64 iOS executable")
        for marker in (b"GoToMykonosActionAct5", b"SoloGaia/Dragoon/Scene.bin", b"Arcade map: restoring",
                       b"Fleet", b"Colossus", b"Awakening", b"Perfect"):
            if marker not in binary:
                raise ValueError(f"Missing runtime feature {marker!r}")
        return hashlib.sha256(binary).hexdigest()


def restore(destination, platform="both", base=None, offline=None, runtime=None):
    if platform not in ("windows", "ios", "both") or (runtime and platform == "windows"):
        raise ValueError("Choose windows, ios or both. A runtime requires iOS output.")
    out = Path(destination).resolve()
    if out.exists():
        raise FileExistsError(f"Choose a new folder. Existing builds and saves are preserved at {out}")
    out.parent.mkdir(parents=True, exist_ok=True)
    version = json.loads((HERE / "Recovery78.json").read_bytes())
    archive = json.loads((HERE / "Archive73.json").read_bytes())
    if version["repository"] != archive["repository"] or version["repository"] != "Ulises-Estrad/World-iOS":
        raise ValueError("Unexpected repository")
    want_ios = platform in ("ios", "both")
    want_windows = platform in ("windows", "both")
    with tempfile.TemporaryDirectory(dir=out.parent, prefix="world-restore-") as tmp:
        scratch = Path(tmp)
        if base:
            source = Path(base).resolve()
            if (source / WINDOWS_BASE).is_dir():
                source = source / WINDOWS_BASE
        else:
            Restore73.restore(archive, scratch / "base", offline, {"Windows73.zip"})
            source = scratch / "base" / WINDOWS_BASE
        if not (source / "portable.txt").is_file():
            raise ValueError("The Windows 73 base is missing")
        groups = {"World78.zip"}
        if want_ios and runtime is None:
            groups.add("Runtime78.zip")
        update = scratch / "changes"
        Restore73.restore(version, update, offline, groups)
        if want_ios:
            code = Path(runtime).resolve() if runtime else update / "Runtime78.ipa"
            if runtime is None and digest(code) != version["runtime_sha256"]:
                raise ValueError("Wrong device runtime")
            exe_digest = check_runtime(code)
        win = json.loads((update / "win78.json").read_bytes())
        ios = json.loads((update / "ios78.json").read_bytes())
        if len(win) != 1610 or len(ios) != 1603 or win["UnleashedRecomp.exe"] != version["windows_sha256"]:
            raise ValueError("Incomplete recovery manifest")
        ready = scratch / "verified"
        ready.mkdir()
        desktop = ready / "World Adventure 78 - Windows"
        data = scratch / "GameData"
        for name, expected in win.items():
            path = child(update, name)
            if not path.is_file():
                path = child(source, name)
            if want_windows:
                stage(path, desktop, name, expected)
                path = desktop / name
            ios_name = "Story/PL_MPEG-LICENSE.txt" if name == "PL_MPEG-LICENSE.txt" else name
            if want_ios and ios_name in ios:
                # Limit temporary hard links to files created in this restore.
                stage(path, data, ios_name, ios[ios_name], temporary=path.is_relative_to(scratch))
        if want_ios:
            result = ready / ("World Adventure custom.ipa" if runtime else "World Adventure 78.ipa")
            package.inject(code, data, result, 5)
            package.verify(result)
            with zipfile.ZipFile(result) as installed:
                prefix = package.app_prefix(installed)
                if json.loads(installed.read(prefix + package.MANIFEST_NAME)) != ios:
                    raise ValueError("Unexpected game data")
            if check_runtime(result) != exe_digest:
                raise ValueError("The device executable changed during packaging")
        if out.exists():
            raise FileExistsError(out)
        ready.rename(out)
    print(f"Verified {platform} restore in {out}")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("destination", type=Path)
    cli.add_argument("--platform", choices=("windows", "ios", "both"), default="both")
    cli.add_argument("--base", type=Path, help="Read from an intact Windows 73 folder")
    cli.add_argument("--offline", type=Path, help="Use downloaded parts from both recovery drafts")
    cli.add_argument("--runtime", type=Path, help="Package a freshly compiled code-only IPA using build 78 data")
    args = cli.parse_args()
    restore(args.destination, args.platform, args.base, args.offline, args.runtime)
