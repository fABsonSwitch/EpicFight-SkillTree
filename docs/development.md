# Development

## Install a local build

1. Back up the test world and close Minecraft. Install the Epic Fight 1.0.3 or newer client with progression API v1.
2. Extract the client archive. Place `fABsEpicFightSkillTree` under the instance’s `mods` directory.
3. Keep both pack directories inside the mod folder for automatic loading.
4. Start the world and press **N**. If the extension cannot find the required Epic Fight interface, it disables itself.

## Compatibility

Skill Trees and Epic Fight have independent versions. The launcher requires Epic Fight 1.0.3 or newer. LeviLamina loads the base mod first by name. Skill Trees requests API v1 from `EpicFight_GetApi` and checks its size and callbacks before registering progression or replacing book drops.

Keep the v1 members in their original order and append new callbacks at the end. Retain the v1 entry point and existing skill identifiers. Run `tests/reference.py` with the matching Java archive and the updated Epic Fight checkout before shipping a new client. A new game or LeviLamina build may require recompilation.

## Operator commands

These commands require operator permission. Use `@s` for yourself. The tree identifiers are `epicskills:battleborn` and `epicskills:infernal_might`. Use the full skill identifier, such as `epicfight:roll`.

| Command | Result |
| --- | --- |
| `/abilitypoints get <player>` | Show a single player's balance. |
| `/abilitypoints set <targets> <amount>` | Set a nonnegative balance. |
| `/abilitypoints add <targets> <amount>` | Add or subtract points. The balance cannot fall below zero. |
| `/abilitypoints reset_exp_require <targets>` | Return the next conversion price to 7 XP. |
| `/skilltree unlock <targets> <tree>` | Open a tree. |
| `/skilltree unlock <targets> <tree> <skill> [force]` | Grant a skill. The default checks prerequisites and available points without spending them. Set `force` to `true` to include missing prerequisites. |
| `/skilltree lock <targets> <tree> [skill] [force] [unequip]` | Close a tree or remove a skill. Forced locks also affect dependent skills. Set the last flag to `true` to remove affected skills from equipped slots. |
| `/skilltree reset [targets] [return_points]` | Reset the tree. With a target and `true`, refund allocated points and keep unlocked pages. |

Resetting the tree without a refund discards spent points. Existing skills carried over from books grant no refund. Back up progress before changing a player's tree.

## Build from source

Use a Visual Studio x64 developer shell with Python 3.11 or newer, Xmake, clang-cl and an [Epic Fight source checkout with the progression API](https://github.com/fABsonSwitch/EpicFight/commit/2e6cd6e). Supply your local copy of Epic Fight: Skill Tree 21.3.3 for NeoForge 1.21.1. The importer checks its SHA-256 before reading any data.

```powershell
$jar = 'path/to/epicfight-skilltree-neoforge-21.3.3-1.21.1.jar'
python tools/build.py $jar --core ../EpicFight
```

The script runs the C++ tests, builds the client and checks the paired packs, native interface and skill identifiers. It writes `build/EpicFightSkillTree-client-windows-x64.zip` and a SHA-256 file. For only the progression and layout tests, run `python tools/build.py $jar --test-only`. No Minecraft installation or world is modified by either command.

## Verification

Live checks covered the tree on ultrawide and 16:9 displays, XP conversion, Ability Stone use, unlocking Infernal Might, equipping skills, refunds, relogging and a Survival respawn. A buried treasure chest generated an Ability Stone and a zombie dropped one. The remaining chest and mob mappings were checked against Bedrock content indexes. Meteor Slam unlocked after a summoned Dragon died from damage credited to the test player.

The automated checks cover both trees, XP prices, prerequisites, refunds, saved progress, operator commands, 24 chest pools and 21 eligible mob types. They also compare the three packaged icons against the original artwork and the inventory texture against the supplied JAR.

The build uses the LeviLamina template. Its CC0 notice is in [Template-CC0.txt](../Template-CC0.txt). The repository excludes the reference JAR and generated game assets.
