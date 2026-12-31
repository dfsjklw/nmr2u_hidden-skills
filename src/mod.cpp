#include "save.h"
#include <atomic>
#include <filesystem>
#include <string>
#include <string_view>

#include "sdk/unchained.h"
#include "sdk/game.h"
#include "picker.h"
#include "inspect.h"

namespace steam {
static std::atomic<bool> g_closed;

template <class F>
static F Fn(const char* n) {
    const HMODULE m = g_closed ? nullptr : GetModuleHandleW(L"steam_api64.dll");
    return m ? reinterpret_cast<F>(GetProcAddress(m, n)) : nullptr;
}
}  // namespace steam

#include "core/cloud.h"

namespace hidden_skills {
static const UnchainedApi* g_api;
static void* g_self;
static bool g_on = false;
static Save g_save;

static void LogMsg(const char* s) {
    if (g_api && g_self) g_api->log(g_self, s);
}

static const char* Answer(const char* call, const char* question) {
    static std::string answer;
    return g_save.Ask(call, question, answer) ? answer.c_str() : nullptr;
}

static bool Load(const UnchainedApi* api, void* self) {
    g_api = api;
    g_self = self;
    g_save.config.complete = api->setting(self, "CompleteSkills", 1) != 0;
    g_save.config.experimental = api->setting(self, "ExperimentalSkills", 0) != 0;
    g_save.config.includeNormal = api->setting(self, "IncludeNormalVariants", 0) != 0;

    const auto root = std::filesystem::path(api->folder(self)).parent_path().parent_path();
    g_save.folder = root / "progress";
    g_save.log = [](const std::string& s) {
        if (g_api && g_self) g_api->log(g_self, s.c_str());
    };
    g_save.steam = steam::Id;
    g_save.name = steam::Name;

    // Takes effect on next restart if enabled mid-session after the game already queried responders.
    if (!api->responders(self, Answer)) return true;
    if (!g_save.Open()) {
        api->responders(self, nullptr);
        return false;
    }
    g_on = true;
    return true;
}

static bool Event(int event, intptr_t arg) {
    if (event == UC_TICK && g_on) {
        picker::Tick(g_save.OfferCount(), LogMsg);
        inspect::OnTick(g_api, g_self, g_save.Responder());
    }
    if (event == UC_LEVEL) {
        picker::Reset();
        inspect::Reset();
    }
    if (event == UC_CHAT && g_on && arg) {
        if (!_wcsicmp(reinterpret_cast<const wchar_t*>(arg), L"!hskills")) {
            inspect::Dump(g_api, g_self, g_save.Responder(), true);
            return true;
        }
    }
    if (event == UC_CLOSE) {
        g_save.Leave();
        steam::g_closed = true;
    }
    return false;
}
}  // namespace hidden_skills

#include "sdk/native.h"
UNCHAINED_NATIVE(hidden_skills)
