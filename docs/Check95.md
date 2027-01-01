# World Adventure 95 · Apotos frame times

[Complete iPhone package](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-95) · [Source](https://github.com/Ulises-Estrad/World-iOS/commit/cce045ad10c8c6182e1dd9185b596eafe53d7399) · [Mac build and tests](https://github.com/Ulises-Estrad/World-iOS/actions/runs/53201814519) · [Recovery](Recovery.md#build-95)

Version 1.0.25 is ready for physical iPhone testing. The two open questions are whether the warm Act 5 slowdown returns and whether Act 1 Hard still freezes. The Windows distribution remains on 92.

## Previous iPhone results

![Build 94 timing chart showing the warm Act 5 dip and Act 1 Hard freeze](Apotos94-timings.png)

Build 94 recorded 40,106 accepted gameplay frames. The table separates the two Act 5 passes. The FPS low is the lowest whole five-second window in each pass.

| Stage | Frames | Mean FPS | Low FPS | Over 33.3 ms | Over 50 ms | Maximum ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Act 5, first | 9,907 | 59.92 | 59.21 | 0 | 0 | 30.2 |
| Act 3 | 3,527 | 58.66 | 54.28 | 1 | 0 | 49.8 |
| Act 4 | 3,895 | 59.80 | 59.25 | 2 | 2 | 69.9 |
| Act 1 Hard | 13,121 | 59.55 | 54.94 | 13 | 8 | 246.4 |
| Act 5, warm | 9,656 | 58.43 | 44.27 | 14 | 0 | 39.9 |

Act 5 ran at 59.92 FPS on the first pass. The phone reported serious thermal pressure throughout the second pass. Around 70–75 seconds into the measured gameplay, one five-second window accounted for 13 of the 14 intervals over 33.3 ms. The worst one-second sample averaged 31.54 FPS. The blur reduction was already active in all 222 frames of that five-second window. Near its longest frame, the game update consumed 28.72 ms of CPU time, with 0.03 ms of measured lock contention and no synchronous texture upload time.

Process CPU time per frame rose from 15.77 ms on the first pass to 22.85 ms on the second. Those figures use differences between cumulative CPU readings for consecutive valid samples within a stage, thermal state and settings group. The first pass contributed 9,308 matched frames and the second 9,356. Process time sums multiple threads, so it can exceed elapsed frame time. The samples cover different parts of the route and do not isolate a single cause.

Act 1 Hard reached a 246.43 ms interval around 86.5 seconds. The one-second timing reports landed about 16 ms into each of three long intervals, including the worst one. The nearby game and render samples were too short to explain those stalls. Synchronous writes are a plausible cause. The previous log cannot prove that they were responsible.

## What changed

- Periodic frame and loading reports go through one ordered, bounded writer. Capture times are recorded when the sample is taken. The game can continue while the writer flushes. Full queues count dropped reports.
- Two scene routines process the same instance lists with fewer floating-point mode changes and copies. Tests compare memory, registers and floating-point state with the generated guest routines over 10,000 calls. The original code still handles exceptional cases.
- Each HUD node remembers its path classifications until it unloads. The actual visibility rules still read live stage state. Local comparisons matched all 18 categories across 30,061 path variations, including duplicate registrations and reuse.
- The iOS renderer reuses a producer per thread. An identical update can reuse an existing shader constant binding. Resets, changed bytes and pending updates still cause an upload.
- For the seven Apotos day acts, the default profile requests a 3 ms native event wait between idle controller polls. An input source can end the wait early. The Mac runner delivered the test source and took 320.15 ms across 30 idle waits (10.67 ms on average). The timeout is a request. The Mac result does not measure iPhone input latency. The SDL pump and the previous fallback remain in place. Pauses, loads, movies, suspended play and other countries retain their previous event-loop behavior. See [Apple’s run loop guide](https://developer.apple.com/library/archive/documentation/Cocoa/Conceptual/Multithreading/RunLoopManagement/RunLoopManagement.html) and [energy guidance](https://developer.apple.com/library/archive/documentation/Performance/Conceptual/EnergyGuide-iOS/MinimizeTimerUse.html).

## Windows checks

The tests ran on a separate, muted Windows desktop. Both comparison builds used matching graphics settings and input. The test harness enabled the same scene, HUD and rendering code used by the iOS candidate. It cannot reproduce iPhone scheduling, touch input, thermal pressure or Metal.

### Matched checkpoints

Both versions ran twice per checkpoint with their order reversed. The comparison used point markers 2302 and 23231 in temporary copies. It excluded loading and the first 60 frames after each load. Update and render preparation are mean wall times in milliseconds. CPU is the mean sum of cycle counts in millions from the update, render preparation and graphics submission threads.

| Stage / source | Frames | Update | Render | CPU | p99 ms | Peak ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Act 5 / 94 | 1,743 | 4.285 | 3.013 | 33.463 | 16.74 | 16.99 |
| Act 5 / 95 | 1,742 | 4.137 | 2.875 | 31.984 | 16.74 | 16.92 |
| Act 1 Hard / 94 | 1,322 | 4.227 | 2.518 | 29.501 | 16.73 | 17.72 |
| Act 1 Hard / 95 | 1,322 | 4.184 | 2.415 | 28.396 | 16.78 | 17.98 |

The measured cycles per frame fell by 4.4% at the Act 5 checkpoint and 3.7% at the Act 1 Hard checkpoint. These small samples show reduced work on this PC. They do not establish the size of an improvement on the phone.

### Stage entry

All eight entries followed their normal stage-select routes, with the original spawn settings restored. The input script held forward and boost and encountered retries. These checks cover the openings and some retries. They do not constitute full playthroughs.

| Stage | Frames | p99 ms | Over 33.3 ms | Peak ms |
| --- | ---: | ---: | ---: | ---: |
| Act 1 | 1,050 | 16.89 | 0 | 26.82 |
| Act 2 | 1,051 | 16.74 | 0 | 17.83 |
| Act 3 | 736 | 16.75 | 0 | 19.26 |
| Act 4 | 1,051 | 16.72 | 0 | 17.17 |
| Act 5 | 4,734 | 16.79 | 1 | 75.98 |
| Act 1 Hard | 5,310 | 16.74 | 0 | 16.97 |
| Act 2 Hard | 1,051 | 16.78 | 0 | 16.90 |
| Titan | 1,245 | 17.38 | 0 | 20.55 |

### Act 5 repeat check

The first row below shows the same build 95 pass as the stage entry table. Its 75.98 ms interval followed an automatic retry and did not recur on the second pass. The scripted Windows route differs from the physical playthrough. A similar elapsed time does not establish a common cause.

| Version / pass | Frames | Mean FPS | p99 ms | Over 33.3 ms | Peak ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| 95 / A | 4,734 | 59.95 | 16.79 | 1 | 75.98 |
| 94 / A | 4,739 | 59.96 | 16.81 | 2 | 37.88 |
| 94 / B | 4,740 | 59.99 | 16.81 | 0 | 24.52 |
| 95 / B | 4,738 | 60.00 | 16.72 | 0 | 16.92 |

Two additional 95 runs disabled the test harness’s high-frequency audio event trace. Of 9,469 measured frames, 1 exceeded 33.3 ms. The maximum was 39.94 ms. The release excludes the test harness entirely.

### Act 1 Hard writer experiment

A test-only sink paused for approximately 70, 125 and 246 ms while Act 1 Hard was running. Two synchronous runs and two with the release writer used the same injected waits. The synchronous runs peaked at 253.14 ms on the following frame. With the release writer, the next frame never exceeded 16.69 ms and the worst of the next 18 frames was 16.74 ms. This tests the behavior of a blocked sink. It does not identify the original source of the iPhone freeze.

## Device package

The Windows host suite passed 46 Python tests and 29 C++ test programs. The Mac workflow compiled the iPhone runtime, exercised the native event loop, compared both scene routines against the generated implementation and checked the executable markers. Local checks verified the arm64 device target, declared iOS 16.4 minimum, framework paths, bundle identity and file hashes. The linker warned that some library objects target iOS 18.5. Builds 94 and 95 share those warnings, the same 971 imported symbols and an identical MoltenVK binary. Compatibility on iOS 16.4 remains untested. All 1,607 game data entries, including the two starter save entries, match the 94 manifest. Personal saves are excluded.

## Next iPhone check

1. Back up your save. Sign the complete IPA using the same account and bundle identifier and update the existing installation in place.
2. Start cool, stay plugged in and keep the same 60 FPS cap, controls and graphics settings. Use the same route on both Act 5 passes.
3. Play **Act 5 → Act 3 → Act 4 → Act 1 Hard → Act 5** without closing the app. Note the location of any freeze, delayed input or missed button. The chart times are relative to the measured windows and may differ from the game clock.
4. Compare the second Act 5 pass at a similar thermal state. Inspect the lowest one- and five-second rates, time over the frame budget and the worst interval in Act 1 Hard. A cooler run alone does not settle the warm-performance question.
5. The longest interval is split into seven consecutive parts. `outside` is the time before the next presentation starts, `prepare` covers setup, `drain` waits for render submission, `swap` includes presentation, `retire` handles fence and frame resources, `pace` includes the limiter and `report` covers the remaining time before the sample. CPU, GPU and writer readings can overlap these intervals. Check `writer_peak_ms`, `writer_drops`, `event_pumps` and `native_waits` separately.
