# Sonic World Adventure

[Stage and checkpoint changes](docs/ArcadeRoutes.md) · [Build guide](docs/Build.md) · [Earlier verification](docs/Verification.md) · [Earlier releases](https://github.com/Ulises-Estrad/World-iOS/releases)

**Start** opens the world map. Switch between nine countries with L1 and R1, then move up or down to choose an act. The globe turns toward the last selected country, including when you change direction mid-turn. The flag tracks that country's location.

## Seven Super Sonic fights

| Country | Encounter |
| --- | --- |
| Apotos | Titan |
| Chun-Nan | [Dark Gaia Phoenix](docs/Phoenix.md) |
| Holoska | Big Mother |
| Shamar | Dark Guardian |
| Empire City | Master |
| Eggmanland | [Egg Dragoon](docs/Dragoon.md), then Perfect Dark Gaia |

The six three-round encounters give an S rank for a clear in two minutes or less. Perfect Dark Gaia uses its longer timer and a checkpoint at the Titan fight. A new best time replaces the previous record only when it is faster. In Options, choose English or Japanese for **Voice Language**. Menu text stays in English.

The iOS workflow compiles a code-only artifact. The full installable package also needs the matching game data. Keep your save backed up when updating.

## Earlier Titan downloads

The [download helper](https://github.com/Ulises-Estrad/sonic-unleashed-recompiled-ios/releases/download/v1.0.19-titan.4/Get-Arcade.py) fetches **Titan.4 for iOS** or **Titan.3 for Windows**, checks each part and saves one complete file beside the script. It needs Python 3.9 or newer. In the folder where you saved the helper, run the command for your platform.

| Platform | Windows command | Open the result |
| --- | --- | --- |
| **iOS** · main build | `py -3 Get-Arcade.py ios` | Sign and install the full `.ipa` with iLoader. Connect a controller. |
| **Windows** · testing and development | `py -3 Get-Arcade.py windows` | Extract the `.7z` into a fresh folder with 7-Zip. Start `UnleashedRecomp.exe`. |

On macOS or Linux use `python3` in place of `py -3`. If you downloaded every part and its matching `.manifest.json` yourself, put them beside the helper and append `--offline`. For Windows you can also extract `.7z.001` directly with all six pieces together.

Keep your saves backed up. To update an iPhone install, use the same signing identity and bundle identifier. For Windows, keep the old folder until you have moved your save and verified it in the new one.

## Perfect Dark Gaia

Choose **Eggmanland → Dark Gaia** for all three boost sections, the seven shield heads and the free-flight fight. The stage clock carries into Titan combat. Your final time determines the rank.

The iOS build retains the Metal fix from Titan.4. At default brightness, the attack smear samples a separate texture.

| In the Titan fight | PlayStation controls |
| --- | --- |
| Fly and aim manually | Left stick to move, right stick for free aim, R3 to lock back onto the eye |
| Boost | Square or R2 |
| Attack | Release boost, then press Cross → Cross → Circle. You can buffer both follow-ups. |
| Parry a claw | Press L1 and R1 together. The window lasts 15 frames at 60 fps. |
| Use the finisher | Land three full combos without taking damage. When the gold aura flares, use Triangle at close range. |

Punches deal damage and link into the spin kick. Both punches and both kick arcs must connect to earn one charge. Taking damage clears all charges. Charge stops at three. Triangle spends all three charges and can deliver the final blow.

## Project layout

| Location | Contents |
| --- | --- |
| [src](src) | Shared gameplay, rendering, sound and [stage list](src/UnleashedRecomp/patches/arcade_native_catalog.h) |
| [patches](patches) · [shaders](shaders) · [ios](ios) | Changes to the pinned engine, graphics backends and Apple support |
| [arcade](arcade) | Base catalog and checksums for 1,573 shared files |
| [tools](tools) · [tests](tests) | Source assembly, data preparation, packaging and regression checks |

The [recovery release](https://github.com/Ulises-Estrad/sonic-unleashed-recompiled-ios/releases/tag/recovery-v1.0.3) keeps the original Windows runtime, both upstream source archives and the unmodified boss files separate. [Arcade before Titan](https://github.com/Ulises-Estrad/sonic-unleashed-recompiled-ios/releases/tag/v1.0.19) remains available.

Built on [Unleashed Recompiled](https://github.com/hedge-dev/UnleashedRecomp) and [the iOS port](https://github.com/Markos-Th09/UnleashedRecomp). The daytime route uses [Eggmanland — Day Sections Only](https://gamebanana.com/mods/590834).
