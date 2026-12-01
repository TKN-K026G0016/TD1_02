#pragma once
#include "Vector2.h"
class Boss;
namespace ExactPlayerBattle {

    void SetBoss(Boss* boss);
    void SetIsFinishRush(bool enabled);
    void SetFinishRushTarget(Vector2 targetPos);
    Vector2 GetFinishRushTarget();
    void RequestReleaseAllGrips();

    //真ん中に穴をあける処理
    void SetCenterPit(bool enabled, float halfWidth = 140.0f);
    struct Snapshot {
        Vector2 position = { 420,128 }; Vector2 velocity = {}; bool gripping = false; bool pulling = false; int gripIndex = -1; int peeledStake = -1;
        int handGripIndex[2] = { -1,-1 }; bool handPulling[2] = { false,false };
        int loosenTarget[2] = { -1,-1 }; float loosenDelta[2] = { 0.0f,0.0f };
        int yankTarget = -1; float yankGap = 0.0f;

        bool fellInPit = false;
    };
    void SetBossAnchorStart(int index);
    // 第2ステージでスクロールする背景GPの個数（0なら通常ステージ）。
    void SetMovingAnchorCount(int count);
    void RequestReleaseBossGrips();
    int BossAnchorStart();
    void Reset();
    void SetLargeArena(bool enabled);
    void SetAlternate(bool alternate);
    bool IsAlternate();
    void Update(const Vector2* anchors, int count);
    void Draw();
    Snapshot GetSnapshot();
    // プレイヤー本体の絵に掛ける色(0xRRGGBBAA)。通常は0xFFFFFFFF。ゲームオーバーで黒くする時に使う。
    void SetPlayerTint(unsigned int color);
    // プレイヤー本体の絵だけを画面上でずらす量(px)。ゲームオーバーで揺らす時に使う。通常は0,0。
    void SetPlayerShake(float x, float y);
    // trueの間、プレイヤーと触手の描画を全部やめる(赤い光の弾に変わった後に使う)。
    void SetDrawHidden(bool hidden);
    // 直前に描いたプレイヤー本体の絵だけをもう一度描く(位置・揺れ・色は直前のまま)。
    // 画面を赤く塗りつぶした後、プレイヤーだけを赤の上に出したい時に使う。
    void DrawPlayerBodyLast();
}
