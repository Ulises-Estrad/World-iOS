# Build 78 verification

Gameplay source at [60ce576](https://github.com/Ulises-Estrad/World-iOS/commit/60ce57626002a0d95849d6eb1f64958566b405ad) is shared by Windows and [iOS run 78](https://github.com/Ulises-Estrad/World-iOS/actions/runs/52836018937). [Recovery instructions](Recovery.md) cover the playable packages. The iOS job compiles and inspects the device app. It cannot verify a phone's GPU, audio session or controller input.

## Windows

The clean restored executable launched and opened Fleet with each of the English and Japanese audio tracks. Input and frame captures used a separate test executable with the same game logic, a private portable profile, simulated controls and logging. The test harness and its saves are excluded from the shipping builds.

| Route | Time between confirming Restart and entering the native loading state |
| --- | --- |
| Apotos Act 2 and Act 5 | 63 ms and 62 ms |
| Titan and Big Mother | 46 ms and 47 ms |
| Master and Dark Guardian | 46 ms and 63 ms |
| Dark Gaia Phoenix and Egg Dragoon | 63 ms and 47 ms |
| Perfect Dark Gaia duel | 63 ms, returning to the playable shield |

These are individual Windows observations. The old Egg Dragoon sequence took 281 ms here. Selecting No kept the fight running. All six standalone routes created a replacement director. Only a pending restart permits the factory to change the owner. The active director accepts the clear once. Egg Dragoon defers that acceptance during Awakening.

| Three-round run | Observation |
| --- | --- |
| Egg Dragoon, ordinary win | 00:58.91, S, Next reached the map |
| Egg Dragoon, restart then win | 00:59.23, S, Next reached the map |
| Egg Dragoon, death then win | Saved 3,541 playable ticks and exited results |
| Apotos Titan, restart then win | 00:54.30, S, 3,258 ticks saved, Next reached the map |
| Dark Gaia Phoenix, restart then win | 01:25.10, S, 5,106 ticks saved, Next reached the map |

For the full runs, scripted movement, parries, combos and finishers drive the fight. Short transition tests also used a staged last throw or a prepared Gaia phase boundary. The opening movie and the map do not count toward stage time. Egg Dragoon kept the timer hidden through entrance tick 228, both on initial entry and after fatal damage. The clock wrote 1/60 second at tick 229. A displayed frame may arrive later.

## Other checks

- The hold test used Cross on the PlayStation layout, A on the Xbox layout and keyboard X. Releasing cancels the progress ring. The skip input must be released before another skip.
- The duel uses the shield's laser model, timing measured from the shield attack and 25 damage. Its aim, camera and collision handling are still the duel's implementation. The seeker test registered hits on all 9,632 straight boosts and misses on all 19,264 late turns. These are deterministic trajectories, not a player success rate.
- The stepped ceiling was removed. The duel retains the eye exclusion radius 12.5, outer radius 136, vertical bounds of -17 to +21 relative to the eye, and the actual stage collision mesh. Of 216 high flight sweeps, 214 cleared and two met mesh surfaces. A test wall stopped the player at the configured body radius.
- The Python suite includes recovery and archive integrity tests. Windows ran the C++ tests for the globe, music, attack timing, checkpoints, Dragoon combat and route, Phoenix, starter ranks, movies, records and seekers. A separate harness exercised 16 result handoff sequences, including repeated restarts, unchanged and replaced directors, and the cinematic phase.

## Phone acceptance

1. Back up the existing profile before signing and updating with the same bundle ID. Test only on a device the owner chooses.
2. Start in both languages. Square should have no effect on a movie. Release Cross early, then hold for one second. Verify that the ring vanishes on release and the next screen receives no extra press.
3. On an ordinary act and a Super Sonic boss, cancel Restart once and then accept. Compare confirmation, Now Loading, stage music and control. Beat Titan and Phoenix after restart. Check the time, grade, Next and saved best after relaunch.
4. Enter Egg Dragoon, die and watch the full entrance. The clock stays hidden until steering starts. Win normally and after a restart. Watch Awakening fully on one run and skip on another. Confirm that the movie ends before the rank screen.
5. Play through the complete Dark Gaia approach. Check Colossus, the boost-to-Perfect movie, shield and duel in order. Compare laser telegraph and damage, turn across approaching purple missiles, and fly high near the rim. Check that a death resumes the duel while a manual restart returns to the shield.
6. Clear Apotos Act 5, relaunch and compare its saved score with Act 2. Verify the 140,000 S threshold. Check that a new Perfect Dark Gaia time survives relaunch independently. Complete the last required stage of a land mass, listen for the restoration cue and watch the globe return to the correct country.
