#include "GameViewport.h"
#include "Stage4.h"
#include "ExactPlayerBattle.h"
#include "CloudStage.h"
#include "ScrewManagementEditor.h"
#include "RenderCamera.h"
#include "StageBattle.h"
#include "Stage1.h"
#include "Stage2.h"
#include "Texture.h"
#include "BossBase.h"
#include "PortalArena.h"
#include "PortalConfig.h"
#include "Camera.h"
#include <Novice.h>
#include <dinput.h>
#include <cstring>
#include <string>
#include <algorithm>
#include "BossBattleSettings.h"
#include "FinalTuningEditor.h"
#include "PlayerTuning.h"
#include "AssetEditor.h"
#include "BossPartsEditor.h"
#include "Stage2Tuning.h"
#include "BossCombatEditorSettings.h"
#include "PortalDraw.h"
#include "MiniUnityEditor.h"
#include "StageCollision.h"
#include "CameraBackgroundTuning.h"
#include "PortalMath.h"
#include "CreatorGameRuntime.h"
#include "GameHudEditor.h"
#ifdef USE_IMGUI
#include <imgui.h>
#endif

#include "StageBattleContext.h"
using namespace StageBattleInternal;

#ifdef USE_IMGUI
static char attackTestMessage[128] = "テスト待機中";
static bool battleEditorDirty = false;
// 軽量なボス戦デバッグ。1タブに攻撃ON/OFF・発射点・ネジ設定をまとめる。
static void DrawBossFiringPanel() {
    using namespace BossCombatEditor;
    const bool stage2 = GetStageId() == StageId::Coaster;
    auto& timing = values.attacks[stage2 ? 1 : 0];
    auto& shot = timing.shot;
    ImGui::TextUnformatted("待機は攻撃・復帰が終わってから。-1 は従来の待機時間。");
    ImGui::SliderInt("縦突進後の待機(F)", &timing.rest[PressTiming], kUseDefaultRest, kMaxRestFrames);
    ImGui::SliderInt("横突進後の待機(F)", &timing.rest[RushTiming], kUseDefaultRest, kMaxRestFrames);
    if (stage2) {
        ImGui::SliderInt("大型ミサイルの発射数（0で自動）", &values.stage2MissileCount, 0, 4);
        ImGui::SliderInt("大型ミサイルの発射間隔(F)", &Stage2Tuning::values.missileInterval, 20, 180);
        ImGui::SliderInt("大型ミサイル後の待機(F)", &timing.rest[MissileTiming], kUseDefaultRest, kMaxRestFrames);
        ImGui::SliderInt("反射カッターの発射数", &values.stage2CutterCount, 1, 4);
        ImGui::SliderInt("反射カッターの発射間隔(F)", &values.stage2CutterInterval, 1, 180);
        ImGui::SliderInt("カッター後の待機(F)", &timing.rest[CutterTiming], kUseDefaultRest, kMaxRestFrames);
        ImGui::SliderInt("機体分離後の待機(F)", &timing.rest[BreakTiming], kUseDefaultRest, kMaxRestFrames);
    }
    else {
        ImGui::SliderInt("コマの後の待機(F)", &timing.rest[TopTiming], kUseDefaultRest, kMaxRestFrames);
        ImGui::SliderInt("ヨーヨーの後の待機(F)", &timing.rest[YoYoTiming], kUseDefaultRest, kMaxRestFrames);
    }
    ImGui::Separator();
    ImGui::TextUnformatted(stage2 ? "通常射撃（単独テスト用）" : "通常射撃");
    ImGui::SliderInt("1回の射撃あたりの弾数", &shot.bullets, 1, 6);
    ImGui::SliderInt("射撃回数", &shot.volleys, 1, 8);
    ImGui::SliderInt("射撃と射撃の間隔(F)", &shot.interval, 1, 180);
    ImGui::SliderInt("射撃後の待機(F)", &timing.rest[ShotTiming], kUseDefaultRest, kMaxRestFrames);
}

static void DrawBossCombatPanel() {
    auto& v = BossCombatEditor::values;
    const char* attackNames[5] = { "縦突進 (Press)","射撃 (Shot)","横突進 (Rush)","コマ (Top)","ヨーヨー (YoYo)" };
    ImGui::TextUnformatted("通常AIのON/OFFと、テストボタンは独立しています。");
    ImGui::TextUnformatted("開始位置: ワールド座標のオフセット (+Yは上)");
    if (ImGui::BeginTable("##BossAttacks", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("攻撃");ImGui::TableSetupColumn("ON/OFF");
        ImGui::TableSetupColumn("開始位置 X/Y");ImGui::TableSetupColumn("単独テスト");
        ImGui::TableHeadersRow();
        for (int i = 0;i < 5;++i) {
            ImGui::PushID(i); ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);ImGui::TextUnformatted(attackNames[i]);
            ImGui::TableSetColumnIndex(1);ImGui::Checkbox("##enable", &v.attackEnabled[i]);
            ImGui::TableSetColumnIndex(2);ImGui::SetNextItemWidth(-1.0f);
            ImGui::PushItemWidth(65.0f);
            ImGui::DragFloat("X", &v.startOffsetX[i], 1.0f, -500.0f, 500.0f, "%.0f");
            ImGui::SameLine();
            ImGui::DragFloat("Y", &v.startOffsetY[i], 1.0f, -300.0f, 300.0f, "%.0f");
            ImGui::PopItemWidth();
            ImGui::TableSetColumnIndex(3);
            if (ImGui::Button("実行")) {
                const BossAttack ids[5] = { BossAttack::Press,BossAttack::Shot,BossAttack::Rush,BossAttack::Top,BossAttack::YoYo };
                const bool ok = battleContext.boss.TriggerAttackForEditor(ids[i]);
                std::snprintf(attackTestMessage, sizeof(attackTestMessage), "%s: %s", attackNames[i], ok ? "予兆から開始" : "ダウン中などで開始不可");
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::Separator();
    if (GetStageId() == StageId::Coaster) {
        ImGui::TextUnformatted("ステージ2専用攻撃（第2ステージでテスト）");
        ImGui::Checkbox("大型ミサイル ON", &v.missileEnabled);
        ImGui::DragFloat("ミサイル発射X補正", &v.missileOffsetX, 1.0f, -400.0f, 400.0f);
        ImGui::DragFloat("ミサイル発射Y補正", &v.missileOffsetY, 1.0f, -300.0f, 300.0f);
        if (ImGui::Button("大型ミサイルをテスト")) {
            if (GetStageId() == StageId::Coaster) { battleContext.arena.TestStage2Missile();std::snprintf(attackTestMessage, sizeof(attackTestMessage), "大型ミサイルの発射テストを開始"); }
            else std::snprintf(attackTestMessage, sizeof(attackTestMessage), "第2ステージで実行してください");
        }
        ImGui::Checkbox("8の字カッター ON", &v.cutterEnabled);
        ImGui::DragFloat("カッター開始X補正", &v.cutterOffsetX, 1.0f, -400.0f, 400.0f);
        ImGui::DragFloat("カッター開始Y補正", &v.cutterOffsetY, 1.0f, -300.0f, 300.0f);
        if (ImGui::Button("8の字カッターをテスト")) {
            if (GetStageId() == StageId::Coaster) { battleContext.arena.TestStage2Cutter();std::snprintf(attackTestMessage, sizeof(attackTestMessage), "8の字カッターをテスト中"); }
            else std::snprintf(attackTestMessage, sizeof(attackTestMessage), "第2ステージで実行してください");
        }
    }
    ImGui::TextWrapped("テスト: %s", attackTestMessage);
    ImGui::TextUnformatted("注意: 既存攻撃を予兆から開始。ゲームオーバー時はリスタートが必要です。");
    ImGui::Separator();
    BossCombatEditor::Clamp();
    ImGui::TextWrapped("保存状態: %s", BossCombatEditor::status);
}
// 旧F5/F6/F9を1つのウィンドウへ統合する。
static bool showGameEditor = false;
static bool pauseBattle = true;
static bool advanceFrame = false;
// 第2形態の軌道を数値とプレビューで同時に調整。
static void DrawStage2TrajectoryPanel() {
    using namespace Stage2Tuning;
    Settings& v = values;
    ImGui::TextWrapped("ステージ2専用。変更はその場で反映。保存は上の『まとめて保存』。");
    ImGui::Separator();
    if (ImGui::CollapsingHeader("8の字カッター", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::SliderFloat("画面端の余白", &v.cutterEdgeMargin, 10.0f, 270.0f, "%.0f px");
        ImGui::SliderFloat("上端Y (画面座標)", &v.cutterTop, 15.0f, 300.0f, "%.0f px");
        ImGui::SliderFloat("下端Y (画面座標)", &v.cutterBottom, 400.0f, 700.0f, "%.0f px");
        ImGui::SliderFloat("中央通過X", &v.cutterCenterX, 400.0f, 880.0f, "%.0f px");
        ImGui::SliderInt("1周の長さ (frame)", &v.cutterDuration, 45, 180);
    }
    if (ImGui::CollapsingHeader("大型追尾ミサイル", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::SliderFloat("初速", &v.missileStartSpeed, 1.0f, 25.0f, "%.2f");
        ImGui::SliderFloat("加速", &v.missileAcceleration, 0.0f, 0.50f, "%.3f");
        ImGui::SliderFloat("追尾旋回角 (度/frame)", &v.missileTurnDeg, 0.0f, 12.0f, "%.2f");
        ImGui::SliderInt("追尾フレーム", &v.missileHomingFrames, 0, 160);
    }
    if (ImGui::CollapsingHeader("横突進・縦突進")) {
        ImGui::SliderFloat("横突進の高さ (世界Y)", &v.rushHeight, 180.0f, 650.0f, "%.0f");
        ImGui::SliderFloat("横突進の速度倍率", &v.rushSpeedMultiplier, 0.50f, 4.0f, "%.2f");
        ImGui::SliderFloat("縦突進中の機首角度 (度)", &v.verticalDiveAngleDeg, -180.0f, 180.0f, "%.0f");
        ImGui::TextDisabled("0=左 / 90=真下 / -90=真上 / 180=右（描画のみ）");
        ImGui::SameLine();if (ImGui::SmallButton("角度を90度に戻す"))v.verticalDiveAngleDeg = 90.0f;
        ImGui::SliderFloat("縦突進の開始高度", &v.verticalStartHeight, 350.0f, 650.0f, "%.0f");
        ImGui::SliderFloat("横位置を合わせる速度", &v.alignXSpeed, 2.0f, 30.0f, "%.1f");
        ImGui::SliderFloat("縦位置を合わせる速度", &v.alignYSpeed, 2.0f, 30.0f, "%.1f");
        ImGui::SliderInt("落下前の待機 (frame)", &v.verticalWaitFrames, 5, 120);
        ImGui::SliderFloat("急降下加速度", &v.verticalAccel, 0.1f, 8.0f, "%.2f");
        ImGui::SliderFloat("急降下最高速度", &v.verticalMaxSpeed, 8.0f, 70.0f, "%.1f");
        ImGui::SliderInt("急降下後の硬直", &v.verticalRecoveryFrames, 0, 180);
        ImGui::SliderFloat("急降下後の復帰高度", &v.verticalReturnHeight, 200.0f, 550.0f, "%.0f");
    }
    ImGui::Separator();
    ImGui::TextUnformatted("カッター軌道プレビュー（実際の軌道計算を使用）");
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float w = (std::min)(490.0f, ImGui::GetContentRegionAvail().x);
    const float h = w * 720.0f / 1280.0f;
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), IM_COL32(19, 28, 42, 255));
    draw->AddRect(pos, ImVec2(pos.x + w, pos.y + h), IM_COL32(112, 126, 144, 255));
    for (int i = 0;i < 180;++i) {
        const Vector2 a = CutterPoint(float(i) / 180.0f), b = CutterPoint(float(i + 1) / 180.0f);
        draw->AddLine(ImVec2(pos.x + a.x * w / 1280.0f, pos.y + a.y * h / 720.0f),
            ImVec2(pos.x + b.x * w / 1280.0f, pos.y + b.y * h / 720.0f), IM_COL32(255, 112, 164, 255), 2.0f);
    }
    ImGui::Dummy(ImVec2(w, h));
    if (ImGui::Button("第2ステージの初期値に戻す")) v = Settings{};
    ImGui::TextWrapped("%s", Stage2Tuning::status);
}

static int editorRequestedTab = 4; // 初回は攻撃調整を開く
static bool f5Prev = false;
static bool f6Prev = false;
static bool f9Prev = false;
static bool f4Prev = false;
static char gameEditorStatus[512] = "";


// すべてワールド座標(+Yが上)。UIの入力値はBossBattleSettingsで検証してから反映。
static void DrawBossBattleEditorContents() {
    ImGui::TextUnformatted("Edit while playing / F8: reload saved settings");
    ImGui::Separator();
    bool changed = false;
    auto valueF = [&](const char* label, float* value, float min, float max) {
        if (ImGui::SliderFloat(label, value, min, max, "%.2f")) changed = true;
        };
    auto valueI = [&](const char* label, int* value, int min, int max) {
        if (ImGui::SliderInt(label, value, min, max, "%d", ImGuiSliderFlags_AlwaysClamp)) changed = true;
        };
    if (ImGui::CollapsingHeader("ボスHPテスト")) {
        int bossHpEditor = battleContext.boss.GetHp();
        ImGui::Text("Boss: %d / %d", bossHpEditor, battleContext.boss.GetMaxHp());
        if (ImGui::SliderInt("現在のボスHP", &bossHpEditor, 1, battleContext.boss.GetMaxHp()))
            battleContext.boss.SetCurrentHpForEditor(bossHpEditor);
        if (ImGui::Button("外装復帰直前のHPにする")) {
            const int threshold = (battleContext.boss.GetMaxHp() * battleContext.liveBattleConfig.phase2HpPercent) / 100;
            battleContext.boss.SetCurrentHpForEditor(threshold < 1 ? 1 : threshold);
        }
        ImGui::TextWrapped("Current HP test only. In Stage 1, hit the boss after setting HP to test armor rebuild. Saved TXT stores maximum HP and damage.");
    }
    if (ImGui::CollapsingHeader("ボス出現位置")) {
        if (ImGui::DragFloat2("出現位置 X/Y", &battleContext.liveBattleConfig.bossSpawn.x, 1.0f, 30.0f, 1250.0f)) changed = true;
    }
    if (GetStageId() == StageId::Copter && ImGui::CollapsingHeader("背景GP配置")) {
        int& count = battleContext.liveBattleConfig.anchorCount;
        const int previousCount = count;
        valueI("背景GP数", &count, 1, BossBattleSettings::kMaxAnchors);
        for (int i = previousCount; i < count; ++i) {
            auto& point = battleContext.liveBattleConfig.anchors[i];
            if (point.x == 0.0f && point.y == 0.0f)
                point = { 100.0f + 190.0f * static_cast<float>(i % 6), 250.0f + 85.0f * static_cast<float>(i / 6) };
        }
        for (int i = 0; i < count; ++i) {
            ImGui::PushID(i);
            if (ImGui::DragFloat2("GP X/Y", &battleContext.liveBattleConfig.anchors[i].x, 1.0f)) {
                auto& point = battleContext.liveBattleConfig.anchors[i];
                point.x = (std::clamp)(point.x, 30.0f, 1250.0f);
                point.y = (std::clamp)(point.y, 70.0f, 680.0f);
                changed = true;
            }
            ImGui::PopID();
        }
    }
    if (ImGui::CollapsingHeader("コア当たり判定")) {
        if (ImGui::DragFloat2("コア相対 X/Y", &battleContext.liveBattleConfig.coreOffset.x, 1.0f, -100.0f, 100.0f)) changed = true;
        valueF("コア半径", &battleContext.liveBattleConfig.coreRadius, 24, 120);
    }
    if (changed) {
        battleEditorDirty = true;
        if (battleContext.liveBattleConfig.Valid()) {
            battleContext.boss.SetBattleSettings(battleContext.liveBattleConfig);
            battleContext.arena.SetBattleSettings(battleContext.liveBattleConfig);
            battleContext.arena.GetPlayer().SetMaxHp(battleContext.liveBattleConfig.playerMaxHp);
        }
    }
    if (!battleContext.liveBattleConfig.Valid()) ImGui::TextColored(ImVec4(1, 0.35f, 0.35f, 1), "Invalid setting; change it back before saving");
    ImGui::TextDisabled("保存・再読込・戦闘再開始はウィンドウ上部から行えます。");
}
// 各設定は読込成功時に反映する。個別ネジなど再初期化が必要な項目も同時に適用する。
static void ReloadEditorSettings() {
    AssetEditor::Initialize();
    const bool parts = BossPartsEditor::Load(), peel = PeelEditor::Load();
    const bool trajectory = Stage2Tuning::Load(Stage2FilePath().c_str());
    const bool cloud = LoadCloudTuning(), stage4 = Stage4::LoadTuning();
    const bool scene = MiniUnityEditor::Load();
    const bool combat = BossCombatEditor::Load(BossCombatFilePath().c_str());
    const bool camera = CameraBackgroundTuning::Load(CameraBGFilePath().c_str());
    const bool render = RenderCamera::Load(), hud = GameHudEditor::Load(GameHudFilePath().c_str());
    const bool player = PlayerTuning::Load(PlayerTuningFilePath().c_str());
    BossBattleSettings loaded;
    const bool boss = loaded.Load(AssetEditor::BossSettingsPath().c_str());
    if (boss) {
        battleContext.liveBattleConfig = loaded;
        battleEditorDirty = false;
        FinalTuningEditor::dirty = false;
    }
    battleContext.creatorRuntime.Reload();
    advanceFrame = false;
    ResetStageBattle(GetStageId());
    battleContext.reloadIndicatorFrames = boss ? 120 : -120;
    std::snprintf(gameEditorStatus, sizeof(gameEditorStatus),
        "再読込  ボス基本 %s / 攻撃 %s / 飛行 %s / 雲 %s / ボス4 %s / 触手 %s / ネジ %s / パーツ %s / HUD %s / カメラ %s / 配置 %s",
        boss ? "OK" : "未読込", combat ? "OK" : "未読込", trajectory ? "OK" : "未読込",
        cloud ? "OK" : "未読込", stage4 ? "OK" : "未読込", player ? "OK" : "未読込",
        peel ? "OK" : "未読込", parts ? "OK" : "未読込", hud ? "OK" : "未読込",
        camera && render ? "OK" : "未読込", scene ? "OK" : "未読込");
}

// 既存のゲーム設定と画像設定を一つの画面から扱う。
// 操作はF5:ステージ配置 / F6:画像 / F9:ボス / F8:バランス再読込。
static bool expandedLayout = false;

bool StageBattleEditor::UsesLiveViewport() {
    return showGameEditor && !expandedLayout && ImGui::GetCurrentContext();
}

void StageBattleEditor::Draw() {
    if (!showGameEditor || !ImGui::GetCurrentContext()) return;
    // 画面いっぱいを初期サイズにする（Noviceのウィンドウ外には広げない）。
    // ウィンドウIDを更新し、古いimgui.iniの小さな位置・サイズ設定を引き継がない。
    const ImVec2 editorDisplay = ImGui::GetIO().DisplaySize;
    const ImVec2 editorSize((std::max)(320.0f, editorDisplay.x - 4.0f),
        (std::max)(320.0f, editorDisplay.y - 4.0f));
    ImGui::SetNextWindowPos(ImVec2(2.0f, 2.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(expandedLayout ? editorSize.x : float(GameViewport::panelWidth),
        editorSize.y), ImGuiCond_Always);
    if (!ImGui::Begin("ゲーム調整エディター###UnifiedGameEditorLarge", &showGameEditor)) {
        ImGui::End(); return;
    }
    if (ImGui::SmallButton(expandedLayout ? "ライブ調整へ" : "配置を広く編集")) expandedLayout = !expandedLayout;
    const StageId stage = GetStageId();
    const bool cloud = stage == StageId::Cloud;
    const bool form4 = stage == StageId::Form4;
    const bool hasStageLayout = !cloud && !form4;
    auto& player = form4 ? Stage4::GetPlayer() : cloud ? GetCloudPlayer() : battleContext.arena.GetPlayer();
    int stageIndex = static_cast<int>(stage) - 1;
    const char* stageNames[] = { "1 コプター", "2 飛行機", "3 雲", "4 最終ボス" };
    ImGui::SetNextItemWidth(165.0f);
    if (ImGui::Combo("##AdjustStage", &stageIndex, stageNames, 4)) {
        BossPartsEditor::selectedBoss = stageIndex;
        editorRequestedTab = 4;
        advanceFrame = false;
        ImGui::End();
        ResetStageBattle(static_cast<StageId>(stageIndex + 1));
        return;
    }
    ImGui::SameLine();
    if (ImGui::Button(pauseBattle ? "再生##BattleSimulation" : "一時停止##BattleSimulation")) {
        pauseBattle = !pauseBattle;
        advanceFrame = false;
    }
    if (pauseBattle) {
        ImGui::SameLine();
        if (ImGui::Button("1フレーム進む")) advanceFrame = true;
    }
    const int bossHp = cloud ? CloudBossHp() : form4 ? Stage4::GetBossHp() : battleContext.boss.GetHp();
    const int maxBossHp = cloud ? CloudBossMaxHp() : form4 ? Stage4::GetBossMaxHp() : battleContext.boss.GetMaxHp();
    ImGui::Text("ボスHP %d / %d", bossHp, maxBossHp);
    ImGui::SameLine();
    ImGui::Text("プレイヤーHP %d / %d", player.GetHp(), player.GetMaxHp());

    // 「まとめて保存」は画像・アニメとボス設定の両方を記録する。
    // 失敗時は失敗を明示し、保存できたと偽らない。
    if (ImGui::Button("まとめて保存")) {
        const bool assetOk = AssetEditor::Save();
        const bool partsOk = BossPartsEditor::Save();
        const bool peelOk = PeelEditor::Save();
        const bool bossOk = battleContext.liveBattleConfig.Valid() &&
            battleContext.liveBattleConfig.Save(AssetEditor::BossSettingsPath().c_str());
        const bool cloudOk = SaveCloudTuning();
        const bool stage4Ok = Stage4::SaveTuning();
        const bool trajectoryOk = Stage2Tuning::Save(Stage2FilePath().c_str());
        const bool sceneOk = MiniUnityEditor::Save();
        const bool combatOk = BossCombatEditor::Save(BossCombatFilePath().c_str());
        const bool cameraOk = CameraBackgroundTuning::Save(CameraBGFilePath().c_str());
        const bool renderOk = RenderCamera::Save();
        const bool hudOk = GameHudEditor::Save(GameHudFilePath().c_str());
        const bool playerOk = PlayerTuning::Save(PlayerTuningFilePath().c_str());
        std::snprintf(gameEditorStatus, sizeof(gameEditorStatus),
            "保存  画像 %s / ボス基本 %s / 攻撃 %s / 飛行 %s / 雲 %s / ボス4 %s / 触手 %s / ネジ %s / パーツ %s / HUD %s / カメラ %s / 配置 %s",
            assetOk ? "OK" : "失敗", bossOk ? "OK" : "失敗", combatOk ? "OK" : "失敗",
            trajectoryOk ? "OK" : "失敗", cloudOk ? "OK" : "失敗", stage4Ok ? "OK" : "失敗",
            playerOk ? "OK" : "失敗", peelOk ? "OK" : "失敗", partsOk ? "OK" : "失敗",
            hudOk ? "OK" : "失敗", cameraOk && renderOk ? "OK" : "失敗",
            sceneOk ? "OK" : "失敗");
        if (bossOk) { battleEditorDirty = false; FinalTuningEditor::dirty = false; }
    }
    ImGui::SameLine();
    if (ImGui::Button("保存設定を再読込")) {
        ReloadEditorSettings();
    }
    ImGui::SameLine();
    if (ImGui::Button("戦闘をやり直す")) {
        if (!hasStageLayout || battleContext.liveBattleConfig.Valid()) { advanceFrame = false; ResetStageBattle(stage); }
    }
    if (*gameEditorStatus) ImGui::TextWrapped("%s", gameEditorStatus);
    if (battleEditorDirty || FinalTuningEditor::dirty) ImGui::TextDisabled("ボス基本設定に未保存の変更があります。");
    if (!battleContext.liveBattleConfig.Valid())
        ImGui::TextColored(ImVec4(1, .4f, .4f, 1), "ボスの設定値が無効です。保存前に修正してください。");
    ImGui::Separator();

    // 二重ナビゲーションをやめ、機能別タブだけに統一。
    ImGui::BeginChild("##UnityRightWorkspace", ImVec2(0, 0), false);
    if (ImGui::BeginTabBar("GameEditTabs", ImGuiTabBarFlags_FittingPolicyScroll)) {
        const ImGuiTabItemFlags tab0 = editorRequestedTab == 0 ? ImGuiTabItemFlags_SetSelected : 0;
        const ImGuiTabItemFlags tab1 = editorRequestedTab == 1 ? ImGuiTabItemFlags_SetSelected : 0;
        const ImGuiTabItemFlags tab3 = editorRequestedTab == 3 ? ImGuiTabItemFlags_SetSelected : 0;
        const ImGuiTabItemFlags tab4 = editorRequestedTab == 4 ? ImGuiTabItemFlags_SetSelected : 0;
        const ImGuiTabItemFlags tab5 = editorRequestedTab == 5 ? ImGuiTabItemFlags_SetSelected : 0;
        const ImGuiTabItemFlags tab6 = editorRequestedTab == 6 ? ImGuiTabItemFlags_SetSelected : 0;
        const ImGuiTabItemFlags tab7 = editorRequestedTab == 7 ? ImGuiTabItemFlags_SetSelected : 0;
        const ImGuiTabItemFlags tab8 = editorRequestedTab == 8 ? ImGuiTabItemFlags_SetSelected : 0;
        const ImGuiTabItemFlags tab10 = editorRequestedTab == 10 ? ImGuiTabItemFlags_SetSelected : 0;
        const ImGuiTabItemFlags tab9 = editorRequestedTab == 9 ? ImGuiTabItemFlags_SetSelected : 0;
        // フォーカスしたいタブは一回だけ要求する（次フレームのタブ戻りを防ぐ）。
        editorRequestedTab = -1;
        if (!cloud && ImGui::BeginTabItem("HUD・ルール", nullptr, tab9)) {
            ImGui::BeginChild("##HudRuleEditor", ImVec2(0, 0), false);
            GameHudEditor::DrawPanel();
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("プレイヤー", nullptr, tab7)) {
            ImGui::BeginChild("##PlayerTuningArea", ImVec2(0, 0), false);
            if (ImGui::CollapsingHeader("触手の操作・被弾判定", ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::TextUnformatted("Hold: grab and reel / Release: let go");
                const auto snapshot = ExactPlayerBattle::GetSnapshot();
                const char* states[] = { "収納中", "伸ばし中", "GP接続中", "戻り中" };
                ImGui::Text("左：%s   右：%s", states[static_cast<int>(snapshot.handState[0])],
                    states[static_cast<int>(snapshot.handState[1])]);
                ImGui::Checkbox("ゲーム画面に被弾の円を表示", &PortalDraw::showPlayerHitbox);
                if (player.UsesTentacleDamageHitboxes()) {
                    ImGui::Text("判定位置：触手の先端（%d本）", static_cast<int>(player.DamageCenters().size()));
                }
                else {
                    ImGui::TextUnformatted("判定位置：プレイヤー本体");
                }
                ImGui::TextDisabled("赤：被弾あり  灰：被弾なし");
                float& damageRadius = PlayerTuning::values.damageRadius;
                ImGui::SliderFloat("被弾判定の半径", &damageRadius, 1.0f, 96.0f, "%.1f px", ImGuiSliderFlags_AlwaysClamp);
                if (ImGui::SmallButton("半径を24pxに戻す")) damageRadius = 24.0f;
                if (!cloud && !GameHudEditor::UsesHp()) ImGui::TextUnformatted("被弾なし（時間制）");
                else if (player.IsDefeated()) ImGui::TextUnformatted("被弾なし（撃破済み）");
                else if (player.HurtFramesLeft() > 0) ImGui::Text("被弾なし（無敵 残り%dF）", player.HurtFramesLeft());
                else ImGui::TextUnformatted("被弾あり（戦闘中）");
            }
            if (ImGui::CollapsingHeader("HP・耐久力", ImGuiTreeNodeFlags_DefaultOpen)) {
                int& maxHp = battleContext.liveBattleConfig.playerMaxHp;
                if (ImGui::SliderInt("最大HP（全ステージ共通）", &maxHp, 1, 1000, "%d", ImGuiSliderFlags_AlwaysClamp)) {
                    player.SetMaxHp(maxHp);
                    battleEditorDirty = true;
                }
                int currentHp = player.GetHp();
                ImGui::Text("現在のHP  %d / %d", currentHp, player.GetMaxHp());
                if (ImGui::SliderInt("現在HP", &currentHp, 0, player.GetMaxHp()))
                    player.SetCurrentHpForEditor(currentHp);
                if (ImGui::Button("全回復")) player.SetCurrentHpForEditor(player.GetMaxHp());
                ImGui::SameLine();
                if (ImGui::Button("HPを1にする")) player.SetCurrentHpForEditor(1);
                if (hasStageLayout && ImGui::SliderInt("受けるダメージ倍率 (%)##PlayerTab",
                    &battleContext.liveBattleConfig.incomingDamagePercent, 0, 500)) battleEditorDirty = true;
                ImGui::TextDisabled("現在HPはテスト用。戦闘をやり直すと最大HPで開始します。");
            }
            ImGui::Separator();
            PlayerTuning::DrawPanel(!cloud);
            ImGui::TextUnformatted("反映後は画面上部の『まとめて保存』を押してください。");
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("ボス", nullptr, (tab0 || tab4 || tab8) ? ImGuiTabItemFlags_SetSelected : 0)) {
            if (ImGui::BeginTabBar("BossManagementTabs", ImGuiTabBarFlags_FittingPolicyScroll)) {
                if (ImGui::BeginTabItem("基本・数値", nullptr, tab0)) {
                    ImGui::BeginChild("##TuningArea", ImVec2(0, 0), false);
                    if (form4) Stage4::DrawMovementPanel();
                    else if (cloud) DrawCloudMovementPanel();
                    else {
                        const FinalTuningEditor::Actions action = FinalTuningEditor::DrawContents(
                            battleContext.liveBattleConfig, battleContext.boss.GetHp(), battleContext.arena.GetPlayer().GetHp(), GetStageId() == StageId::Coaster);
                        if (action.reset) { battleContext.liveBattleConfig = BossBattleSettings{}; FinalTuningEditor::dirty = true; }
                        if (action.reload) {
                            BossBattleSettings loaded;
                            if (loaded.Load(AssetEditor::BossSettingsPath().c_str())) {
                                battleContext.liveBattleConfig = loaded; ResetStageBattle(GetStageId());
                                FinalTuningEditor::dirty = false;
                            }
                        }
                        if (battleContext.liveBattleConfig.Valid()) {
                            if (action.apply || action.save || action.restart) {
                                battleContext.boss.SetBattleSettings(battleContext.liveBattleConfig);
                                battleContext.arena.SetBattleSettings(battleContext.liveBattleConfig);
                                battleContext.arena.GetPlayer().SetMaxHp(battleContext.liveBattleConfig.playerMaxHp);
                            }
                            if (action.save) {
                                const bool ok = battleContext.liveBattleConfig.Save(AssetEditor::BossSettingsPath().c_str());
                                if (ok) FinalTuningEditor::dirty = false;
                                std::snprintf(gameEditorStatus, sizeof(gameEditorStatus), "ボス設定の保存: %s", ok ? "OK" : "失敗");
                            }
                            if (action.restart) ResetStageBattle(GetStageId());
                            if (action.stage1) ResetStageBattle(StageId::Copter);
                            if (action.stage2) ResetStageBattle(StageId::Coaster);

                        }
                    }
                    ImGui::EndChild();
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("攻撃・GP", nullptr, tab4)) {
                    ImGui::BeginChild("##AllBossAttacks", ImVec2(0, 0), false);
                    if (form4) Stage4::DrawAttackPanel();
                    else if (cloud) DrawCloudAttackPanel();
                    else {
                        if (GetStageId() == StageId::Copter &&
                            ImGui::CollapsingHeader("開幕：初回攻撃までの猶予", ImGuiTreeNodeFlags_DefaultOpen)) {
                            int& extra = BossCombatEditor::values.boss1OpeningExtraFrames;
                            ImGui::SliderInt("初回だけ追加する待機", &extra, 0, BossCombatEditor::kMaxRestFrames,
                                "%d F", ImGuiSliderFlags_AlwaysClamp);
                            ImGui::Text("追加 %.2f 秒（60 FPS）", extra / 60.0f);
                            if (ImGui::SmallButton("初期値の2秒に戻す")) extra = BossCombatEditor::kBoss1OpeningExtraDefault;
                        }
                        if (ImGui::CollapsingHeader("弾数・発射間隔・攻撃後の待機", ImGuiTreeNodeFlags_DefaultOpen))
                            DrawBossFiringPanel();
                        if (ImGui::CollapsingHeader("攻撃ON/OFF・開始位置・単独テスト", ImGuiTreeNodeFlags_DefaultOpen))
                            DrawBossCombatPanel();
                        if (GetStageId() == StageId::Coaster && ImGui::CollapsingHeader("ステージ2：飛行・軌道", ImGuiTreeNodeFlags_DefaultOpen)) {
                            DrawStage2TrajectoryPanel();
                            ImGui::Separator();
                            ImGui::Checkbox("4種類のフライバイを使う", &Stage2Tuning::values.flybyVariants);
                            ImGui::SliderFloat("画面外へ抜ける距離", &Stage2Tuning::values.flybyOutsideMargin, 20.f, 300.f, "%.0f px");
                            ImGui::SliderFloat("上昇・S字の高度差", &Stage2Tuning::values.flybyArcHeight, 0.f, 280.f, "%.0f px");
                            ImGui::SliderFloat("高速通過の速度倍率", &Stage2Tuning::values.flybySpeed, 0.5f, 3.f, "%.2f");
                            const char* styles[4] = { "低空フライバイ", "高高度フライバイ", "急上昇フライバイ", "S字フライバイ" };
                            for (int i = 0;i < 4;++i) {
                                ImGui::PushID(800 + i);
                                if (ImGui::Button(styles[i])) {
                                    const bool ok = GetStageId() == StageId::Coaster && battleContext.boss.TriggerFlybyForEditor(i);
                                    std::snprintf(attackTestMessage, sizeof(attackTestMessage),
                                        ok ? "飛行テストを開始しました" : "ステージ2で、ダウンしていない時に試してください");
                                }
                                if (i != 3) ImGui::SameLine();
                                ImGui::PopID();
                            }
                            Stage2Tuning::ClampValues(Stage2Tuning::values);
                        }
                        if (GetStageId() == StageId::Coaster && ImGui::CollapsingHeader("背景GP：流れ・配置", ImGuiTreeNodeFlags_DefaultOpen)) {
                            auto& v = Stage2Tuning::values;
                            ImGui::SliderInt("ステージ2：流れるGP数", &v.gpCount, 0, 20);
                            ImGui::SliderFloat("GPの流速", &v.gpScrollSpeed, 0.0f, 6.0f);
                            ImGui::SliderFloat("GPの間隔", &v.gpSpacing, 260.0f, 1000.0f);
                            ImGui::DragFloat("GP開始X", &v.gpStartX, 1.0f, 0.0f, 1280.0f);
                            ImGui::DragFloat("GP 1 高さY", &v.gpLeftY, 1.0f, 50.0f, 650.0f);
                            ImGui::DragFloat("GP 2 高さY", &v.gpRightY, 1.0f, 50.0f, 650.0f);

                            Stage2Tuning::ClampValues(v);
                        }
                        if (ImGui::CollapsingHeader("詳細（出現位置・背景GP・コア・HPテスト）")) {
                            DrawBossBattleEditorContents();
                        }
                    }
                    ImGui::EndChild();
                    ImGui::EndTabItem();
                }
                if (!cloud && ImGui::BeginTabItem("パーツ", nullptr, tab8)) {
                    ImGui::BeginChild("##BossPartsArea", ImVec2(0, 0), false);
                    BossPartsEditor::DrawPanel();
                    ImGui::EndChild();
                    ImGui::EndTabItem();
                }
                if (!cloud && ImGui::BeginTabItem("ネジ管理")) {
                    ImGui::BeginChild("##ScrewManagement", ImVec2(0, 0), false);
                    if (form4) Stage4::DrawScrewPanel();
                    else {
                        float loosen = 0.f;battleContext.arena.MostLooseScrew(&loosen);
                        if (ScrewManagementEditor::Draw(GetStageId() == StageId::Coaster ? 1 : 0, &battleContext.liveBattleConfig, nullptr, loosen)) {
                            if (battleContext.liveBattleConfig.Valid()) {
                                battleContext.boss.SetBattleSettings(battleContext.liveBattleConfig);
                                battleContext.arena.SetBattleSettings(battleContext.liveBattleConfig);
                                battleEditorDirty = true;
                            }
                        }
                    }
                    ImGui::EndChild();ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("画像・アニメ", nullptr, tab1)) {
            ImGui::BeginChild("##ImageArea", ImVec2(0, 0), false);
            auto& background = CameraBackgroundTuning::Current();
            ImGui::Checkbox("背景スクロール##ImagePanel", &background.parallax);
            ImGui::SliderFloat("背景の流速 (px/F)", &background.autoSpeed[0], -15.0f, 15.0f, "%.2f");
            if (cloud) ImGui::TextWrapped("雲ステージの背景PNGを指定すると、横スクロールを調整できます。");
            AssetEditor::DrawPanel(int(stage));
            if (!cloud && ImGui::CollapsingHeader("ボスパーツの画像")) {
                BossPartsEditor::selectedBoss = int(stage) - 1;
                BossPartsEditor::DrawPanel();
            }
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        // カメラ編集は探しやすいよう上部の独立タブにまとめる。
        if (hasStageLayout && ImGui::BeginTabItem("ステージ配置", nullptr, tab5)) {
            ImGui::BeginChild("##MiniUnitySceneArea", ImVec2(0, 0), false);
            MiniUnityEditor::DrawPanel(int(GetStageId()), battleContext.arena.GetPlayer().GetPosition(), battleContext.boss.GetPosition());
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("カメラ・背景", nullptr, tab6)) {
            ImGui::BeginChild("##MiniUnityCameraArea", ImVec2(0, 0), false);
            CameraBackgroundTuning::DrawPanel();
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("カメラ影響", nullptr, tab10)) {
            ImGui::BeginChild("##RenderCameraArea", ImVec2(0, 0), false);
            RenderCamera::DrawPanel();
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("デバッグ・保存先", nullptr, tab3)) {
            ImGui::TextUnformatted("リソースを再起動後にも維持するには「まとめて保存」を押します。");
            ImGui::TextWrapped("画像: %s", AssetEditor::settingsFile.c_str());
            ImGui::TextWrapped("ボス: %s", AssetEditor::BossSettingsPath().c_str());
            ImGui::TextWrapped("軌道: %s", Stage2FilePath().c_str());
            ImGui::TextWrapped("直近の読み込み: %s", AssetEditor::status);
            ImGui::Separator();
            if (hasStageLayout) {
                ImGui::Checkbox("画面上のデバッグ文字を表示", &battleContext.showDebugOverlay);
                ImGui::Checkbox("ステージ表示", &battleContext.creatorRuntime.showStage);
                ImGui::Checkbox("当たり判定表示", &battleContext.creatorRuntime.showCollision);
                ImGui::Checkbox("UI表示", &battleContext.creatorRuntime.showCreatorUI);
                ImGui::Checkbox("エフェクト表示", &battleContext.creatorRuntime.showEffects);
                ImGui::Checkbox("アニメ確認", &battleContext.creatorRuntime.showAnimation);
                ImGui::Checkbox("ギミック表示", &battleContext.creatorRuntime.showGimmicks);
                if (ImGui::Button("ステージデータを再読込")) battleContext.creatorRuntime.Reload();
            }
            ImGui::TextUnformatted("※ F8はボス設定とステージデータを再読込します。");
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::EndChild(); // UnityRightWorkspace
    ImGui::End();
}
#endif

#ifndef USE_IMGUI
void StageBattleEditor::Draw() {}
bool StageBattleEditor::UsesLiveViewport() { return false; }
#endif

bool StageBattleEditor::CanAdvanceBattle() {
#ifdef USE_IMGUI
    if (!showGameEditor || !pauseBattle) { advanceFrame = false; return true; }
    const bool advance = advanceFrame;
    advanceFrame = false;
    return advance;
#else
    return true;
#endif
}

void StageBattle::UpdateShortcuts(const char* liveKeys) {
    // 【F8】エディターで保存したtxtをゲーム中に読み直し、同じ配置から再テスト。
    // キー押しっぱなしによる連続リロードを防ぐためエッジ判定。
#ifdef USE_IMGUI
    const bool f4Now = liveKeys[DIK_F4] != 0;
    if (f4Now && !f4Prev && (GetStageId() == StageId::Copter || GetStageId() == StageId::Coaster)) { showGameEditor = true; editorRequestedTab = 5; }
    f4Prev = f4Now;
    const bool f5Now = liveKeys[DIK_F5] != 0;
    if (f5Now && !f5Prev) { showGameEditor = !showGameEditor; }
    f5Prev = f5Now;
    const bool f6Now = liveKeys[DIK_F6] != 0;
    if (f6Now && !f6Prev) { showGameEditor = true; editorRequestedTab = 1; }
    f6Prev = f6Now;
    const bool f9Now = liveKeys[DIK_F9] != 0;
    if (f9Now && !f9Prev) { showGameEditor = true; editorRequestedTab = 4; }
    f9Prev = f9Now;
    const bool f8Now = liveKeys[DIK_F8] != 0;
    if (f8Now && !battleContext.f8Prev) ReloadEditorSettings();
    battleContext.f8Prev = f8Now;
#else
    (void)liveKeys;
#endif
}
