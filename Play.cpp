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
#include <Novice.h>

static bool Pause(void) {
    if (!CheckInputAction(InputAction::Pause)) return false;
    ChangeScene(Scene::Pause);
    return true;
}

void InitPlay(void) {
    InitCamera();
    InitStage();
    UpdateCamera();

    InitPlayUi();
}

void UpdatePlay(void) {
    if (Pause()) return;
    const bool projectActors = Story::NeedsActorProjection();
    if (projectActors) UpdateCamera();
    UpdateStage();
    if (!projectActors) UpdateCamera();
    if (GetStageId() == StageId::Copter || GetStageId() == StageId::Coaster) UpdatePlayUi();
}

void DrawPlay(void) {

    DrawStage();

    // 雲・最終ボスは各ステージのHP表示を使う。
    if (GetStageId() == StageId::Copter || GetStageId() == StageId::Coaster) DrawPlayUi();

    RoundIntro::Draw();
}
