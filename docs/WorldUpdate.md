# World map, boss fights and day stages

[Player guide](../README.md) · [59 routes](Arcade-routes.csv) · [Release checks](WorldChecks.md) · [Build guide](Build.md)

This guide covers the changes from [Titan.4](https://github.com/Ulises-Estrad/World-iOS/tree/v1.0.19-titan.4) through the [seven-fight build with normal ice traction](https://github.com/Ulises-Estrad/World-iOS/commit/682571722a87fb719d9a56046a5abf27cbcf3542). The [complete source comparison](https://github.com/Ulises-Estrad/World-iOS/compare/v1.0.19-titan.4...682571722a87fb719d9a56046a5abf27cbcf3542) includes the intermediate changes. The sections below describe what shipped at the end of that sequence.

| To check a change | Where to look |
| --- | --- |
| Title, options, world map, country flag, loading, pause | [Menus and transitions](#menus-and-transitions) |
| Cool Edge ice, whale, 2D hazards and Eggmanland chute | [Running the sled routes](#running-the-sled-routes) |
| Death, checkpoints, time cutoffs, old records and empty saves | [Retries and records](#retries-and-records) |
| Flight, controls, combo timing, mouth, aura and sound | [Shared Super Sonic](#shared-super-sonic) |
| Individual attacks, counters, stages and finishers | [All seven encounters](#all-seven-encounters) |
| Rendering, timing, the iOS crash and data validation | [Engine and packaging](#engine-and-packaging) |
| Individual commits grouped by feature | [Change history](#change-history) |

## Menus and transitions

### Starting the game

- The startup sequence goes to the **Sonic World Adventure** title without the logo reel. The first action reads **Start** and opens the World Map. The original title animation stays in use. The title resource builder hides the Japanese caption, the trademark sprite and the caption’s second copy in the glow.
- The sound bank silences the old slash at cue 27. Cue 26 still acknowledges Start. Title music no longer waits 1.1 seconds for the slash. On iPhone, backing out at the title no longer offers to terminate the app. Circle still backs out of menus such as a restart confirmation.
- The iPhone home screen uses **Sonic World Adventure**. The internal app folder, executable and bundle identifier retain the earlier names. This keeps the same update path for a consistently signed installation.
- Options is one scrolling list with Voice Language, audio and graphics. English stays fixed for text. English and Japanese dialogue remain available. Applying the exposed settings no longer asks to reset the game. The game updates the live voice selection, and the mixer resolves a localized cue when playback begins. A line already playing can finish in its original language. Labels scroll only if their rendered width exceeds the row.
- Arcade omits the achievement UI, unlock path and achievement save handling, including the former Ring Leader notification in Apotos Act 5. Existing achievement files can stay in an old profile. Results goes directly through the normal completion message after Next, skipping the medal and experience menus.

See [title and audio resources](WorldAdventure.md), the [title builder](../tools/build_world_adventure.py) and the [engine patch](../patches/arcade.patch).

### Country selection

The [runtime catalog](../src/UnleashedRecomp/patches/arcade_native_catalog.h) orders 49 acts and 10 boss rows in nine countries. Eggmanland lists Act 1, Egg Dragoon and Dark Gaia in that order. Menu labels and internal mission sequences are separate, so selecting a new encounter leaves the other missions intact.

1. **Input.** L1 and R1 change countries. A new tap or stick flick can interrupt a held direction’s repeat delay. The selector rebuilds the list and changes the country caption and flag together. It suppresses the delayed second copy of the marquee for stage labels that already fit.
2. **Rotation.** The selector reads the native picker’s marker coordinates. It passes angles to the renderer without retaining guest pointers. The camera takes the shortest turn around the longitude seam. A critically damped spring retains velocity when the target changes. Its vector speed is limited to 72 degrees per second, and a long frame contributes at most 50 ms. Repeated taps retarget the current turn.
3. **Flag.** The pin is projected from the country's real direction in the original 1280 × 720 layout. It fades at the horizon and next to the menu panels. The camera can move without dragging the flag off its geographical point.
4. **Eggmanland and sun.** Looking directly at the marker lined the floating section up with the exposed core. An extra 26 degrees of pitch and 18 degrees of yaw separate them in the view. The marker stays fixed. The game initializes its daylight sun once and retains the original sky, planet pieces and reflection effects. The camera no longer pins the sun behind Earth. Ocean and cloud reflections are still visible.
5. **Text.** The mission description has its own text box outside the panel transform. Its new origin and 276-unit width keep the English objective, including “Head for the goal!”, inside the right-hand panel. The row, caption and icon retain their own placement rules at wide aspect ratios.

[Selector hooks](../src/UnleashedRecomp/patches/arcade_selector_patches.cpp) · [Camera and projection math](../src/UnleashedRecomp/patches/arcade_globe.h) · [Orbit regression test](../tests/arcade_globe_test.cpp)

### Entering, pausing and leaving a fight

- The native World Map cells and Miles Electric screen use the encounter previews. Phoenix replaces the blank boss card. Dragoon shows the lava arena. Master and Guardian use shots without introductory lettering. The loading image fills the display under the original LCD treatment, including the narrow strips at both edges of Dark Gaia’s image.
- The three-band arrow wipe reveals the stage. The transition keeps the underlying host stage covered while the selected scene takes over. The matching audio route suppresses the brief Perfect Dark Gaia music on entry to the other fights. Restart uses the dark fade and Now Loading sequence.
- The fight HUD brings in the timer and both bars together. The timer uses a colon glyph. The boss introductions retain their own animated names. The night trial names use the night lettering treatment. The layout respects the inner area of wide displays.
- Pause freezes the combat clock and accepts Resume, Restart and Quit Game. Phoenix music continues in the pause menu. Back from a warning restores the list and button prompts. The combat controller ignores menu input during handoffs.
- The finishing blow freezes the time. The native result director takes control under the fade. The camera and Sonic’s entrance continue in the arena. Only the time row, new-record indicator when earned, and grade remain for bosses. The hidden score widgets and their animated highlights must stay hidden on wide displays. The return transition covers the previous world until the menu is ready.

[Phoenix integration](Phoenix.md#integration) · [Dragoon presentation](Dragoon.md#native-scene-and-animation) · [Timer layout](../src/UnleashedRecomp/patches/phoenix_timer.h)

## Running the sled routes

The [on-foot builder](../tools/arcade_on_foot.py) edits object sets in the original stage archives and the corresponding loose overrides. It checks input hashes, object type and set ID. Replacements preserve archive offsets. The [eight output hashes](../arcade/on_foot.sha256) cover both copies of the four affected layouts. The [regression tests](../tests/test_on_foot.py) also protect nearby objects and the distinction between side view and forward view.

### Cool Edge in Holoska

| Area | What changed | How it works |
| --- | --- | --- |
| Ice in all six daytime acts | Running, stopping and turning use normal ground traction in 2D and 3D. Manual drift still works. | The contact code maps Havok property `0x2010` to movement flag 8. The hook at `sub_82317EA0` calls the original query and clears a positive result for that flag only in `ActD_Snow` and `ActD_SubSnow_01` through `05`. Other flags, collision geometry, surface sounds and effects keep their original data. The night boss is outside that list. |
| 3D sled routes | Sonic runs and drifts. The placed mines and spikes that obstructed the drifting line are gone. | A per-archive and per-layer list removes 80 bombs, 34 spike-ball sets and 62 spiked cylinders across layouts. The enemy spawn list remains available. The totals span multiple layouts. |
| Whale approach | A successful ramp entry guides Sonic across the whale without manual steering. Missing the ramp still has consequences. | A longer native control lock carries the player over the back. The water bypass has a stop before the whale so a missed approach ends in a fall. |
| Tail launch | Sonic rises as the tail flips and lands at the start of the 2D ice. | Whale 2670 begins the tail cue near X = −1216. The rising joint begins near −1218. Two jump collision actions follow the first lift, then send Sonic to the dash panel. The Hard board has a different launch heading. Two robots flank that landing. The camera blends to the side and the player regains control on the original route. |
| 2D former sled sections | All 33 previously removed placements are back, including 18 spike-ball sets, 14 cylinders and one bomb. | The clear list excludes the stretch after the whale between gates 2152 and 2619, the circuit’s opening side view and the return at gate 42447. The restored definitions match the clean object data. |
| First side-view spike pit | The launch carries a runner over the far lip. The later rows still need manual jumps. | Boards 2153 and 2854 use speed 33 for both normal and boosted entries. At 28, the runner reached the lip near X = −1609. The existing panel is near −1614. Other boards keep their own speeds. |

The steering assistance belongs to the whale crossing. The automated jumps in the verification capture were controller inputs supplied by the test harness. The shipped game leaves the later spikes active.

### Eggmanland

Keep the rollercoaster ride, detachment and airborne car. The first ground contact after launch runs the original vehicle break on the green chute. Sonic keeps his rings. The break no longer depends on taking damage. The exit briefly guides the runner while the camera turns.

A new `PointMarker` at Z = −55 saves the run before the first robots. The chute removes 13 laser sets and 16 spike sets across the base, Normal and Hard layers. The builder uses space from a removed object for the checkpoint. The robots, route exit and unrelated obstacle sets remain. Death after the marker resumes the on-foot run.

[Route details](ArcadeRoutes.md) · [Movement filter](../src/UnleashedRecomp/patches/arcade_selector_patches.cpp) · [Player and checkpoint hooks](../patches/arcade.patch)

## Retries and records

### What a death restores

| Situation | Time after retry | Other state |
| --- | --- | --- |
| Day act before a marker | Zero | Score and marker counters clear. |
| Day act after a marker | Exact saved stage time | Enemy points, trick points, marker count and recorded marker speed return together. |
| New act or explicit Restart | Zero | The prior marker is discarded. |
| One of the six three-round Super Sonic fights | Zero | The encounter starts again. The best clear on disk stays intact. |
| Perfect Dark Gaia during the shield | Zero | All seven shield targets return. |
| Perfect Dark Gaia after the transition | First controllable time in the Titan battle | The shield and glide count once. A second death before another hit reuses that same checkpoint. |

[DayCheckpoint](../src/UnleashedRecomp/patches/day_checkpoint.h) saves the raw big-endian clock bits at document offset `0x5c` with the score fields. It waits for the game document to become playable after the reload. It does not retain the old document pointer. The boss [clock and record code](../src/UnleashedRecomp/patches/super_records.h) separately freezes the final time when the fight ends.

### Reading the grades

| Grade | Egg Beetle, Egg Devil Ray and Egg Lancer | Titan, Big Mother, Phoenix, Dragoon, Guardian and Master |
| --- | --- | --- |
| S | Below 3:00.00 | Through 2:00.00 |
| A | 3:00.00 to 3:29.99 | Above 2:00 through 2:30 |
| B | 3:30.00 to 3:59.99 | Above 2:30 through 3:00 |
| C | 4:00.00 to 4:29.99 | Above 3:00 through 3:30 |
| D | 4:30.00 to 5:29.99 | Above 3:30 through 4:30 |
| E | 5:30.00 and above | Above 4:30 |

Every boss presents time and rank. Ordinary acts keep their high score, best time and grade.

**Perfect Dark Gaia** keeps its longer stage-specific thresholds. The result hook reads the game’s time points, clears the six fields at offsets 28 through 48, then writes the time points back as the total. It walks the stage’s native S, A, B, C and D thresholds in order. A clear below the D threshold gets E. This preserves the original grading curve for the full shield and Titan sequence.

- **Empty saves.** The original data can report a valid E index with a placeholder of 99 minutes or 99:59.99. The selector validates the time as well as the grade. An untouched act shows zero score, zero time and no rank. An untouched boss shows zero time and no rank. For rows read directly from the original save, a time of exactly 99:00.00 is indistinguishable from the first placeholder. The selector also treats native times at or above 99:59.99 as empty. The nine separate best-time files do not use this test.
- **The three day bosses.** The hook at `sub_8235C908` lets the game build its native result and replaces the score categories and rank before the results widgets consume them. The [record manager](../src/UnleashedRecomp/patches/super_records.h) stores displayed hundredths in `.boss-beetle.v1`, `.boss-devil-ray.v1` and `.boss-lancer.v1` files alongside the save. Old score-derived ranks stay in the original save but no longer supply these rows. A 2:59.99 clear gets S. Exactly 3:00.00 gets A.
- **The six shorter Super fights.** Each `.super-*.v2` file stores the best clear in 60 Hz ticks. Conversion corrects downward float rounding on exact hundredths. The game can still calculate internal points for the result director. Rings, hit count, damage taken and score bonuses have no independent weight in the displayed grade.
- **Build 97 combat reset.** The six shorter fights and Perfect Dark Gaia now use separate v2 records, including `.boss-perfect-gaia.v2` for Gaia. Previous times, scores and grades remain in the v1 files for rollback. Each affected map piece stays away until all its required rows have fresh clears. Regular acts and the three daytime boss records still count. A new clear survives the next launch.
- **New Record.** Only a faster clear replaces a valid best. Building a second copy of a native result cannot clear the first copy’s improvement flag. The record writer checks the value against its stored complement, writes a temporary file and renames it. A Windows lock is scoped to the individual record. A sharing failure preserves the current best and removes an incomplete temporary write.

[Checkpoint tests](../tests/day_checkpoint_test.cpp) · [Time and record tests](../tests/super_records_test.cpp) · [Native rank hooks](../patches/arcade.patch)

## Shared Super Sonic

The same [flight and combat controller](../src/UnleashedRecomp/gpu/titan_flight.h) supplies all seven encounters. Each boss owns its target volumes, resistance, guard conditions and Triangle sequence. The controller supplies the four hit opportunities and the three-charge limit.

| Input | Response |
| --- | --- |
| Left stick | Fly relative to the camera. Keep steering during ordinary strikes. |
| Right stick, then R3 | Turn and pitch the view. Click to return to boss tracking. Attacks with a directed camera temporarily frame the action. |
| Square or R2 | Boost. This cancels ordinary attacks and clears pending links. Release before attacking again. |
| Cross or Cross twice | Punch at any range. Only a hit deals damage. |
| Circle | Spin kick with two separate contacts. A standalone kick does not earn a charge. |
| Cross → Cross → Circle | Both fists and both kick arcs must connect to award one charge. A miss preserves damage already dealt. |
| L1 + R1 | A fresh press opens a 15-tick guard at 60 Hz. A successful counter preserves charge. Taking damage clears it. |
| Triangle | Spend three charges in reach. A press during the final kick can be buffered through its active frames. |

On a continuous sequence, punches hit on ticks 6 and 20. The kick starts on 32, hits on 49 and 61, and stays active through 79. Triangle can replace recovery from tick 80. Multiple hit tests against one fist still count once. The input queue remembers short presses through a parry hold. Guard duration stays consistent while enemy windups vary, so reading the incoming strike matters. See [the timeline](SuperCombat.md) and [contact tests](../tests/attack_timing_test.cpp).

### What the player sees and hears

- The base flight effect comes from the game’s particle manager. The renderer transforms the original boost cones and aura emitters together with the player. The additional gold aura is reserved for three charges. A finisher can add its own motion effects. The player’s glow can illuminate nearby terrain.
- The player pose, particle placement and camera use the same actor transform during the change to Results. This keeps the light with the flip and final pose. The presentation uses the existing entrance path so that the player moves into frame.
- A mouth and the two cheeks share one mesh strip. Pulling the lip joints into a frown could tear the muzzle. [The replacement geometry](../src/UnleashedRecomp/gpu/super_muzzle.h) clips the unbroken cheek at the center plane, mirrors it, preserves the material coordinates and binds it to the mouth reference. The [actor pass](../src/UnleashedRecomp/gpu/titan_actor.inl) selects that surface for gameplay and the original animated mouth for Results.
- [Voice selection](../src/UnleashedRecomp/gpu/titan_voice.h) suppresses the two Super Sonic damage takes before either language can fall back. Ring loss, shield impacts, punches, kick sounds and Triangle efforts still play. An unavailable Japanese attack take can fall back to English.
- The custom trials use the original player actor and native rendering path. The shared [effect bank](../tools/build_boss_effects.py) supplies several of the original boss particle textures. New paths, timing, contact points, lighting and finishers are specific to these encounters.

## All seven encounters

The six shorter fights have three rounds and use Triangle to end a round. Entering an opening can make the target easier to reach or more vulnerable. You can attempt ordinary attacks during flight. Phoenix’s flame shield is an explicit exception to safe contact. Perfect Dark Gaia retains its shield and Titan structure.

### Titan in Apotos

**Windmill Isle Night (Battle Remix).** The enlarged Titan drops into the widened night platform. Its mallet stays in the right hand. The renderer corrects a half-turn mismatch in the right leg's bind frames. Ground support comes from the animated feet or the fallen torso and limbs. The windmills and lamps remain, with the barrels and fences removed from the combat floor.

- Fly back during the chest and mallet charge. A strike releases wind past the shoulders and head. This expanding dome cannot be parried. The 36.5-unit front crosses most of the 47-unit arena radius in 16 ticks. A hit costs 60 health and drives Sonic toward the rim. The test accounts for height.
- After the slam, Titan chooses a left-hand sweep or a three-contact mallet sequence. The first choice is even. Later choices favor switching attacks. The hand and mallet have separate contact tracks. Four consecutive counters stagger Titan, including mid-combination. A missed counter breaks the streak.
- Triangle sweeps the legs, lifts Titan from behind and sends Sonic headfirst into the chest. The three contacts use the calf, back and chest on ticks 14, 30 and 60. The body reaches the paving on 71. Sonic compresses and springs away. The club breaks at defeat. Recovery keeps the ground Titan gained during its attacks.

### Big Mother in Holoska

**Cool Edge Night.** The stage uses the coastal floe facing the ice arch. Fourteen irregular groups of ice break up at the first body-slam blast. Another 26 groups farther out remain. The night stage omits penguins. Dark flame follows the animated body sockets. A fatal fall over water ends with spray at the water surface.

- Escape the body-slam dome, then parry three descending stretch punches and the spinning sweep in succession. The leading arm changes in the middle round. The counter corresponds to the incoming hand. Moving sideways alone does not break its tracking.
- Triangle enters the body in four ticks. Six interior hits build up gold light before the breakout. Sonic rises in one continuous arc, turns headfirst toward the snow, rotates upright and lands on one knee and fist. The landing checks nearby raised surfaces, adjusts the path and checks hand and boot support again at touchdown. Impact adds camera shake and snow.

[Attack timing and terrain](NightTrials.md) · [Trial simulation](../src/UnleashedRecomp/gpu/phoenix_battle.h) · [Animation and shading](../src/UnleashedRecomp/gpu/phoenix_stage.inl)

### Dark Gaia Phoenix in Chun-Nan

**Dragon Road Night.** The courtyard keeps the pond, lighting and scenery. The old jar and platform obstacles are gone. The opening call shakes the camera and emits clear waves. Reignition uses the color of the flames. The same white and purple body remains visible when the fire goes out.

| Round | Wingbeats × projectiles | Total | Direct approach |
| --- | --- | --- | --- |
| 1 | 4 × 6 | 24 | 0.95–1.35 s |
| 2 | 5 × 8 | 40 | 0.85–1.25 s |
| 3 | 6 × 10 | 60 | 0.75–1.15 s |

- Each downstroke releases flat banking feathers and spinning corkscrews. Each has its own approach, commitment and lifetime. The latter turn more sharply and trail more fire. Impact with the player or terrain and expiry cause explosions. Contact with the burning bird punishes the player.
- The first two dives fly through the target and climb into rolling returns that can extend outside the arena. All three dives must be parried in the same set. A failed set repeats the dives. On the third success the bird recoils, loses fire and droops over that location.
- A ten-second opening begins at burnout. Each Triangle pass takes one twelfth of the remaining round health measured at the start of Triangle. Six passes leave half for the downward slam. Thin gold electricity marks the passes. There is no throw.
- A timeout or nonfatal slam leads to spinning reignition. The initial recovery breaks three nearby pagodas. Recovery pushes Sonic away without damage. The last impact leaves the bird on the paving with its eyes closed as the game fades to Results.

[Phoenix mechanics, asset extraction and timing](Phoenix.md) · [Stage bank and audio](../src/UnleashedRecomp/gpu/phoenix_assets.h)

### Egg Dragoon in Eggmanland

The native lava scene supplies the host, with the original machine, pilot and drill animations. This route redirects the host music request to the Dragoon intro and loop. Returning to Dark Gaia restores its own bank.

1. **Vulcan.** The gun sends 48 rounds in the opening volley and 60 in later volleys. Some lead Sonic or cross his route. Others turn in behind him. At range, the second and fifth rounds of each six-shot group take wider arcs. Two shots use the Phoenix feather velocity smoothing to follow changes in all three axes. The controller samples recent movement and tightens its aim against tight circles, repeated reversals and sustained straight boosts. Traveling across the arena and changing direction after a shot commits opens a gap.
2. **Damage and movement.** The first bullet costs two health and triggers a block. Guarded rounds cost one. A boost can break the block. Player hits use the bullet response without the machine’s damage clang. Dragoon retreats while firing but can be overtaken. Releasing boost within striking range allows normal attack contacts against its armor.
3. **Ice and drill.** Continuously holding boost leaves the ice locked on. A fresh boost in the final six windup ticks or during flight commits the shot to that position. Sonic still has to leave its path. A hit freezes him until shatter. Every clean miss leads to the drill, including when a bullet connected earlier. The approach varies from 43 to 69 ticks. The counter uses the moving drill and its keyed contact.
4. **Stall.** A parry opens one fixed ten-second window. Hits do not extend the deadline. A timeout restores only the current round’s armor and clears charge. The three completed rounds each remove a third of the 9,600 HP total.
5. **Triangle.** The 64-contact punch barrage shortens the gap between punches until it reaches two ticks. The launch sends Dragoon backward. The controller computes the remaining distance to the rim, brakes inside it and tests the path against the arena. The first two recoveries replay the entrance motion at double speed with steering available after the release. The last launch ends in the distant explosion.
6. **Voices.** A recovery hit cannot retrigger the recovery line. Triangle uses one localized effort at the start of each barrage. The sequence is `triangle`, `triangle_growl`, `triangle` in either language. The ordinary punch grunt no longer precedes it.

[Flight and cannon logic](../src/UnleashedRecomp/gpu/dragoon_fight.h) · [Sound events](../src/UnleashedRecomp/gpu/dragoon_runtime.inl) · [Full Dragoon notes](Dragoon.md) · [Controller regression tests](../tests/dragoon_fight_test.cpp)

### Master in Empire City

The wizard descends over the night rooftop with Sonic already present. The music starts on a later phrase of the night battle theme. The scene bank stores the chosen opening, and the mixer uses the full loop for subsequent repeats. The staff follows the hand. Form-specific colors, scrolling texture detail, flame and smoke follow the animated body.

- Master opens with Power or chooses Heal below half health. The spell order is randomized. Each cycle includes both Fire and Thunder before the three figures reunite.
- Three orbiting casters launch three large fireballs each. The spread mixes a plunging shot, a rising low pass and a wide hook. The bright core has a swept collision test. A trail alone cannot hit. The flight camera stays behind Sonic during the barrage.
- Thunder warns with marks on the floor. Six pulses lead to a larger simultaneous strike. The controller spaces marks and increases the count in later rounds. It clears outstanding hazards on the transition out of the spell sequence.
- The returning wizard twirls the staff, drops it, then swipes. The twirl has a sound but cannot deal damage. The drop uses source key 85 and the follow-up uses key 26. The two contact sounds begin 10 and 7 ticks early to put their peaks at impact. Counter both to stagger Master into a lower hover.
- Triangle makes one low circuit on ticks 6–20. Angled spears lift Master at tick 30. A climbing path carries Sonic into the second circuit on ticks 60–73 without an intervening punch. A central spear drives through the target on tick 88. The 25-unit drop reaches the roof over the next 15 ticks. The landing pose rests on the arena surface.

### Dark Guardian in Shamar

The original court keeps its floor, luminous details, pillars, fire and shadowing. The moving fences and their ground fittings are removed. A low camera frames the landing and hammer impact. The player moves clear of both the falling head and the return arc. Arid Sands Night begins on the accented phrase in bar 17. The first playback offset is 306,263 + 1,630,080 stereo frames at 48 kHz. Later wraps begin at 306,263.

- The sequence runs through a hammer blow, a leap and a straight punch. Three consecutive parries stagger Guardian. A missed counter clears the streak. Repeated pressure early in a heavy attack can trigger a shield. The shield has a cooldown and resumes the interrupted move. The boss stays upright and dazed in the opening.
- When the heavy sequence continues into Thunderstorm, leave the close discharge and the marked ground. The simultaneous storm cannot be parried. The Guardian gains distance while airborne after discharge. Its shoulder tackle has a variable lead, a 47-tick windup and a 14-tick run-in. Successful contact uses the parry sound. A missed counter uses regular knockback and recovery. The earlier separate wall-slam cutscene is gone.
- Triangle begins head-on at a distance of 22 units. The flight direction changes on ticks 7, 14, 21 and 27, returns toward center at 33 and closes to 1.9 units at 39. The camera, afterimages, streaks, pose and impacts use the same clock. Contact starts at 40. The game chooses an exit behind Guardian that leaves depth between the two characters. Sonic hovers facing away as Guardian drops onto its hands. At defeat the body and hammer settle against the arena.

[City fight logic](../src/UnleashedRecomp/gpu/phoenix_battle.h) · [Spell, weapon and stage rendering](../src/UnleashedRecomp/gpu/phoenix_stage.inl) · [City resources](NightTrials.md#empire-city-and-shamar)

### Perfect Dark Gaia in Eggmanland

This is the longer encounter. The three boost sections, seven shield heads, transition, free flight, Titan battle and finale stay together. The first controllable moment after the glide establishes the retry clock.

- Purple missiles stop steering with about a third of a second of travel left. A direct boost toward Gaia still crosses their path. Banking or strafing can take Sonic clear before impact.
- The eye laser uses the shield beam mesh and scrolling texture. The visible core follows the damage axis. The shield stage sets its damage to 25. The duel retains its own camera and collision checks.
- The arena uses the actual ceiling triangles for low outcrops. The global floor, ceiling, outer wall and space around Gaia remain bounded.
- Choosing Restart reloads the native shield stage. Dying in the duel keeps the fight checkpoint.
- Three original Colossus swipes animate the 243-joint rig. Left contact uses `las2_battle_b01` at key 50. The right alternates `las2_battle_b02` at 52 and `las2_battle_a03` at 42. The swipe solver tracks the hand and nail tips, fixes the prediction three ticks before contact and blends back into the moving wait pose. A successful parry holds the actual contact pose briefly.
- The right stick and R3 work here as in the shorter fights. The timing and hit tests use the shared combo system, with the eyes as targets. A fatal rock collision stops the projectile update immediately so it cannot continue iterating a list cleared by death.
- The shield, transition and combat share the stage clock. The HUD and Results use the same final value. The stage retains its existing time grade table.

[Swipe extraction and alignment](WorldAdventure.md#perfect-dark-gaia) · [Projectile tracking](../src/UnleashedRecomp/gpu/titan_seeker.inl) · [Full battle controller](../src/UnleashedRecomp/gpu/titan_battle.inl) · [Ending](../src/UnleashedRecomp/gpu/titan_finale.inl)

## Engine and packaging

### How the stages enter the game

The game starts the requested sequence from the original country selector. [PhoenixRoute](../src/UnleashedRecomp/patches/phoenix_route.h) maps the four new night trials onto their own stage slots and selects the appropriate bank. [DragoonRoute](../src/UnleashedRecomp/patches/dragoon_route.h) handles Eggmanland separately. The original Super Sonic game document supplies the player, stage clock and Results. The bosses have their own state, collisions, assets and camera rules. UI, gameplay and sound run inside the engine.

| Data | Purpose |
| --- | --- |
| [Shared content](../arcade/content.sha256) | Base stages, original player, audio, Titan and finale resources, initial save pair |
| [Phoenix](../arcade/phoenix.sha256) | Courtyard, enemy, rig, projectile models, lighting, attacks and sound |
| [Dragoon](../arcade/dragoon.sha256) | Scene, audio and redirected local boss track |
| [Night trials](../arcade/night_trials.sha256) | `Night.bin` for Apotos and Holoska, `Duel.bin` for Empire City and Shamar, the trial loading images and shared effects |
| [Previews](../arcade/previews.sha256) | World Map texture replacements and loading resources |
| [Title](../arcade/world_adventure.sha256) | Title animation and menu cue overrides |
| [Gaia swipes](../arcade/gaia_swipes.sha256) | Three captured Colossus clips and contact data |
| [On foot](../arcade/on_foot.sha256) | Four stage archives and four matching loose sets |

The manifest layers replace selected paths in the base list. Their line counts cannot simply be added. The current iOS data set has 1,588 distinct files. A clean Windows package has those plus the executable, the portable marker, default configuration and three runtime libraries. Both start with the clean `SYS-DATA` and `EXT-DATA` pair. Personal profiles, per-boss records and test controllers stay out of the archives.

### Rendering, sound and frame pacing

A change to a material starts in HLSL. The [shader generator](../tools/shaders.py) prepares the Titan, crosswind, Phoenix, Phoenix shadow and Dragoon programs. The shadow pass reuses the Phoenix source with `PHOENIX_CASTER` enabled. Dragoon supplies a separate pixel shader. The generator converts the Metal variants to the resource layout used by the port, including the device addresses at buffer 8. The [assembly script](../tools/assemble_arcade.py) packages the SPIR-V variants and compiles the Metal sources with the iPhoneOS SDK. The [runtime selector](../src/UnleashedRecomp/gpu/titan_shaders.inl) chooses DXIL, SPIR-V or Metal for the active renderer. A successful Direct3D test covers the Windows path. Rebuilding and checking the Metal versions is a separate step.

- The selected stage draws into the game’s scene color and depth attachments before resolve. The stage-finish checks run when the render target, depth attachment or resolve changes. Each checks its own route. Terrain, actors, shadows, effect depth, glow and HUD can therefore share the original render order.
- The original force aura, moving sparks and boost are player effects. The exposure, local lights and shadow receivers differ by arena. A charged state changes the added light. The shared boss effects include Titan’s impact rays, Big Mother’s body fire, spell layers, Guardian’s hammer energy, Phoenix wind, Dragoon’s drill trail and the Gaia claw ribbons.
- Windows begins CPU loading of the Phoenix bank at selection. The rendering thread owns upload and fence completion. The city and island trials load the appropriate bank on demand. Audio starts after initialization, and track replacement happens on stage load to keep it outside the real-time mixer callback.
- The sound manager can register the Results music with the clear jingle. At handoff it checks the current package and cue sheet before falling back to the original load. This moves the expensive first load away from the first Results frame. The fade manages music and impact levels separately.
- Windows at 60 FPS with VSync off uses a high-resolution wait with a short final wait near presentation. Long stalls reset the deadline. The combat simulation still uses 60 Hz ticks. Dragoon prepares both punch meshes and effect depth on load. The last opaque white frame can give the director up to 3 ms extra for Results. Work hidden by a fully opaque fade can be skipped.
- The historical [Titan.3 crash](Verification.md#titan4-ios-attack-fix) involved sampling a display drawable in the attack smear at default brightness. [TitanMetal](../src/UnleashedRecomp/gpu/titan_metal.h) requests an intermediate whenever the fight needs one. A smear is allowed only when the active texture is that intermediate and the dimensions are current and nonzero. During a target change the smear can skip a frame. The [Metal backend](../patches/plume.patch) separately checks missing and framebuffer-only inputs before encoding a copy. The [regression test](../tests/titan_metal_test.cpp) exercises these decisions without a device.

### Reproducing the package

Follow the [build guide](Build.md). The workflow checks out a pinned engine, applies the source and graphics patches, runs tests and builds an unsigned arm64 app. The runner can be Apple silicon or Intel. Both target iPhoneOS. The Actions output has no game data. The local packager verifies the staged resources, selects only approved files, and checks the app again after adding them. The [release checks](WorldChecks.md) state which tests ran in the game, which used fixtures and which still need a phone.

## Change history

These links cover the 20 changes after Titan.4 that produced the build. The [runtime revision](https://github.com/Ulises-Estrad/World-iOS/commit/682571722a87fb719d9a56046a5abf27cbcf3542) is the reference for executable and data checks.

| Work | Revisions in order |
| --- | --- |
| Combat charge and first combined scenes | [`e5728b7`](https://github.com/Ulises-Estrad/World-iOS/commit/e5728b713e1594c5441762f47fb4a49018aabb04) · [`498fc42`](https://github.com/Ulises-Estrad/World-iOS/commit/498fc429d4f7e69a19b01d25e5a92a825ee1b495) |
| Transitions, pause, widescreen Results and Phoenix tick pacing | [`c2f57ca`](https://github.com/Ulises-Estrad/World-iOS/commit/c2f57ca0cf7c564351433f2355c759eb81a5c8e9) · [`ee1cb30`](https://github.com/Ulises-Estrad/World-iOS/commit/ee1cb30fa2aee2a2b8836195839bb3577203053b) |
| Loading-screen shading and the initial Vulcan intercepts | [`62ac466`](https://github.com/Ulises-Estrad/World-iOS/commit/62ac46631d27ba906955981d561364f579c4698b) · [`5b972ff`](https://github.com/Ulises-Estrad/World-iOS/commit/5b972ff99bacf1ac16c48d734490f5ed0b4deb52) |
| Wide arcs, constant-turn prediction, Dragoon timing and repeated-path tracking | [`56c1395`](https://github.com/Ulises-Estrad/World-iOS/commit/56c139545fc2e139988bf5f14b421106c5afa3fa) · [`c92fdd4`](https://github.com/Ulises-Estrad/World-iOS/commit/c92fdd4165b4dd988284b8ecffcfdfab710eafc6) · [`4d11295`](https://github.com/Ulises-Estrad/World-iOS/commit/4d11295fcbf7f1dfe6cf1cf71398ca4f30b77606) · [`983319c`](https://github.com/Ulises-Estrad/World-iOS/commit/983319ce2ccf7f7efa51b79ae0084ee85dedaee1) |
| Seven encounters, lighting, effects and body attachments | [`3f8e1a4`](https://github.com/Ulises-Estrad/World-iOS/commit/3f8e1a4a30a159e91ce09f71e166302a96371f2c) · [`cf12bed`](https://github.com/Ulises-Estrad/World-iOS/commit/cf12bed2aa35eff44258597e4cb56ae2b5834a61) · [`579e0b0`](https://github.com/Ulises-Estrad/World-iOS/commit/579e0b083f41d418d9c1a547bcabafc7bf78b588) |
| Title, options, stage captions and previews | [`1f9942e`](https://github.com/Ulises-Estrad/World-iOS/commit/1f9942ed3dc25d4d1a9870ea46756170dd61785f) |
| Day retries, achievements, sled removal, car landing and whale launch | [`b20d7a8`](https://github.com/Ulises-Estrad/World-iOS/commit/b20d7a86e1e3bb76e11fdd548ba59ae9355c86f1) · [`7089cbe`](https://github.com/Ulises-Estrad/World-iOS/commit/7089cbe719bb645fa2d3f19fd22b87104f39560c) · [`f220bb1`](https://github.com/Ulises-Estrad/World-iOS/commit/f220bb1b0c908db7dd96563190a83e5fc3ab834c) |
| Globe motion, Guardian rush, stability and Mac build host selection | [`7d9361e`](https://github.com/Ulises-Estrad/World-iOS/commit/7d9361e58d7a4ca462c68980c0c428769d56b32f) · [`6948b6b`](https://github.com/Ulises-Estrad/World-iOS/commit/6948b6bf2713a790ea3a028e245885530b4cc4e5) |
| Native globe lighting, time-only boss records, muzzle, voice, drift hazards and ice traction | [`6825717`](https://github.com/Ulises-Estrad/World-iOS/commit/682571722a87fb719d9a56046a5abf27cbcf3542) |
