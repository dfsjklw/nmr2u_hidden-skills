#pragma once
// Must be included before <windows.h> because core/local_service.h pulls in <winsock2.h>.
#include "core/backend.h"
#include <set>
#include <string>
#include <vector>

namespace hidden_skills {
using namespace backend;

struct Config {
    bool complete = true;
    bool experimental = false;
    bool includeNormal = false;
};

struct SkillPair {
    const char* base;
    const char* ult;
};

inline constexpr SkillPair kComplete[] = {
    {"Skill.TeddyBear", "Skill.TeddyBear_Ult"},
    {"Skill.DevilsPact", "Skill.DevilsPact_Ult"},
    {"Skill.Averaging", "Skill.Averaging_Ult"},
    {"Skill.Guts", "Skill.Guts_Ult"},
    {"Skill.Frontliner", "Skill.Frontliner_Ult"},
    {"Skill.OneForOne", "Skill.OneForOne_Ult"},
    // In game assets SD_ScalesofJustice_Ultimate uses the same Skill.ScalesofJustice tag (no _Ult suffix).
    {"Skill.ScalesofJustice", nullptr},
    {"Skill.SupplyStack", "Skill.SupplyStack_Ult"},
};

inline constexpr SkillPair kExperimental[] = {
    // In game assets SD_BloodStopper_Ultimate uses ".Ult" rather than "_Ult"; Backend::Better() handles both.
    {"Skill.BloodStopper", "Skill.BloodStopper.Ult"},
    {"Skill.CrowdControl", "Skill.CrowdControl_Ult"},
    {"Skill.WildSlash", nullptr},
    {"Skill.Grab_EfficientHoldout", nullptr},
    {"Skill.Shotgun_HardBlow", nullptr},
    {"Skill.1hMelee_IncreasedDamage", "Skill.1hMelee_IncreasedDamage_Ult"},
};

class Save : public Backend {
public:
    Config config;
    std::set<std::string> injected;

    Save() { file = "hidden_skills.json"; }

    size_t OfferCount() {
        std::lock_guard l(lock_);
        return offerCount_;
    }

private:
    size_t offerCount_ = 0;

protected:
    static Value MakeEntry(const char* avoid, const char* bracket) {
        Value avoidList = Lst();
        if (avoid) avoidList.items.push_back(Value(avoid));
        return Obj({
            {"backgroundRequirements", Lst()},
            {"skillRequirements", Lst()},
            {"characterLevelRequirement", 0},
            {"accountLevelRequirement", 0},
            {"retirementLevelRequirement", 0},
            {"avoidSkills", std::move(avoidList)},
            {"blockSkills", Lst()},
            {"weightBracket", Value(bracket)},
        });
    }

    void Prepare() override {
        injected.clear();
        std::vector<SkillPair> enabled;
        if (config.complete)
            for (const auto& p : kComplete) enabled.push_back(p);
        if (config.experimental)
            for (const auto& p : kExperimental) enabled.push_back(p);

        auto& title = tables_["title"];
        for (auto& f : title.fields) {
            if (f.first != "characterSkills" && !f.first.starts_with("characterSkills_")) continue;
            Value skills;
            if (f.second.kind != Value::String || !json::Parse(f.second.text, skills)) continue;
            for (const auto& p : enabled) {
                if (p.base && !skills.Find(p.base)) {
                    skills[p.base] = MakeEntry(p.ult, "common");
                    injected.insert(p.base);
                }
                if (p.ult && !skills.Find(p.ult)) {
                    skills[p.ult] = MakeEntry(p.base, "ultimate");
                    injected.insert(p.ult);
                }
            }
            f.second = json::Text(skills);
        }

        Unlock();
        const Value all = Table("characterSkills");
        size_t offers = 0;
        for (const auto& s : all.fields)
            if (Better(all, s.first).empty() || (config.includeNormal && injected.count(s.first) != 0)) ++offers;
        offerCount_ = offers;
        log("hidden-skills: injected " + std::to_string(injected.size()) + " skill entries");
    }

    // Seed from existing save.json without modifying it, so responders carry over.
    Value First() override {
        Value v = Backend::First(), old;
        std::string t;
        if (!disk::Load(folder / "save.json", t) || !IsSave(t, old)) return v;
        for (auto* k : {"account", "money", "items", "data", "characters"})
            if (const Value* x = old.Find(k)) v[k] = *x;
        return v;
    }

    Value Skills(Value& c, const std::string& instead) override {
        if (!config.includeNormal) return Backend::Skills(c, instead);
        const Value all = Table("characterSkills");
        const Value& have = c["data"]["skills"];
        Value out = Lst();
        if (!instead.empty()) out.items.push_back(instead);
        for (auto& s : all.fields) {
            if (s.first == instead || Has(&have, s.first)) continue;
            if (injected.count(s.first) == 0 && !Better(all, s.first).empty()) continue;
            if (!Clash(all, have, s.first, instead)) out.items.push_back(s.first);
        }
        return out;
    }
};
}  // namespace hidden_skills
