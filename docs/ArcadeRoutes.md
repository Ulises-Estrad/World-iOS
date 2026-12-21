# Arcade routes and records

The combined build uses the native day-stage controls in Holoska and Eggmanland.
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
