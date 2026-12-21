# Sonic World Adventure

## Title and iPhone name

Run `python tools/build_world_adventure.py <extracted-Title> <game-root>` with ui_title.yncp and se_system_worldmap.csb from Title.ar.00. Keep the base game archive intact. The two outputs live under mods/DayStageArcade and are checked by arcade/world_adventure.sha256.

The title lookup selects the animated World Adventure scene. Three hidden sprites contain the Japanese caption, the TM mark and a second image of the caption in the glow. The menu language, button prompts and entry and exit animations stay in the native scene. The title impact at cue 27 is silent. Cue 26 still plays when the player presses Start. The title uses the original music bank and skips the 1.1-second wait for the muted impact.

The iOS template supplies Sonic World Adventure for both CFBundleDisplayName and CFBundleName. The executable, internal directory and bundle identifier keep their previous names. The local filename is Sonic World Adventure.ipa.

## Perfect Dark Gaia

Use the model and animations in BossFinalDarkGaia.ar.00 and BossFinalDarkGaia.ar.03. Extract em_boss_las2_body.model, em_boss_las2_body.skl.hkx and the three animation files below. Convert the HKX animations with the matching skeleton at 30 Hz in meters, Y up and +Z forward with right-handed coordinates. Place each .anm.glb beside its .anm.hkx original. Run `python tools/build_gaia_swipes.py <extracted-folder> <game-root>/SoloGaia/GaiaSwipes.bin` and compare with arcade/gaia_swipes.sha256.

| Source take | Attacking hand | Zero-based contact key | Source keys |
| --- | --- | ---: | ---: |
| las2_battle_b01 | Left | 50 | 121 |
| las2_battle_b02 | Right | 52 | 121 |
| las2_battle_a03 | Right | 42 | 97 |

Each take animates the complete 243-joint rig. The game keeps the eye anchor and selects the side nearest Sonic. Right-hand attacks alternate between two cuts. The lead-in follows the existing randomized 65–82 tick windup. Around contact the game plays one source key per two simulation ticks. Recovery blends to the continuing wait loop. The existing targeting rule locks the predicted flight path three ticks before contact.

The bake measures the farthest fully weighted point of each upper-hand nail in bind space. The renderer transforms those ten points using their finger bones. It adjusts the attacking arm for the middle nail to reach Sonic at the keyed contact. Collision follows the animated hand and all five nails. A parry holds the actual pose before recoil. Older data folders without GaiaSwipes.bin can still use their previous attack.

The packager checks that the iPhone executable supports all three takes before including the new animation data.
