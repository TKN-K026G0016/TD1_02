#include "play.h"
#include "input.h"
#include "scene_manager.h"
#include "Camera.h"
#include "Stage.h"
#include "Play_Ui.h"
#include "GameOver.h"
#include <Novice.h>

static void Pause(void) {
    // スキップ可能なイベント中は、ポーズよりスキップを優先する
    if (CheckInputAction(InputAction::Pause) && !BlocksPause()) {
        ChangeScene(Scene::Pause);
    }
}

void InitPlay(void) {
    InitCamera();
    InitStage();
    UpdateCamera();
}

void UpdatePlay(void) {
    Pause();
    UpdateStage();
    UpdatePlayUi();
    UpdateCamera();
}

void DrawPlay(void) {
    DrawStage();
    // 敗北演出の赤い幕は戦闘HUDより手前に重ねる。
    DrawGameOverStageOverlay();
}
