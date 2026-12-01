#include "play.h"
#include "input.h"
#include "scene_manager.h"
#include "Camera.h"
#include "Stage.h"
#include "RoundIntro.h"
#include "Effect.h"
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

    CreateFinishRushHitEffect({ 640, 360 }, TypeDrawEffect::Obj);
}

void UpdatePlay(void) {
    Pause();
    UpdateStage();
    UpdateCamera(); 
}

void DrawPlay(void) {

    DrawStage();
    RoundIntro::Draw();
}
