"""Verify the Windows 79 distribution and stage its data for the matching iOS runtime."""
import argparse
import json
import os
import plistlib
from pathlib import Path
import shutil
import tempfile
import zipfile

from RestoreWorld import check_runtime, child, digest
from tools import inject_userdata_into_ipa as package


def package79(windows, manifests, runtime=None, destination=None):
    if bool(runtime) != bool(destination):
        raise ValueError("Specify both --runtime and --output, or neither to check the data")
    if destination and destination.exists():
        raise FileExistsError(destination)
    windows = windows.resolve()
    win = json.loads((manifests / "win79.json").read_bytes())
    ios = json.loads((manifests / "ios79.json").read_bytes())
    if len(win) != 1614 or len(ios) != 1607:
        raise ValueError("Unexpected file count")
    for prefix in ("", "#"):
        for suffix in (".arl", ".ar.00"):
            name = "game/" + prefix + "BossEggDragoon" + suffix
            if win[name] != ios[name]:
                raise ValueError(name)
    if runtime:
        executable = check_runtime(runtime)
        with zipfile.ZipFile(runtime) as archive:
            prefix = package.app_prefix(archive)
            info = plistlib.loads(archive.read(prefix + "Info.plist"))
            binary = archive.read(prefix + info["CFBundleExecutable"])
            if b"<Archive>BossEggDragoon</Archive>" not in binary:
                raise ValueError("Requires the new standalone arena runtime")
        destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=destination.parent if runtime else windows.parent) as folder:
        data = Path(folder) / "data"
        for name, expected in win.items():
            source = child(windows, name)
            if digest(source) != expected:
                raise ValueError("Changed file in the distribution " + name)
            relative = "Story/PL_MPEG-LICENSE.txt" if name == "PL_MPEG-LICENSE.txt" else name
            if relative not in ios:
                continue
            if ios[relative] != expected:
                raise ValueError(relative)
            target = child(data, relative)
            target.parent.mkdir(exist_ok=True, parents=True)
            try:
                os.link(source, target)
            except OSError:
                shutil.copyfile(source, target)
        package.validate_source(data)
        if sum(file.is_file() for file in data.rglob("*")) != len(ios):
            raise ValueError("Missing iOS data")
        print("Verified Windows and iOS data", len(win), len(ios))
        if not runtime:
            return
        result = Path(folder) / "World Adventure 79.ipa"
        package.inject(runtime, data, result, 5)
        package.verify(result)
        with zipfile.ZipFile(result) as archive:
            prefix = package.app_prefix(archive)
            if json.loads(archive.read(prefix + package.MANIFEST_NAME)) != ios:
                raise ValueError("Manifest mismatch")
        if check_runtime(result) != executable:
            raise ValueError("Runtime changed while packaging")
        if destination.exists():
            raise FileExistsError(destination)
        result.rename(destination)
        print(digest(destination), destination)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("windows", type=Path)
    parser.add_argument("manifests", type=Path)
    parser.add_argument("--runtime", type=Path)
    parser.add_argument("--output", dest="destination", type=Path)
    package79(**vars(parser.parse_args()))
