# Ultimate Mod Menu Ship Upgrades

This Anno 1800 content mod (0.2.1) supplies the custom items used by the Ships tab in Ultimate Mod Menu.

Copy this folder into the game's `Mods` directory and restart Anno 1800. Keep it installed alongside the matching menu DLL. In the Ships tab, select an upgrade tier. **Add upgrade to cargo** requires free space. **Equip item in socket** replaces the contents of the selected socket. **Add item to island storage** is a fallback that lets you transfer the item to a ship manually.

| Category | Tiers |
| --- | --- |
| Movement speed | +50%, +100%, +150%, +200% |
| Maximum hit points | +50%, +100%, +150%, +200% |
| Health regeneration | +50%, +100%, +150%, +200% |

The items use Anno's `VehicleItem` asset template and target combat ships, trade ships, and airships. The GUIDs are from Anno's personal-use range; reserve a dedicated range before publishing this mod.

The matching menu also has selected-ship controls to enable/disable Anno's debug invulnerability flag and apply a full heal.

## Fleet buff

Install the whole folder for a new installation. The default fleet effect is configured for +50% movement speed, maximum health, regeneration and base damage and +100% cargo handling speed. It cannot stack with itself. Reapply after changing regions if necessary. Check a ship before and after enabling, then disable to compare. Individual invulnerability is separate. Damage and cargo modifiers only apply to ships with those capabilities.

The trigger design draws on Cheat Keybinds by Serp. The personal-use GUIDs for the effect and controls are 9900200 and 9900211 through 9900213.

With menu v2.6.0 or later, Fleet edits the bonuses in fleet.include.xml. Save, restart the game, then use Ships to activate the effect. Keep the file and its backup when updating. The menu can also store three equipment presets for delivery to your island.
