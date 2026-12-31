#pragma once
// In-match diagnostics for hidden-skills: logs active responder skills, UKCheatManager::PlayerSkillEffects,
// loaded SD_*/GE_* assets, and live UKAttributeSet_Item / UKAttributeSet_Stamina values to unchained.log.
#include <cstdio>
#include <string>
#include <vector>

#include "picker.h"

namespace hidden_skills::inspect {

constexpr int kCheatSkillEffects = 0x1a8;  // UKCheatManager::PlayerSkillEffects (TArray)
constexpr uint32_t kItemSetVt = off::ItemEffect.vtable;
constexpr uint32_t kStaminaSetVt = off::StaminaEffect.vtable;

// UKAttributeSet_Item offsets (build 27282489)
constexpr int kStrongDmg = 0x4b8;
constexpr int kStrongHeadDmg = 0x4c8;
constexpr int kHeavyDmg = 0x4e8;
constexpr int kHeavyHeadDmg = 0x4f8;
constexpr int kHeavyStabDmg = 0x508;

// UKAttributeSet_Stamina offsets (build 27282489)
constexpr int kRegenDelay = 0x58;
constexpr int kStaminaRefund = 0x148;

struct RawArray {
    void** data;
    int num, max;
};

inline void* g_dumpedChar = nullptr;
inline ULONGLONG g_dumpAt = 0;

inline void Reset() {
    g_dumpedChar = nullptr;
    g_dumpAt = 0;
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

    // 2. Check loaded SD_*/GE_* objects in GUObjectArray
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
    std::string loaded;
    std::vector<uint64_t> want;
    want.reserve(sizeof(kLoadedNames) / sizeof(kLoadedNames[0]));
    for (auto* s : kLoadedNames) want.push_back(picker::N(s));

    picker::Each([&](void* o, char*) {
        const uint64_t nm = picker::NameOf(o);
        for (size_t i = 0; i < want.size(); ++i) {
            if (nm == want[i]) {
                if (!loaded.empty()) loaded += ", ";
                loaded += kLoadedNames[i];
                break;
            }
        }
        return false;
    });
    log("diag: loaded assets = [" + loaded + "]");

    // 3. Log live UKAttributeSet_Item & UKAttributeSet_Stamina values on local player
    void *ch = nullptr, *mv = nullptr;
    float heavyBase = 0.0f, heavyCur = 0.0f, heavyHeadBase = 0.0f, heavyHeadCur = 0.0f;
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
            heavyBase = At<float>(itemSet, kHeavyDmg + 8);
            heavyCur = At<float>(itemSet, kHeavyDmg + 12);
            heavyHeadBase = At<float>(itemSet, kHeavyHeadDmg + 8);
            heavyHeadCur = At<float>(itemSet, kHeavyHeadDmg + 12);
            logAttr("HeavyAttackDamage", kHeavyDmg);
            logAttr("HeavyAttackHeadshotDamage", kHeavyHeadDmg);
            logAttr("StrongAttackDamage", kStrongDmg);
            logAttr("StrongAttackHeadshotDamage", kStrongHeadDmg);
            logAttr("HeavyAttackStabilityDamage", kHeavyStabDmg);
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
            swprintf_s(msg, L"[hidden-skills] Heavy=%.1f/%.1f HeavyHead=%.1f/%.1f SkillEffects=%d (see unchained.log)",
                       heavyBase, heavyCur, heavyHeadBase, heavyHeadCur, effectCount);
        else
            swprintf_s(msg, L"[hidden-skills] no item set on player, SkillEffects=%d (see unchained.log)",
                       effectCount);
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
