#include "play.h"
#include "input.h"
#include "scene_manager.h"
#include "Camera.h"
#include "Stage.h"
#include "RoundIntro.h"
#include "Effect.h"
#include "Play_Ui.h"
#include <Novice.h>

static void Pause(void) {
    if (CheckInputAction(InputAction::Pause)) {
        ChangeScene(Scene::Pause);
    }
}

void InitPlay(void) {
    InitCamera();
    InitStage();
    UpdateCamera(); 

    InitPlayUi();
}

void UpdatePlay(void) {
    Pause();
    UpdateStage();
    UpdateCamera(); 

    UpdatePlayUi();
}

void DrawPlay(void) {

    DrawStage();

    DrawPlayUi();

    RoundIntro::Draw();
}
