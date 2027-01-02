**59 playable entries across nine countries · 49 acts · 10 boss fights**

[**What changed and how it works**](docs/WorldUpdate.md) · [Route list](docs/Arcade-routes.csv) · [Tests and package checks](docs/WorldChecks.md) · [Build guide](docs/Build.md)

Choose **Start** to go straight to the World Map. Use **L1 / R1** to switch countries and the directional pad or stick to choose a stage. The flag follows the selected country while the globe turns. In **Options**, choose English or Japanese voices and adjust audio and graphics. Interface text stays in English.

## Build 97 for iPhone and Windows

[Get the full unsigned iPhone package](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-97) · [Display and save checks](docs/Check97.md) · [Recovery](docs/Recovery.md#build-97)

Version 1.0.27 draws the five animated Super Sonic entrance titles at display resolution. You can lower the 3D resolution to 25% and keep the original lettering and glow. The native HUD and timer keep their existing rendering paths.

**Back up the entire save folder before updating.** The combat damage changes start fresh times and ranks for all seven Super Sonic bosses. The globe recalculates the five affected pieces. Completed acts and daytime boss records still count. The previous game can still use your old boss files.

## Build 96 for iPhone

[Get the full unsigned iPhone package](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-96) · [Apotos measurements and iPhone test route](docs/Check96.md) · [Recovery](docs/Recovery.md#build-96)

Version 1.0.26 gives the mixer time to retire sounds between Apotos updates and reduces repeated scene checks. During sustained GPU pressure on a hot phone, Apotos can temporarily skip motion blur sooner. The frame cap, resolution, saved settings and data match build 95. Check the Act 4 hitch and a warm Act 5 run on an iPhone. Windows stays on build 92.

## Build 95 for iPhone

[Get the full unsigned iPhone package](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-95) · [Apotos measurements and iPhone test route](docs/Check95.md) · [Recovery](docs/Recovery.md#build-95)

Version 1.0.25 reduces repeated CPU work in scene processing, HUD checks and graphics submission. Periodic reports use a background writer. The default profile uses a native event wait during Apotos day stages. The frame cap, settings and game content match build 94. Test warm Act 5 performance and the Act 1 Hard freeze on a physical phone. Windows remains on 92.

## Build 94 for iPhone

[Get the unsigned iPhone package](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-94) · [Apotos checks and iPhone test route](docs/Check94.md) · [Recovery](docs/Recovery.md#build-94)

Version 1.0.24 prepares three additional shader variants during startup. It also reduces repeated lock bookkeeping and skips empty Metal waits during texture uploads. Frame pacing adjusts to the phone's wake-up delay. The frame cap and game data stay the same. Windows remains on build 92.

## Build 92

[Get the unsigned iPhone package](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-92) · [Test results and iPhone checklist](docs/Check92.md) · [Recover Windows](docs/Recovery.md#build-92)

A charged Triangle now takes a fixed 19⅓ HP from the five 100 HP bosses. Extra punches and kicks keep their damage, down to 1 HP. The final Triangle impact finishes the fight. Egg Dragoon takes 64 hits of 23 HP per barrage. Perfect Dark Gaia keeps four hits of 240 HP.

Titan, Big Mother, Dark Guardian, Master and Dark Gaia Phoenix each have their own stage call and stage name. A death retry prepares the new encounter during loading so the old defeat stays off screen.

## Build 90

[Get the unsigned iPhone package](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-90) · [Test results and iPhone checklist](docs/Check90.md) · [Recover Windows](docs/Recovery.md#build-90)

Super Sonic's punches and kicks move the camera on contact. Triangle ends with a stronger jolt. Four dedicated sounds sharpen the impact without raising the rest of the mix. The HUD stays still. Normal attacks can take a boss down to 1 HP. Land Triangle to finish.

## Build 78

[Recover the game and source](docs/Recovery.md) · [Windows and iPhone checks](docs/Check78.md) · [iOS compiler run 78](https://github.com/Ulises-Estrad/World-iOS/actions/runs/52836018937)

- Hold **Cross** for one second to skip a movie. On Xbox use A, or use X on the keyboard. Release to cancel. The opening and three boss movies use the selected voice language.
- Pause and choose Restart to use the stage confirmation and loading sequence. Egg Dragoon hides its clock during the entrance. The last duel restarts from the playable shield. A death keeps the duel checkpoint.
- Apotos Act 5 uses its own mission record. Its S, A, B, C and D score cutoffs are 140,000, 120,000, 100,000, 80,000 and 60,000. Perfect Dark Gaia records come from completed fights in this mode.
- Clear every installed stage and boss on a land mass to restore it. Pieces shared by two countries require both. The map returns to the chosen country after the event.
- The last duel uses the shield laser model and damage. Purple shots commit to their course on approach. The stepped ceiling is gone. Flight still respects the stage mesh and the outer play area. Vibration defaults to off on a new profile.

## Earlier changes

- **Holoska.** Ice uses normal running traction in all six daytime acts. You can still drift. The former sled courses keep their enemies. The 3D drift sections omit the mines and spikes, while the 2D sections keep all 33 original hazard placements. Enter the ramp to ride the whale and launch from the tail. You control the later jumps.
- **Eggmanland.** Ride the coaster, then run. The car breaks safely on chute contact. A new checkpoint precedes the robots. Egg Dragoon now sits above Dark Gaia in the stage list.
- **Time and records.** Day-stage deaths restore the last checkpoint’s score and time. Boss grades use clear time. A fresh record shows zero time and no letter until the first clear. Egg Beetle, Egg Devil Ray and Egg Lancer start with separate time records.
- **Combat.** All seven Super Sonic routes share flight, camera, strike timing, charges and voice handling. Gameplay uses a neutral muzzle. Results restores the original animated expression. Egg Dragoon’s flurry plays one alternating Triangle take.
- **World Map.** Repeated country changes turn the camera smoothly. Eggmanland’s floating section and exposed core are visible together. The sun follows its normal path. The stage description fits inside its panel.

[Running the sled routes](docs/WorldUpdate.md#running-the-sled-routes) · [Checkpoints and grade table](docs/WorldUpdate.md#retries-and-records) · [Menu and camera changes](docs/WorldUpdate.md#menus-and-transitions)

## Where to find every boss

| Country | Encounter | What to watch for |
| --- | --- | --- |
| Apotos | [Titan](docs/WorldUpdate.md#titan-in-apotos) | Escape the dome. Parry four consecutive left-hand or mallet contacts. |
| Mazuri | Egg Beetle | Clear in under 3 minutes for S. |
| Spagonia | Egg Devil Ray | Clear in under 3 minutes for S. |
| Chun-Nan | [Dark Gaia Phoenix](docs/Phoenix.md) | Avoid the feathers and counter all three dives. Striking the burning body costs health. |
| Adabat | Egg Lancer | Clear in under 3 minutes for S. |
| Holoska | [Big Mother](docs/WorldUpdate.md#big-mother-in-holoska) | Retreat from the slam, then counter three palms and the sweep. |
| Shamar | [Dark Guardian](docs/WorldUpdate.md#dark-guardian-in-shamar) | Read the hammer, leap and fist. The storm forces a retreat. |
| Empire City | [Master](docs/WorldUpdate.md#master-in-empire-city) | Evade both spells. Counter the staff drop and swipe after the copies merge. |
| Eggmanland | [Egg Dragoon](docs/Dragoon.md) | Change course through the barrage and save a fresh boost for the ice shot. |
| Eggmanland | [Dark Gaia](docs/WorldUpdate.md#perfect-dark-gaia-in-eggmanland) | Clear the approach and shield. The Titan fight resumes from the end of the glide. |

The six shorter Super Sonic encounters last three rounds. A clear through **2:00.00** earns S. Perfect Dark Gaia keeps its longer time table. The three day bosses require **less than 3:00.00** for S. A slower finish leaves a faster saved record intact.

## Super Sonic controls

| Action | PlayStation input |
| --- | --- |
| Fly, aim and lock on again | Left stick to fly, right stick for manual aim, R3 to return to tracking |
| Boost | Square or R2. Release before striking. |
| Combo | Cross → Cross → Circle. Land both punches and both kick arcs for a charge. |
| Parry | L1 + R1 together. The window lasts 15 ticks at 60 Hz. |
| Finisher | Triangle with three charges in range. Damage clears the charges. |

[Shared controller](docs/SuperCombat.md) · [Arena and effect details](docs/NightTrials.md) · [Title and Colossus animations](docs/WorldAdventure.md)

## Building and updating

[World-iOS](https://github.com/Ulises-Estrad/World-iOS) holds the source and recovery files. See the [recovery guide](docs/Recovery.md#build-97) for iPhone and Windows 97. The owner needs access to the draft releases as well as the Git history to restore the full development environment.

Since build 89, daytime stages reserve drifting for L2 and R2. Circle slides on the ground and stomps in the air. In Spagonia Act 5, the red balloon before the last rainbow ring is half a unit higher so the 60 FPS launch can reach it. The change ships in the stage data.

The [iPhone release](https://github.com/Ulises-Estrad/World-iOS/releases/tag/world-adventure-97) contains the complete unsigned IPA in two numbered parts and a Python helper. Run `python Get-World-97.py` in the download folder to assemble and verify it. The raw Actions artifact contains only the runtime. Keep the same signing account and bundle identifier when updating. Back up the entire save folder, including the boss records stored beside SYS-DATA.

| Source | Purpose |
| --- | --- |
| [Runtime catalog](src/UnleashedRecomp/patches/arcade_native_catalog.h) and [selector](src/UnleashedRecomp/patches/arcade_selector_patches.cpp) | Country order, stage sequences, records and menu behavior |
| [Gameplay and rendering](src/UnleashedRecomp/gpu) | Boss controllers, animation, terrain, effects, sound and cameras |
| [Patches](patches), [shaders](shaders) and [iOS](ios) | Pinned engine integration and graphics backends |
| [Manifests](arcade), [builders](tools) and [tests](tests) | Data preparation, package checks and regression coverage |

### Recovery for build 73

The [build 73 workflow](https://github.com/Ulises-Estrad/World-iOS/actions/runs/51647767077) compiled the iOS code. Its artifact contains only the executable and runtime. Use the complete IPA for SideStore.

The repository owner can retrieve the complete Windows, iOS, original game and development archive from the **World Adventure 73** draft under [Releases](https://github.com/Ulises-Estrad/World-iOS/releases). Sign in with write access, download Archive73.json and [Restore73.py](Restore73.py) together, and use GitHub CLI and Python 3.12 in a new destination:

~~~sh
gh auth login
python Restore73.py "D:/Restored/Sonic Unleashed"
~~~

For one package, add --only Windows73.zip or --only iOS73.zip. For the offline Git bundle, engine and build information choose --only Development.zip. The restore tool verifies each part. Read START HERE.txt in the restored folder for setup. Use [Build.md](docs/Build.md) for a fresh checkout. The build input and finale resources are required for development.
