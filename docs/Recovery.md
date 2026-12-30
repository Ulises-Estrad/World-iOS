# Recovery from World-iOS

Keep **Ulises-Estrad/World-iOS** private. The build inputs and game data are personal backups. Keep both recovery drafts and the input release intact. A Git clone alone omits release assets.

## Recover the game

Sign in with the repository owner's account. Draft downloads require write access. Install Git and Python 3.12. The scripts support Python 3.11 or later and use the standard library. The restore tool can use Git's saved GitHub login, GitHub CLI or a GH_TOKEN environment variable. Never commit a credential.

~~~sh
git clone https://github.com/Ulises-Estrad/World-iOS.git
cd World-iOS
python RestoreWorld.py "D:/Recovered/World78"
~~~

Choose a new directory. The script verifies each downloaded part and each shipped file. It creates the local output folder after validation. It never imports an existing profile into the new build.

| Need | Command from the repository root |
| --- | --- |
| Windows only | `python RestoreWorld.py D:/Recovered/PC --platform windows` |
| iOS only | `python RestoreWorld.py D:/Recovered/iPhone --platform ios` |
| Both from a local Build 73 archive | `python RestoreWorld.py D:/Recovered/Pair --base "D:/Restored/Sonic Unleashed"` |
| Validate a complete IPA again | `python tools/inject_userdata_into_ipa.py --verify "D:/Recovered/iPhone/World Adventure 78.ipa"` |

The Windows base is about 2.66 GB compressed. The update is about 357 MB plus the iPhone runtime for iOS. Allow about 18 GB of free working space for both builds. With an intact Windows 73 folder, use `--base` to skip downloading the base. For an offline restore put all listed parts together and add `--offline D:/Parts`. These are the Windows73.zip parts from [Archive73.json](../Archive73.json) and the applicable World78.zip parts and Runtime78.zip from [Recovery78.json](../Recovery78.json). The Windows files supply the shared data for both platforms.

- Launch **World Adventure 78 - Windows/UnleashedRecomp.exe**. The clean portable folder has 1,610 files before launch. Back up the whole save directory before moving a profile. Keep the boss record files next to SYS-DATA.
- **World Adventure 78.ipa** is the complete unsigned app. It contains the original arm64 program from [run 78](https://github.com/Ulises-Estrad/World-iOS/actions/runs/52836018937) and 1,603 checked data files. Sign it before installation. Keep the prior bundle ID and signing account when updating.
- The recovery data includes starter files. Changes to a live profile or personal saves after the archive date require their own backup. GitHub Actions build artifacts may expire. The retained runtime in the draft is independent of the Actions artifact.

## Recover the development tree

Use a full Git clone for the engine helper. It reads two historical patches from Git and verifies the original Engine.zip before extracting to a new folder.

~~~sh
python Restore73.py D:/Recovered/Archive --only Development.zip
python tools/restore_engine.py D:/Recovered/Archive/Development/Engine.zip D:/Recovered/Engine --clang-seh
python -m unittest discover -s tests
~~~

The snapshot includes compiler inputs, the pinned engine, and the source of its bundled dependencies. The helper reverts the archived overlay, accounts for the older Windows save seeding code, applies this checkout's engine patch and refreshes the source, shader headers and routing scripts. The other three dependency patches already match the archive. The optional Clang switch includes the Windows D3D12 exception wrapper and the SDL header fix for Clang 23. Use [the Windows build instructions](Build.md#windows) for toolchain installation and compilation. A clean source build requires a suitable Windows SDK, compiler, libraries and build tools. The binary restore does not require a build toolchain.

For new iOS code, run the [private compile workflow](../.github/workflows/compile-ios-ipa.yml) on the intended revision. Unzip its artifact, rename the code-only IPA to `code-only.ipa` and package it with the verified data using

~~~sh
python RestoreWorld.py D:/Recovered/NewPhone --platform ios --runtime code-only.ipa
~~~

The output is **World Adventure custom.ipa**. This option is for compatible code changes. A change to game data requires new manifests and verified recovery parts.

## What to preserve

| Location | Contents |
| --- | --- |
| [Source at run 78](https://github.com/Ulises-Estrad/World-iOS/commit/60ce57626002a0d95849d6eb1f64958566b405ad) | Gameplay, routing, frontend, iOS workflow and tests |
| [Private releases](https://github.com/Ulises-Estrad/World-iOS/releases) → World Adventure 78 recovery, draft 504497134 | Windows changes, clean starter, localized movies and music, full file manifests, compiled iOS runtime and prior compiler history |
| World Adventure 73, draft 496546647 | Windows, iOS, Development, Originals and Vanilla archives. The original bundle and engine remain available independently |
| private-build-inputs-v1 | Three compiler inputs plus their checksums for Actions |
| Tag `recovery/legacy-compiler` and `legacy-ci-runs.json` in the 78 draft | Preserved former compiler branch, six run records and three successful downloadable artifacts |

To retrieve the full historical archive run `python Restore73.py D:/Recovered/OriginalArchive` with at least 40 GB free. The archived START HERE file describes the historical build. Use this guide for 78. Keep the private repository, its releases and an independent offline backup if possible.
