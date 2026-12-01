#include "RenderCamera.h"
#include "CameraBackgroundTuning.h"
// ステージ管理：初期化・切り替え・更新・描画の振り分けのみを担当。
#include "Stage.h"
#include "StageBattle.h"
#include "Stage1.h"
#include "Stage2.h"
#include "CloudStage.h"
#include "Stage4.h"
#include "Camera.h"
#include "Effect.h"
#include "ExactPlayerBattle.h"
#include <Novice.h>
#include <dinput.h>
#include "GameOver.h"
#include "RoundIntro.h"
#include "ScoreSystem.h"

namespace {
    StageId currentStage = StageId::Copter;
    bool f7Prev = false;
    bool spacePrev = false;
    constexpr Vector2 kGravityScale = { 0.0f, -1.2f };
}

StageId GetStageId() { return currentStage; }

void ResetStageBattle(StageId stage) {
    currentStage = stage;
    RenderCamera::SelectStage(int(stage));
    CameraBackgroundTuning::SelectStage(int(stage));
    SetBossMashCamera(false, 640, 360);
    InitGameOver();
    ScoreSystem::BeginStage(static_cast<int>(stage)); // コンティニュー時は開始時点の点数へ戻す
    ExactPlayerBattle::SetLargeArena(stage == StageId::Form4);
    SetLargeArenaCamera(stage == StageId::Form4);
    switch (currentStage) {
    case StageId::Copter: Stage1::Init(); break;
    case StageId::Coaster: Stage2::Init(); break;
    case StageId::Cloud: InitCloudStage(); break;
    case StageId::Form4: Stage4::Init(); break;
    }
    // 戦闘開始前の演出
    // 雲ステージだけは雲が上に着いた時に BossCloud.cpp 側で流す
    if (stage == StageId::Cloud) {
        RoundIntro::Stop();
    } else {
        RoundIntro::Start(static_cast<int>(stage) - 1);
    }
}

void InitStage() {
    StageBattle::LoadSettings();
    ScoreSystem::ResetRun();
    ResetStageBattle(StageId::Copter);
}

void RetryStage(void) {
    InitCamera();
    ResetStageBattle(currentStage);
}

void UpdateStage() {
    UpdateEffect(); // ヒットストップ中も演出タイマーは進める。
    char liveKeys[256] = {};
    Novice::GetHitKeyStateAll(liveKeys);
    StageBattle::UpdateShortcuts(liveKeys);

    const bool f7Now = liveKeys[DIK_F7] != 0;
    const bool spaceNow = liveKeys[DIK_SPACE] != 0;
    const bool nextStage = (f7Now && !f7Prev) ||
        (spaceNow && !spacePrev && StageBattle::IsCleared() && (currentStage == StageId::Copter || currentStage == StageId::Coaster));
    f7Prev = f7Now;
    spacePrev = spaceNow;
    if (nextStage) {
        switch (currentStage) {
        case StageId::Copter: ResetStageBattle(StageId::Coaster); break;
        case StageId::Coaster: ResetStageBattle(StageId::Cloud); break;
        case StageId::Cloud: ResetStageBattle(StageId::Form4); break;
        case StageId::Form4: ResetStageBattle(StageId::Copter); break;
        }
        return;
    }
    // 演出中は戦闘を止める。雲ステージだけは雲を動かし続ける
    if (RoundIntro::IsPlaying()) {
        RoundIntro::Update();
        if (currentStage == StageId::Cloud) UpdateCloudStage();
        return;
    }
    ScoreSystem::Tick(); // 戦闘中のみ: 点数ポップアップと戦闘時間を進める

    switch (currentStage) {
    case StageId::Copter: Stage1::Update(liveKeys); break;
    case StageId::Coaster: Stage2::Update(liveKeys); break;
    case StageId::Cloud: UpdateCloudStage(); break;
    case StageId::Form4: Stage4::Update(); break;
    }
}

void DrawStage() {
    switch (currentStage) {
    case StageId::Copter: Stage1::Draw(); break;
    case StageId::Coaster: Stage2::Draw(); break;
    case StageId::Cloud: DrawCloudStage(); break;
    case StageId::Form4: Stage4::Draw(); break;
    }
    ScoreSystem::DrawPopups();
    ScoreSystem::DrawHud();
}

Vector2 GetGravityScale() { return kGravityScale; }