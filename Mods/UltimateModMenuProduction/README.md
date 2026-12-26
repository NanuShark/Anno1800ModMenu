# Ultimate Mod Menu Production Settings

This content mod supplies the restart-applied Production and Population settings:

- **Goods per cycle:** changes factory outputs whose original per-cycle amount is 1. `1` is the base amount; this setting does not shorten production cycles.
- **Cycle speed** ranges from 1x to 5x for 91 supported factories, rounded to whole seconds. Keep production_speed_boost.include.xml intact as the speed reference.
- **Input and workforce reductions** round up to at least one. Inputs cover amounts 2 to 20. Workforce reductions cover common Old and New World factory labour quantities. Coins are unchanged.
- **Warehouse minimum** raises smaller positive capacities per warehouse. Zero disables the setting.
- **Factory storage:** sets minimum input and output buffer amounts. Only buffers below the selected minimum are raised; larger capacities remain unchanged. `0` disables each setting. These values affect factory buffers, not warehouse capacity or ship cargo.

- **Residence density:** scales supported homes' maximum resident counts from 100% to 500%. More capacity can provide more workforce as residents move in, and increases goods demand. This does not automatically balance every production chain.

The in-game menu writes the selected amount to `production_multipliers.include.imyatweak.include.xml`, controls cycle speed through `production_speed_settings.include.xml`, and controls factory storage through `storage_settings.include.xml`. The game reads these XML changes at startup, so restart Anno 1800 after saving.

The Population tab also includes **Residence Density / Workforce**. It scales the maximum resident count for supported base-game, regional, Hacienda, and High Life residences. More housing capacity can provide more workforce as residents move in, and it also increases the goods those residents demand. The setting writes residence `ResidentMax` patches to `residence_density_settings.include.xml` and requires a game restart. It does not automatically scale every production chain's output; the goods-per-cycle setting only matches factory outputs whose original amount is 1. Review production and consumption after changing density. Avoid running another population-density mod at the same time, since both may patch the same residence capacities.

Factory storage uses UMM-authored XML predicates over `FactoryInputs` and `FactoryOutputs`. The production cycle-time patches are adapted from **Codex101**'s *Production-Boosts-Updated* and credit **Slvrmane** for the original Production Boosts mod.

The mod also exposes the output amount in iModYourAnno. Avoid changing the same output setting in both the menu and iModYourAnno while the game is open; the last saved value will be loaded at the next launch.

## Credits and license

We thank **Codex101** for [Production-Boosts-Updated](https://github.com/Codex101/Production-Boosts-Updated). Its code and XML examples helped us understand how to apply production changes through Anno's `FactoryBase` data. The speed patch here adapts cycle-time entries from that project; this mod does not include its menu code. The upstream project credits **Slvrmane** for the original Production Boosts mod, which also informed this work. Production-Boosts-Updated is provided under the MIT license, included as `Production-Boosts-Updated-LICENSE.txt`.
