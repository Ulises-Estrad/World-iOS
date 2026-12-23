# Seven-fight build checks

[Runtime 6825717](https://github.com/Ulises-Estrad/World-iOS/commit/682571722a87fb719d9a56046a5abf27cbcf3542) · [iOS build 59](https://github.com/Ulises-Estrad/World-iOS/actions/runs/51405009973) · [Implementation and history](WorldUpdate.md) · [Earlier Titan crash report and tests](Verification.md)

This page distinguishes current package checks from earlier Windows playthroughs and test fixtures. A phone-shaped Windows viewport checks proportions. It cannot establish physical iPhone performance or stability.

## Build and file identity

| Output | Measurements | SHA-256 |
| --- | --- | --- |
| Windows executable | x64 release | `614a518d5b26879cf04a1af3e09a0b02e5e2c0e0e2d449adb8b878d11fb3ac7d` |
| Complete Windows ZIP | 1,594 files · 2,646,434,283 bytes | `ce610caa8cbf29c8c90d0beeb416f1fcb47808acf53768eeed07e9231e6df8d4` |
| Actions app before adding data | unsigned arm64 · code only | `72864cc57f66605f7b586e2f7d466f174f421e0a6169183f55407996292bc15c` |
| Full local IPA | 1,588 data files · 2,621,844,334 bytes | `fef40a1f9ea1b048b4676563980dc4c0a16d51d1995cd5910aead16459283fb8` |

The Actions artifact is an intermediate. Its hash differs from the final IPA because it does not contain the game files. The complete package requires signing. File names and hashes describe the verified local artifacts, independent of the historical downloads on the Releases page.

- The Windows archive was read back by path and file hash. The complete mobile data set matches the corresponding 1,588 entries in that Windows archive. The Windows-only files are `UnleashedRecomp.exe`, `portable.txt`, `config.toml`, `dxcompiler.dll`, `dxil.dll` and `D3D12/D3D12Core.dll`.
- The iPhone app targets **iPhoneOS arm64**, minimum **16.4.0**, with bundle identifier `hedge-dev.UnleashedRecomp` and display name **Sonic World Adventure**. The compiled and packaged executables share UUID `5f54fb59-3f94-322d-ab00-a70126bcface` and SHA-256 `aff22e13ac73d0256668f6285ab711fdf8c3bffe43e0118b7446e93108e65fe8`. The runtime library and 49 embedded Metal library headers survived packaging.
- Validation checks the archive structure, executable permissions, metadata, app icons, expected routes, rendering safeguards, starter saves and embedded game manifest. It excludes instrumentation, profile overrides and capture data. The two starter files are `save/SYS-DATA` and `save/EXT-DATA`.
- Per-boss time files are created at play time. Never use a live profile to stage a distributable data set. Keep the same signing identity and bundle identifier to update an installation, and retain a backup before testing.

## Automated regression suite

The release check ran **25 Python tests** and **16 standalone C++ programs**. The [workflow](../.github/workflows/compile-ios-ipa.yml) runs those policy and unit tests on the Mac host before compiling the device executable. The tests do not execute Metal on an iPhone.

| Area | Coverage |
| --- | --- |
| Data preparation | Archive layout, dependencies, route transformations, stage overrides and package handling in [the Python suite](../tests) |
| Map and clock | [Orbit and flag projection](../tests/arcade_globe_test.cpp), [day checkpoints](../tests/day_checkpoint_test.cpp), [time limits and storage](../tests/super_records_test.cpp) |
| Shared player | [Hit ordering and timing](../tests/attack_timing_test.cpp), [cheek seam and vertex attributes](../tests/super_muzzle_test.cpp), [voice selection](../tests/titan_voice_test.cpp), [projectile guidance](../tests/titan_seeker_test.cpp) |
| Routes and fights | [Music](../tests/arcade_music_test.cpp), [Phoenix and trials](../tests/phoenix_test.cpp), [stage resources](../tests/phoenix_assets_test.cpp), [Dragoon combat](../tests/dragoon_fight_test.cpp), [route](../tests/dragoon_route_test.cpp) and [lettering](../tests/dragoon_label_test.cpp) |
| Rendering | [Shader warmup](../tests/shader_warmup_tracker_test.cpp), [Metal cache policy](../tests/metal_pipeline_cache_policy_test.cpp), [safe attack source](../tests/titan_metal_test.cpp) |

## Targeted Windows gameplay checks

The test controller ran in the native Windows engine with separate saves, silent audio output and diagnostic capture enabled. The release executable omits those features.

| Test | Observation | Scope |
| --- | --- | --- |
| World Map | Selected all 59 entries at 1920 × 1080 and 2496 × 1152. The long Adabat objective fit, and the Eggmanland view separated the floating section and core. | Selector and layout checks. Selecting a row does not mean the act was cleared. |
| Base boss records | After a restart, Egg Beetle at 2:59.99 showed S, Egg Devil Ray at 3:00.00 showed A, and Egg Lancer at 3:28.76 showed A. | Controlled clocks and temporary finish triggers in separate saves. Untouched entries showed zeroes with no grade. |
| Super Sonic expression | Big Mother and Japanese Dragoon matched the expected gameplay or Results buffers in 31,121 muzzle submissions. | Draw submissions, including the handoff. This number is not a frame count. |
| Dragoon voice selection | Each of three flurries logged one localized take, in first, second, first order. | Full English and Japanese runs with sound-event logging. |
| Eggmanland | One car break on landing. Two forced deaths restored 12.786361 seconds, 5,000 enemy points and 900 trick points. | Started before the car launch. The marker and enemies were present on the chute. |
| Holoska movement | All six acts loaded. Act 1 and Act 1 Hard encountered ice after the whale. Apotos Act 5 kept the filter off. | The four other openings sampled ordinary ground. The stage-name tests cover all six acts. |
| Ice traction | From the same Act 1 position, release the stick on tick 413. Over 140 ticks the original movement traveled 34.0 units and was still moving. Normal traction traveled 7.9 units and stopped by tick 459. | Paired input samples at 60 Hz. This is stopping distance in game units. |
| Whale and 2D route | The launch reached the ice shelf. The revised jump board cleared the first pit. Sonic broke the ice walls, jumped the next two rows in sequence and kept his rings. A separate missed jump lost rings. | Targeted approach with a test controller. Later jumps are manual in the release. |
| Restored hazards | Compared object IDs, types and bodies against clean stage files. All 18 spike-ball sets, 14 cylinders and one bomb matched. | Includes variants. The other intentional change to the earlier cleared sets was the two jump board speeds. |

## Earlier runs retained as evidence

These observations come from the seven-fight development sequence. They give coverage for the systems carried forward. They were collected before the last traction and record changes.

- Scripted Windows runs reached Results and returned to the map for all six shorter Super Sonic fights. Faster times replaced previous records. Slower clears kept the faster record. Both normal and wide Guardian runs showed Sonic throughout the approach.
- Earlier camera tests covered all 81 country pairs at six refresh rates from 30 to 240 Hz and irregular frame intervals. Separate map runs used held inputs, reversals and individual taps. The final framing change also has its own projection tests.
- Twelve day-stage retry tests recovered the expected clock on the first playable update. Four concurrent Windows record writers retained the fastest time in 660 tests. Thirty file-access trials exercised failures and cleanup.
- Tests of fatal damage at all 19 positions in a rock volley restored the same Titan checkpoint and cleared charges. A shield death restored seven targets, 30 rings and the opening clock. Earlier end-to-end Titan attempts used a shortened shield opening. A full standard-opening Perfect Dark Gaia clear is still unverified.
- Longer Perfect Dark Gaia samples included isolated slow frames. These checks support the fixes for specific stalls. They do not establish a permanent frame-time ceiling.

## Remaining device checks

No physical iPhone playthrough is recorded for this IPA. After signing, check the following on the intended phone and controller.

1. Launch the game with the previous save backed up. Confirm Start, the nine countries, the flag behind the panels, the Eggmanland framing and text placement at the phone’s landscape aspect ratio.
2. Change voice language, graphics and brightness. Switch between fights, pause, back out of the confirmation, resume, restart and return to the map.
3. At 50% brightness, use both kick arcs and Triangle during active effects. Background and resume the app, then repeat after a display change. Check for a valid drawable, correct orientation and complete result rows.
4. Complete a day boss and a Super fight, quit normally and relaunch. Confirm time, grade, persistence and the absence of unused rows. Repeat with a slower finish.
5. Test the whale and green chute from normal stage starts. Verify the manual 2D jumps and the first retry after each checkpoint.
