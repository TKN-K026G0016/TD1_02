#include "play.h"
#include "input.h"
#include "scene_manager.h"
#include "Camera.h"
#include "Stage.h"
#include "StageBattle.h"
#include "RoundIntro.h"
#include "Story.h"
#include "Effect.h"
#include "Play_Ui.h"
#include "CloudStage.h"
#include "GameOver.h"
#include "Boss_Arms.h"
#include <Novice.h>

static bool Pause(void) {
    if (!CheckInputAction(InputAction::Pause)) return false;
    ChangeScene(Scene::Pause);
    return true;
}

void InitPlay(void) {
    InitCamera();
    InitStage();
    InitBossArms();
    UpdateCamera();

    InitPlayUi();
}

void UpdatePlay(void) {
    if (Pause()) return;
    const bool projectActors = Story::NeedsActorProjection();
    if (projectActors) UpdateCamera();
    UpdateStage();
    UpdateBossArms();
    if (!projectActors) UpdateCamera();
    //if (GetStageId() == StageId::Copter || GetStageId() == StageId::Coaster || GetStageId() == StageId::Cloud) UpdatePlayUi();
    UpdatePlayUi();
}

void DrawPlay(void) {

    DrawStage();

    DrawBossArms();

    // 第1〜3ボスは共通のHPゲージ。最終ボスは各ステージのHP表示を使う。
    // 雲ボスは倒した後(HP0)はゲージを消す。
    if (GetStageId() == StageId::Copter || GetStageId() == StageId::Coaster || GetStageId() == StageId::Form4 ) DrawPlayUi();
    if (GetStageId() == StageId::Cloud && CloudBossHp() > 0) DrawPlayUi();

    // ゲームオーバーの赤い幕: ステージ・スコア・HPゲージなど、すべてのUIより手前(演出のROUND表示より奥)
    DrawGameOverStageOverlay();

    RoundIntro::Draw();
    Story::DrawOverlay();   // 会話・トランジションをHUDとROUND表示より前面に描画
}
