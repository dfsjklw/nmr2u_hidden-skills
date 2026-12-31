# [NMRiH2: Unchained] Hidden Skills

An experimental **test mod** for [NMRiH2: Unchained](https://github.com/dysphie/nmrih2_unchained) that restores removed and hidden skills still present inside the game assets (such as **Teddy Bear**, **Devil's Pact**, **Averaging**, **Guts**, **Frontliner**, **One for One**, **Scales of Justice**, and **Supply Stack**).

一个用于 [NMRiH2: Unchained](https://github.com/dysphie/nmrih2_unchained) 的实验性**测试模组**，用于恢复原游戏资源中仍保留的已移除/隐藏技能（如**泰迪熊**、**恶魔契约**、**均值化**、**毅力**、**前锋**、**以一换一**、**正义天平**、**物资堆叠**等）。

> **Note / 注意**：
> - This mod is for **testing**. Some skills may be unfinished, unbalanced, or have placeholder names/icons.
> - **v0.2.0+**: Preserves and extends Unchained's self-pick skill picker (`KSkillSelectionWidget`) to display all stock + hidden skills in a scrollable list (since `core/character.h` normally skips extending the picker when a mod registers `api->responders`).
> - **v0.2.2+**: Automatically logs `PlayerSkillEffects`, loaded `SD_*`/`GE_*` assets, active responder skills, live `UGameplayEffect` CDO modifiers/components, primary & heavy/strong `UKAttributeSet_Item` attributes, and `UKAttributeSet_Stamina` values to `game\Unchained\unchained.log` 3 seconds after spawning in a match. Type `!hskills` in chat anytime to dump again on screen and to log.
> - Conflicts with the built-in **Progression** mod (only one mod can own `api->responders`).
> - Uses an isolated local save file (`game\Unchained\progress\hidden_skills.json`) seeded from your existing `save.json`. Your original `save.json` and Steam Cloud are **not modified**.
> - Changing mod settings requires a **game restart**.
> - 本模组仅供**测试**；部分技能可能未完成、不平衡或复用占位图标/名称；与内置 `Progression` 模组互斥；使用独立本地存档 `hidden_skills.json`，不会修改原存档或 Steam 云存档；修改设置后需**重启游戏**生效。

---

## Restored Skills / 已恢复技能清单

### Complete Assets / 资源完整组（默认开启）

| Skill | GameplayTag (Base / Ultimate) | Notes |
| :--- | :--- | :--- |
| **Teddy Bear（泰迪熊）** | `Skill.TeddyBear` / `Skill.TeddyBear_Ult` | Removed blunt stagger skill with full `SD_*`, `GE_*`, and icon assets |
| **Devil's Pact（恶魔契约）** | `Skill.DevilsPact` / `Skill.DevilsPact_Ult` | `GE_*` modifies `HeavyAttackDamage` (`2.0` / `3.0`); icon named `Doomslayer` |
| **Averaging（均值化）** | `Skill.Averaging` / `Skill.Averaging_Ult` | Removed skill (lower headshot / higher body damage) |
| **Guts（毅力）** | `Skill.Guts` / `Skill.Guts_Ult` | `GE_*` modifies `RegenDelay` (`0.75` / `0.5`) |
| **Frontliner（前锋）** | `Skill.Frontliner` / `Skill.Frontliner_Ult` | `GE_FrontlinerCombo` modifies `ZombieDamageResistance` (`0.3`, `2.0s`) |
| **One for One（以一换一）** | `Skill.OneForOne` / `Skill.OneForOne_Ult` | `GE_*` modifies `StaminaRefundedUponDamageTaken` (`0.02`) |
| **Scales of Justice（正义天平）** | `Skill.ScalesofJustice` | Ultimate `SD_*` shares the same tag (no `_Ult` suffix); icon named `LandoftheFree` |
| **Supply Stack（物资堆叠）** | `Skill.SupplyStack` / `Skill.SupplyStack_Ult` | Full `SD_*`, `GE_*`, and icon assets |

### Experimental / WIP Assets / 实验性技能组（默认关闭）

| Skill | GameplayTag (Base / Ultimate) | Notes |
| :--- | :--- | :--- |
| **BloodStopper（止血）** | `Skill.BloodStopper` / `Skill.BloodStopper.Ult` | Uses `.Ult` suffix; placeholder `Guts` icon |
| **CrowdControl（群体控制）** | `Skill.CrowdControl` / `Skill.CrowdControl_Ult` | Placeholder `Guts` icon |
| **WildSlash（狂野斩击）** | `Skill.WildSlash` | Ultimate `SD_*` has no tag; placeholder `Guts` icon |
| **Grab_EfficientHoldout（挣脱减耗）** | `Skill.Grab_EfficientHoldout` | Only base has `GE_*` (`0.1`); no icon |
| **Shotgun_HardBlow（霰弹远射）** | `Skill.Shotgun_HardBlow` | Maps to `SD_Shotgun_LongRange`; only base has `GE_*` |
| **Hitman (Legacy)（旧版单手近战）** | `Skill.1hMelee_IncreasedDamage` / `Skill.1hMelee_IncreasedDamage_Ult` | Legacy tag distinct from active `Skill.1hMelee_Hitman` |

---

## Installing / 安装方法

1. Get [NMRiH2: Unchained](https://github.com/dysphie/nmrih2_unchained).
2. Download `hidden-skills.zip` from the [latest release](https://github.com/dfsjklw/nmr2u_hidden-skills/releases/latest) and leave it zipped.
3. In the game, go to **MODS > ADD MOD**, pick `hidden-skills.zip`, and press **INSTALL**.
4. Disable **Progression** if it is enabled, then enable **Hidden Skills** and press **ENABLE** when asked (native C++ mods require explicit user approval).
5. **Restart the game** so the mod can register its responder backend before the game fetches skill tables.

---

## Building / 从源码构建

Requires Visual Studio C++ (MSVC, C++20).

1. Clone [nmrih2_unchained](https://github.com/dysphie/nmrih2_unchained) next to this folder:
   ```text
   workspace/
     nmrih2_unchained/
     nmr2u_hidden-skills/
   ```
2. Run:
   - `build.bat` — compiles `mod.dll`
   - `build.bat test` — builds and runs `tests\test_hidden_skills.cpp` against `tables.json`
   - `build.bat zip` — packs `hidden-skills.zip` from `HEAD` + `mod.dll`

---

## License

PolyForm Noncommercial License 1.0.0 — see [LICENSE](LICENSE).
