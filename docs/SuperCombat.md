# Super Sonic combat

Titan, Big Mother, Dark Gaia Phoenix, Egg Dragoon, Master, Dark Guardian and Perfect Dark Gaia use the same player controller. Steer freely while attacking. Boost cancels an ordinary attack and clears queued strikes. Release boost before pressing an attack button again. Taking damage clears all charges. Successful parries preserve them. Move the right stick for manual aim and press R3 to resume tracking.

| Input | What happens |
| --- | --- |
| × or × × | Throw a punch or link both punches. Each can hit independently. |
| ○ | Perform the two-hit spinning kick. A standalone kick earns no charge. |
| × × ○ | Land both punches and both kick arcs for one charge. A missed contact leaves the landed damage intact. |
| △ | Spend three charges on the boss’s finisher when in range. An early press during the final kick waits for recovery. |
| L1 + R1 | Guard a parryable strike for 15 ticks. A new guard interrupts the current string. |

Each swing animates at any distance. The boss supplies its own contact test. Flames punish a connected hit on the Phoenix. Parrying makes Titan, Big Mother and Dragoon easier to hit. Perfect Dark Gaia checks the actual projected strikes against its eyes.

## Damage and recovery

A charged Triangle has fixed power. Normal attacks can bring an enemy down to 1 HP. Only the final Triangle contact can finish the fight. Overkill stops at zero.

| Encounter | Triangle damage | Full health |
| --- | ---: | ---: |
| Titan, Big Mother, Master, Dark Guardian, Dark Gaia Phoenix | 19⅓ | 100 |
| Egg Dragoon | 64 × 23 = 1,472 | 9,600 |
| Perfect Dark Gaia | 4 × 240 = 960 | 9,600 |

On the five 100 HP gauges, three full combinations against a staggered boss deal 14 HP. Adding Triangle makes 33⅓ HP. Extra hits carry over when the boss gets up. Master can regain health with a successful heal. A heal has no effect on the power of the next Triangle.

## Flight effects

The Super Sonic actor launches and stops the original `sp_sonic_boost` in the game’s particle manager. The shared renderer maps the five cone meshes and the two native force-aura emitters into the active flight camera. The game still animates their textures, opacity and sparks. Keep whole particle batches together to preserve their spacing around the torso.

The [neutral gameplay muzzle](../src/UnleashedRecomp/gpu/super_muzzle.h) uses both halves of a mirrored cheek. The normal animated mouth returns on Results. The [shared voice table](../src/UnleashedRecomp/gpu/titan_voice.h) suppresses only the two hurt takes per language. All attack effects and ring loss remain.

The added gold aura appears only at three charges. Punches, the spinning kick, parries and Triangle sequences keep their combat effects. The attack boost pass only runs during a finisher. Normal flight uses the original particles.

## Perfect Dark Gaia projectiles

The seven heads lead the direction Sonic is actually moving. A straight boost into the center puts him on their intercept path. Each shot stops turning with about 9, 11 or 13 ticks left before contact. Break across its path as it closes and change direction again for the following shots. A projectile that passes Sonic cannot turn around.

The necks, eyes and muzzle flares use the world depth buffer before Super Sonic’s aura and boost. On frames without a stage particle pass, the renderer keeps the heads in the existing world fallback.

## Retries and records

Titan, Big Mother, Dark Gaia Phoenix, Egg Dragoon, Master and Dark Guardian restart at zero. The final impact freezes the time for Results. Each fight has its own best clear beside the active save in a `.super-*.v1` file. A slower clear keeps the faster record. The original stage scores stay separate.

| Rank | Latest clear |
| --- | --- |
| S | 2:00.00 |
| A | 2:30.00 |
| B | 3:00.00 |
| C | 3:30.00 |
| D | 4:30.00 |
| E | Later |

Perfect Dark Gaia keeps its longer time table. Dying during the shield resets the time to zero. Dying after the shield restores the time when control first passed to the player after the glide. The shield and glide count once.

## Adding an encounter

Use one [TitanFlight::Combat](../src/UnleashedRecomp/gpu/titan_flight.h) per player. Keep encounter phases, collision, damage, target reactions and finishers in the boss controller.

1. Feed each button edge once through `record`. Pass the held boost state even on ticks without a button edge. Use `beginGuard` when the encounter accepts a guard. During hit stop, keep buffered inputs and hold the simulation clock.
2. Call `advanceCombat` once per live 60 Hz tick with the finisher’s current eligibility and guard animation time. Dispatch the resulting move. Range only gates actual hits and the finisher.
3. Test the four contacts individually. Call `connect` once a beat reaches the target. Multiple rays from one fist count once. The two slash arcs count separately. On an interruption, `clearCombo` drops queued moves and the pending Triangle. Call `loseCharge` when the player actually takes damage.
4. Use `Battle::syncCombat` for the player rig. The authored clips and strike effects use the same time constants. If the animation assets change, keep the source clip and contact samples aligned.

For an uninterrupted sequence, the punches land on frames 6 and 20. The kick begins on 32 and hits on 49 and 61. Its last active frame is 79. Triangle can replace recovery starting on frame 80. Frames are zero-based. A delayed link holds the previous punch’s final pose for up to 26 ticks.

[Controller and tracking tests](../tests/attack_timing_test.cpp) cover every combination of landed hits, duplicate rays, range changes, link buffering, and the Triangle boundary. [Dragoon tests](../tests/dragoon_fight_test.cpp) cover active and stalled armor, boost, ice, and finishers. [Phoenix tests](../tests/phoenix_test.cpp) and [stage tests](../tests/phoenix_assets_test.cpp) cover the flame shield, timed openings, guard streaks, and the two night arenas.
