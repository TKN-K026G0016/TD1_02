#pragma once
#include "Vector2.h"
class Boss;
namespace ExactPlayerBattle {

    void SetBoss(Boss* boss);
    float GetLookBlend();
    void SetBattleLook(bool on);
    void SetIsFinishRush(bool enabled);
    void SetFinishRushTarget(Vector2 targetPos);
    void SetFinishRushHitCallback(void (*onHit)());
    Vector2 GetFinishRushTarget();
    void RequestReleaseAllGrips();

    //真ん中に穴をあける処理
    void SetCenterPit(bool enabled, float halfWidth = 140.0f);
    enum class HandState { Stored, Reaching, Attached, Retracting };
    struct Snapshot {
        Vector2 position = { 420,128 }; Vector2 velocity = {}; bool gripping = false; bool pulling = false; int gripIndex = -1;
        int handGripIndex[2] = { -1,-1 }; bool handPulling[2] = { false,false };
        int loosenTarget[2] = { -1,-1 }; float loosenDelta[2] = { 0.0f,0.0f };
        int yankTarget = -1; float yankGap = 0.0f; // 先に掛けたボスGPが張って離れたフレームだけ通知

        Vector2 bodyDamageCenter = position; // 足元を基準に置いたプレイヤー画像の中心（ワールド座標）
        bool fellInPit = false;
        bool handAttached[2] = { false,false };
        HandState handState[2]{};
        bool handTipActive[2]{};
        Vector2 handTip[2]{};
        int releasedGrip[2] = { -1,-1 }; // ボタンを離した手の接続先
        int peeledBackground[2] = { -1,-1 };
    };
    void SetBossAnchorStart(int index);
    void SetGripPriorityTarget(int index);
    int GripPriorityTarget();
    // 0以上なら、その番号の杭だけを狙える(他の杭は見えたまま、触手の狙い先から外す)。-1で解除。
    void SetGripOnlyTarget(int index);
    int GripOnlyTarget();
    // 第2ステージでスクロールする背景GPの個数（0なら通常ステージ）。
    void SetMovingAnchorCount(int count);
    void RequestReleaseBossGrips();
    int BossAnchorStart();
    void Reset();
    // 初回の描画に使う杭を配置する。入力や物理を進めない。
    void InitializeGrips(const Vector2* anchors, int count);
    void SetStartX(float x);
    float GetStartX();
    void SetLargeArena(bool enabled);
    void Update(const Vector2* anchors, int count);
    void Draw();
    void DrawPlayerHitbox(Vector2 center, float radius, unsigned int color, bool tentacle = false);
    // チュートリアルの固定位置デモ用。本編と同じ戦闘時の本体・外枠で描画する。
    void DrawBattlePlayerAt(Vector2 screenPosition, bool faceRight, int texture, int animationFrame);
    Snapshot GetSnapshot();
    // プレイヤー本体の絵に掛ける色(0xRRGGBBAA)。通常は0xFFFFFFFF。ゲームオーバーで黒くする時に使う。
    void SetPlayerTint(unsigned int color);
    // プレイヤー本体の絵だけを画面上でずらす量(px)。ゲームオーバーで揺らす時に使う。通常は0,0。
    void SetPlayerShake(float x, float y);
    // プレイヤーがダメージを受けた時に1回呼ぶ。コントローラー振動+赤点滅+揺れで被弾を分かりやすくする。
    void NotifyPlayerDamaged();
    // trueの間、プレイヤーと触手の描画を全部やめる(赤い光の弾に変わった後に使う)。
    void SetDrawHidden(bool hidden);
    // 直前に描いたプレイヤー本体の絵だけをもう一度描く(位置・揺れ・色は直前のまま)。
    // 画面を赤く塗りつぶした後、プレイヤーだけを赤の上に出したい時に使う。
    void DrawPlayerBodyLast();

    // ---- 雲ステージ(空中ステージ)用 ----
    // 床と天井をなくす。SetLargeArena()の後で呼ぶ。ステージ切替で自動的に解除される。
    void SetSkyMode(bool enabled);
    // 位置・速度を次の更新で強制変更する(ワールド座標・Y上向き)。風や登場演出に使う。
    void SetPlayerPose(Vector2 worldPos, Vector2 worldVelocity, bool restoreJump = false);
    // trueの間は実入力を無視し、左触手を押しているかどうかだけ外部指定する(エンディング演出用)。
    void SetScriptedInput(bool locked, bool holdLeftTentacle);
    // 指定番号の杭の耐久・外れ状態を初期化する(落ちてきた杭の使い回し用)。
    void RequestResetStake(int index);

    Vector2 GetArenaSize();
}
