"""Refresh the archived Windows source tree without downloading an upstream checkout."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import zipfile

from assemble_arcade import ROOT, add_shader_headers

SNAPSHOT = "30dd932cabe8e9f3521441f083ccf0a78f4e0a69f9d04ecfdd7a76c93c57cf62"
RELEASE = "e39ff4e640d184310083438e42cb5c01e034e7e9"
BEFORE_MIGRATION = "b1d7351da2446336804608b9b7c4b3cc323c7b32"


def original_patch():
    def read(revision):
        return subprocess.check_output(["git", "show", revision + ":patches/arcade.patch"], cwd=ROOT)

    def paths(data):
        marker = b"diff --git a/UnleashedRecomp/user/paths.cpp "
        return next(part for part in re.split(br"(?m)(?=^diff --git )", data) if part.startswith(marker))

    # The archived Windows engine was staged before the iPhone starter-rank
    # migration reached paths.cpp. Its remaining hunks match the release.
    old = read(RELEASE)
    return old.replace(paths(old), paths(read(BEFORE_MIGRATION)))


def refresh(tree, clang_seh):
    def apply(data, *args):
        subprocess.run(["git", "-c", "core.autocrlf=false", "apply", "--no-index",
                        "--whitespace=nowarn", *args, "-"], cwd=tree, input=data, check=True,
                       env=dict(os.environ, GIT_CEILING_DIRECTORIES=str(tree.parent)))

    apply(original_patch(), "--reverse")
    apply((ROOT / "patches/arcade.patch").read_bytes())
    if clang_seh:
        apply((ROOT / "patches/windows-clang-seh.patch").read_bytes())
    shutil.copytree(ROOT / "src", tree, dirs_exist_ok=True)
    for name in ("skipair.py", "route.py"):
        shutil.copy2(ROOT / "tools" / name, tree / "UnleashedRecompLib" / name)
    add_shader_headers(tree / "UnleashedRecomp/gpu", False)


def restore(archive, destination, clang_seh=False):
    target = destination.resolve()
    if target.exists():
        raise FileExistsError(f"Choose a new engine directory. Preserving {target}")
    with archive.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != SNAPSHOT:
            raise ValueError("Expected the unmodified Development/Engine.zip from the build 73 draft")
        target.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=target.parent, prefix="source-restore-") as tmp:
            stage = Path(tmp) / "engine"
            with zipfile.ZipFile(stream) as source:
                source.extractall(stage)
            refresh(stage, clang_seh)
            if target.exists():
                raise FileExistsError(target)
            stage.rename(target)
    print("Windows source ready in", target)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("destination", type=Path)
    cli.add_argument("--clang-seh", action="store_true", help="Use the build 78 Direct3D 12 exception wrapper")
    opts = cli.parse_args()
    restore(opts.archive, opts.destination, opts.clang_seh)
