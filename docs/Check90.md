# World Adventure 90 verification

[Full iPhone release](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-90) · [Source used for the build](https://github.com/Ulises-Estrad/World-iOS/commit/61451726b3d56ba36ed319a7e224da18a2610279) · [iOS build and checks](https://github.com/Ulises-Estrad/World-iOS/actions/runs/53080532818)

## What changed

Super Sonic gets a short camera jolt on contact with an enemy and a stronger one on the last Triangle hit. The timer and both health bars stay anchored. Misses get no extra feedback. The game prepares four attack sounds from its existing effects banks when a battle loads. It uses the same volume controls and one sound event per contact. Damage, charge, input timing and the final Triangle requirement are unchanged.

In a 960 × 540 Titan replay with the same attack sequence in builds 89 and 90, the arena moved 7 pixels left and 3 up on the first jab, then 7 left and 11 down on the kick. The timer and boss bar stayed at their original coordinates. At full strength the finisher pulse reaches 26 reference pixels at 720p. Individual displayed frames depend on the frame rate and contact timing.

The first 35 ms of the isolated attack sounds measured 6.1 dB stronger for a jab, 4.1 dB for a kick, 8.5 dB for a heavy strike and 8.4 dB for a slam. These are changes in the initial RMS level of each sound, before in-game mixing. The boost, shield attacks, dialogue and music keep their earlier levels.

## Windows gameplay

The shipping executable passed a 46-second startup and responsiveness check. The gameplay runs used the same combat implementation with separate test controls, event logging, audio capture and a temporary profile. Music was off so contact sounds could be measured. The controller replay against Dark Gaia Phoenix used normal health, enemy behavior and attack windows. At 60 FPS, it parried nine dives, connected 60 hits and used three Triangle sequences. It finished with 92 HP, an S rank at 1:25.26 and a return to the Chun-Nan act list via the loading screen.

### Health and results

The following controlled tests started each boss combat phase at full health. The test harness brought Sonic in range and supplied openings to repeat normal combos. The Perfect Dark Gaia test accelerated the three landing runs and shield clear and kept the opponent stationary during damage checks. The first five fights report health on a 100-point scale. The last two report raw HP. The event columns give the first observed simulation tick relative to the start of that test. These numbers describe combat order and cannot be compared with a player record.

| Opponent | Initial HP | At 1 HP | Triangle input | At 0 HP | Rank and exit |
| --- | ---: | ---: | ---: | ---: | --- |
| Titan | 100 | 2,137 | 2,467 | 2,545 | S, map |
| Dark Gaia Phoenix | 100 | 2,137 | 2,467 | 2,585 | S, map |
| Big Mother | 100 | 2,137 | 2,467 | 2,572 | S, map |
| Dark Guardian | 100 | 2,137 | 2,467 | 2,556 | S, map |
| Master | 100 | 2,137 | 2,467 | 2,555 | S, map |
| Egg Dragoon | 9,600 | 1,680 | 1,966 | 2,165 | S, map |
| Perfect Dark Gaia | 9,600 | 7,992 | 8,217 | 8,333 | S, map |

The Egg Dragoon run played Awakening before rank. A separate Perfect Dark Gaia check started at 360 HP. It reached 1 at tick 292, accepted Triangle at 317 and finished at 433. The four camera hits in that sequence reached 14, 16, 18 and 26 reference pixels. Both Gaia tests returned to the map.

### Timing and audio

The full Phoenix controller test completed at 30, 60 and 120 FPS targets. Each run recorded 60 distinct camera pulses, 60 player impacts, nine parries and three Triangle finishes. All three reached S rank and the world map. The 30 FPS run ended at 84 HP. The 60 and 120 FPS runs ended at 92 HP. At 30 FPS the display sampled a later portion of the finisher pulse and its recorded maximum was 17.6 pixels at the 720p reference size. At 60 and 120 the peak was 26 pixels.

I compared the logged contact events to the 48 kHz game mix. All 1,133 effects were present across 11 runs. They include 621 contacts in the first seven controlled tests, 332 in the full-health Gaia test and 180 in the three full Phoenix runs. The largest difference from a sound request to its match in the mix was 256 samples, or 5.33 ms. No measured combat sample reached digital full scale. The game's limiter did engage. This measures the Windows mixer and excludes speaker, wireless and iPhone output latency.

### Package checks

The local suite passed 31 Python tests and 19 C++ test programs. The Phoenix asset test also ran with the supplied game data. The release helper passed 19 tests including interrupted transfers, wrong hashes, missing parts and existing files.

The iOS job compiled the arm64 executable. The final unsigned IPA is 2,942,078,002 bytes. I checked all 1,614 Windows files, all 1,607 iOS data files and every other package member. The app bundle identity, minimum OS version and two starter save files matched builds 88 and 89. The build and packaging steps left the installed app and personal saves alone.

- Full IPA SHA-256 `b1f59a68405a824b1361f69dcfe6ada9e9a194d7c8d490f708f6f63af6ccea1b`
- Windows executable SHA-256 `8f30d7e4d1a198d46ef54bd87112499a6ce7f7d2a62f9b5a1506f23d5dea59a4`
- iOS executable SHA-256 `09c62dbef5131158c6565ad548a66a7b3e4374b767f9b48070641eef0d88b76b`

## Desktop log analysis

The offline log reader now distinguishes stage and loading changes recorded in the same millisecond. Shader fallbacks also carry an ordinal to distinguish separate compilations. Replaying 15 saved logs recovered the events without changing any accepted performance group. Three new regression tests raised the Python total to 34. This analysis change is separate from the release executable.

## Included changes from build 89

- Daytime Circle on PlayStation and B on Xbox slide on the ground and stomp in the air. L2 and R2 still start drifts. A controller replay and 56,250 input combinations checked this behavior.
- In Spagonia Act 5, balloon 2149 after the rainbow ring moved from Y 40.2665 to 40.7665. The [Sonic Unleashed Fixes notes](https://gamebanana.com/mods/361287) describe the same missed landing. The corrected data passed the full upper path at 30 and 60 FPS, including the four Light Speed Dashes, A rank and return to the act list. Isolated ring approaches also reached the goal at 90 and 120 FPS. The build 90 data manifest matches the one verified in 89.
- On iOS, drawable acquisition overlaps game updates. Completed pipeline cache batches can be saved earlier. Sustained GPU pressure at a 60 FPS target can temporarily reduce daytime motion blur. Apotos telemetry from a physical iPhone confirmed version 1.0.22 and the expected source commit. The attack sound and camera measurements here are from Windows.

## iPhone test

1. Back up the entire save folder. Sign the complete IPA using the signing identity and bundle identifier from the installed copy. Keep the same frame limit and graphics settings for the first comparison.
2. Try a missed swing followed by a normal combo and Triangle against Titan or Phoenix. Listen for separate attack sounds and check that the timer and health bars stay fixed. Try the same combo against Egg Dragoon and Perfect Dark Gaia. Check the last hit, rank time and return to the map.
3. At 60 FPS take the upper route in Spagonia Act 5 through both rainbow rings. Check that the balloon leads into the last ring. On a sharp bend, verify Circle slides, a trigger drifts and airborne Circle stomps.
4. Play Apotos Act 3 twice with the phone connected. Keep the same route and settings. Compare the first and second runs, including shader compilation, device temperature and long frames. Preserve the completed PerformanceLab logs for comparison with the measured build 88 session.
