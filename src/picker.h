#pragma once
// Preserves and extends Unchained's self-pick skill picker (KSkillSelectionWidget) when hidden-skills
// registers api->responders. core/character.h skips extending whenever guard::g_keeper is set.
#include <windows.h>
#include <algorithm>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "sdk/game.h"
#include "sdk/unchained.h"

extern char* Unchained_Image;

namespace hidden_skills::picker {

inline constexpr size_t kMost = 128;
inline constexpr float kPickerHeight = 440.0f;

enum H : uint8_t { Fill, Left, Center, Right };
enum V : uint8_t { VFill, Top, Middle, Bottom };
enum Look : uint8_t { Shown, Collapsed };

struct Pad {
    float l = 0, t = 0, r = 0, b = 0;
};

struct List {
    void** data;
    int num, max;
};

struct Block {
    alignas(16) uint8_t b[0x100]{};

    template <class T>
    T get(int at) const {
        T v;
        std::memcpy(&v, b + at, sizeof(v));
        return v;
    }

    template <class T>
    void put(int at, const T& v) {
        static_assert(std::is_trivially_copyable_v<T>);
        std::memcpy(b + at, &v, sizeof(v));
    }
};

inline char* Base() {
    static char* b = reinterpret_cast<char*>(GetModuleHandleW(nullptr));
    return Unchained_Image ? Unchained_Image : b;
}

template <class F>
inline F GameFn(uint32_t rva) {
    return reinterpret_cast<F>(Base() + rva);
}

template <class F>
inline F VtFn(void* o, int offset) {
    return reinterpret_cast<F>(At<void**>(o, 0)[offset / 8]);
}

inline uint64_t N(const char* text) {
    static std::map<std::string, uint64_t> known;
    auto [it, fresh] = known.try_emplace(text, 0);
    if (fresh) GameFn<void* (*)(uint64_t*, const char*, int)>(off::FNameCtor)(&it->second, text, 1);
    return it->second;
}

inline uint64_t NameOf(void* o) { return At<uint64_t>(o, off::ObjectName); }
inline void* Outer(void* o) { return At<void*>(o, off::ObjectOuter); }

inline uint64_t ClassOf(void* o) {
    void* c = At<void*>(o, off::ObjectClass);
    return c ? NameOf(c) : 0;
}

template <class F>
inline void* Each(F f) {
    const int num = At<int>(Base(), off::ObjectCount);
    char** chunks = At<char**>(Base(), off::ObjectChunks);
    if (!chunks) return nullptr;
    for (int i = 0; i < num; ++i) {
        char* c = chunks[i >> 16];
        if (!c) {
            i |= 0xffff;
            continue;
        }
        char* item = c + 0x18ull * (i & 0xffff);
        void* o = At<void*>(item, 0);
        if (o && !(At<int>(item, 8) & off::ObjectDead) && At<void*>(o, off::ObjectClass) && f(o, item)) return o;
    }
    return nullptr;
}

inline bool Made(void* o, uint64_t cls) {
    const uint64_t n = NameOf(o);
    return uint32_t(n) == uint32_t(cls) && (n >> 32) && ClassOf(o) == cls;
}

inline bool Inside(void* o, void* parent, int most = 8) {
    for (void* p = Outer(o); p && most--; p = Outer(p))
        if (p == parent) return true;
    return false;
}

inline bool Has(void* o, const char* function) {
    const uint64_t n = N(function);
    int most = 64;
    for (void* c = At<void*>(o, off::ObjectClass); c && most--; c = At<void*>(c, off::StructSuper)) {
        int k = 5000;
        for (void* f = At<void*>(c, off::StructChildren); f && k--; f = At<void*>(f, 0x28))
            if (NameOf(f) == n) return true;
    }
    return false;
}

inline void Do(void* o, const char* function, void* params) {
    if (!o) return;
    if (void* f = GameFn<void* (*)(void*, uint64_t)>(off::FindFunction)(o, N(function)))
        VtFn<void (*)(void*, void*, void*)>(o, off::VtProcessEvent)(o, f, params);
}

template <class... A>
inline Block Ask(void* o, const char* f, const A&... a) {
    Block k;
    int at = 0;
    ((at = (at + int(alignof(A)) - 1) & -int(alignof(A)), k.put(at, a), at += int(sizeof(A))), ...);
    if (o) Do(o, f, k.b);
    return k;
}

inline void Show(void* w, bool on, Look look = Shown) { Ask(w, "SetVisibility", uint8_t(on ? look : Collapsed)); }

struct State {
    std::map<std::string, void*> parts;
    void* lastPicker = nullptr;
    void* lastHome = nullptr;
    void* lastWorld = nullptr;
    ULONGLONG nextTick = 0;
    ULONGLONG worldSince = 0;
    int matchLooks = 0;
    bool retireAllowed = false;
};

inline State g_state;

inline void* Part(const char* n) {
    const auto i = g_state.parts.find(n);
    return i == g_state.parts.end() ? nullptr : i->second;
}

inline bool Gather() {
    static constexpr const char* kNeeded[] = {"ScrollBox", "SizeBox", "Default__GameplayStatics",
                                              "Default__WidgetBlueprintLibrary"};
    bool ready = true;
    for (auto* n : kNeeded)
        if (!Part(n)) ready = false;
    if (ready) return true;

    std::map<uint64_t, const char*> want;
    for (auto* n : kNeeded) want[N(n)] = n;
    const uint64_t cls = N("Class");
    Each([&](void* o, char*) {
        const auto i = want.find(NameOf(o));
        if (i == want.end()) return false;
        const uint64_t c = ClassOf(o);
        if (c == cls || !std::strncmp(i->second, "Default__", 9)) g_state.parts[i->second] = o;
        return false;
    });
    for (auto* n : kNeeded)
        if (!Part(n)) return false;
    return true;
}

inline void* New(const char* cls, void* tree) {
    return Ask(Part("Default__GameplayStatics"), "SpawnObject", Part(cls), tree).get<void*>(0x10);
}

inline void* Put(void* panel, void* w, Pad p = {}, H h = Fill, V v = VFill) {
    if (!panel || !w) return nullptr;
    void* slot = Ask(panel, "AddChild", w).get<void*>(8);
    if (!slot) return nullptr;
    Ask(slot, "SetPadding", p);
    Ask(slot, "SetHorizontalAlignment", uint8_t(h));
    Ask(slot, "SetVerticalAlignment", uint8_t(v));
    return slot;
}

inline void* Sized(void* w, void* tree, float width, float height) {
    void* s = New("SizeBox", tree);
    if (!s) return nullptr;
    if (width > 0) Ask(s, "SetWidthOverride", width);
    if (height > 0) Ask(s, "SetHeightOverride", height);
    Put(s, w);
    return s;
}

inline bool On(void* widget, uint64_t page) {
    void* const tree = Outer(widget);
    void* const owner = tree ? Outer(tree) : nullptr;
    return owner && (ClassOf(owner) == page || NameOf(owner) == page);
}

inline void* Find(const char* cls) {
    const uint64_t name = N(cls);
    return Each([&](void* o, char*) {
        if (At<int>(o, off::ObjectFlags) & 0x10) return false;
        if (Made(o, name)) return true;
        void* parent = At<void*>(At<void*>(o, off::ObjectClass), off::StructSuper);
        return parent && NameOf(parent) == name && Outer(o) && At<int>(o, off::PickerButtons + 8) > 0;
    });
}

inline void* FindHome() {
    const uint64_t name = N("WBP_HomeScreen_New_C");
    return Each([&](void* o, char*) { return !(At<int>(o, off::ObjectFlags) & 0x10) && ClassOf(o) == name; });
}

enum class ExtendResult : uint8_t { NotReady, AlreadyExtended, Extended };

inline ExtendResult Extend(void* picker, size_t offerCount) {
    if (!picker || !Gather()) return ExtendResult::NotReady;
    void* const panel = At<void*>(picker, off::PickerPanel);
    List& buttons = At<List>(picker, off::PickerButtons);
    const size_t want = std::min(offerCount, kMost);
    if (!panel || !buttons.data || buttons.num <= 0) return ExtendResult::NotReady;
    if (size_t(buttons.num) >= want) return ExtendResult::AlreadyExtended;

    void* const tree = Outer(panel);
    void* const player = Ask(picker, "GetOwningPlayer").get<void*>(0);
    if (!tree || !player) return ExtendResult::NotReady;

    void* const cls = At<void*>(buttons.data[0], off::ObjectClass);
    auto** all = static_cast<void**>(GameFn<void* (*)(size_t)>(off::Malloc)(want * sizeof(void*)));
    if (!all) return ExtendResult::NotReady;
    void* const list = New("ScrollBox", tree);
    void* const sized = list ? Sized(list, tree, 0, kPickerHeight) : nullptr;
    if (!list || !sized) {
        GameFn<void (*)(void*)>(off::Free)(all);
        return ExtendResult::NotReady;
    }

    int n = 0;
    for (; n < buttons.num; ++n) {
        all[n] = buttons.data[n];
        Ask(all[n], "RemoveFromParent");
    }
    for (; size_t(n) < want; ++n) {
        all[n] = Ask(Part("Default__WidgetBlueprintLibrary"), "Create", picker, cls, player).get<void*>(0x18);
        if (!all[n]) break;
    }
    for (int i = 0; i < n; ++i) Put(list, all[i], {0, 0, 12, 10});
    Put(panel, sized);

    const uint64_t about = N("CommonTextBlock_67");
    if (void* text = Each([&](void* o, char*) { return NameOf(o) == about && Inside(o, picker, 2); }))
        Show(text, false);
    Ask(At<void*>(picker, off::PickerReroll), "RemoveFromParent");

    void* const old = buttons.data;
    buttons = {all, n, int(want)};
    GameFn<void (*)(void*)>(off::Free)(old);
    return ExtendResult::Extended;
}

inline void HideProgress() {
    static const uint64_t loss = N("CommonTextBlock_73"), loadout = N("W_Character_Customization_LoadoutLayer_C");
    static const std::set<uint64_t> kinds{N("W_AccountLevel_New_C"),
                                          N("W_AccountLevelValue_C"),
                                          N("W_RetirementLevelValue_C"),
                                          N("W_CharacterLevel_C"),
                                          N("W_Character_InlineLevel_C"),
                                          N("W_InlineStat_C"),
                                          N("W_CurrencyWidget_C"),
                                          N("W_CurrencyWidget_Merits_C"),
                                          N("W_CurrencyWidget_HellTokens_C"),
                                          N("W_InventoryExperienceDisplay_C")};
    static const std::set<uint64_t> names{N("Button_ServiceRank"),
                                          N("Panel_NextSkillUnlock"),
                                          N("Panel_WeeklyAssignments"),
                                          N("W_ChallengeLogPanel"),
                                          N("VB_Rewards"),
                                          N("Text_LevelRequirement_Locked"),
                                          N("Text_LevelRequirement_Unlocked"),
                                          N("Text_LevelRequirement_Ready"),
                                          N("W_ProgressionWidget_Account"),
                                          N("W_ProgressionWidget_Operator"),
                                          N("W_CreditsRewardWidget"),
                                          N("Text_MatchXP"),
                                          N("Text_CurrentAccountLevel"),
                                          N("W_MatchXPRatingWidget"),
                                          N("Text_LevelRequirement_Assigned")};
    static const uint64_t pool = N("W_Skill_Catalog_C"), difficulty = N("W_DifficultyPreferenceOptionDetails_C"),
                          frame = N("SizeBox_0");
    static const uint64_t display = N("W_DifficultyDisplay_C"), level = N("W_AccountLevel_New_C");
    static const std::map<uint64_t, uint64_t> parts{{N("SB_Rewards"), difficulty},
                                                    {N("Recommendation"), difficulty},
                                                    {N("Box_Rewards"), display},
                                                    {N("Img_Rewards_Bg"), display},
                                                    {N("Box_ContainerText"), level},
                                                    {N("Box_LockedSkill"), level},
                                                    {N("SizeBox_2"), level},
                                                    {N("VB_XP"), N("W_InventoryMatchInfoWidget_C")},
                                                    {N("CommonTextBlock_57"), pool},
                                                    {N("Spacer_87"), pool},
                                                    {loss, loadout},
                                                    {N("Overlay_1"), N("W_CharacterRetirement_Popup_C")}};
    static const uint64_t rewards = N("OV_Rewards");
    std::vector<void*> found, frames, empty;
    Each([&](void* o, char*) {
        if (At<int>(o, off::ObjectFlags) & 0x10) return false;
        const uint64_t name = NameOf(o);
        const auto part = parts.find(name);
        if (kinds.count(ClassOf(o)) || names.count(name) || (part != parts.end() && On(o, part->second)))
            found.push_back(o);
        else if (name == frame && On(o, pool))
            frames.push_back(o);
        else if (name == rewards && On(o, display))
            empty.push_back(o);
        return false;
    });
    for (void* o : frames)
        if (Has(o, "SetWidthOverride")) Ask(o, "SetWidthOverride", 820.0f);

    struct Size {
        float value;
        int rule;
    };

    for (void* o : empty)
        if (void* slot = At<void*>(o, off::WidgetSlot); slot && Has(slot, "SetSize")) {
            Ask(slot, "SetSize", Size{1, 0});
            Ask(slot, "SetPadding", 0.0f, 0.0f, 0.0f, 0.0f);
        }
    for (void* o : found)
        if (Has(o, "SetVisibility") && Ask(o, "GetVisibility").get<uint8_t>(0) != Collapsed) Show(o, false);
}

inline void hkMayRetire(void* character, void* frame, bool* answer) {
    if (auto& code = At<uint8_t*>(frame, off::FrameCode)) ++code;
    *answer = !At<bool>(character, off::CharacterRetired);
}

inline void AllowRetiring() {
    if (g_state.retireAllowed) return;
    const uint64_t name = N("IsRetirementAvailable"), cls = N("KBackendCharacter");
    void* const f = Each([&](void* o, char*) { return NameOf(o) == name && Outer(o) && NameOf(Outer(o)) == cls; });
    if (!f) return;
    void*& code = At<void*>(f, off::FunctionCode);
    if (code == Base() + off::IsRetirementAvailable) code = reinterpret_cast<void*>(hkMayRetire);
    g_state.retireAllowed = true;
}

inline void TrimRetiring() {
    static const uint64_t window = N("W_CharacterRetirement_Popup_C"), frame = N("SizeBox_1");
    void* const box = Each([&](void* o, char*) {
        return NameOf(o) == frame && !(At<int>(o, off::ObjectFlags) & 0x30) && On(o, window);
    });
    if (!box) return;
    Ask(box, "ClearMinDesiredHeight");
    Ask(box, "ClearHeightOverride");
    if (void* slot = At<void*>(box, off::WidgetSlot))
        if (Has(slot, "SetVerticalAlignment")) Ask(slot, "SetVerticalAlignment", uint8_t(Middle));
}

inline void Reset() {
    g_state.lastPicker = nullptr;
    g_state.lastHome = nullptr;
    g_state.lastWorld = nullptr;
    g_state.worldSince = 0;
    g_state.matchLooks = 0;
}

inline void Tick(void* world, size_t offerCount, void (*log)(const char*)) {
    const ULONGLONG now = GetTickCount64();
    if (now < g_state.nextTick) return;
    g_state.nextTick = now + 1000;

    if (world != g_state.lastWorld) {
        g_state.lastWorld = world;
        g_state.worldSince = now;
        g_state.matchLooks = 0;
    }

    // In-match: run a few looks after match start (like core/character.h) to hide XP/weekly panels, then stop scanning.
    if (world) {
        if (g_state.matchLooks < 3 && now - g_state.worldSince > 4000ull * (g_state.matchLooks + 1)) {
            ++g_state.matchLooks;
            HideProgress();
        }
        return;
    }

    void* const home = FindHome();
    if (!home) return;
    if (home != g_state.lastHome) {
        g_state.lastHome = home;
        g_state.lastPicker = nullptr;
    }

    HideProgress();
    TrimRetiring();
    AllowRetiring();

    if (void* const picker = Find("KSkillSelectionWidget"); picker && picker != g_state.lastPicker) {
        const ExtendResult res = Extend(picker, offerCount);
        if (res == ExtendResult::Extended) {
            g_state.lastPicker = picker;
            if (log) log("hidden-skills: extended skill picker");
        } else if (res == ExtendResult::AlreadyExtended) {
            g_state.lastPicker = picker;
        }
    }
}

}  // namespace hidden_skills::picker
