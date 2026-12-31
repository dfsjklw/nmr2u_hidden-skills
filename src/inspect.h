#pragma once
// In-match diagnostics for hidden-skills: logs active responder skills, UKCheatManager::PlayerSkillEffects,
// loaded SD_*/GE_* assets, live UGameplayEffect CDO modifiers/components, and UKAttributeSet_Item /
// UKAttributeSet_Stamina values to unchained.log.
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "picker.h"

namespace hidden_skills::inspect {

constexpr int kCheatSkillEffects = 0x1a8;  // UKCheatManager::PlayerSkillEffects (TArray)
constexpr uint32_t kItemSetVt = off::ItemEffect.vtable;
constexpr uint32_t kStaminaSetVt = off::StaminaEffect.vtable;

// UKAttributeSet_Item offsets (build 27282489)
constexpr int kItemDamage = 0x038;
constexpr int kItemDamageMult = 0x048;
constexpr int kItemHeadshotDmg = 0x058;
constexpr int kItemStabDmg = 0x068;
constexpr int kItemStabDmgMod = 0x078;
constexpr int kItemCleaveDmgMod = 0x088;
constexpr int kStrongDmg = 0x4b8;
constexpr int kStrongHeadDmg = 0x4c8;
constexpr int kStrongStabDmg = 0x4d8;
constexpr int kHeavyDmg = 0x4e8;
constexpr int kHeavyHeadDmg = 0x4f8;
constexpr int kHeavyStabDmg = 0x508;
constexpr int kInitHitStabMult = 0x678;

// UKAttributeSet_Stamina offsets (build 27282489)
constexpr int kRegenDelay = 0x58;
constexpr int kStaminaRefund = 0x148;

// UGameplayEffect & FGameplayModifierInfo offsets (build 27282489)
constexpr int kGeDurationPolicy = 0x30;       // uint8_t: 0=Instant, 1=Infinite, 2=HasDuration
constexpr int kGeModifiers = 0x248;           // TArray<FGameplayModifierInfo>
constexpr int kGeExecutions = 0x258;          // TArray<FGameplayEffectExecutionDefinition>
constexpr int kGeConditionalEffects = 0x2a0;  // TArray
constexpr int kGeGrantedAbilities = 0x9f0;    // TArray
constexpr int kGeComponents = 0xa60;          // TArray<UGameplayEffectComponent*>
constexpr int kExecDefSize = 0x48;            // sizeof(FGameplayEffectExecutionDefinition)
constexpr int kModInfoSize = 0x338;           // sizeof(FGameplayModifierInfo)

struct RawArray {
    void** data;
    int num, max;
};

struct RawByteArray {
    char* data;
    int num, max;
};

struct RawFString {
    wchar_t* data;
    int num, max;
};

inline void* g_dumpedChar = nullptr;
inline ULONGLONG g_dumpAt = 0;

inline void Reset() {
    g_dumpedChar = nullptr;
    g_dumpAt = 0;
}

inline std::string WideToUtf8(const wchar_t* w, int maxChars = 256) {
    if (!w || maxChars <= 0) return {};
    int len = 0;
    while (len < maxChars && w[len] != L'\0') ++len;
    if (len == 0) return {};
    const int needed = WideCharToMultiByte(CP_UTF8, 0, w, len, nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, len, out.data(), needed, nullptr, nullptr);
    return out;
}

inline std::string NameText(uint64_t n) {
    if (!n) return {};
    static void* lib = nullptr;
    static void* fn = nullptr;
    if (!lib) {
        void* any = picker::GameFn<void* (*)()>(off::MaterialClass)();
        void* cls = static_cast<char*>(At<void**>(any, off::ClassChain)[0]) - off::ClassChain;
        lib = picker::GameFn<void* (*)(void*, void*, const wchar_t*, const wchar_t*, uint32_t, void*, bool, void*)>(
            off::StaticLoadObject)(cls, nullptr, L"/Script/Engine.Default__KismetStringLibrary", nullptr, 0, nullptr,
                                   true, nullptr);
        if (lib) fn = picker::GameFn<void* (*)(void*, uint64_t)>(off::FindFunction)(lib, picker::N("Conv_NameToString"));
    }
    if (!fn) return {};
    struct {
        uint64_t name;
        RawFString out;
    } p{n, {}};
    picker::VtFn<void (*)(void*, void*, void*)>(lib, off::VtProcessEvent)(lib, fn, &p);
    std::string result;
    if (p.out.data && p.out.num > 1) result = WideToUtf8(p.out.data, p.out.num);
    if (p.out.data) picker::GameFn<void (*)(void*)>(off::Free)(p.out.data);
    return result;
}

inline const char* DurationPolicyName(uint8_t p) {
    switch (p) {
        case 0:
            return "Instant";
        case 1:
            return "Infinite";
        case 2:
            return "HasDuration";
        default:
            return "?";
    }
}

inline const char* ModifierOpName(uint8_t op) {
    switch (op) {
        case 0:
            return "Add";
        case 1:
            return "Mul";
        case 2:
            return "Div";
        case 3:
            return "Override";
        default:
            return "?";
    }
}

inline const char* CalcTypeName(uint8_t t) {
    switch (t) {
        case 0:
            return "ScalableFloat";
        case 1:
            return "AttributeBased";
        case 2:
            return "CustomCalc";
        case 3:
            return "SetByCaller";
        default:
            return "?";
    }
}

template <class LogFn>
inline void DumpGameplayEffect(void* cdo, const char* cdoName, LogFn&& log) {
    if (!cdo) return;
    const uint8_t dur = At<uint8_t>(cdo, kGeDurationPolicy);
    const RawByteArray& mods = At<RawByteArray>(cdo, kGeModifiers);
    const RawByteArray& execs = At<RawByteArray>(cdo, kGeExecutions);
    const RawByteArray& conds = At<RawByteArray>(cdo, kGeConditionalEffects);
    const RawByteArray& abils = At<RawByteArray>(cdo, kGeGrantedAbilities);
    const RawArray& comps = At<RawArray>(cdo, kGeComponents);

    const bool modsValid = mods.num >= 0 && mods.num <= 256 && (mods.num == 0 || mods.data != nullptr);
    const bool execsValid = execs.num >= 0 && execs.num <= 64 && (execs.num == 0 || execs.data != nullptr);
    const bool condsValid = conds.num >= 0 && conds.num <= 64;
    const bool abilsValid = abils.num >= 0 && abils.num <= 64;
    const bool compsValid = comps.num >= 0 && comps.num <= 64 && (comps.num == 0 || comps.data != nullptr);

    std::string execList;
    if (execsValid) {
        for (int i = 0; i < execs.num; ++i) {
            void* calcCls = At<void*>(execs.data + size_t(i) * kExecDefSize, 0x0);
            if (!calcCls) continue;
            if (!execList.empty()) execList += ", ";
            execList += NameText(picker::NameOf(calcCls));
        }
    }

    std::string compList;
    if (compsValid) {
        for (int i = 0; i < comps.num; ++i) {
            void* comp = comps.data[i];
            if (!comp) continue;
            if (!compList.empty()) compList += ", ";
            compList += NameText(picker::ClassOf(comp));
        }
    }

    char header[512];
    std::snprintf(header, sizeof(header),
                  "diag: GE %s: dur=%s mods=%d execs=%d[%s] cond=%d abil=%d comps=[%s]", cdoName,
                  DurationPolicyName(dur), modsValid ? mods.num : -1, execsValid ? execs.num : -1, execList.c_str(),
                  condsValid ? conds.num : -1, abilsValid ? abils.num : -1, compList.c_str());
    log(header);

    if (!modsValid) return;
    for (int i = 0; i < mods.num; ++i) {
        char* m = mods.data + size_t(i) * kModInfoSize;

        std::string attrStr;
        const RawFString& rawName = At<RawFString>(m, 0x00);
        if (rawName.data && rawName.num > 1 && rawName.num < 256) attrStr = WideToUtf8(rawName.data, rawName.num);

        std::string propName;
        int propOff = -1;
        if (void* prop = At<void*>(m, 0x10)) {
            propName = NameText(At<uint64_t>(prop, off::PropertyName));
            propOff = At<int>(prop, off::PropertyOffset);
        }

        std::string ownerName;
        if (void* owner = At<void*>(m, 0x30)) ownerName = NameText(picker::NameOf(owner));

        const uint8_t op = At<uint8_t>(m, 0x38);
        const uint8_t calcType = At<uint8_t>(m, 0x40);

        char detail[256];
        if (calcType == 0) {
            const float val = At<float>(m, 0x48);
            void* curveTable = At<void*>(m, 0x50);
            if (curveTable) {
                const std::string tableName = NameText(picker::NameOf(curveTable));
                const std::string rowName = NameText(At<uint64_t>(m, 0x58));
                std::snprintf(detail, sizeof(detail), "val=%.3f curve=%s:%s", val, tableName.c_str(), rowName.c_str());
            } else {
                std::snprintf(detail, sizeof(detail), "val=%.3f", val);
            }
        } else if (calcType == 2) {
            void* calcCls = At<void*>(m, 0x180);
            const std::string clsName = calcCls ? NameText(picker::NameOf(calcCls)) : "(null)";
            const float coeff = At<float>(m, 0x188);
            std::snprintf(detail, sizeof(detail), "calc=%s coeff=%.3f", clsName.c_str(), coeff);
        } else if (calcType == 3) {
            const std::string dataName = NameText(At<uint64_t>(m, 0x210));
            const std::string dataTag = NameText(At<uint64_t>(m, 0x218));
            std::snprintf(detail, sizeof(detail), "name=%s tag=%s", dataName.c_str(), dataTag.c_str());
        } else {
            std::snprintf(detail, sizeof(detail), "calcType=%u", static_cast<unsigned>(calcType));
        }

        char line[512];
        std::snprintf(line, sizeof(line), "diag:   mod[%d] %s.%s (prop=%s +0x%x) op=%s %s %s", i, ownerName.c_str(),
                      attrStr.c_str(), propName.c_str(), propOff, ModifierOpName(op), CalcTypeName(calcType), detail);
        log(line);
    }
}

inline std::string ExtractSkills(const std::string& responderJson) {
    const size_t k = responderJson.find("\"skills\":[");
    if (k == std::string::npos) return "(none)";
    const size_t start = k + 9;
    const size_t end = responderJson.find(']', start);
    if (end == std::string::npos) return "(malformed)";
    return responderJson.substr(start, end - start + 1);
}

inline void* FindCheatManager(const UnchainedApi* api) {
    void *ch = nullptr, *mv = nullptr;
    if (api && api->player(&ch, &mv) && ch) {
        if (void* pc = At<void*>(ch, off::PawnController)) {
            if (void* cm = At<void*>(pc, off::CheatManager)) return cm;
            if (void* cm = At<void*>(pc, off::OwnCheatManager)) return cm;
        }
    }
    const uint64_t cls = picker::N("KCheatManager");
    return picker::Each([&](void* o, char*) {
        return !(At<int>(o, off::ObjectFlags) & 0x10) && picker::ClassOf(o) == cls;
    });
}

inline void Dump(const UnchainedApi* api, void* self, const std::string& responderJson, bool printToScreen) {
    if (!api || !self) return;
    auto log = [&](const std::string& s) { api->log(self, s.c_str()); };
    log("diag: === hidden-skills match diagnostics ===");
    log("diag: backend responder skills = " + ExtractSkills(responderJson));

    // 1. Check UKCheatManager::PlayerSkillEffects
    static constexpr const char* kEffectNames[] = {
        "GE_DevilsPact_C",        "GE_DevilsPact_Ultimate_C", "SD_DevilsPact",
        "SD_DevilsPact_Ultimate", "GE_TeddyBear_C",           "GE_TeddyBear_Ultimate_C",
        "SD_TeddyBear_Ultimate",  "GE_Guts_Ultimate_C",       "GE_Headhunter_Ultimate_C",
        "SD_Headhunter_Ultimate",
    };
    int effectCount = -1;
    void* cm = FindCheatManager(api);
    if (!cm) {
        log("diag: KCheatManager not found");
    } else {
        const RawArray& arr = At<RawArray>(cm, kCheatSkillEffects);
        if (arr.data && arr.num >= 0 && arr.num <= 4096) {
            effectCount = arr.num;
            std::string matched;
            for (int i = 0; i < arr.num; ++i) {
                void* elem = arr.data[i];
                if (!elem) continue;
                const uint64_t nm = picker::NameOf(elem);
                for (auto* target : kEffectNames) {
                    if (nm == picker::N(target)) {
                        if (!matched.empty()) matched += ", ";
                        matched += target;
                    }
                }
            }
            char line[512];
            std::snprintf(line, sizeof(line), "diag: PlayerSkillEffects count=%d, matched=[%s]", arr.num,
                          matched.c_str());
            log(line);
        } else {
            char line[128];
            std::snprintf(line, sizeof(line), "diag: PlayerSkillEffects invalid (data=%p num=%d)", arr.data, arr.num);
            log(line);
        }
    }

    // 2. Check loaded SD_*/GE_* objects in GUObjectArray and collect Default__GE_* CDOs
    static constexpr const char* kLoadedNames[] = {
        "SD_DevilsPact",
        "SD_DevilsPact_Ultimate",
        "GE_DevilsPact_C",
        "GE_DevilsPact_Ultimate_C",
        "Default__GE_DevilsPact_C",
        "Default__GE_DevilsPact_Ultimate_C",
        "SD_TeddyBear_Ultimate",
        "GE_TeddyBear_Ultimate_C",
        "Default__GE_TeddyBear_Ultimate_C",
        "SD_Guts_Ultimate",
        "GE_Guts_Ultimate_C",
        "Default__GE_Guts_Ultimate_C",
        "SD_Averaging_Ultimate",
        "GE_Averaging_Ultimate_C",
        "Default__GE_Averaging_Ultimate_C",
        "SD_Headhunter_Ultimate",
        "GE_Headhunter_Ultimate_C",
        "Default__GE_Headhunter_Ultimate_C",
    };
    static constexpr const char* kCdoNames[] = {
        "Default__GE_TeddyBear_C",
        "Default__GE_TeddyBear_Ultimate_C",
        "Default__GE_DevilsPact_C",
        "Default__GE_DevilsPact_Ultimate_C",
        "Default__GE_Averaging_C",
        "Default__GE_Averaging_Ultimate_C",
        "Default__GE_Guts_C",
        "Default__GE_Guts_Ultimate_C",
        "Default__GE_Frontliner_C",
        "Default__GE_Frontliner_Ultimate_C",
        "Default__GE_FrontlinerCombo_C",
        "Default__GE_OneForOne_C",
        "Default__GE_OneForOne_Ultimate_C",
        "Default__GE_ScalesofJustice_C",
        "Default__GE_ScalesofJustice_Ultimate_C",
        "Default__GE_SupplyStack_C",
        "Default__GE_SupplyStack_Ultimate_C",
        "Default__GE_Headhunter_C",
        "Default__GE_Headhunter_Ultimate_C",
        "Default__GE_2hMelee_HardBlow_C",
        "Default__GE_2hMelee_HardBlow_Ultimate_C",
        "Default__GE_BloodStopper_C",
        "Default__GE_BloodStopper_Ultimate_C",
        "Default__GE_CrowdControl_C",
        "Default__GE_CrowdControl_Ultimate_C",
        "Default__GE_WildSlash_C",
        "Default__GE_WildSlash_Ultimate_C",
        "Default__GE_Grab_EfficientHoldout_C",
        "Default__GE_Shotgun_HardBlow_C",
        "Default__GE_1hMelee_IncreasedDamage_C",
        "Default__GE_1hMelee_IncreasedDamage_Ultimate_C",
    };

    std::string loaded;
    std::vector<uint64_t> want;
    want.reserve(sizeof(kLoadedNames) / sizeof(kLoadedNames[0]));
    for (auto* s : kLoadedNames) want.push_back(picker::N(s));

    std::vector<uint64_t> wantCdos;
    wantCdos.reserve(sizeof(kCdoNames) / sizeof(kCdoNames[0]));
    for (auto* s : kCdoNames) wantCdos.push_back(picker::N(s));

    std::vector<std::pair<void*, const char*>> foundCdos;
    picker::Each([&](void* o, char*) {
        const uint64_t nm = picker::NameOf(o);
        for (size_t i = 0; i < want.size(); ++i) {
            if (nm == want[i]) {
                if (!loaded.empty()) loaded += ", ";
                loaded += kLoadedNames[i];
                break;
            }
        }
        if (At<int>(o, off::ObjectFlags) & 0x10) {
            for (size_t i = 0; i < wantCdos.size(); ++i) {
                if (nm == wantCdos[i]) {
                    foundCdos.emplace_back(o, kCdoNames[i]);
                    break;
                }
            }
        }
        return false;
    });
    log("diag: loaded assets = [" + loaded + "]");

    // Dump live UGameplayEffect CDO modifiers & components AFTER GUObjectArray iteration finishes
    for (const auto& [cdo, name] : foundCdos) DumpGameplayEffect(cdo, name, log);

    // 3. Log live UKAttributeSet_Item & UKAttributeSet_Stamina values on local player
    void *ch = nullptr, *mv = nullptr;
    float dmgBase = 0.0f, dmgCur = 0.0f;
    float stabBase = 0.0f, stabCur = 0.0f;
    float stabModBase = 0.0f, stabModCur = 0.0f;
    bool hasItemSet = false;
    if (api->player(&ch, &mv) && ch) {
        void* itemSet = picker::Each([&](void* o, char*) {
            return !(At<int>(o, off::ObjectFlags) & 0x10) &&
                   At<void*>(o, 0) == static_cast<void*>(picker::Base() + kItemSetVt) && picker::Outer(o) == ch;
        });
        if (itemSet) {
            hasItemSet = true;
            auto logAttr = [&](const char* label, int off) {
                char buf[160];
                std::snprintf(buf, sizeof(buf), "diag: Item.%s base=%.2f cur=%.2f", label, At<float>(itemSet, off + 8),
                              At<float>(itemSet, off + 12));
                log(buf);
            };
            dmgBase = At<float>(itemSet, kItemDamage + 8);
            dmgCur = At<float>(itemSet, kItemDamage + 12);
            stabBase = At<float>(itemSet, kItemStabDmg + 8);
            stabCur = At<float>(itemSet, kItemStabDmg + 12);
            stabModBase = At<float>(itemSet, kItemStabDmgMod + 8);
            stabModCur = At<float>(itemSet, kItemStabDmgMod + 12);

            logAttr("Damage", kItemDamage);
            logAttr("DamageMultiplier", kItemDamageMult);
            logAttr("HeadshotDamage", kItemHeadshotDmg);
            logAttr("StabilityDamage", kItemStabDmg);
            logAttr("StabilityDamageModifier", kItemStabDmgMod);
            logAttr("CleaveDamageModifier", kItemCleaveDmgMod);
            logAttr("StrongAttackDamage", kStrongDmg);
            logAttr("StrongAttackHeadshotDamage", kStrongHeadDmg);
            logAttr("StrongAttackStabilityDamage", kStrongStabDmg);
            logAttr("HeavyAttackDamage", kHeavyDmg);
            logAttr("HeavyAttackHeadshotDamage", kHeavyHeadDmg);
            logAttr("HeavyAttackStabilityDamage", kHeavyStabDmg);
            logAttr("InitialHitStabilityDamageMultiplier", kInitHitStabMult);
        } else {
            log("diag: UKAttributeSet_Item not found on local player");
        }

        void* stamSet = picker::Each([&](void* o, char*) {
            return !(At<int>(o, off::ObjectFlags) & 0x10) &&
                   At<void*>(o, 0) == static_cast<void*>(picker::Base() + kStaminaSetVt) && picker::Outer(o) == ch;
        });
        if (stamSet) {
            char buf[160];
            std::snprintf(buf, sizeof(buf), "diag: Stamina.RegenDelay base=%.2f cur=%.2f",
                          At<float>(stamSet, kRegenDelay + 8), At<float>(stamSet, kRegenDelay + 12));
            log(buf);
            std::snprintf(buf, sizeof(buf), "diag: Stamina.StaminaRefundedUponDamageTaken base=%.3f cur=%.3f",
                          At<float>(stamSet, kStaminaRefund + 8), At<float>(stamSet, kStaminaRefund + 12));
            log(buf);
        } else {
            log("diag: UKAttributeSet_Stamina not found on local player");
        }
    } else {
        log("diag: local player not spawned yet");
    }

    if (printToScreen) {
        wchar_t msg[256];
        if (hasItemSet)
            swprintf_s(msg, L"[hidden-skills] Dmg=%.1f/%.1f Stab=%.1f/%.1f StabMod=%.2f/%.2f CDOs=%d (see unchained.log)",
                       dmgBase, dmgCur, stabBase, stabCur, stabModBase, stabModCur, static_cast<int>(foundCdos.size()));
        else
            swprintf_s(msg, L"[hidden-skills] no item set on player, SkillEffects=%d CDOs=%d (see unchained.log)",
                       effectCount, static_cast<int>(foundCdos.size()));
        api->print(self, msg);
    }
}

inline void OnTick(const UnchainedApi* api, void* self, const std::string& responderJson) {
    if (!api || !self) return;
    void *ch = nullptr, *mv = nullptr;
    if (!api->player(&ch, &mv) || !ch) return;
    const ULONGLONG now = GetTickCount64();
    if (ch != g_dumpedChar) {
        g_dumpedChar = ch;
        g_dumpAt = now + 3000;
        return;
    }
    if (g_dumpAt && now >= g_dumpAt) {
        g_dumpAt = 0;
        Dump(api, self, responderJson, false);
    }
}

}  // namespace hidden_skills::inspect
