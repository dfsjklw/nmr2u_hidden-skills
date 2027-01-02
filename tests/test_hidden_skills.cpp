#include "../src/save.h"
#include <cstdio>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

static int g_failures = 0;

static void Expect(bool ok, const char* what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_failures;
}

static bool HasSubstr(const std::string& s, const char* sub) { return s.find(sub) != std::string::npos; }

static bool HasItem(const json::Value& list, const std::string& item) {
    if (list.kind != json::Value::List) return false;
    for (const auto& v : list.items)
        if (v.kind == json::Value::String && v.text == item) return true;
    return false;
}

static fs::path FreshTemp(const wchar_t* name, const fs::path& tablesSrc) {
    const fs::path dir = fs::temp_directory_path() / name;
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    fs::copy_file(tablesSrc, dir / "tables.json", fs::copy_options::overwrite_existing);
    return dir;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: test_hidden_skills <path-to-tables.json>\n");
        return 1;
    }
    const fs::path tablesSrc = argv[1];
    if (!fs::exists(tablesSrc)) {
        fprintf(stderr, "tables.json not found: %s\n", argv[1]);
        return 1;
    }

    // Test 1: default config (complete=true, experimental=false, includeNormal=false)
    {
        const fs::path dir = FreshTemp(L"nmr2u_hidden_skills_t1", tablesSrc);
        hidden_skills::Save save;
        save.folder = dir;
        save.config = {true, false, false};
        Expect(save.Open(), "default config opens");
        Expect(save.injected.size() == 15, "default config injects 15 skill entries");
        Expect(save.SkillCount() == 59, "SkillCount increases from 51 to 59");
        Expect(save.OfferCount() == 59, "OfferCount is 59 for default config");
        Expect(save.OfferCount() == 59, "cached OfferCount remains stable across repeated calls");

        std::string ans;
        Expect(save.Ask("getassignments", "{}", ans) && HasSubstr(ans, "\"Assignments\":[]"),
               "getassignments returns empty assignments list");
        Expect(save.Ask("gettitledata", "{\"Keys\":[\"characterSkills\"]}", ans), "gettitledata succeeds");
        for (const char* k : {"Skill.TeddyBear", "Skill.TeddyBear_Ult", "Skill.DevilsPact", "Skill.DevilsPact_Ult",
                              "Skill.Averaging_Ult", "Skill.Guts_Ult", "Skill.Frontliner_Ult", "Skill.OneForOne_Ult",
                              "Skill.ScalesofJustice", "Skill.SupplyStack_Ult"}) {
            Expect(HasSubstr(ans, k), k);
        }
        Expect(!HasSubstr(ans, "Skill.BloodStopper"), "experimental skill absent when disabled");
        Expect(fs::exists(dir / "hidden_skills.json"), "hidden_skills.json created");
        Expect(!fs::exists(dir / "save.json"), "save.json untouched");

        std::error_code ec;
        fs::remove_all(dir, ec);
    }

    // Test 2: all enabled (complete=true, experimental=true, includeNormal=true)
    {
        const fs::path dir = FreshTemp(L"nmr2u_hidden_skills_t2", tablesSrc);
        hidden_skills::Save save;
        save.folder = dir;
        save.config = {true, true, true};
        Expect(save.Open(), "full config opens");
        Expect(save.injected.size() == 24, "full config injects 24 skill entries");
        Expect(save.OfferCount() == 75, "OfferCount is 75 with experimental and includeNormal");

        std::string ans;
        Expect(save.Ask("gettitledata", "{\"Keys\":[\"characterSkills\"]}", ans), "full gettitledata succeeds");
        for (const char* k : {"Skill.BloodStopper.Ult", "Skill.CrowdControl_Ult", "Skill.WildSlash",
                              "Skill.Grab_EfficientHoldout", "Skill.Shotgun_HardBlow",
                              "Skill.1hMelee_IncreasedDamage_Ult"}) {
            Expect(HasSubstr(ans, k), k);
        }

        // Generate combinations, create a character, and generate skill options to verify includeNormal
        Expect(save.Ask("generatecharactercombinations", "{}", ans), "generatecharactercombinations succeeds");
        Expect(save.Ask("createcharacter", "{\"CombinationIndex\":0,\"Name\":\"Tester\",\"Gender\":\"Male\"}", ans),
               "createcharacter succeeds");
        json::Value created;
        Expect(json::Parse(ans, created), "parse createcharacter json");
        const std::string cid = created.Find("CharacterId") ? created.Find("CharacterId")->text : "";
        if (!cid.empty()) {
            const std::string req = "{\"CharacterId\":\"" + cid + "\"}";
            Expect(save.Ask("generatecharacterskilloptions", req, ans), "generatecharacterskilloptions succeeds");
            json::Value offered;
            Expect(json::Parse(ans, offered), "parse skill options json");
            const auto* opts = offered.Find("CharacterSkillOptions");
            Expect(opts && HasItem(*opts, "Skill.TeddyBear"), "includeNormal offers Skill.TeddyBear");
            Expect(opts && HasItem(*opts, "Skill.TeddyBear_Ult"), "includeNormal offers Skill.TeddyBear_Ult");
        } else {
            Expect(false, "created character has CharacterId");
        }

        std::error_code ec;
        fs::remove_all(dir, ec);
    }

    if (g_failures == 0)
        printf("test_hidden_skills ok\n");
    else
        printf("test_hidden_skills failed: %d\n", g_failures);
    return g_failures ? 1 : 0;
}
