# World Adventure 79

## What runs when you select a boss

Egg Dragoon, Dark Gaia Phoenix, Titan, Big Mother, Dark Guardian and Master use the retail Egg Dragoon slot. The six menu rows retain their own records and loading art. Each now enters a small stage with an empty object set and no terrain. Its archive tree adds Super Sonic and the common action resources. It never starts the Dark Gaia shield sequence. The separate Dark Gaia route still needs its boost stages and shield.

The live player starts each standalone fight and sends the native results message on clear. A retry may replace the player. The callback uses the current player instead of waiting for a previous director. Death requests the native death transition after the fall. Pause and Restart use the game's explicit restart confirmation. The player and the game document still supply the timer, pause, loading and results. Removing those systems would also remove the menus.

The arena adds four files under game. Their total size is 4,416,599 bytes. The menu checks for both the registered stage and all four files. The build tool reuses common assets from already unpacked player-owned resources. To regenerate in a new folder, run this from the source root with the five unpacked archives in the order shown.

~~~powershell
python tools/build_super_arena.py NewArena "#BossFinalDarkGaia.ar.00" BossFinalDarkGaia.ar.00 BossFinalDarkGaia.ar.01 BossFinalDarkGaia.ar.02 BossFinalDarkGaia.ar.03
~~~

Compare all four SHA-256 values with manifests/arena.json before using them. The recovery update already contains these files.

## Recover on a fresh PC

Keep this recovery update private. It contains source history and the five files changed since the Windows 78 distribution. It requires the verified Build 78 base or the earlier recovery parts. It does not contain the user's save, the entire game or an iPhone runtime.

Unzip the update in a new folder. From that folder, use a fresh destination for each command. If the matching 73 and 78 recovery parts are already in D:/Parts, use the following example. See docs/Recovery.md in the clone for other ways to restore 78.

~~~powershell
git clone -b local/story-restoration ./World-iOS-79.bundle ./source
python ./source/RestoreWorld.py ./fresh --platform windows --offline D:/Parts
Rename-Item -LiteralPath "./fresh/World Adventure 78 - Windows" -NewName "World Adventure 79 - Windows"
Copy-Item -LiteralPath ./overlay/UnleashedRecomp.exe -Destination "./fresh/World Adventure 79 - Windows/UnleashedRecomp.exe" -Force
Copy-Item -Path ./overlay/game/* -Destination "./fresh/World Adventure 79 - Windows/game/"
python ./source/Package79.py "./fresh/World Adventure 79 - Windows" ./manifests
~~~

Only replace the executable in the newly created copy. To use an existing intact Windows 78 distribution, copy the distribution into a fresh 79 folder first. Verify the clean distribution before opening it or importing a save. The tool compares 1,614 Windows files and 1,607 iOS data files, including the starter profile.

## iOS

Compile the matching source using the private macOS workflow described in docs/Build.md. Regenerate the guest code with the matching tools/route.py so the player and shield share one results dispatcher. The workflow requires a private repository. A successful job supplies a code-only IPA. Verify its job revision and artifact digest separately. To package it with the clean 79 distribution, use a new output path.

~~~powershell
python ./source/Package79.py "./fresh/World Adventure 79 - Windows" ./manifests --runtime ./Runtime79.ipa --output "./World Adventure 79.ipa"
~~~

An old runtime is rejected. The resulting unsigned IPA still needs signing and device testing. No device or save is modified by verification.

## Regression checks

1. Select each of the six standalone missions. Verify the correct loading art, entrance, music and first playable tick. There should be no shield stage, stray boss gauge or second arena behind the fight.
2. Clear Egg Dragoon normally, then repeat with Pause, Restart and confirmation. On a third run die, wait for the native reload and clear it. Confirm the entrance hides the clock until control returns. Let Awakening finish and check time, grade, Next and the return to the map. Repeat with a one-second Cross hold.
3. Restart Titan, clear it and exit Results. Verify the selected country's stage record after reopening the list. Also test Phoenix death and retry.
4. Select Dark Gaia. Check Colossus, the boost sections, Perfect, shield, duel and rank. In the duel, compare a straight boost, an ordinary sideways drift and a sideways boost against the same purple volley. The third should clear it. Verify the shield-style laser still sweeps and tracks. Check death and Pause separately in the duel.
