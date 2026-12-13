# Seelie and Blackthorn card abilities

The local catalog review starts with Heartwood Sister and ends with Gilded Cage. It covers 34 cards in the November 27 snapshot. Lady Mirrorglass appears in the catalog as Lady Mirrorglace. Lady Quill has no entry. The five earlier missing titles are still absent.

## Controls

Use a button once to resolve its effect. A regular action takes a single drag from the unit to the destination. A passive works automatically. Existing turn limits, status effects and placement rules still apply. A separate turn spent moving in a transformed state is an ordinary action.

## Seelie

| Card | How to play |
| --- | --- |
| Heartwood Sister | Drag to an ally up to two squares away to heal 2 with Regrowth. Her automatic end-turn aura still heals adjacent pieces on both sides. |
| Thorn Griffin | Dive Attack adds 1 damage when Griffin Flight starts at least two squares from the enemy. |
| Quinberry Lark | While visible, target a row or column up to three squares away with Binding Song to root an enemy for its next turn. Swoop uses diagonals. Dematerialize still hides Lark. |
| Lady Mirrorglace | Mirror Step crosses blockers to an empty square. Shattering Reflection hits and disables an enemy from a distance. Rescue automatically moves an ally out of danger once per round if space permits. |
| Sylvan Enchantress | Use Fading Glamour to reduce every adjacent enemy's Power by 1. The penalty stacks and can be purified. |
| Sylvan Champion | Keep Bodyguard. Stand next to vulnerable allies to absorb incoming damage. |
| Marrowind | Advance in a straight line or hit diagonally with Old Growth to push an enemy two squares. A blocked push deals collision damage. |
| Glimmer Stag | Reveal exposes adjacent hidden enemies at the end of your turn. Use Antler Vault to get into position or Glimmer Call to take control of an enemy companion. |
| Sun Sprite | Solar Spark hits an enemy within two squares for 1. Warmth heals an adjacent ally for 2. Sunrise flies to empty ground. |
| Mossy Giant | Advance along ranks or files. On a diagonal, use Stonefist at one square and Boulder Toss at two or three squares, even over blockers. |
| Fairy Ring | Enchanted Circle heals 2 and purifies an adjacent ally, even at full Health. Fairy Snare remains the enemy action. |
| Heartwood | Shelter protects an ally directly behind Heartwood from enemy piece attacks. |

## Blackthorn

| Card | How to play |
| --- | --- |
| Thaeron Baelstone | Rally immediately gives each adjacent ally 1 Power. The bonus stacks. Prince Vesper retains his separate assignment to the original Command object. |
| Ashenfang | Blight arms the empty square ahead. The first enemy ground contact takes 1 damage and consumes the trap. |
| Blackthorn Debt Collector | Asset Seizure pulls an enemy two squares away in a row or column into reach without damage. Tax still collects Resources. |
| Blackthorn Alchemist | Use Acid Flask exactly two squares away for 1 damage. At close range, heal an ally or disable an enemy. |
| Blackthorn Foreman | Keep Summon. Create an exhausted Lumberjack in the square ahead. |
| Blackthorn Lumberjack | Timber adds 1 damage against Ancient or Plant targets. It applies once even when both match. |
| Grove Sister | Keep Trail. Moving leaves a Sapling on the starting square. |
| Mog | Berserk grants 1 Power while wounded. Healing to full removes the bonus. |
| Grask | Hook and Haul hits a diagonal enemy two or three squares away for 1 and pulls the survivor toward Grask. Swing Axes covers adjacent diagonals. |
| Goblin Ambusher | While hidden, a one-square drag uses Ambush, including against a hidden enemy. Sneak Around starts at two squares. |
| Braun Stonefist | Bristle deals 1 damage back to a non-ranged attacker, even on a lethal hit. |
| Goblin Sharpshooter | Keep the single stance toggle. Advance while lowered. While raised, Fire down a clear row or column. |
| Victor Greyshard | Keep Relentless. A defeat automatically grants Victor another action, which can be skipped. |
| Fizzlewick Gearwright | Workshop heals all friendly Mechanical units within two squares for 1. Drag to repair a single adjacent Mechanical ally for 2. |
| Lumber Automaton | Self Repair restores 1 Health to the Automaton. Maintenance heals an adjacent Mechanical ally for 2. |
| Clockwork Guardian | Intercept automatically swaps with an attacked adjacent ally when legal. Guard Repair heals a nearby Mechanical ally. |
| Gearjaw | Bind pins adjacent enemies. Rebuild repairs an adjacent Mechanical ally. |
| Remy Croche | Sic Gearjaw summons an exhausted Gearjaw directly ahead. Aim the summon to pin an enemy. |
| Camp Physician | Field Dressing heals 2 and purifies a friendly unit within two squares. |
| Blackthorn Engineer | Repair restores 2 Health to a Mechanical ally within two squares. |
| Black Powder Keg | Detonate sacrifices the Keg and deals 2 damage to every other adjacent piece, including allies and hidden units. Bodyguards can absorb damage. |
| Gilded Cage | Lockdown silences enemies currently within two squares through their next turn. Golden Bind still disables one adjacent enemy. |

## Local checks

Use an unused output path and the current client, card server and game server together. The preparation tool reads its input in read-only mode and checks every table and foreign key. The compiled check reads native card packets, resolves drags and executes each button. The offline Story drills use packaged card definitions.

```powershell
python tools/prepare_remaining_cards.py --source output/unicorn-rollout/cards-post-unicorn.db --output output/remaining/cards.db
cmake --build build --config Release --target client gameserver cardserver abilityobjecttest gametest storymodetest conquesttest
build/Release/abilityobjecttest.exe --verify-remaining output/remaining/cards.db output/remaining/keg.bin
build/Release/gametest.exe --movement-only
build/Release/storymodetest.exe
build/Release/conquesttest.exe
build/Release/SteamTactics.exe --ui-capture=output/remaining/ui --ui-capture-screens=game-keg,game-keg-result,story-blackthorn-hidden-collision-resolved --ui-capture-game-card=output/remaining/keg.bin
```

## Verification on December 13

Both Windows builds passed movement and offline Story checks, including 184 before-and-after checks covering 162 mastery claims. Release also passed Conquest, 28 isolated card service checks and eight client captures. The captures include Detonate before and after the press, Ambush against a hidden target and the final step of the Blackthorn drill.

The schema-17 Story checker read 97 cards from a temporary local TLS server. It now checks passives separately from keywords. Both Rebirth missions passed after Nettle learned to punch a Fairy instead of taking lethal damage from Bristlejack's retaliation. The full check still reports 19 findings.

- 17 packaged cards differ from the server copy. Among the revised cards, Lumberjack and Ambusher differ in traits, Fizzlewick in type and Hero cost, and Marrowind in animation paths. These fields were left alone.
- Joni's lesson expects a healing aura that the server card lacks.
- The automated player did not prove a win for Controlled Fall within 320 commands against a passive opponent.

## Production rollout on December 13

Release `c4c03d78ef49aab553bc89d8063497cd8dfa8281` is live at `/opt/bayou/releases/c4c03d7-20261213194124`. The cached Oracle build matched all four installed and running binaries. All four TLS endpoints passed hostname and certificate checks. The installer waited for the card server before restarting the other services. Each service reported zero restarts.

The rollback backup remains on the server in `/var/lib/bayou/rollout-backups/c4c03d7-20261213T192116Z`. The production database stayed in place. An in-memory rehearsal matched the tested changes, then a single transaction updated 29 cards. All 15 tables matched the expected contents and passed integrity and foreign key checks. Account and starter deck rows and existing TLS and game configuration were unchanged. Earlier isolated assignments remain separate.

Both public feeds matched their expected 97 cards. Schema 17 has all 29 updates. Schema 14 has 27 because it omits Blight and Detonate. Use the matching Windows client, since older clients can also reject the new passives or Blast. The packaged client passed all eight captures. The public Story check reproduced exactly the 19 findings above. No storefront publication or authenticated live playtest took place.
