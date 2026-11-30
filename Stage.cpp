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
    ExactPlayerBattle::SetLargeArena(stage == StageId::Form4);
    SetLargeArenaCamera(stage == StageId::Form4);
    switch (currentStage) {
    case StageId::Copter: Stage1::Init(); break;
    case StageId::Coaster: Stage2::Init(); break;
    case StageId::Cloud: InitCloudStage(); break;
    case StageId::Form4: Stage4::Init(); break;
    }
}

void InitStage() {
    StageBattle::LoadSettings();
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
}

Vector2 GetGravityScale() { return kGravityScale; }