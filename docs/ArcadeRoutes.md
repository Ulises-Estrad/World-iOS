# Arcade routes and records

Eggmanland keeps its original rollercoaster and airborne car. The first ground
contact after launch runs the native sled break and releases Sonic onto the
green chute. This exit neither costs rings nor requires a damage event.

In Cool Edge the launch boards keep steering locked through the first whale.
A second impulse carries Sonic from its back to the far ice shelf and its
2D camera switch. On Hard, two robots flank the landing instead of blocking
the center of the shelf before Sonic can steer. Missing the boards and boosting along the water leads to
an invisible stop and a fall before the whale.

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

The stage picker keeps the normal score row for day stages. The Super Sonic
encounters show the best time and letter grade. Egg Dragoon can be overtaken
during cannon fire. Release boost before attacking and keep steering to stay
within reach. A successful drill parry opens the stationary attack window.
