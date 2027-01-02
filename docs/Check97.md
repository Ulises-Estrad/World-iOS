# Build 97 for Windows and iPhone

[Full unsigned iPhone package](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-97) · [Source](https://github.com/Ulises-Estrad/World-iOS/commit/64c85bc9508f023fe1104565c6f772342a82f635) · [iOS tests and build](https://github.com/Ulises-Estrad/World-iOS/actions/runs/53227167753) · [Recovery](Recovery.md#build-97)

Version 1.0.27 keeps the boss titles sharp when resolution scaling is low. It also starts a new set of Super Sonic records under the revised damage rules. **Back up your complete save folder before updating.** The old records remain available for rollback.

## Display quality

Titan, Big Mother, Dark Gaia Phoenix, Master and Dark Guardian previously drew their entrance lettering into the reduced 3D image. The game now uses the same animated cells and opacity keys to draw those letters and their highlights on the full display before the native HUD. The game uses the display aspect to place the title. The separate title layer expires at the next frame even when loading or a movie skips the HUD.

We checked these cases on Windows with a test controller driving the world map and a capture build logging the render targets. The release executable contains no capture hooks. A separate startup check launched that executable on an isolated desktop.

| Encounter | Scene | Title target | Setting |
| --- | --- | --- | --- |
| Titan | 320 × 180 | 1280 × 720 | 25% |
| Titan | 512 × 288 | 1280 × 720 | 40% |
| Titan | 1280 × 720 | 1280 × 720 | 100% |
| Titan | 388 × 180 | 1552 × 720 | 25%, 4× MSAA |
| Big Mother and Dark Gaia Phoenix | 320 × 180 | 1280 × 720 | 25% |
| Master and Dark Guardian | 396 × 180 | 1584 × 720 | 25% |

Eight runs supplied 168 screenshots and 1,414 title submissions. Each title finished before its first gameplay HUD sample. The 1584-wide runs kept the departing highlights inside a centered 1280-wide region. The asset test checked all 180 keys for five names at five aspect ratios. The Titan letter crop excludes a sliver from the adjacent glyph on the source sheet.

We compared frame 100 of the three 1280 × 720 Titan runs. In the title region, all 885 pixels with red, green and blue values at or below 4 at 100% occupied the same positions at 25% and 40%. At 40% one more pixel met the threshold. This checks the dark letter edges in one frame. The 3D background still changes with resolution.

Four more runs supplied 200 screenshots and 210 samples of native UI draws at 25%. Egg Dragoon's existing title path and the native HUD in the Dark Gaia opening run, Apotos Act 5 and Egg Beetle used a 1280 × 720 target. These were entry and display tests. They did not complete the fights.

## Which records change

The selector and the globe both read the active profile. The six shorter encounters use `.super-*.v2` files and the final fight uses `.boss-perfect-gaia.v2`. A valid v1 clear or a native story record cannot repopulate a blank entry. A new qualifying win writes the v2 file, so clearing a fight again persists across launches.

| Landmass | Required fresh boss clears |
| --- | --- |
| Apotos and Mazuri | Titan |
| Chun-Nan | Dark Gaia Phoenix |
| Holoska | Big Mother |
| Shamar and Empire City | Dark Guardian and Master |
| Eggmanland | Egg Dragoon and Perfect Dark Gaia |

Existing stage requirements continue to apply. Mazuri keeps its Egg Beetle record. Spagonia and Adabat retain their clears, including Egg Devil Ray and Egg Lancer. The map recomputes the pieces from completed rows.

The Windows selector showed empty ranks and times for all seven old Super Sonic records. It showed a replacement Titan time of 2:03.50 with rank A and retained Egg Beetle at 2:00.00 with rank S. These values came from a disposable profile. A separate automated test used a fully cleared map, verified the five affected pieces, then checked each restoration, the active record after reopening, and the untouched legacy and native data.

A separate Windows test wrote all seven new records and reopened the disposable profile in a fresh process. It checked the map for all 1,024 combinations of the ten boss clears. It used those results to test all 5,040 orders of the seven Super Sonic wins. It also omitted each of the 49 acts in turn. Each missing act kept the correct piece incomplete. These checks exercised the save and map code without playing through those fights.

## Build checks

- All 30 C++ tests and 46 Python tests passed locally. The iOS workflow passed its combat, map, record, audio and rendering tests. The scene comparison matched 15,000 original game calls.
- The Windows distribution has 1,614 files. Only the executable differs from the previous Windows 92 distribution. The 1,607 iPhone data files match build 96, including both starter saves.
- The full IPA contains the verified ARM64 runtime. The app identifier, device family, minimum OS and file sharing settings match build 96.
- The workflow reported 191 dependency deployment-target warnings. The same libraries produced the same counts in build 96. Imported runtime symbols and the bundled MoltenVK binary match the previous build.

## iPhone verification

Physical iPhone behavior remains unverified for this build. Sign with the existing account and bundle identifier. Keep 60 FPS, 25% resolution and Original shadows for the next Apotos circuit. Play each act once, including both Hard stages and Titan, in any order.

Check the title edge, glow, timer and gauge labels on Titan, along with the new best time and map after a win. Reopen the app once to verify persistence. The frame-time review will separate Titan from the day stages and keep changes in graphics settings or thermal state visible. Watch Act 4 near 0:32 and the late sections of Act 5 when warm.

## SHA-256

| File | SHA-256 |
| --- | --- |
| World-Adventure-97.ipa | `affe6cb42b5a9b4fa2ac25186d7e2b3d472cddc3e7a5d690604b60d335d0d2b9` |
| UnleashedRecomp.exe | `ac2480050fa84ad9301da90b82c96f36ae6022a45e81a55c27d3f847a9542600` |
| World-97-recovery.zip | `9da51564a0c23f2bd2253c9dc748572a18ead0dc632fe586554fb81738345728` |
