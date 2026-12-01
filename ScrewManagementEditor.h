#pragma once
// ネジのGUI専用。既存の保存形式と戦闘用変数をそのまま利用する。
#include "BossPartsEditor.h"
#include "BossCombatEditorSettings.h"
#include "BossBattleSettings.h"
#include "AssetEditor.h"
#ifdef USE_IMGUI
namespace ScrewManagementEditor {
    inline int Count(int form) { return PeelEditor::edited[form].count; }
    inline const char* Name(int form, int id) {
        static const char* f1[] = { "左プロペラ","中央プロペラ","右プロペラ","ジェット1","ジェット2","ジェット3","ジェット4","パイプ" };
        static const char* f2[] = { "ネジ1","ネジ2","ネジ3" };
        static const char* f4[] = { "ナパーム","連射弾","反射カッター","GP引き抜き・巻き直し" };
        if (id<1 || id>Count(form))return "未使用";
        if (id > PeelEditor::BaseCount(form)) { static std::string labels[PeelEditor::kMaxScrews];labels[id - 1] = "追加ネジ " + std::to_string(id);return labels[id - 1].c_str(); }
        return form == 0 ? f1[id - 1] : form == 1 ? f2[id - 1] : f4[id - 1];
    }
    inline BattlePoint* SharedPoint(BossBattleSettings* cfg, int id) {
        if (!cfg)return nullptr;
        if (id >= 0 && id <= 3)return &cfg->partGrips[id];
        if (id >= 4 && id <= 9)return &cfg->accessoryGrips[id - 4];
        return nullptr;
    }
    inline int Link(int form, int id) { return id > PeelEditor::BaseCount(form) ? 100 + PeelEditor::TargetId(form, id) : id <= 3 ? id : id + 6; }
    inline Vector2 Position(int form, int id, BossBattleSettings* cfg, const Vector2* offsets) {
        const auto& s = PeelEditor::edited[form].screws[id - 1];
        if (s.customPosition)return { s.x,s.y };
        if (id <= PeelEditor::BaseCount(form))if (auto* pt = SharedPoint(cfg, id))return { pt->x,pt->y };
        return offsets && id <= PeelEditor::BaseCount(form) ? offsets[id - 1] : Vector2{ s.x,s.y };
    }
    // 共通座標を編集する時のみ即時反映。それ以外はリスタートで適用。
    inline bool SetPosition(int form, int id, Vector2 pos, BossBattleSettings* cfg) {
        auto& s = PeelEditor::edited[form].screws[id - 1];
        if (id <= PeelEditor::BaseCount(form) && !s.customPosition)if (auto* pt = SharedPoint(cfg, id)) {
            pt->x = std::clamp(pos.x, -320.f, 320.f);pt->y = std::clamp(pos.y, -320.f, 320.f);return true;
        }
        s.customPosition = true;s.x = std::clamp(pos.x, -2000.f, 2000.f);s.y = std::clamp(pos.y, -2000.f, 2000.f);return false;
    }
    inline bool DrawBasic(int form, BossBattleSettings* cfg, const Vector2* offsets) {
        int n = Count(form); auto& profile = PeelEditor::edited[form];
        ImGui::Checkbox("引き剥がし有効", &profile.enabled);
        static int selections[4] = { 1,1,1,1 };int& id = selections[form];if (id<1 || id>n)id = 1;
        if (ImGui::Button("ネジ追加") && PeelEditor::Add(form)) { n = Count(form);id = n; }
        ImGui::SameLine();if (ImGui::Button("最後の追加ネジを削除") && PeelEditor::RemoveLast(form)) { n = Count(form);if (id > n)id = n; }
        int active = 0;for (int i = 0;i < n;++i)if (profile.enabled && profile.screws[i].enabled)++active;
        ImGui::Text("有効 %d / 登録 %d / 最大 %d", active, n, PeelEditor::kMaxScrews);
        ImGui::TextDisabled("任意のネジは使用チェックで除外。末尾の追加ネジは登録から削除できます。連動IDは維持されます。");
        const char* names[PeelEditor::kMaxScrews]{};for (int i = 0;i < n;++i)names[i] = Name(form, i + 1);
        int choice = id - 1;if (ImGui::Combo("編集するネジ", &choice, names, n))id = choice + 1;
        auto& screw = profile.screws[id - 1];
        ImGui::Checkbox("このネジを使用", &screw.enabled);
        ImGui::DragFloat("耐久・張力倍率", &screw.resistance, .05f, .1f, 10.f, "%.2f");
        const Vector2 before = Position(form, id, cfg, offsets);
        if (id <= PeelEditor::BaseCount(form) && ImGui::Checkbox(form == 3 ? "初期位置を上書き" : "このステージ専用の座標を使う", &screw.customPosition) && screw.customPosition) {
            screw.x = before.x;screw.y = before.y;
        }
        if (form != 3 && !screw.customPosition) ImGui::TextDisabled("共通座標：ステージ1・2に反映（専用座標が有効なネジを除く）");
        else ImGui::TextDisabled("専用座標・有効状態・耐久倍率は戦闘リスタートで反映");
        auto pos = Position(form, id, cfg, offsets);
        const float limit = (id <= PeelEditor::BaseCount(form) && !screw.customPosition && cfg) ? 320.f : 2000.f;
        bool changed = false;
        if (ImGui::DragFloat2("ボス中心からの相対 X/Y", &pos.x, 1.f, -limit, limit, "%.1f"))
            changed = SetPosition(form, id, pos, cfg);
        if (ImGui::Button("座標を初期値に戻す")) {
            const bool wasCustom = screw.customPosition;screw.customPosition = false;
            if (id > PeelEditor::BaseCount(form)) { screw.customPosition = true;screw.x = float(((id - 1) % 5) - 2) * 65.f;screw.y = float(1 + ((id - 1) / 5) % 4) * 55.f; }
            if (cfg && !wasCustom && id <= PeelEditor::BaseCount(form)) { BossBattleSettings defaults;auto* dst = SharedPoint(cfg, id);auto* src = SharedPoint(&defaults, id);if (dst && src) { *dst = *src;changed = true; } }
        }
        // 一覧の全座標は実際に選ばれる上書き／共通座標を表示する。
        const float side = 290.f; float extent = form == 3 ? 650.f : 340.f;
        for (int i = 1;i <= n;++i) { auto p = Position(form, i, cfg, offsets);extent = (std::max)(extent, (std::max)(std::fabs(p.x), std::fabs(p.y)) + 30.f); }
        const float scale = side / (extent * 2.f);
        const ImVec2 origin = ImGui::GetCursorScreenPos();const float cx = origin.x + side * .5f, cy = origin.y + side * .5f;
        ImGui::InvisibleButton("##ScrewMap", ImVec2(side, side));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(origin, ImVec2(origin.x + side, origin.y + side), IM_COL32(22, 31, 45, 255));
        dl->AddLine(ImVec2(cx, origin.y), ImVec2(cx, origin.y + side), IM_COL32(91, 108, 130, 255));
        dl->AddLine(ImVec2(origin.x, cy), ImVec2(origin.x + side, cy), IM_COL32(91, 108, 130, 255));
        for (int i = 1;i <= n;++i) {
            auto p = Position(form, i, cfg, offsets);
            if (std::fabs(p.x) > extent || std::fabs(p.y) > extent)continue;
            ImVec2 v(cx + p.x * scale, cy - p.y * scale);
            dl->AddCircleFilled(v, i == id ? 7.f : 4.5f, i == id ? IM_COL32(255, 210, 80, 255) : profile.screws[i - 1].enabled ? IM_COL32(99, 188, 241, 255) : IM_COL32(110, 110, 110, 255));
            dl->AddText(ImVec2(v.x + 7, v.y - 8), IM_COL32(240, 240, 240, 255), std::to_string(i).c_str());
        }
        const auto mouse = ImGui::GetIO().MousePos;
        static bool dragging = false;
        if (ImGui::IsItemHovered() && ImGui::GetIO().MouseClicked[0]) {
            dragging = false;float best = 13.f * 13.f;
            for (int i = 1;i <= n;++i) {
                auto p = Position(form, i, cfg, offsets);
                float dx = mouse.x - cx - p.x * scale, dy = mouse.y - cy + p.y * scale, d = dx * dx + dy * dy;
                if (d < best) { id = i;best = d;dragging = true; }
            }
        }
        if (ImGui::IsItemActive() && dragging && ImGui::GetIO().MouseDown[0] &&
            (ImGui::GetIO().MouseDelta.x != 0 || ImGui::GetIO().MouseDelta.y != 0)) {
            changed = SetPosition(form, id, { (mouse.x - cx) / scale,(cy - mouse.y) / scale }, cfg) || changed;
        }
        ImGui::TextDisabled("黄色：選択 / 青：使用 / 灰：無効。点をドラッグして移動。");
        if (cfg && ImGui::CollapsingHeader("破壊しない本体・目の接続点")) {
            changed = ImGui::DragFloat2("本体GP X/Y", &cfg->partGrips[0].x, 1.f, -320.f, 320.f) || changed;
            changed = ImGui::DragFloat2("目GP X/Y", &cfg->accessoryGrips[5].x, 1.f, -320.f, 320.f) || changed;
        }
        return changed;
    }
    inline void DrawMechanics() {
        auto& v = BossCombatEditor::values;
        ImGui::TextDisabled("以下の数値はステージ1・2・4共通。変更は戦闘中にも反映。");
        if (ImGui::Button("サクサク設定を適用"))BossCombatEditor::ApplyQuickArmorPreset();
        if (ImGui::CollapsingHeader("照準・GP吸着", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::SliderFloat("ボスGPの照準距離倍率", &v.bossGripRangeMultiplier, 1.f, 2.f, "%.2f");
            ImGui::SliderFloat("照準角の許容値", &v.bossGripAimCos, -.5f, .9f, "%.2f");
            ImGui::SliderFloat("ボスGPの優先度", &v.bossGripPriorityBonus, 0.f, 250.f);
        }
        if (ImGui::CollapsingHeader("緩み設定", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::SliderFloat("近距離ヒットの緩み度", &v.hitMinLoosen, 0.f, 1.f);
            ImGui::SliderFloat("遠距離ヒットの緩み度", &v.hitMaxLoosen, v.hitMinLoosen, 1.f);
            ImGui::SliderFloat("最短判定距離(px)", &v.hitMinDistance, 0.f, 1200.f);
            ImGui::SliderFloat("最大判定距離(px)", &v.hitMaxDistance, v.hitMinDistance + 1.f, 3000.f);
            ImGui::SliderInt("再ヒット待機(F)", &v.hitCooldownFrames, 0, 600);
            if (ImGui::Button("緩ませ設定を初期値に戻す")) {
                BossCombatEditor::Settings d;v.hitMinLoosen = d.hitMinLoosen;v.hitMaxLoosen = d.hitMaxLoosen;
                v.hitMinDistance = d.hitMinDistance;v.hitMaxDistance = d.hitMaxDistance;v.hitCooldownFrames = d.hitCooldownFrames;
            }
        }
        if (ImGui::CollapsingHeader("引き剥がし条件", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Checkbox("緩ませだけでネジを外す", &v.loosenAutoPeelEnabled);
            if (v.loosenAutoPeelEnabled)ImGui::SliderFloat("自動で外れる緩み割合", &v.loosenAutoPeelThreshold, .1f, 1.f, "%.2f");
            ImGui::Checkbox("背景GP＋ボスGPの2本引き剥がし", &v.twoGripPeelEnabled);
            ImGui::SliderFloat("緩ませ前の必要張力", &v.requiredTensionFull, 30.f, 1500.f);
            ImGui::SliderFloat("緩ませ100%%時の必要張力", &v.requiredTensionLoose, 10.f, v.requiredTensionFull);
            ImGui::SliderInt("引き剥がし失敗時のダメージ", &v.failedYankDamage, 0, 50);
        }
        if (ImGui::CollapsingHeader("巻き直し", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Checkbox("巻き直しを有効", &v.repairEnabled);
            ImGui::SliderFloat("開始緩み割合", &v.repairThreshold, .05f, 1.f, "%.2f");
            ImGui::SliderInt("間隔(F)", &v.repairCooldown, 0, 1800);
            ImGui::SliderInt("動作時間(F)", &v.repairDuration, 30, 600);
            ImGui::SliderFloat("1Fあたりの締め量", &v.repairPerFrame, .0001f, .05f, "%.4f");
        }
        BossCombatEditor::Clamp();
    }
    inline void DrawLinks(int form) {
        auto& parts = BossPartsEditor::profiles[form].parts;
        if (parts.empty()) { ImGui::TextUnformatted("ボスパーツタブでパーツを登録してください。");return; }
        ImGui::TextWrapped("常時表示にするとネジ破壊で消えません。本体・目は常時表示を推奨。");
        const int n = Count(form);
        const char* names[PeelEditor::kMaxScrews + 1] = { "常時表示" };for (int i = 1;i <= n;++i)names[i] = Name(form, i);
        for (int i = 0;i<int(parts.size());++i) {
            auto& p = parts[i];ImGui::PushID(i);ImGui::TextUnformatted(p.name.c_str());
            int selected = p.link < 0 ? 0 : -1;
            for (int id = 1;id <= n;++id)if (p.link == Link(form, id))selected = id;
            if (selected < 0)ImGui::TextDisabled("旧連動ID %d（変更するまで保持）", p.link);
            if (ImGui::Combo("破壊状態と連動", &selected, names, n + 1))
                p.link = selected == 0 ? -1 : Link(form, selected);
            ImGui::PopID();
        }
    }
    inline bool Draw(int form, BossBattleSettings* cfg, const Vector2* offsets, float loose, int repair) {
        if (Count(form) == 0) { ImGui::TextUnformatted("ステージ3は独立した雲の引き剥がし方式です。");return false; }
        ImGui::Text("ステージ%d：最大緩み %.0f%% / 巻き直し対象 %d", form + 1, loose * 100.f, repair);
        bool changed = false;
        if (ImGui::BeginTabBar("ScrewManagementTabs")) {
            if (ImGui::BeginTabItem("基本・位置")) { changed = DrawBasic(form, cfg, offsets);ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("緩み・張力・修復")) { DrawMechanics();ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("パーツ連動")) { DrawLinks(form);ImGui::EndTabItem(); }
            ImGui::EndTabBar();
        }
        ImGui::Separator();
        if (cfg) { ImGui::TextWrapped("上部の「まとめて保存」で保存。個別設定は戦闘リスタートで反映します。");return changed; }
        static std::string status;
        if (ImGui::Button("共通戦闘・ネジ・パーツ設定を保存")) {
            const bool a = PeelEditor::Save(), b = BossCombatEditor::Save((AssetEditor::resourceRoot + "/boss_combat_editor_settings.txt").c_str()), c = BossPartsEditor::Save();
            status = a && b && c ? "保存成功" : "一部保存失敗";
        }
        ImGui::SameLine();
        if (ImGui::Button("共通戦闘・ネジ・パーツ設定を読込")) {
            const bool a = PeelEditor::Load(), b = BossCombatEditor::Load((AssetEditor::resourceRoot + "/boss_combat_editor_settings.txt").c_str()), c = BossPartsEditor::Load();
            status = a && b && c ? "読込成功" : "一部読込失敗（該当データを維持）";
        }
        ImGui::TextWrapped("%s / 個別ネジ設定の反映には戦闘リスタートが必要です。", status.c_str());
        return changed;
    }
}
#endif
