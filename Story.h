#pragma once
// ============================================================================
// Story.h - OP / 第一ボス前 / 第一ボス後 の演出
//  ・OP は独立シーン(Scene::Story)。InitStory/UpdateStory/DrawStory をScene_Managerに登録
//  ・ボス前後は Play 画面の上に重ねる「オーバーレイ」(Stage.cppから呼ぶ)
// ============================================================================
#include "Vector2.h"
#include <functional>

void InitStory(void);
void UpdateStory(void);
void DrawStory(void);

namespace Story {
    // 撃破確定後、本体全体に爆発を発生させる
    void EmitBossClearExplosions(Vector2 bossPosition);

    // ボス前後の演出の前に、ワールド座標の位置を渡す
    void SetActors(Vector2 playerWorld, Vector2 bossWorld);

    void StartBoss1Pre(std::function<void()> onFinish);    // 終了時に戦闘開始処理を渡す
    void StartBoss1Post(std::function<void()> onFinish);   // 終了時に次ステージへ

    // 第二ボス: Pre は第一ボス後のトランジションから続く / Post は終了時に次ステージへ
    void StartBoss2Pre(std::function<void()> onFinish);
    void StartBoss2Post(std::function<void()> onFinish);
    bool ConsumeBoss2PreRequest();

    // 第三ボス: 第二ボス後の星型トランジションから開き、雲ステージ本来の登場へつなぐ
    void StartBoss3Pre(std::function<void()> onFinish);
    bool ConsumeBoss3PreRequest();

    // 第四ボス: 城に到着 → 古代兵器 → 黒フェード。黒が明けてからonFinish(=ROUND演出)を呼ぶ
    void StartBoss4Pre(std::function<void()> onFinish);

    void CancelBattleOverlay(); // リトライで進行中の演出と完了コールバックを破棄
    bool UpdateOverlay();   // 演出中はtrue(=戦闘を止める)。毎フレーム呼んでよい
    void DrawOverlay();     // DrawStageの最後で呼ぶ
    bool IsPlaying();
    bool NeedsActorProjection();
    bool HideBoss();        // 演出中にボスを描かない
    void ReleasePlayerHold(); // 戦闘の最初の更新の直前に呼ぶ。演出側のプレイヤー絵を片付け、本物に切り替える
    bool HidePlayer();      // 演出側のプレイヤー絵に差し替える間、本物を隠す
    Vector2 BossDrawOffset(); // 撃破後の演出中、倒れた機械を動かす量(画面px・Y下向き)。普段は0,0

    void RequestBoss1Pre();        // OP終了時に呼ぶ
    bool ConsumeBoss1PreRequest(); // ResetStageBattleが1度だけ読む
}
