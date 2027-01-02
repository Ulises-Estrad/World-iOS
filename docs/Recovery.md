# Recovery from World-iOS

**Ulises-Estrad/World-iOS** contains the source and the recovery releases. Keep the build 73 archive, build 78 base, compiler inputs, Windows 92 base and build 97 update in the same repository. The draft assets require owner access. A Git clone alone excludes them. Keep a separate backup of personal saves.

## Build 97

[Complete iPhone package](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-97) · [Test coverage](Check97.md) · [iOS runtime workflow](https://github.com/Ulises-Estrad/World-iOS/actions/runs/53227167753)

Version 1.0.27 replaces the Windows 92 executable. Its 1,607 iPhone data files match build 96. Preserve the full save folder, including SYS-DATA and the files beside it. The new version uses v2 records for the seven Super Sonic fights. Keep the v1 files for earlier builds and for the three daytime bosses.

| File | SHA-256 |
| --- | --- |
| World-Adventure-97.ipa | `affe6cb42b5a9b4fa2ac25186d7e2b3d472cddc3e7a5d690604b60d335d0d2b9` |
| World-97-recovery.zip | `9da51564a0c23f2bd2253c9dc748572a18ead0dc632fe586554fb81738345728` |
| UnleashedRecomp.exe | `ac2480050fa84ad9301da90b82c96f36ae6022a45e81a55c27d3f847a9542600` |
| Runtime only | `a13837bff23c4c0495ab11eb32dd447fa739aa8e06368e32b401dae448e39019` |

1. For an iPhone update, run `python Get-World-97.py` in a new folder. For an offline install or a private repository, download both numbered parts first and put them beside the helper. Sign the complete IPA with your existing account and bundle identifier. Install over the current app.
2. For recovery, extract **World Adventure 97 recovery** from [Releases](https://github.com/Ulises-Estrad/World-iOS/releases) with owner access. Run `git clone -b local/story-restoration World-iOS-97.bundle source` in the extracted folder. Compare `git -C source rev-parse HEAD` with [the release commit](https://github.com/Ulises-Estrad/World-iOS/commit/64c85bc9508f023fe1104565c6f772342a82f635) (`64c85bc9508f023fe1104565c6f772342a82f635`).
3. [Restore Windows 92](#restore-windows-92) with the 78 base in a fresh folder. Copy that folder to `Windows97`. Replace only the copy's `UnleashedRecomp.exe` with `overlay/UnleashedRecomp.exe` from the 97 draft. Run `python source/Package79.py Windows97 manifests` before loading a personal save.
4. To repackage, extract the runtime IPA from the linked workflow, or compile the release commit on a Mac. Run `python source/Package79.py Windows97 manifests --runtime Runtime.ipa --output World-Adventure-97.ipa`, using the actual paths. A fresh compilation can change the runtime digest.

## Build 96

[Complete iPhone package](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-96) · [Apotos checks](Check96.md) · [iOS runtime workflow](https://github.com/Ulises-Estrad/World-iOS/actions/runs/53214562700)

Version 1.0.26 reuses Windows 92 game data. Its 1,607 iOS entries, including both starter saves, match the build 95 manifest.

| File | SHA-256 |
| --- | --- |
| World-Adventure-96.ipa | `0ccf22772fced7463c9bd9808861743bb4c6c7c62c92bb125be56a7b71694ca3` |
| World-96-recovery.zip | `4fe50109d59db5cd062144eea2f68df1e2312cab8bb3731acdab7a6c31c306aa` |
| Runtime only | `fcc77de7f5a1a5684d3e86564b43be0cdeccf6ec2ee1363c7f4ffddcf85242d1` |

1. Run `python Get-World-96.py` in an empty folder to assemble and verify the complete IPA. Put the two numbered parts beside the helper for an offline install or when the repository is private. Back up personal saves and use the existing signing identity and bundle ID.
2. Check out [the release commit](https://github.com/Ulises-Estrad/World-iOS/commit/6c47e022e07b1f8a34cf0332425105dac15e1ac7). Alternatively, extract the **World Adventure 96 recovery** draft and run `git clone -b local/story-restoration World-iOS-96.bundle source`. Verify `git -C source rev-parse HEAD` returns `6c47e022e07b1f8a34cf0332425105dac15e1ac7`.
3. [Restore Windows 92](#restore-windows-92) into a fresh directory. Keep the 78 base, the 92 overlay and the compiler inputs. The 96 draft contains the source history and manifests.
4. Extract the matching runtime IPA from the linked workflow if it is still available, or compile the release commit on a Mac. From the recovered folder run `python source/Package79.py Windows92 manifests --runtime Runtime.ipa --output World-Adventure-96.ipa`. Substitute the actual paths. The packager checks the input hashes. A new compilation can produce a different runtime digest.

## Build 95

[Complete iPhone package](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-95) · [Apotos checks](Check95.md) · [iOS runtime workflow](https://github.com/Ulises-Estrad/World-iOS/actions/runs/53201814519)

Version 1.0.25 reuses Windows 92 game data. Its 1,607 iOS entries, including both starter saves, match the build 94 manifest.

| File | SHA-256 |
| --- | --- |
| World-Adventure-95.ipa | `f5138dd8e23dbf8a73259eb13e332c23c2beb1ba61bbbc18e4d2d45737244265` |
| World-95-recovery.zip | `ffac5b01301707d1f9931ff3a522894d36de111dacce5a69d50cdd47b64e9e26` |
| Runtime only | `c3322ee5d91db3e75e5ffa33145521ac08af56a53e47a33c26a887b056d28dac` |

1. Run `python Get-World-95.py` in an empty folder to assemble and verify the complete IPA. Put the two numbered parts beside the helper for an offline install or when the repository is private. Back up personal saves and use the existing signing identity and bundle ID.
2. Check out [the release commit](https://github.com/Ulises-Estrad/World-iOS/commit/cce045ad10c8c6182e1dd9185b596eafe53d7399). Alternatively, extract the **World Adventure 95 recovery** draft and run `git clone -b local/story-restoration World-iOS-95.bundle source`. Verify `git -C source rev-parse HEAD` returns `cce045ad10c8c6182e1dd9185b596eafe53d7399`.
3. [Restore Windows 92](#restore-windows-92) into a fresh directory. Keep the 78 base, the 92 overlay and the compiler inputs. The 95 draft contains the source history and manifests.
4. Extract the matching runtime IPA from the linked workflow if it is still available, or compile the release commit on a Mac. From the recovered folder run `python source/Package79.py Windows92 manifests --runtime Runtime.ipa --output World-Adventure-95.ipa`. Substitute the actual paths. The packager checks the input hashes. A new compilation can produce a different runtime digest.

## Build 94

[Full iPhone package](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-94) · [Frame pacing checks](Check94.md) · [iOS runtime workflow](https://github.com/Ulises-Estrad/World-iOS/actions/runs/53187195349)

Version 1.0.24 is an iOS update. Windows 92 supplies the matching game data. Its starter saves and all 1,607 packaged files have the same hashes in both releases.

| File | SHA-256 |
| --- | --- |
| World-Adventure-94.ipa | `7f611a7416801e7ff479fe5bae4275f1143155e71070bf487245ba75478eedf6` |
| World-94-recovery.zip | `4f509f445bff211080297915517f1407f539cb8473f65a837d9ec49800779e06` |
| Runtime only | `1052d4e05bca763e0a29f65b7ea1918ab661e30cce571b1dc0ca32790b12563a` |

1. To install the existing iPhone build, put `Get-World-94.py` in an empty folder and run `python Get-World-94.py` or `python3 Get-World-94.py`. If the repository is private, download both numbered parts while signed in. Place them beside the helper before running it. Back up your saves and use the same signing identity and bundle identifier as the installed app.
2. To recover the source, check out [the release commit](https://github.com/Ulises-Estrad/World-iOS/commit/571d26251cdb9f90bec53f2113cefdbb8d749e5a). For an offline checkout, extract the **World Adventure 94 recovery** draft and use `git clone -b local/story-restoration World-iOS-94.bundle source`. Confirm that `git -C source rev-parse HEAD` prints `571d26251cdb9f90bec53f2113cefdbb8d749e5a`.
3. [Restore Windows 92](#restore-windows-92) into a fresh folder. Keep the 78 base, 92 overlay and compiler inputs. The 94 draft contains a Git bundle and manifests and reuses those files.
4. Rebuild the unsigned runtime at the release commit or extract the runtime IPA from the workflow if still available. From the extracted 94 draft, run `python source/Package79.py Windows92 manifests --runtime Runtime.ipa --output World-Adventure-94.ipa`. Supply the actual paths if your filenames differ. The command verifies the data before packaging. A fresh compilation can produce a different runtime digest.

## Build 92

[Full iPhone package](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-92) · [Build checks](Check92.md) · [iOS runtime workflow](https://github.com/Ulises-Estrad/World-iOS/actions/runs/53096803209)

Download `Get-World-92.py` into an empty directory. Run `python Get-World-92.py` on Windows or `python3 Get-World-92.py` on macOS. The helper verifies the numbered parts and the complete unsigned IPA. If the repository requires authentication, download both parts while signed in and place them next to the script first.

| File | SHA-256 |
| --- | --- |
| World-Adventure-92.ipa | `f05770d76fafdad9ac6f3a640b2b4bf214bc9bcf9cd91218a9907beb4ababb69` |
| UnleashedRecomp.exe | `8c019a56f1a75ba5ccbb2818f8cbec1a6cb0dfccf9742a25817798f77a1d7659` |
| World-92-recovery.zip | `626a582810f762f663f4f7d4ac1dfcb2ec9035b0368e401a69675adce742a3ab` |

### Restore Windows 92

1. Run `python RestoreWorld.py D:/Recovered/Base --platform windows` in a clean checkout. Use a new directory to keep the installed game and saves intact.
2. Open the **World Adventure 92 recovery** draft in [Releases](https://github.com/Ulises-Estrad/World-iOS/releases) with maintainer access. Download and verify `World-92-recovery.zip`. Extract it to `D:/Recovered/Update92`.
3. Rename the freshly restored `World Adventure 78 - Windows` folder to `Windows92`. Copy the contents of `Update92/overlay` into this new game folder. This cumulative update includes the executable, sound bank, four shared arena files and the corrected Spagonia Act 5 data. No intervening update is needed.
4. Before playing, run `python Package79.py D:/Recovered/Base/Windows92 D:/Recovered/Update92/manifests`. The verifier checks all 1,614 Windows files and 1,607 iOS data files against the manifests. The filename refers to the manifest format. Start the game with `Windows92/UnleashedRecomp.exe`.
5. To recover the source offline, run `git clone -b local/story-restoration World-iOS-92.bundle source` from the extracted update directory. The bundle includes the full history through [the release source](https://github.com/Ulises-Estrad/World-iOS/commit/bc8abdf7ff9cb2f6482c3d1e44b4ac6874041e3c).

### Repackage iOS 92

Use the complete release for the original unsigned IPA. For a newly compiled iOS runtime, use clean Windows 92 data with the build 92 manifests.

~~~sh
python Package79.py D:/Recovered/Base/Windows92 D:/Recovered/Update92/manifests --runtime D:/Recovered/Runtime.ipa --output D:/Recovered/World92.ipa
~~~

Keep user saves separate from the recovery files. Back up the entire installed profile before signing an update with the same account and bundle identifier.

## Build 90

The [full iPhone package](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-90) includes 1,607 data files and the 1.0.22 executable from [run 90](https://github.com/Ulises-Estrad/World-iOS/actions/runs/53080532818). Download `Get-World-90.py` into an empty directory and run `python Get-World-90.py`. The helper verifies each part and the finished IPA. If access requires signing in, save both numbered files alongside the helper first.

- Complete IPA SHA-256 `b1f59a68405a824b1361f69dcfe6ada9e9a194d7c8d490f708f6f63af6ccea1b`
- Windows executable SHA-256 `8f30d7e4d1a198d46ef54bd87112499a6ce7f7d2a62f9b5a1506f23d5dea59a4`
- Source commit `61451726b3d56ba36ed319a7e224da18a2610279`

[Build 90 test results](Check90.md) cover hit timing, rank and map transitions, gameplay recordings and the remaining iPhone checks.

### Restore a clean Windows build

1. From a full checkout, run `python RestoreWorld.py D:/Recovered/Base --platform windows` in a new location. The command creates a clean build 78 base.
2. Sign in as a maintainer and open the **World Adventure 90 recovery** draft under [Releases](https://github.com/Ulises-Estrad/World-iOS/releases). Download `World-90-recovery.zip`. Verify SHA-256 `1c2246115a7add001857ec557197e520b89d6b54e7068eab6756ac1280abf0fd`. Extract it to `D:/Recovered/Update90`.
3. Rename the newly restored `World Adventure 78 - Windows` folder to `Windows90`. Copy the contents of `Update90/overlay` into that new Windows folder. Replace files there only. Leave installed builds and saves intact.
4. Run `python Package79.py D:/Recovered/Base/Windows90 D:/Recovered/Update90/manifests` from the checkout. The filename reflects the manifest format first used in 79. It checks 1,614 Windows files and all 1,607 iOS data files. Verify before first launch. Play from `Windows90/UnleashedRecomp.exe`.
5. For an offline source checkout, run `git clone -b local/story-restoration World-iOS-90.bundle source` in the extracted update directory. The bundle contains the complete history through the runtime commit.

In build 90 the new camera and audio behavior ships in each executable. Both use the existing game data to prepare Super Sonic’s hit sounds during loading. The seven-file update includes the Windows executable, shared sound bank, four standalone boss arena files and Spagonia Act 5 data. The change in `dlc/Spagonia Adventure Pack/#ActD_SubEU_04.ar.00` is in `Base.set.xml`. Balloon 2149 moved from Y 40.2665 to 40.7665. The [Sonic Unleashed Fixes project](https://gamebanana.com/mods/361287) also documents the missed balloon. Neither ring changed. Keep this data update when compiling a new runtime. The source commit alone does not modify the packaged DLC.

### Repackage iOS

Restore Windows 90 first. For a new [compiled runtime](../.github/workflows/compile-ios-ipa.yml), pass the unsigned runtime to `Package79.py` with the clean Windows data and manifests. For a runtime that matches the shipped app, use the original release or rebuild the pinned commit.

~~~sh
python Package79.py D:/Recovered/Base/Windows90 D:/Recovered/Update90/manifests --runtime D:/Recovered/Runtime.ipa --output D:/Recovered/World90.ipa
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

For a build 92 runtime, follow [Repackage iOS 92](#repackage-ios-92). For a build 90 runtime, follow [Repackage iOS](#repackage-ios). For older code compatible with build 78 data, run the [compile workflow](../.github/workflows/compile-ios-ipa.yml) on the intended revision. Unzip its artifact, rename the code-only IPA to `code-only.ipa` and package it with the verified data using

~~~sh
python RestoreWorld.py D:/Recovered/NewPhone --platform ios --runtime code-only.ipa
~~~

The output is **World Adventure custom.ipa**. This option is for compatible code changes. A change to game data requires new manifests and verified recovery parts.

## What to preserve

| Location | Contents |
| --- | --- |
| [Build 97](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-97) | Both iPhone parts, assembly helper and checksums |
| World Adventure 97 recovery, draft 507097808 | Git bundle through build 97, Windows executable, package manifests and restoration steps |
| [Build 92](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-92) | Complete iPhone package in two parts, helper and checksums |
| World Adventure 92 recovery, draft 506148728 | Complete history through the release source, seven Windows files and both platform manifests |
| [Build 90](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-90) | Both iPhone download parts, assembly helper and checksums |
| World Adventure 90 recovery, draft 506078777 | Complete source history through the runtime commit, seven-file Windows overlay and both platform manifests |
| [Source at run 78](https://github.com/Ulises-Estrad/World-iOS/commit/60ce57626002a0d95849d6eb1f64958566b405ad) | Gameplay, routing, frontend, iOS workflow and tests |
| [Maintainer drafts](https://github.com/Ulises-Estrad/World-iOS/releases) → World Adventure 78 recovery, draft 504497134 | Windows changes, clean starter, localized movies and music, full file manifests, compiled iOS runtime and prior compiler history |
| World Adventure 73, draft 496546647 | Windows, iOS, Development, Originals and Vanilla archives. The original bundle and engine remain available independently |
| private-build-inputs-v1 | Three compiler inputs plus their checksums for Actions |
| Tag `recovery/legacy-compiler` and `legacy-ci-runs.json` in the 78 draft | Preserved former compiler branch, six run records and three successful downloadable artifacts |

To retrieve the full historical archive run `python Restore73.py D:/Recovered/OriginalArchive` with at least 40 GB free. The archived START HERE file describes the historical build. The instructions above distinguish the 78 base from its later updates.
