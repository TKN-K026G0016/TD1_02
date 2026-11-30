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
    struct Screw { bool enabled = true; bool customPosition = false; float x = 0, y = 0; float resistance = 1; };
    struct Profile { bool enabled = true; std::array<Screw, 8> screws{}; };
    inline std::array<Profile, 4> Defaults() {
        std::array<Profile, 4> p{};
        for (int i = 3;i < 8;++i) p[1].screws[i].enabled = false;
        p[2].enabled = false;
        for (int i = 4;i < 8;++i) p[3].screws[i].enabled = false;
        return p;
    }
    inline auto edited = Defaults();
    inline auto runtime = Defaults();
    inline std::string path;
    inline const char* status = "未保存";
    inline bool Enabled(int form, int id) { return id >= 1 && id <= 8 && runtime[form].enabled && runtime[form].screws[id - 1].enabled; }
    inline float Resistance(int form, int id) { return id >= 1 && id <= 8 ? runtime[form].screws[id - 1].resistance : 1.f; }
    inline void Apply(int form) { runtime[form] = edited[form]; }
    inline bool Save() {
        std::ofstream f(path); if (!f) return false;
        f << "PEEL_V1\n";
        for (const auto& p : edited) { f << p.enabled << '\n'; for (const auto& s : p.screws) f << s.enabled << ' ' << s.customPosition << ' ' << s.x << ' ' << s.y << ' ' << s.resistance << '\n'; }
        f.close(); return bool(f);
    }
    inline bool Load() {
        std::ifstream f(path); std::string magic; if (!(f >> magic) || magic != "PEEL_V1") return false;
        auto p = Defaults(); for (auto& v : p) { if (!(f >> v.enabled)) return false; for (auto& s : v.screws) { if (!(f >> s.enabled >> s.customPosition >> s.x >> s.y >> s.resistance) || !std::isfinite(s.x) || !std::isfinite(s.y) || !std::isfinite(s.resistance)) return false; s.resistance = (std::clamp)(s.resistance, .1f, 10.f); } } edited = p; return true;
    }
#ifdef USE_IMGUI
    inline void Draw(int form) {
        if (!ImGui::CollapsingHeader("引き剥がし・ネジ設定")) return;
        if (form == 2) { ImGui::TextUnformatted("Form3は独立戦闘のため未接続です。"); return; }
        auto& p = edited[form]; ImGui::Checkbox("引き剥がし有効", &p.enabled);
        const int max = form == 3 ? 4 : 8;
        for (int i = 0;i < max;++i) { ImGui::PushID(i); ImGui::Checkbox("使用", &p.screws[i].enabled); ImGui::SameLine(); ImGui::Text("ネジ %d", i + 1); auto& s = p.screws[i]; ImGui::Checkbox("座標を上書き", &s.customPosition); if (s.customPosition) { ImGui::DragFloat("相対X", &s.x, 1.f, -2000.f, 2000.f); ImGui::DragFloat("相対Y", &s.y, 1.f, -2000.f, 2000.f); } ImGui::DragFloat("耐久・張力倍率", &s.resistance, .05f, .1f, 10.f); ImGui::PopID(); }
        if (ImGui::Button("ネジ設定を保存")) status = Save() ? "保存成功" : "保存失敗";
        ImGui::SameLine(); if (ImGui::Button("ネジ設定を読込")) status = Load() ? "読込成功" : "読込失敗";
        ImGui::TextWrapped("%s / ステージ再開始で反映。未使用のネジは破壊済み扱い。", status);
    }
#endif
}
