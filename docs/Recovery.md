# Recovery from World-iOS

**Ulises-Estrad/World-iOS** contains the source and the recovery releases. Keep the build 73 archive, build 78 base, compiler inputs and build 89 update in the same repository. The draft assets require owner access. A Git clone alone excludes them. Keep a separate backup of personal saves.

## Build 89

The [full iPhone package](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-89) includes 1,607 data files and the 1.0.21 executable from [run 89](https://github.com/Ulises-Estrad/World-iOS/actions/runs/53071496211). Download `Get-World-89.py` into an empty directory and run `python Get-World-89.py`. The helper verifies each part and the finished IPA. If access requires signing in, save both numbered files alongside the helper first.

- Complete IPA SHA-256 `1ca05b8dc1b348f5680f51651da7dc74bab32fa9a0ef3d30c1a4e903f19b5fe1`
- Windows executable SHA-256 `f206be5c66e47fc486a90f06db692747bad686fcfd5bbc801de973a4f6259196`
- Source commit `5c9e3d6b9699e8c599685052d56fbec2ff25d4c6`

### Restore a clean Windows build

1. From a full checkout, run `python RestoreWorld.py D:/Recovered/Base --platform windows` in a new location. The command creates a clean build 78 base.
2. Sign in as a maintainer and open the **World Adventure 89 recovery** draft under [Releases](https://github.com/Ulises-Estrad/World-iOS/releases). Download `World-89-recovery.zip`. Verify SHA-256 `a1dd6ec61f157a1c0090476c3c22ddb5482631b767f8af785621f951489dce85`. Extract it to `D:/Recovered/Update89`.
3. Rename the newly restored `World Adventure 78 - Windows` folder to `Windows89`. Copy the contents of `Update89/overlay` into that new Windows folder. Replace files there only. Leave installed builds and saves intact.
4. Run `python Package79.py D:/Recovered/Base/Windows89 D:/Recovered/Update89/manifests` from the checkout. The filename reflects the manifest format first used in 79. It checks 1,614 Windows files and all 1,607 iOS data files. Verify before first launch. Play from `Windows89/UnleashedRecomp.exe`.
5. For an offline source checkout, run `git clone -b local/story-restoration World-iOS-89.bundle source` in the extracted update directory. The bundle contains the complete history through the runtime commit.

The seven-file update includes the Windows executable, shared sound bank, four standalone boss arena files and Spagonia Act 5 data. The change in `dlc/Spagonia Adventure Pack/#ActD_SubEU_04.ar.00` is in `Base.set.xml`. Balloon 2149 moved from Y 40.2665 to 40.7665. The [Sonic Unleashed Fixes project](https://gamebanana.com/mods/361287) also documents the missed balloon. Neither ring changed. Keep this data update when compiling a new runtime. The source commit alone does not modify the packaged DLC.

### Repackage iOS

Restore Windows 89 first. For a new [compiled runtime](../.github/workflows/compile-ios-ipa.yml), pass the unsigned runtime to `Package79.py` with the clean Windows data and manifests. For a runtime that matches the shipped app, use the original release or rebuild the pinned commit.

~~~sh
python Package79.py D:/Recovered/Base/Windows89 D:/Recovered/Update89/manifests --runtime D:/Recovered/Runtime.ipa --output D:/Recovered/World89.ipa
~~~

Check the package before signing. Keep the same signing account and bundle ID to update an installed copy. Do not replace a live profile with the starter save.

## Recover the build 78 base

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

For a build 89 runtime, follow [Repackage iOS](#repackage-ios). For older code compatible with build 78 data, run the [compile workflow](../.github/workflows/compile-ios-ipa.yml) on the intended revision. Unzip its artifact, rename the code-only IPA to `code-only.ipa` and package it with the verified data using

~~~sh
python RestoreWorld.py D:/Recovered/NewPhone --platform ios --runtime code-only.ipa
~~~

The output is **World Adventure custom.ipa**. This option is for compatible code changes. A change to game data requires new manifests and verified recovery parts.

## What to preserve

| Location | Contents |
| --- | --- |
| [Build 89](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-89) | Both iPhone download parts, assembly helper and checksums |
| World Adventure 89 recovery, draft 506027286 | Complete source history through the runtime commit, seven-file Windows overlay and both platform manifests |
| [Source at run 78](https://github.com/Ulises-Estrad/World-iOS/commit/60ce57626002a0d95849d6eb1f64958566b405ad) | Gameplay, routing, frontend, iOS workflow and tests |
| [Maintainer drafts](https://github.com/Ulises-Estrad/World-iOS/releases) → World Adventure 78 recovery, draft 504497134 | Windows changes, clean starter, localized movies and music, full file manifests, compiled iOS runtime and prior compiler history |
| World Adventure 73, draft 496546647 | Windows, iOS, Development, Originals and Vanilla archives. The original bundle and engine remain available independently |
| private-build-inputs-v1 | Three compiler inputs plus their checksums for Actions |
| Tag `recovery/legacy-compiler` and `legacy-ci-runs.json` in the 78 draft | Preserved former compiler branch, six run records and three successful downloadable artifacts |

To retrieve the full historical archive run `python Restore73.py D:/Recovered/OriginalArchive` with at least 40 GB free. The archived START HERE file describes the historical build. The instructions above distinguish the 78 base from its later updates.
