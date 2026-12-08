#pragma once
// ステージ別・描画対象別のカメラ設定。更新/衝突判定には使用しない。
#include <array>
#include <fstream>
#include <string>
#include <cmath>
#include <algorithm>
#ifdef USE_IMGUI
#include <imgui.h>
#endif
namespace RenderCamera {
    enum Group { Background, Floor, Map, SceneObject, Boss, BossPart, Grip, Attack, Player, Tentacle, Aim, Effect, Hud, Text, Count, None = -1 };
    enum Mode { Legacy, Linked, Fixed };
    struct Setting {
        int mode = Legacy;
        bool x = true, y = true, zoom = true, shake = true, visible = true;
        float offsetX = 0, offsetY = 0, scale = 1;
    };
    inline std::array<std::array<Setting, Count>, 4> stages{};
    inline int stage = 0;
    inline Group group = None;
    inline const Setting* partOverride = nullptr;
    inline std::string path = "./resources/render_camera.txt";
    inline const char* status = "未保存";
    inline const char* names[Count] = {
        "背景", "床・地形", "マップチップ", "配置オブジェクト", "ボス本体・目", "ボスパーツ",
        "GP・ネジ", "敵の攻撃・予兆", "プレイヤー", "触手・ゲート", "照準・接続マーク", "エフェクト", "HP・HUD", "案内・デバッグ文字"
    };
    inline void SelectStage(int n) { stage = (std::max)(0, (std::min)(3, n - 1)); }
    inline const Setting* Current() { return partOverride ? partOverride : (group == None ? nullptr : &stages[stage][group]); }
    inline bool Visible() { const auto* s = Current();return !s || s->visible; }
    inline bool IsOverride() { const auto* s = Current(); return s && s->mode != Legacy; }
    // スコープ終了時に必ず直前のモードに戻す。別の描画や更新に漏れない。
    struct Scope {
        Group previous;
        explicit Scope(Group g) :previous(group) { group = g; }
        void Set(Group g) { group = g; }
        ~Scope() { group = previous; }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;
    };
    struct PartScope {
        const Setting* previous;
        Setting setting{};
        explicit PartScope(int mode) :previous(partOverride) {
            if (mode == Linked || mode == Fixed) { setting.visible = Visible();setting.mode = mode;partOverride = &setting; }
        }
        ~PartScope() { partOverride = previous; }
        PartScope(const PartScope&) = delete;
    };
    inline bool Save() {
        std::ofstream f(path);
        if (!f) { status = "保存失敗";return false; }
        f << "RENDER_CAMERA_V2\n";
        for (const auto& form : stages) for (const auto& s : form)
            f << s.mode << ' ' << s.x << ' ' << s.y << ' ' << s.zoom << ' ' << s.shake << ' ' << s.offsetX << ' ' << s.offsetY << ' ' << s.scale << ' ' << s.visible << '\n';
        f.close();const bool ok = bool(f);status = ok ? "保存成功" : "保存失敗";return ok;
    }
    inline bool Load() {
        std::ifstream f(path);std::string tag;decltype(stages) tmp{};
        if (!(f >> tag) || (tag != "RENDER_CAMERA_V1" && tag != "RENDER_CAMERA_V2")) { status = "設定なし／読み込み失敗（現在値を維持）";return false; }
        for (auto& form : tmp) for (auto& s : form) {
            if (!(f >> s.mode >> s.x >> s.y >> s.zoom >> s.shake >> s.offsetX >> s.offsetY >> s.scale)
                || s.mode<Legacy || s.mode>Fixed || !std::isfinite(s.scale) || s.scale < 0.1f || s.scale>5
                || !std::isfinite(s.offsetX) || !std::isfinite(s.offsetY) || std::fabs(s.offsetX) > 5000 || std::fabs(s.offsetY) > 5000) {
                status = "設定不正（現在値を維持）";return false;
            }
            if (tag == "RENDER_CAMERA_V2" && !(f >> s.visible)) { status = "設定不正（現在値を維持）";return false; }
        }
        stages = tmp;status = "読み込み成功";return true;
    }
#ifdef USE_IMGUI
    inline void DrawPanel() {
        static int editStage = 0, lastStage = -1;
        if (lastStage != stage) { editStage = stage;lastStage = stage; }
        const char* forms[] = { "ステージ1","ステージ2","ステージ3","ステージ4" };
        const char* modes[] = { "従来通り","カメラを通す","カメラを通さない" };
        ImGui::Combo("編集ステージ", &editStage, forms, 4);
        auto& form = stages[editStage];
        ImGui::TextWrapped("描画専用。物理・当たり判定は変わりません。GP・触手・プレイヤーなどのカメラ方式が異なると見た目がずれる場合があります。");
        if (ImGui::Button("全て従来通り")) for (auto& s : form)s = Setting{};
        ImGui::SameLine();if (ImGui::Button("全てカメラON"))for (auto& s : form)s.mode = Linked;
        ImGui::SameLine();if (ImGui::Button("全てカメラOFF"))for (auto& s : form)s.mode = Fixed;
        ImGui::Separator();
        if (ImGui::BeginTable("##CameraGroups", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
            ImGui::TableSetupColumn("描画対象");ImGui::TableSetupColumn("カメラ方式");ImGui::TableSetupColumn("表示");ImGui::TableHeadersRow();
            for (int i = 0;i < Count;++i) {
                ImGui::PushID(i);ImGui::TableNextRow();ImGui::TableNextColumn();ImGui::TextUnformatted(names[i]);
                ImGui::TableNextColumn();ImGui::SetNextItemWidth(-1);ImGui::Combo("##mode", &form[i].mode, modes, 3);
                ImGui::TableNextColumn();ImGui::Checkbox("##visible", &form[i].visible);
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        static int detail = 0;
        if (ImGui::CollapsingHeader("詳細：追従・倍率・オフセット")) {
            ImGui::Combo("対象", &detail, names, Count);
            auto& s = form[detail];
            if (s.mode == Linked) {
                ImGui::Checkbox("X追従", &s.x);ImGui::SameLine();ImGui::Checkbox("Y追従", &s.y);
                ImGui::Checkbox("ズーム", &s.zoom);ImGui::SameLine();ImGui::Checkbox("シェイク", &s.shake);
            }
            if (s.mode != Legacy) {
                ImGui::DragFloat("画面Xオフセット", &s.offsetX, 1, -5000, 5000);
                ImGui::DragFloat("画面Yオフセット", &s.offsetY, 1, -5000, 5000);
                ImGui::SliderFloat("追加描画倍率", &s.scale, 0.1f, 5.0f);
            }
            else ImGui::TextUnformatted("カメラ方式を変更すると詳細を調整できます。");
            if (ImGui::Button("この対象を初期値に戻す"))s = Setting{};
        }
        if (ImGui::Button("カメラ影響設定を保存"))Save();
        ImGui::SameLine();if (ImGui::Button("カメラ影響設定を読み込む"))Load();
        ImGui::TextUnformatted(status);
        ImGui::TextWrapped("個別のボスパーツはパーツタブで上書きできます。配置オブジェクト・HUDは「従来通り」の時に各編集画面の個別設定を優先します。");
    }
#endif
}
