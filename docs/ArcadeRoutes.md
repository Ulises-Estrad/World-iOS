# Arcade routes and records

Eggmanland keeps its original rollercoaster and airborne car. The first ground
contact after launch runs the native sled break and releases Sonic onto the
green chute. The camera settles during a brief guided exit before the first
enemies. The checkpoint on the green chute saves time and score before the
first robots. The lasers and spike cylinders along this run are gone.
Landing costs no rings and requires no damage event.

All six Cool Edge day acts use normal ground traction on ice in both 2D and
3D. The running code ignores the ice flag while the original surface data,
manual drift controls, ramps and jumps stay in place.

Only the 3D drifting sections of the former Cool Edge sled runs omit
the placed bombs, spike balls and spiked cylinders. The 2D ice after the
whale and the side-view parts of the circuit keep their original hazards.
Robots remain in place. The ramp holds steering through the run along the whale.
At the original tail flip, Sonic rises with the fluke and then arcs onto
the first dash panel in the 2D ice section. The Hard layout needs a slightly
different heading. Two robots flank its landing to leave room for Sonic.
The short jump board at the first spike pit uses a launch speed of 33
instead of 28 so a runner clears the far lip and lands on the dash panel.
Missing the boards and boosting along the water leads to an invisible stop
and a fall before the whale.

The title starts its original music as soon as the scene clock starts.
On iPhone, Circle at the root stays on the title. Back inside Options still
closes the menu. The Windows quit prompt stays available.

Run `python tools/arcade_on_foot.py <clean-arcade-data> <new-directory>` to
generate the changes for those stages. The tool validates the original hashes
and object IDs, removes the sled and its end triggers, and checks that each
loose set matches the corresponding set inside its archive. Apply the eight
listed overrides when preparing a combined build. The signed-off hashes are
in `arcade/on_foot.sha256`. No stage files are included here.

In a day act, reaching a marker stores the enemy points, trick points, marker
count, marker speed and exact time. Death restores that snapshot. Selecting a
new act or choosing Restart clears it. Before the first marker a retry begins
at zero. The boss clock and the Dark Gaia checkpoint are separate.

The combined build omits the achievement interface, unlocks and file handling.
A new package has no achievement save. Existing achievement files are ignored.

The stage picker shows score and best time for regular acts. Untouched acts
show zeroes and no grade. Bosses show best time and the grade only after a
clear. The results animation keeps the time row and the rank reveal.

Egg Beetle, Egg Devil Ray and Egg Lancer start with separate, empty records
in files alongside the save. These records store hundredths. Each grade
requires finishing strictly before its cutoff.

| Grade | S | A | B | C | D | E |
| --- | --- | --- | --- | --- | --- | --- |
| Base Sonic | 3:00 | 3:30 | 4:00 | 4:30 | 5:30 | 5:30 and up |

Super Sonic retains his two-minute S cutoff, and Dark Gaia keeps the
longer multi-phase criteria. Neither set of records resets.

Egg Dragoon plays one alternating Triangle take in the chosen voice language
per flurry. All Super Sonic fights use a neutral muzzle during gameplay and
the original expression on Results.

Egg Dragoon can be overtaken
during cannon fire. Release boost before attacking and keep steering to stay
within reach. A successful drill parry opens the stationary attack window.

## Standalone Super Sonic stages

Each of these World Map choices calls its own native entry and creates a stage document for its own country. The [route table](../src/UnleashedRecomp/patches/super_stage.h) maps those entries to the names below. Loading, pause, retry, rank and return to the map use the stage's native sequence.

| Encounter | Map call | Stage name |
| --- | --- | --- |
| Titan | `GoToMykonosETF` | `BossSuperTitan` |
| Big Mother | `GoToSnowETF` | `BossSuperMother` |
| Master | `GoToNYETF` | `BossSuperMaster` |
| Dark Guardian | `GoToPetraBoss` | `BossSuperGuardian` |
| Dark Gaia Phoenix | `GoToChinaBoss` | `BossSuperPhoenix` |
| Egg Dragoon | `GoToEggManLandBoss` | `BossEggDragoon` |

The five new stages still read the common player data in `#BossEggDragoon`. That pack supplies stage settings, lighting, Super Sonic and the HUD. It contains no boss director, terrain or cutscene. Identify an encounter from the document and the active fight in the frame log. Reading that shared pack by itself cannot identify a fight.
