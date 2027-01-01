# World Adventure 94 · Apotos frame pacing

[iPhone 1.0.24](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-94) · [Source](https://github.com/Ulises-Estrad/World-iOS/commit/571d26251cdb9f90bec53f2113cefdbb8d749e5a) · [iOS build](https://github.com/Ulises-Estrad/World-iOS/actions/runs/53187195349) · [Recovery](https://github.com/Ulises-Estrad/World-iOS/blob/main/docs/Recovery.md#build-94)

The unsigned IPA is ready for a physical iPhone test. Build 94 keeps the selected frame cap and uses the same graphics settings, stage files, controls and starter saves as 92. Windows stays on 92.

## What the phone showed on build 92

These are the original phone measurements, before the changes. The baseline uses 44,993 frames from 152 accepted five-second windows. It excludes loading, transitions and pauses.

| Run | Mean FPS | Worst 5 s FPS | Frames over 33.3 ms | Longest frame in ms | Shader misses |
| --- | ---: | ---: | ---: | ---: | ---: |
| Act 5, first | 59.41 | 55.86 | 14 | 121.5 | 2 |
| Act 3 | 59.00 | 53.38 | 0 | 32.9 | 0 |
| Act 4 | 59.75 | 58.81 | 3 | 61.3 | 0 |
| Act 1 Hard | 59.06 | 46.67 | 16 | 71.6 | 1 |
| Act 5, warm | 58.26 | 45.82 | 9 | 82.2 | 0 |
| Titan | 60.00 | 60.00 | 0 | 22.5 | 0 |

The first Act 5 run had two render-thread compilations of 42.8 and 34.7 ms. Act 1 Hard had one of 32.1 ms. Several larger game-update spikes occurred separately. Act 5's worst warm window averaged 45.82 FPS, with the phone reporting serious thermal pressure and no shader miss. Motion blur was already reduced throughout that window.

## Changes and checks

- The engine prepares the three missing alpha-tested variants alongside the original pipelines. Replaying the recorded shader and vertex IDs against all 217 cache templates reproduced the exact three missing variants. The other entries stayed unchanged.
- In release builds the engine avoids allocating a diagnostic record at every game lock. It uses the condition variable only when someone may be waiting. A six-thread stress test exercised recursive entry and owner changes. Release logging still catches invalid releases and timeouts.
- Metal skips the wait command when an upload has no input semaphore. A host test checked 54 combinations of command lists, waits, signals and fences. The two prior Act 5 runs had 7,869 more wait submissions than drawable acquisitions in matched windows. That count describes the opportunity for savings. It does not measure the gain on an iPhone.
- The frame limiter adjusts how early to wake based on measured delays. A deterministic clock simulation covered 576,000 intervals at 30, 60, 90 and 120 FPS. With a simulated 1 ms wake delay at 60 FPS, time spent yielding fell from 1.67 to 0.35 ms per frame. This test does not measure battery life or device temperature.
- All 43 Python and 25 C++ release-source tests passed locally. The GitHub Mac build ran the workflow tests, compiled the arm64 device executable and verified the runtime. The full package passed file checks on all 1,607 data entries. The app identity, deployment target, device family and starter saves match 92.

## Windows gameplay checks

The table compares the 92 and 94 lock paths using the same instrumented Windows game, scripted controls and isolated starter data. Each stage ran twice with each version. Across 24,004 accepted intervals, the timer measured the gap between game updates. The p99 column gives the higher of the two run percentiles for each version. All times are milliseconds. Each arrow goes from 92 to 94.

| Route | Mean interval | p99 interval | Over 33.3 ms | Mean game update |
| --- | ---: | ---: | ---: | ---: |
| Act 3 | 16.667 → 16.667 | 16.87 → 16.81 | 0 → 0 | 1.66 → 1.64 |
| Act 4 | 16.672 → 16.669 | 17.35 → 16.79 | 0 → 0 | 3.80 → 2.88 |
| Act 5 | 16.669 → 16.680 | 16.95 → 17.06 | 0 → 0 | 2.84 → 2.53 |
| Act 1 Hard | 16.667 → 16.667 | 16.74 → 16.74 | 0 → 0 | 2.45 → 2.26 |

These checks cover the stage openings with forward and boost held. They exclude loading and the first 60 updates after each load. Earlier diagnostic runs showed mixed CPU times. Windows scheduling and the short route limit comparisons. The tests do not reproduce the whole phone route, iOS scheduling, sustained heat or Metal presentation.

## Next iPhone run

1. Back up the current save. Sign the complete IPA with the same identity and bundle identifier as your installed copy. Keep your existing app in place.
2. Start cool and use the previous controller, 60 FPS cap and graphics settings. Keep the same power connection for both passes.
3. Run **Act 5 → Act 3 → Act 4 → Act 1 Hard → Act 5** in Apotos without closing the app. Follow the same Act 5 route both times. Note the approximate in-game time or landmark of any hitch. Leave the logs in place.
4. Compare first and warm passes separately. Look for the three former shader misses, one-second dips and frames over 33.3 and 50 ms. Compare thermal state, active motion blur reduction, limiter yield and wake overshoot. The default profile is `retry-paced`. An explicit profile file still overrides it.
5. The longest frame in each window now has nearby CPU, lock wait and synchronous upload timings for game update and render work. The timings may overlap. Keep missing CPU readings blank. The display's GPU timing sample is asynchronous.
