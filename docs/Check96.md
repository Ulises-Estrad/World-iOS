# Build 96 for iPhone

[Get the unsigned IPA](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-96) · [Source](https://github.com/Ulises-Estrad/World-iOS/commit/6c47e022e07b1f8a34cf0332425105dac15e1ac7) · [iOS job](https://github.com/Ulises-Estrad/World-iOS/actions/runs/53214562700) · [Recovery](Recovery.md#build-96)

**Device test pending.** Build 96 targets the Act 4 hitch and the drop in frame rate during a second run of Act 5. All build 96 gameplay measurements below come from a Windows test build.

## What to check on the phone

Start cool, keep the same power connection, controller, graphics settings and 60 FPS cap. Play **Act 5 → Act 3 → Act 4 → Act 1 Hard → Act 5** without closing the app. Take the same route in Act 5. Watch Act 4 around 0:32 and listen for missing or lingering effects. Check the second Act 5 run around 1:10 and 2:10. Keep the session and performance logs together. Compare runs at similar thermal states.

## What happened on build 95

The iPhone recorded 41,261 gameplay frames across 139 accepted five-second windows. Loading and mixed intervals were excluded. No shader compilations were recorded in these windows.

| Run | Average FPS | Lowest five-second FPS | Longest frame | Time of longest frame |
| --- | ---: | ---: | ---: | ---: |
| Act 5 #1 | 59.93 | 58.91 | 65.8 ms | 180.05 s |
| Act 3 #1 | 57.91 | 53.91 | 32.9 ms | 16.68 s |
| Act 4 #1 | 59.72 | 58.65 | 129.9 ms | 32.29 s |
| Act 1 Hard #1 | 59.48 | 53.02 | 57.2 ms | 189.05 s |
| Act 5 #2 | 58.50 | 48.24 | 58.6 ms | 161.93 s |

![Build 95 frame timing on iPhone](Apotos95-timings.png)

In Act 4, update work used 124.3 ms of CPU time on the 129.9 ms frame. The build 95 logs could not identify individual sound releases. In Windows tests, repeated checks while closing sounds stalled the same update thread. The new timing fields can show how much of a similar hitch on iPhone coincides with sound cleanup.

The phone reported serious thermal pressure throughout the second Act 5 run. The 70–75 s and 130–135 s stretches averaged 50.35 and 48.24 FPS, with GPU times of 15.64 and 17.14 ms. The existing motion blur adjustment was active for 199 and 173 frames in those windows. Starting it sooner may reduce a burst. It cannot recover time already spent with blur off.

## Changes in 1.0.26

- **Sound cleanup.** During active Apotos day stages, the game sends the usual immediate stop after confirming the manager holds the last reference. It lets the mixer work for at most two updates before falling back to the normal release. The manager still handles destruction and reference counts. Pauses and stage changes discard the delay history. The pending list holds up to 32 entries per update.
- **Scene processing.** The iOS visibility routine reuses intermediate values. The comparison test checks memory and processor state against the generated guest code.
- **Warm Act 5.** With blur enabled at 60 FPS, an active Apotos day stage can now skip the optional blur pass earlier when the phone is under serious or critical thermal pressure. Each of two consecutive groups of 12 samples needs at least four intervals over 17.5 ms and six GPU samples at or above 15 ms. The usual five recovery reports restore blur during continued play. Pauses and stage changes reset eligibility. Saved settings, screen resolution and the frame cap stay unchanged.
- **Logs.** `voice_stops` and `voice_deferrals` count stop requests and delayed releases. `voice_release_peak_ms` records the highest total cleanup time for one update. `slowest_voice_release_ms` reports cleanup on the slowest frame. `warm_blur_starts` counts earlier blur adjustments.

## Matched Windows checkpoints

The comparison used two starting points per stage, two runs per build at each point and reversed run order. The 16 runs contributed 15,786 measured frames. The test used the game, scripted controls, Direct3D 12 and a silent audio output with the mixer active. Loading and the first 52 frames after loading were excluded. The two builds used matching test instrumentation. This measures CPU work and frame intervals on Windows. It cannot reproduce phone heat, Metal timing or audible playback.

| Stage and checkpoint | Longest frame, 95 → 96 | Longest update, 95 → 96 | Peak sound cleanup, 95 → 96 | Frames over 33.33 ms, 95 → 96 |
| --- | ---: | ---: | ---: | ---: |
| Act 4 · 2521 | 37.11 → 22.12 ms | 21.73 → 8.73 ms | 16.484 → 0.070 ms | 1 → 0 |
| Act 4 · 2031 | 35.11 → 23.32 ms | 21.87 → 8.25 ms | 15.513 → 0.089 ms | 2 → 0 |
| Act 5 · 2302 | 23.30 → 24.37 ms | 9.89 → 7.63 ms | 0.060 → 0.059 ms | 0 → 0 |
| Act 5 · 378 | 28.98 → 21.77 ms | 15.71 → 6.15 ms | 10.949 → 0.032 ms | 0 → 0 |

Across the two Act 4 checkpoints, 3 of 3,873 frames exceeded 33.33 ms on build 95 and 0 of 3,864 on build 96. In Act 5, average CPU cycles per frame on the three measured threads fell by 3.0%. Render preparation alone used 6.2% fewer cycles. At checkpoint 2302 the maximum frame time rose by 1.1 ms. At checkpoint 378 the maximum fell by 7.2 ms and average CPU use was almost unchanged.

Of the 15 Act 4 frames over 25 ms on build 95, 14 included more than 1 ms of sound cleanup. No Act 4 frames exceeded 25 ms on build 96. The 99th percentile fell from 20.30 to 20.08 ms. Act 5 had four frames over 25 ms on 95 and none on 96. Its 99th percentile barely changed, from 20.21 to 20.20 ms. These short tests give better evidence for fewer large spikes than for a sustained frame rate improvement.

The final code also preserves the upper half of the guest stack register. The differential test and the following stage entries use that final change.

## Stage select on Windows

The test restored the normal starting points, selected each entry from the map and sampled play with scripted inputs. Each run covered the opening portion of the stage. Titan uses the normal boss path and recorded no deferred releases.

| Entry | Measured frames | 99th percentile | Longest frame | Over 33.33 ms |
| --- | ---: | ---: | ---: | ---: |
| Act 1 | 1,116 | 18.49 ms | 19.72 ms | 0 |
| Act 2 | 1,080 | 19.86 ms | 21.85 ms | 0 |
| Act 3 | 1,142 | 18.40 ms | 19.07 ms | 0 |
| Act 4 | 2,859 | 20.01 ms | 20.79 ms | 0 |
| Act 5 | 4,759 | 20.29 ms | 28.64 ms | 0 |
| Act 1 Hard | 4,714 | 19.54 ms | 21.00 ms | 0 |
| Act 2 Hard | 1,099 | 20.30 ms | 21.08 ms | 0 |
| Titan | 941 | 17.72 ms | 18.28 ms | 0 |

## Verification

All 46 local Python tests and 30 C++ test programs passed. The macOS job verified the hook placement and checked 15,000 calls against the generated scene routines. The arm64 application has the same 971 imports, app identifier, device targets, deployment target and MoltenVK framework as build 95. The linker reports the same dependency warnings as before. Some prebuilt objects target iOS 18.5 while the app targets 16.4. Compatibility on older iOS versions requires testing on those devices.

The unsigned IPA contains all 1,607 game files. Their SHA-256 values, including both starter saves, match build 95. The installed game and personal saves were left alone. Windows stays on build 92.

Full IPA SHA-256 `0ccf22772fced7463c9bd9808861743bb4c6c7c62c92bb125be56a7b71694ca3`
