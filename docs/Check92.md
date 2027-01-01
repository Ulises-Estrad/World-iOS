# World Adventure 92

[Download version 1.0.23](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-92) · [Source used for the build](https://github.com/Ulises-Estrad/World-iOS/commit/bc8abdf7ff9cb2f6482c3d1e44b4ac6874041e3c) · [iOS compile and tests](https://github.com/Ulises-Estrad/World-iOS/actions/runs/53096803209)

Release 92 uses [iOS workflow run 93](https://github.com/Ulises-Estrad/World-iOS/actions/runs/53096803209). The first compile produced the app, but its check still expected a single constant XML string for the shared archive. The new loader builds the node from its stage name. The [packager](../Package79.py) and workflow now check the six routes and their assets. The C++ tests verify the generated XML. All 13 individual missing-marker tests rejected the incomplete package. The game code is identical to [the Windows gameplay test commit](https://github.com/Ulises-Estrad/World-iOS/commit/d674aeac17e14462288752b72adf101fe017294f).

## Triangle damage

The old finisher used the amount of health left in the current third. Extra punches could leave less for Triangle to do. The [combat rules](SuperCombat.md#damage-and-recovery) now assign a fixed amount to each attack. A staggered target still loses one third to three complete combos and a Triangle. Extra hits count beyond that point. The last Triangle impact can take the last HP.

| Fight | First Triangle | Second Triangle | Final impact |
| --- | ---: | ---: | ---: |
| Titan, Big Mother, Dark Guardian, Master and Dark Gaia Phoenix, controlled openings | 81⅓ → 62 | 43⅓ → 24 | 1 → 0 |
| Phoenix, full controller run | 86 → 66⅔ | 52⅔ → 33⅓ | 19⅓ → 0 |
| Egg Dragoon | 7,296 → 5,824 | 3,520 → 2,048 | 1 → 0 |

The table shows health before the attack and after the slam or barrage. The controlled tests opened the target and moved Sonic into range. They used the combat controller to earn charges and apply damage. The full Phoenix test steered and attacked with scripted controller inputs through nine parries and three finishers. Perfect Dark Gaia keeps four contacts of 240 each. Its practice test used a shortened approach and supplied hits to exercise the 1 HP boundary, death and checkpoint return.

## Stage calls and retry

Titan, Big Mother, Dark Guardian, Master and Dark Gaia Phoenix now have [individual native stage calls](ArcadeRoutes.md#standalone-super-sonic-stages). They share Super Sonic's data. The Windows traces checked the name of the active stage document as well as the assets opened. Frame reports identify the encounter separately from the raw archive name, including in older logs.

The old death retry could show the defeated player for one frame after loading. The game now prepares the new encounter while the loading screen is active and holds the simulation there. The foreground gauges follow the opacity of the same game fade that dims the timer. In a 30 FPS capture of a Windows run targeting 60 FPS, the old Titan frame appeared between the black screen and the new entrance. After the fix, the first visible frame showed Titan overhead. The previous attempt stayed off screen.

## Checks performed

- Windows ran 21 C++ test programs and 42 Python tests. The Triangle regression exercised 85 starting states across five bosses and 16 for Dragoon, plus a separate check after Master healed.
- All five stage routes loaded under their own names in Windows gameplay. The XML checks also ran against the base game and six DLC archives.
- The 11 Windows runs at a 60 FPS target covered seven fights, including a Titan pause restart, deaths in Titan, Egg Dragoon and the Perfect Dark Gaia duel, and the full Phoenix controller run. Each reached an S result and returned to the world map. These are controlled test times. The tests used an isolated profile.
- At first entry and after death, Egg Dragoon kept the timer hidden at zero through tick 228. Tick 229 released the HUD and advanced the clock by one simulation tick. Awakening ran before the rank screen.
- Eight additional runs at 30 and 120 FPS targets repeated Titan’s death retry and Phoenix’s controller sequence twice at each setting. The same HP changes, S ranks and map returns held at both targets. In the first 30 FPS pass the test recorder sampled only the last tick of each rendered frame. It missed some commands. The mixed output contained the three Phoenix slams. A second pass recorded the calls to the audio mixer at each simulation tick. The Titan and Phoenix impact sequences matched the 60 FPS run. Across both passes the timing comparison used a 48 kHz capture and a 256-sample audio buffer.
- The release Windows executable passed a separate startup check. The gameplay tests used an instrumented build of the same encounter sources with scripted controls and a recorder. The release omits these test controls.
- The iOS workflow compiled the unsigned arm64 executable and ran the source tests. Package checks compared the runtime, app identity and all 1,607 data files. The starter saves match build 90. [Recovery instructions](Recovery.md#build-92) include the checksums.

## Next iPhone checks

Physical iPhone gameplay on this build still needs verification.

1. Enter Titan, press pause and choose Restart. Land three full combos while he is staggered. Try adding a fourth combo before Triangle on the next opening. Both Triangle attacks should remove the same amount unless the boss has less health left. At 1 HP, finish with Triangle. Confirm time, rank, Next and the return to Apotos.
2. Lose a life in Titan and Egg Dragoon. Watch the gauges fade, the loading message and the next entrance. Confirm no view of the previous defeat, no stuck hundredths and no clock advance during the entrance.
3. Complete the shield phase normally and note the time. Lose a life in the duel. Confirm the timer returns beside the health bars at the shield checkpoint, the title stays hidden and the result includes the checkpoint time.
4. For a thermal comparison, run Apotos Act 5 first from a cool start. Repeat it after the other acts at the same settings. Keep the order in the test notes.
