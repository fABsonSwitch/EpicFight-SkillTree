<p align="center">
  <img src="docs/banner.png" width="880" alt="fABs' Epic Fight: Skill Trees">
</p>

# fABs' Epic Fight: Skill Trees

Spend experience on **23 skills** across two connected trees. Start with Roll or Step in **Battleborn**, then enter the Nether to unlock **Infernal Might**. Both trees share Endurance, so you only need to learn it once.

[**Download v1.0.0**](https://github.com/fABsonSwitch/EpicFight-SkillTree/releases/tag/v1.0.0) · Minecraft Bedrock for Windows · LeviLamina 26.60.14

This expansion requires the [updated fABs’ Epic Fight v1.0.0 client](https://github.com/fABsonSwitch/EpicFight/releases/tag/v1.0.0). It runs in locally hosted worlds. If you installed Epic Fight before Skill Trees became available, download the current client ZIP again. The original v1.0.0 client lacks the progression interface.

## Installation

1. Back up your world and close Minecraft. Install Epic Fight and its dependencies first.
2. Extract [the Skill Trees client ZIP](https://github.com/fABsonSwitch/EpicFight-SkillTree/releases/download/v1.0.0/EpicFightSkillTree-client-windows-x64.zip). Copy `mods/fABsEpicFightSkillTree` into your instance’s `mods` folder.
3. Copy each `EpicFightSkillTree` pack to the matching `behavior_packs` or `resource_packs` folder. Activate both alongside the Epic Fight packs.
4. Open your world and press **N**. The tree replaces skill books while the expansion is active. Ability Stones can drop from eligible mobs and appear in structure chests.

For commands, build instructions and test coverage, see the [technical guide](docs/development.md).

## Your first skill

1. Press **N** to open Battleborn. Click the green bottle beside the XP counter to trade 7 XP for your first Ability Point (AP).
2. Choose **Roll** or **Step** and select **Unlock**. Both cost 1 AP. A gold border marks an equipped skill.
3. Press **K** to manage your loadout. You can equip one Dodge skill at a time.

Each XP conversion raises the price of the next point. Right-click an **Ability Stone** to gain 1 AP without raising that price. Skills learned from books before installing the expansion carry over.

## Reading the tree

| On screen | Meaning |
| --- | --- |
| Blue swirl | Unspent Ability Points |
| XP counter | Current XP / cost of the next point |
| Number on a skill | AP cost. Red means you need more points. |
| Light and dark branches | Light branches show prerequisites you have learned. Follow each dark branch to see what you still need. |
| Padlock | Hover for a special unlock condition. |
| Faded Endurance icon | Select it to jump to the original skill in Battleborn. |

To unlock **Meteor Slam**, learn Impact Guard and Demolition Leap, defeat the Ender Dragon and spend 6 AP.

## Controls

| Input | Action |
| --- | --- |
| **N** | Open the tree or go back |
| **K** or the book icon | Open the skill editor |
| **Tab** | Switch between unlocked trees |
| **Mouse wheel** or **+ / −** buttons | Zoom |
| **Drag the background** | Move around the tree |
| **1 / 2 / 3** | Choose a passive slot while the slot picker is open |

Based on [Epic Fight: Skill Tree](https://github.com/Epic-Fight/epicskills) by Yesman, version 21.3.3 for [Epic Fight](https://github.com/Epic-Fight/epicfight) 21.17.3.1.
