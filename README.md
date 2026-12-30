# Sonic World Adventure

**59 playable entries across nine countries · 49 acts · 10 boss fights**

[**What changed and how it works**](docs/WorldUpdate.md) · [Route list](docs/Arcade-routes.csv) · [Tests and package checks](docs/WorldChecks.md) · [Build guide](docs/Build.md)

Choose **Start** to go straight to the World Map. Use **L1 / R1** to switch countries and the directional pad or stick to choose a stage. The flag follows the selected country while the globe turns. In **Options**, choose English or Japanese voices and adjust audio and graphics. Interface text stays in English.

## What changed in this build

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

Use [main](https://github.com/Ulises-Estrad/World-iOS) for the current source and [the iOS workflow](.github/workflows/compile-ios-ipa.yml) for the compiler job. The Actions artifact contains **code only**. The [packaging step](docs/Build.md#build-the-iphone-app) adds 1,588 verified game files from a clean local copy. Sign the completed IPA with the same identity and bundle identifier as the previous installation. Back up saves before updating.

On Windows, extract the complete ZIP into a fresh folder and run `UnleashedRecomp.exe`. Preserve the old save folder, including the files next to `SYS-DATA`, if you are migrating a profile. The runtime, generated game data and personal saves are separate from this source tree.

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
