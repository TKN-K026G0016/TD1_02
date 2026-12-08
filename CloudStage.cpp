// ステージ3の入口。状態を固定領域に構築して再利用する。
// std::functionの大きなキャプチャと動的確保を廃止。
#include "CloudStage.h"
#include "BossCloud.h"
#include <optional>
#include <fstream>
#include <iomanip>
#include "AssetEditor.h"

namespace {
    std::optional<CloudRuntime::CloudBoss> cloudBoss;
}
void InitCloudStage() { cloudBoss.emplace(); }
void UpdateCloudStage() { if (cloudBoss) cloudBoss->Update(); }
void DrawCloudStage() { if (cloudBoss) cloudBoss->Draw(); }
bool IsCloudStageEnded() { return cloudBoss && cloudBoss->IsEnded(); }
int CloudBossHp() { return cloudBoss ? cloudBoss->GetHp() : 0; }
float CloudBossHpRate() { return cloudBoss ? cloudBoss->GetHpRate() : 0.0f; }
int CloudBossMaxHp() { return CloudStageSettings::kBossHpMax; }
PortalPlayer& GetCloudPlayer() { return cloudBoss->GetPlayer(); }

bool SaveCloudTuning() {
    using namespace CloudStageSettings;
    const std::string path = AssetEditor::resourceRoot + "/cloud_battle_tuning.txt";
    const std::string temporary = path + ".tmp";
    std::ofstream file(temporary, std::ios::trunc);
    if (!file) return false;
    file << "CLOUD_TUNING_V1\n" << std::setprecision(9) << kClimbSpeed << ' ' << kWaterMax << ' '
        << kPeelNeedLen << ' ' << kCloudReelChip << ' ' << kRestFrames << '\n';
    for (bool enabled : attackEnabled) file << static_cast<int>(enabled) << ' ';
    file << '\n';
    file.close();
    if (!file || !MoveFileExA(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::remove(temporary.c_str());
        return false;
    }
    return true;
}

bool LoadCloudTuning() {
    using namespace CloudStageSettings;
    const std::string path = AssetEditor::resourceRoot + "/cloud_battle_tuning.txt";
    std::ifstream file(path);
    if (!file) return GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES;
    std::string version;
    float climb = 0.0f, water = 0.0f, distance = 0.0f, reel = 0.0f;
    int rest = 0;
    auto enabled = attackEnabled;
    if (!(file >> version >> climb >> water >> distance >> reel >> rest) || version != "CLOUD_TUNING_V1") return false;
    for (auto& active : enabled) {
        int raw = 0;
        if (!(file >> raw) || (raw != 0 && raw != 1)) return false;
        active = raw != 0;
    }
    if (!(climb >= 0.5f && climb <= 12.0f && water >= 40.0f && water <= 260.0f &&
        distance >= 100.0f && distance <= 800.0f && reel >= 0.05f && reel <= 1.0f && rest >= 30 && rest <= 360)) {
        return false;
    }
    kClimbSpeed = climb;
    kWaterMax = water;
    kPeelNeedLen = distance;
    kCloudReelChip = reel;
    kRestFrames = rest;
    attackEnabled = enabled;
    return true;
}

#ifdef USE_IMGUI
void DrawCloudMovementPanel() {
    using namespace CloudStageSettings;
    ImGui::SliderFloat("登場時の上昇速度 (px/F)", &kClimbSpeed, 0.5f, 12.0f, "%.1f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderInt("攻撃後の休憩 (F)", &kRestFrames, 30, 360, "%d", ImGuiSliderFlags_AlwaysClamp);
}

void DrawCloudAttackPanel() {
    using namespace CloudStageSettings;
    ImGui::SliderFloat("最大水位 (px)", &kWaterMax, 40.0f, 260.0f, "%.0f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("引き剥がし距離 (px)", &kPeelNeedLen, 100.0f, 800.0f, "%.0f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("巻き取りダメージ", &kCloudReelChip, 0.05f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    const char* names[] = { "雷", "突撃", "雨・感電", "カエル", "太陽" };
    const int active = cloudBoss ? cloudBoss->CurrentAttack() : 0;
    ImGui::Text("現在の攻撃  %s", active > 0 ? names[active - 1] : "待機");
    static const char* status = "";
    for (int i = 0; i < 5; ++i) {
        ImGui::PushID(i);
        ImGui::Checkbox(names[i], &attackEnabled[i]);
        ImGui::SameLine();
        if (ImGui::Button("単独テスト")) {
            status = cloudBoss && cloudBoss->QueueAttackTest(i + 1)
                ? "予約しました。現在の攻撃後に開始します。" : "戦闘中に実行してください。";
        }
        ImGui::PopID();
    }
    if (*status) ImGui::TextWrapped("%s", status);
}
#endif
