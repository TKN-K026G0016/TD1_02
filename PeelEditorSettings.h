#pragma once
// 固定IDを維持し、既存の触手・ネジ配列を安全に再利用する。
#include <array>
#include <fstream>
#include <string>
#include <cmath>
#include <algorithm>
#ifdef USE_IMGUI
#include <imgui.h>
#endif
namespace PeelEditor {
    // 共通の最大個数と初期個数。追加ネジは固定IDを維持する。
    inline constexpr int kMaxScrews = 24;
    inline constexpr int kBuiltInScrewCount[4] = { 8,3,0,4 };
    // コードから初期登録数を変更する場所（0～最大数。既存部位のIDは維持）。
    inline constexpr int kDefaultScrewCount[4] = { 8,3,0,4 };
    inline constexpr int kCustomFirst = 10; // 9は既存の目GP
    inline constexpr int kTargetCount = kCustomFirst + kMaxScrews - 3;
    static_assert(kMaxScrews >= 8, "Existing stage1 slots must fit");
    inline constexpr int kGripCapacity = 12 + kTargetCount + 2; // 背景GP 8 + 配置GP 4 + ボス対象 + 余裕
    inline int BaseCount(int form) { return kBuiltInScrewCount[form]; }
    inline int TargetId(int form, int id) { return id <= BaseCount(form) ? id : kCustomFirst + id - BaseCount(form) - 1; }
    inline int LogicalId(int form, int target) { return target >= kCustomFirst ? BaseCount(form) + target - kCustomFirst + 1 : target; }
    inline bool CustomTarget(int target) { return target >= kCustomFirst && target < kTargetCount; }
    struct Screw { bool enabled = true; bool customPosition = false; float x = 0, y = 0; float resistance = 1; };
    struct Profile { bool enabled = true; int count = 0; std::array<Screw, kMaxScrews> screws{}; };
    inline std::array<Profile, 4> Defaults() {
        std::array<Profile, 4> p{};
        for (int f = 0;f < 4;++f) {
            p[f].count = f == 2 ? 0 : std::clamp(kDefaultScrewCount[f], BaseCount(f), kMaxScrews);p[f].enabled = f != 2;
            for (int i = 0;i < kMaxScrews;++i) { auto& s = p[f].screws[i];s.enabled = i < std::clamp(kDefaultScrewCount[f], 0, kMaxScrews);if (i >= BaseCount(f)) { s.customPosition = true;s.x = float((i % 5) - 2) * 65.f;s.y = float(1 + (i / 5) % 4) * 55.f; } }
        }
        return p;
    }
    inline auto edited = Defaults();
    inline auto runtime = Defaults();
    inline std::string path;
    inline const char* status = "未保存";
    inline bool Enabled(int form, int id) { return id >= 1 && id <= runtime[form].count && runtime[form].enabled && runtime[form].screws[id - 1].enabled; }
    inline float Resistance(int form, int target) { int id = LogicalId(form, target);return id >= 1 && id <= runtime[form].count ? runtime[form].screws[id - 1].resistance : 1.f; }
    inline void Apply(int form) { runtime[form] = edited[form]; }
    inline bool Add(int form) {
        auto& p = edited[form];if (form == 2 || p.count >= kMaxScrews)return false;
        int i = p.count++;p.screws[i] = Screw{};
        if (i >= BaseCount(form)) { p.screws[i].customPosition = true;p.screws[i].x = float((i % 5) - 2) * 65.f;p.screws[i].y = float(1 + (i / 5) % 4) * 55.f; }
        return true;
    }
    inline bool RemoveLast(int form) { auto& p = edited[form];if (p.count <= BaseCount(form))return false;--p.count;p.screws[p.count].enabled = false;return true; }
    inline bool Save() {
        std::ofstream f(path);if (!f)return false;f << "PEEL_V3\n";
        for (const auto& p : edited) { f << p.enabled << ' ' << p.count << '\n';for (int i = 0;i < p.count;++i) { const auto& s = p.screws[i];f << s.enabled << ' ' << s.customPosition << ' ' << s.x << ' ' << s.y << ' ' << s.resistance << '\n'; } }
        f.close();return bool(f);
    }
    inline bool Load() {
        std::ifstream f(path);std::string magic;if (!(f >> magic) || (magic != "PEEL_V1" && magic != "PEEL_V2" && magic != "PEEL_V3"))return false;
        auto p = Defaults();for (int form = 0;form < 4;++form) {
            auto& v = p[form];if (!(f >> v.enabled))return false;
            int n = magic == "PEEL_V1" ? 8 : kMaxScrews;
            if (magic == "PEEL_V1") v.count = BaseCount(form);
            if (magic != "PEEL_V1" && (!(f >> v.count) || v.count<BaseCount(form) || v.count>kMaxScrews || (form == 2 && v.count != 0)))return false;
            if (magic == "PEEL_V3")n = v.count;
            for (int i = 0;i < n;++i) { auto& s = v.screws[i];if (!(f >> s.enabled >> s.customPosition >> s.x >> s.y >> s.resistance) || !std::isfinite(s.x) || !std::isfinite(s.y) || !std::isfinite(s.resistance))return false;s.resistance = std::clamp(s.resistance, .1f, 10.f); }
        }edited = p;return true;
    }
}
