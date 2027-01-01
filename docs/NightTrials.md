# Night boss fights

Open the regular World Map and scroll to the last row in Apotos, Holoska, Empire City or Shamar. The trials share the installed arcade executable, controller, flight camera, pause menu and Results screen. There is no separate launcher.

| World Map row | Arena | Attack to counter |
| --- | --- | --- |
| Apotos → Titan | The last Mykonos night platform, widened around the windmills | Parry four consecutive contacts from the left hand or mallet |
| Holoska → Big Mother | The opening ice floe facing the natural arch on the Holoska coast | Parry all three stretch punches and the spinning sweep |

Both fights last **three rounds**. Tap **L1 + R1** just before each contact. Use [Super Sonic’s shared moves](SuperCombat.md) while steering. Release boost before striking. You can swing at any distance. Only a connected **× × ○** with both punches and both kick arcs earns a charge. Land three full strings and press **△** in reach to finish the round.

Four consecutive parries stagger the boss for ten seconds. During that opening the boss stops attacking. A full combo deals 4⅔ HP to a staggered target and 2 HP to an unguarded moving target. You keep charges you earned before the stagger. If the boss gets up before you start Triangle, it keeps the damage and your charges reset. The right stick controls the camera.

* **Titan** opens each round with an unblockable shockwave. The first follow-up has equal odds of a left-hand sweep or a three-hit mallet attack. Later choices have a 75% chance of switching moves. The mallet stays in the right hand throughout. Each contact counts separately. The fourth consecutive parry staggers Titan immediately, including partway through a mallet sequence.
* **Big Mother** opens with a body slam. The stretch punches go right, left, right in the first and third rounds and left, right, left in the second. Parry each descending palm, then the spinning sweep. Failing to parry any of the four attacks breaks the streak on both routes.

Watch for the charge at Titan’s chest and mallet. The blast sends wind from the paving past both shoulders and over Titan’s head. Titan keeps the ground it gains as it steps through a swing. The next attack starts from that stance. The Apotos flight arena has no wooden fences or barrels. In Holoska, fourteen groups of glacial ice use the coast’s terrain meshes at different depths along the shore. They break up and sink on the first blast and return on retry. Another 26 offshore groups remain beyond the blast. The platform, windmills, lamps, stone arch and main floe remain. The Holoska encounter omits the penguins. Over open water, a defeated Sonic splashes through the surface. The shoreline test uses the terrain at the landing position.

The left fist, mallet and stretch punches track Sonic through contact, including a last-second change of side or height. Parry each strike. Save the long retreat for the two unblockable slams.

Both slams send a dome out from the boss. Boost back as the boss commits and stay at the rim until the front passes. The dome expands 36.5 units in 16 ticks (0.27 seconds) inside a 47-unit flight radius. The collision check uses the curved surface at Sonic’s current height. Boost moves Sonic but offers no immunity. You cannot parry a slam. A hit costs 60 of 100 health, once per dome. Other hits cost 25. A surviving hit carries Sonic radially out to that side of the arena in 20 ticks.

### Reading the attacks

The windup varies from one attack to the next. Follow the arm or club as it comes around. Every parry still lasts 15 ticks. The last 14 ticks of each swing run at the original animation speed. At 60 Hz the possible timings are

| Attack | Ticks to contact |
| --- | --- |
| Titan spin | 58–86 |
| Titan triple | 113–141 for the first hit, then gaps of 45–68 and 40–63 |
| Big Mother stretch punch | 64–92 per punch |
| Big Mother spinning sweep | 88–116 |

Each encounter has its own timing state. Only entering an attack draws a new timing. Pausing or displaying a frame again cannot change it. The two gaps in Titan’s triple differ by at least seven ticks. The finisher contacts stay on fixed animation keys.

A full Triangle attack takes 19⅓ HP from the 100 HP gauge. Extra hits carry across the old thirds. A surviving boss gets up and Sonic needs to build three fresh charges. A lethal slam leads to Results. Boost remains available during normal flight.

## Boss intros

Titan falls 56 world units and Big Mother falls 50. Both hit the floor on tick 42. The camera follows the accelerating drop and shakes as the landing clip starts. The soles are fitted to the ground under each model. The entrance uses the fall, impact and roar cues from the bosses’ own banks.

The game assembles TITAN and BIG MOTHER pixel by pixel from the English boss texture. Each letter follows the original italic slope across 40 rows, preserving the metallic surface, dark outline and antialiased edges. The names play on the game's 180-frame Phoenix title animation, with a blue flame, moving highlights and a slide off screen. The wide-screen texture clipping follows Egg Dragoon.

## Terrain, rigging and previews

Both trials use the original night terrain and their own character models, skeletons and animation clips. Titan is scaled to 4.10 times its original height and Big Mother to 4.40 times. The Holoska court centers on the first DrifticeG floe, widened for the flight camera. All five pieces of the spire on its left edge are excluded, including its separate snow cap. The world map and loading picture come from the new in-game camera. Super Sonic uses the existing combat and effect pipeline. Titan’s club follows the original weapon tracks relative to the right hand.

### Music and finishers

* **Apotos** plays Windmill Isle Night (Battle Remix). Sonic sweeps Titan’s legs, rises into his back and dives headfirst into his chest in one continuous boost. The right glove leads and the left glove stays clear of the chest and face. The camera keeps Titan in view during the drive. The boost follows Sonic’s animated torso, and the contact flash follows his leading hand. Sonic raises his chin to look toward Titan. The three hits connect on ticks 14, 30 and 60. The pose follows the animated calf, back and chest surfaces. The palm-side knuckles stay on the chest as Titan falls. Titan hits the paving at tick 71. Sonic compresses into the impact, then springs back into flight.
* **Holoska** plays Cool Edge Night. Sonic dashes inside in four ticks. Six blows build a golden glow in 88 ticks. The camera follows his back as he bursts up to a height of 106 game units and banks over the apex at tick 32. Forward speed stays positive all the way to touchdown at tick 68. He dives headfirst with his quills still facing the camera. He rotates feet down before landing on one knee and his right fist. The impact shakes the camera and pushes snow outward before he lifts off.

The skinning matrices compensate for the half turn between Titan’s right-leg bind frames and the animation rig. Both knockouts fit the torso and supporting limbs to the floor. The game samples the terrain beneath the animated mesh. Grounded poses follow the stone or ice, while jumps and launches retain their height. The landing uses the existing Super Sonic skeleton. In Holoska, a separate collision index includes the sides and tops of raised objects. The finisher checks the landing footprint and camera path once at breakout, then bends the dive inward only as far as needed. The contact solver checks the raised surfaces again as the hand and boots touch down.

Titan and Big Mother use the same two-minute S limit as the other three-round fights. Best times have [dedicated record files](WorldUpdate.md#retries-and-records). Existing night-stage grades do not seed them. The new English names and objectives use the game's existing message fields.

## Asset preparation

1. Extract the owner's Mykonos and Snow night stages, their common terrain, lighting and material folders, plus EvilEnemyTitan and EvilEnemyBigMother. Keep the original filenames, including the two enemy CSB banks and the airborne and landing clips (appear01 and appear02). Convert the Havok clips for both enemies, Titan’s matching club tracks (including the neutral weapon pose) and all five Snow aurora models, each with its matching skeleton. Keep each converted `.anm.glb` adjacent to its `.anm.hkx`. The paired finisher reactions start with `titn_atk_chanse01_f` for Titan and `recb_atk_chanse01` for Big Mother. Include parts 02, 03 and 04 for both at 30 Hz.
2. Include the original woodfenceA and barrelA objects and their fracture meshes in EvilActionCommon_Mykonos. Include the iceberg fracture set and se_object_snw_evil.csb in EvilActionCommon_Snow. Extract the water landing bank into game/SuperSonic/se_player_sonic.csb under the same extraction root. Include the left and jumping shockwave variants with the matching three jump weapon tracks.
3. Run `python tools/build_night_trials.py <extracted-root> <game>/SoloGaia/Night.bin --windmill "Sonic Unleashed - Windmill Isle Night (Battle Remix).mp3" --cool-edge "Sonic Unleashed - Cool Edge Night.mp3"`. The music conversion uses `imageio-ffmpeg`. The pack contains both arenas, both skeletons, fourteen Titan clips, twelve Big Mother clips, the club and its light texture, the destructible scenery, 23 sound effects and both stereo tracks. The base Super Sonic, Phoenix and Dragoon data remain installed.
4. Use `python tools/night_previews.py --help` to rebuild map and loading textures from captured frames. Supply the combined Phoenix and Dragoon Windows data as the source, before the night overrides are applied. The writer preserves the Apotos Act 5 atlas and all following records. The preexisting Phoenix and Dragoon atlases must remain byte-identical.
5. Verify the hashes in `arcade/night_trials.sha256` for the two arena packs, shared effects, four loading textures and two World Map files. The game reads these files locally.

## Regression checks

* Check both waves at the rim and inside the blast. An inside hit costs 60 health and pushes Sonic out to the rim. Try all sixteen guard patterns and strafe through each contact. Only four successive parries should stagger the boss. Verify the left hand scores sweeps, the club stays in the right hand, and the opening Triangle camera clears nearby buildings.
* On both new map rows, verify the selected image and matching loading picture. Check each animated boss name, play all three rounds and return to the World Map after Results. Verify recovery after rounds one and two, a fresh charge count and the final knockout.
* Hold the landing on the ice and check both shoes and the right glove from the moment of impact through recovery. Check that the last hit drives Titan to the ground. Verify the music selection on both routes and on a return to Phoenix.
* During Phoenix, pause long enough to hear the song continue while combat and the stage clock remain frozen. Check that restarting fades to black before the game's Now Loading screen.
* On a wide display, watch the entire Egg Dragoon introduction and its replay after Restart. The title should clear the right edge without white fragments.

## Empire City and Shamar

[Master’s spell order and two staff counters](WorldUpdate.md#master-in-empire-city) · [Guardian’s tackle, counters and Triangle](WorldUpdate.md#dark-guardian-in-shamar)

The four encounters share the same runtime. The World Map uses the existing GoToNYETF and GoToPetraBoss entries for Master and Dark Guardian. The two arenas in SoloGaia/Duel.bin use separate model, texture, floor, and Results slots from the pair in SoloGaia/Night.bin. Only the requested terrain is read at first entry. The selected song is replaced on route changes and rewound on restart.

* **Master** uses the Empire City rooftop. Three copies of the caster circle the arena in the fire and lightning phases. Each caster sends three fireballs on different paths. The main volume, trail and flare use the three original em_dark_mstf_fire01 materials. Damage uses a swept sphere around the bright core. The trail is cosmetic. The wizard shader uses the body and staff maps, two scrolling noise samples, and separate falloff colors per form. The shared dark flame and smoke follow the animated spine.
* **Dark Guardian** uses the Shamar court. Arid Sands Night starts 1,630,080 stereo frames into its 48 kHz loop after the 306,263-frame lead-in. The first pass fades in over 480 frames. All subsequent passes include the complete loop.
* **Loading images** use the same native capture and BC1 encoder as the first two trials. Pass both city videos with `--master` and `--guardian` and choose their frames with `--master-frame` and `--guardian-frame`. The world map uses cell 8 in the country atlases 081 and 061.

The device workflow compiles code only. The local packaging step checks the hashes of both arena banks, their loading textures, and the shared arcade files. Game data and captures stay outside the source repository.

## Original effects

Run `python tools/build_boss_effects.py <extracted> <game>/SoloGaia/BossEffects.bin` to assemble the small shared bank. The input subfolders in SHEETS refer to unpacked game archives. The loader checks each name and dimensions before upload. The GPU uses the existing texture heap and depth-aware additive passes. Missing banks on older installations leave the original routes usable.

* Titan's mallet and left hand follow separate socket tracks. His warning and slam use the original shockwave rays.
* Big Mother uses the night aura and breakout effects. Ice impacts and falls into water add liquid spray.
* Master draws a form-dependent staff track and spell spiral. Dark Guardian uses the opening sphere, hammer energy and storm vortex.
* Phoenix adds a second vortex and wind sheet to reignition. Egg Dragoon spins its drill trail along the actual spindle.
* Perfect Dark Gaia samples the animated talon tips for both claw ribbons. The scratch burst follows contact.
* The common Super Sonic route retains the native game aura, boost and flight draws. The charged state and custom finishers retain their encounter-specific animation.
