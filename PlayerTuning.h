#pragma once
// プレイヤーの調整値。
#include <cstdio>
#include <algorithm>
#include <cstring>
#include <cstddef>
#include <cmath>
#include <iterator>
#ifdef USE_IMGUI
#include <imgui.h>
#endif
namespace PlayerTuning {
    inline constexpr float kMinGripMoveSpeed = 0.25f;
    struct Settings {
        float moveSpeed = 8.0f;
        float gravity = 0.8f;
        float maxFallSpeed = 24.0f;
        float jumpPower = 20.0f;
        float jumpCut = 5.0f;
        float lockRange = 400.0f;
        float gripReachSpeed = 45.0f;
        float gripPullSpeed = 10.0f;
        float gripLaunchSpeed = 26.0f;
        int gripLoosenFrames = 135; // 全ステージ共通のGP耐久（巻き取りフレーム数）
        float damageRadius = 24.0f;
    };
    inline Settings values{};
    inline float LoosenPerFrame() { return 1.0f / static_cast<float>(values.gripLoosenFrames); }
    inline void Clamp() {
        values.moveSpeed = (std::clamp)(values.moveSpeed, 0.0f, 30.0f);
        values.gravity = (std::clamp)(values.gravity, 0.0f, 3.0f);
        values.maxFallSpeed = (std::clamp)(values.maxFallSpeed, 1.0f, 60.0f);
        values.jumpPower = (std::clamp)(values.jumpPower, 0.0f, 45.0f);
        values.jumpCut = (std::clamp)(values.jumpCut, 0.0f, 30.0f);
        values.lockRange = (std::clamp)(values.lockRange, 50.0f, 1000.0f);
        values.gripReachSpeed = (std::clamp)(values.gripReachSpeed, 1.0f, 120.0f);
        values.gripPullSpeed = (std::clamp)(values.gripPullSpeed, kMinGripMoveSpeed, 80.0f);
        values.gripLaunchSpeed = (std::clamp)(values.gripLaunchSpeed, kMinGripMoveSpeed, 80.0f);
        values.gripLoosenFrames = (std::clamp)(values.gripLoosenFrames, 15, 600);
        values.damageRadius = (std::clamp)(values.damageRadius, 1.0f, 96.0f);
    }
    inline bool Save(const char* file) {
        Clamp();
        FILE* fp = nullptr;
        if (fopen_s(&fp, file, "w") != 0 || fp == nullptr) return false;
        const int n = fprintf(fp, "PLAYER_TUNING_V4\n%.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %d %.6f\n",
            values.moveSpeed, values.gravity, values.maxFallSpeed, values.jumpPower,
            values.jumpCut, values.lockRange, values.gripReachSpeed, values.gripPullSpeed, values.gripLaunchSpeed,
            values.gripLoosenFrames, values.damageRadius);
        const int closed = fclose(fp);
        return n > 0 && closed == 0;
    }
    inline bool Load(const char* file) {
        FILE* fp = nullptr;
        if (fopen_s(&fp, file, "r") != 0 || fp == nullptr) return false;
        char magic[32]{};
        Settings temp{};
        const bool header = fscanf_s(fp, "%31s", magic, (unsigned)sizeof(magic)) == 1;
        const bool version4 = header && strcmp(magic, "PLAYER_TUNING_V4") == 0;
        const bool version3 = header && strcmp(magic, "PLAYER_TUNING_V3") == 0;
        const bool version2 = header && strcmp(magic, "PLAYER_TUNING_V2") == 0;
        int oldMode = 1; // V3の操作方式は読み捨てる
        const bool ok = header && (version4 || version3 || version2 || strcmp(magic, "PLAYER_TUNING_V1") == 0) &&
            fscanf_s(fp, "%f %f %f %f %f %f %f %f %f", &temp.moveSpeed,
                &temp.gravity, &temp.maxFallSpeed, &temp.jumpPower, &temp.jumpCut,
                &temp.lockRange, &temp.gripReachSpeed, &temp.gripPullSpeed,
                &temp.gripLaunchSpeed) == 9 &&
            (!(version2 || version3 || version4) || fscanf_s(fp, "%d", &temp.gripLoosenFrames) == 1) &&
            (!(version3 || version4) || fscanf_s(fp, "%f", &temp.damageRadius) == 1) &&
            (!version3 || (fscanf_s(fp, "%d", &oldMode) == 1 && (oldMode == 0 || oldMode == 1)));
        fclose(fp);
        const float numbers[] = { temp.moveSpeed, temp.gravity, temp.maxFallSpeed, temp.jumpPower, temp.jumpCut,
            temp.lockRange, temp.gripReachSpeed, temp.gripPullSpeed, temp.gripLaunchSpeed, temp.damageRadius };
        if (!ok || !std::all_of(std::begin(numbers), std::end(numbers), [](float v) { return std::isfinite(v); }))
            return false;
        values = temp;
        Clamp();
        return true;
    }
#ifdef USE_IMGUI
    inline void DrawPanel(bool supportsDamage) {
        ImGui::TextUnformatted("変更した数値はその場で反映されます。");
        if (ImGui::CollapsingHeader("GP耐久", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::SliderInt("巻き取り耐久（全ステージ共通）", &values.gripLoosenFrames,
                15, 600, "%d F", ImGuiSliderFlags_AlwaysClamp);
            ImGui::TextWrapped("背景の杭とボスGPの巻き取りに適用。数値が大きいほど緩むまで時間がかかります。");
        }
        if (ImGui::CollapsingHeader("移動・ジャンプ", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::SliderFloat("左右移動速度", &values.moveSpeed, 0.0f, 30.0f, "%.1f px/f");
            ImGui::SliderFloat("重力", &values.gravity, 0.0f, 3.0f, "%.2f");
            ImGui::SliderFloat("落下速度上限", &values.maxFallSpeed, 1.0f, 60.0f, "%.1f");
            ImGui::SliderFloat("ジャンプ初速", &values.jumpPower, 0.0f, 45.0f, "%.1f");
            ImGui::SliderFloat("短押しジャンプ速度", &values.jumpCut, 0.0f, 30.0f, "%.1f");
        }
        if (ImGui::CollapsingHeader("触手の移動速度", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::SliderFloat("巻き取り中のプレイヤー速度", &values.gripPullSpeed,
                kMinGripMoveSpeed, 80.0f, "%.2f px/F", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
            ImGui::SliderFloat("離したときの飛び出し速度", &values.gripLaunchSpeed,
                kMinGripMoveSpeed, 80.0f, "%.2f px/F", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
            if (ImGui::Button("ゆっくり移動（巻き取り 8 / 飛び出し 12）")) {
                values.gripPullSpeed = 8.0f;
                values.gripLaunchSpeed = 12.0f;
            }
        }
        if (ImGui::CollapsingHeader("触手の伸び・GP照準")) {
            ImGui::SliderFloat("触手を伸ばす速さ", &values.gripReachSpeed, 1.0f, 120.0f, "%.1f px/F");
            ImGui::SliderFloat("GPの自動照準距離", &values.lockRange, 50.0f, 1000.0f, "%.0f px");
        }
        Clamp();
        if (ImGui::Button("プレイヤー設定を初期値に戻す")) values = Settings{};
        ImGui::TextDisabled("画像・描画倍率は『画像・アニメ』タブで編集してください。");
        if (supportsDamage) ImGui::TextDisabled("HPはこのタブの『HP・耐久力』から変更できます。");
    }
#endif
}
