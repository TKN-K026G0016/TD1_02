#include "Effect.h"
#include "RenderCameraDraw.h"
#include "StageBattle.h"
#include "Stage1.h"
#include "Stage2.h"
#include <Novice.h>
#include <dinput.h>
#include <cstring>
#include <string>
#include <algorithm>
#include "PortalDraw.h"
#include "MiniUnityEditor.h"
#include "GameHudEditor.h"
#include "GameOver.h"
#include "Story.h"
#include "ExactPlayerBattle.h"
#ifdef USE_IMGUI
#include <imgui.h>
#endif

#include "StageBattleContext.h"
using namespace StageBattleInternal;

namespace ExactPlayerBattle { float GetLookBlend(); }   // 戦闘の見た目への切り替え具合(0〜1)
void SetExtraScreenOffset(float x, float y);   // Camera.cpp: 画面上のずらし(px)。撃破後の演出で、倒れた機械だけを揺らして落とす

// ------------------------------------------------------------------------
// 【関数】DrawStage()
// 何をする？ 背景→ボス→プレイヤー→UIの順で画面を描く。後から描くものが前に出る。
// 読み方：引数を確認 → ifで早期終了する条件 → 最後に更新/戻り値を確認。
// ------------------------------------------------------------------------

void StageBattle::Draw() {
    RenderCamera::Scope camera(RenderCamera::None);
    // 描画順：背景・杭、ボス、プレイヤー・触手、HUD。

    battleContext.arena.DrawWorld();
    { RenderCamera::Scope map(RenderCamera::Map); battleContext.creatorRuntime.DrawWorld(); }
    TileMapEditor::DrawWorld(int(GetStageId()));
    MiniUnityEditor::DrawWorld(int(GetStageId()), 0);
    if (!Story::HideBoss()) {
        const Vector2 bossShift = Story::BossDrawOffset();   // 撃破後の演出中だけ、機械を震わせて下へ落とす
        SetExtraScreenOffset(bossShift.x, bossShift.y);
        battleContext.boss.Draw(battleContext.arena);
        SetExtraScreenOffset(0.0f, 0.0f);
    }
    if (!battleContext.boss.IsDefeated())battleContext.arena.DrawCustomScrews();

    if (!(battleContext.boss.IsCoasterStage() && Stage2::IsBossOffscreen(battleContext.boss)) &&
        battleContext.boss.IsRepairingScrew() && battleContext.arena.ScrewExists(battleContext.boss.RepairScrewIndex())) {
        // ネジの巻き直しを表示する。
        RenderCamera::Scope repairCamera(RenderCamera::Attack);
        const Vector2 screw = battleContext.arena.GetScrewWorldPosition(battleContext.boss.RepairScrewIndex());
        const Vector2 body = battleContext.boss.GetPosition();
        PortalDraw::Line({ body.x,body.y + 20.0f }, screw, 0xFFBE63FF);
        PortalDraw::Circle(screw, 18.0f, 0xFFE19AFF);
        RenderCameraDraw::Print(500, 155, "BOSS REPAIRING SCREW %d", battleContext.boss.RepairScrewIndex() + 1);
    }
    MiniUnityEditor::DrawWorld(int(GetStageId()), 1);
    PrepareGameOverStagePlayerDraw();
    if (Story::HidePlayer()) ExactPlayerBattle::SetDrawHidden(true); // 演出側のプレイヤー絵に差し替え中

    DrawEffectAsObj();
    battleContext.arena.DrawPlayer();
    if (!Story::HideBoss() &&
        !(battleContext.boss.IsCoasterStage() && Stage2::IsBossOffscreen(battleContext.boss))) {
        battleContext.boss.DrawBoltGauges(battleContext.arena);
    }
    // 被弾判定(攻撃を受ける円)を赤く光らせる。演出でプレイヤーを隠している間と、ゲームオーバーの光の弾になった後は出さない
    const float lookBlend = ExactPlayerBattle::GetLookBlend();   // イベントの見た目からフェードで出てくる
    if (lookBlend > 0.0f && !Story::HidePlayer() && !GetGameOverEffect().playerHidden) {
        PortalPlayer& hitPlayer = battleContext.arena.GetPlayer();
        RenderCamera::Scope hitCamera(hitPlayer.UsesTentacleDamageHitboxes() ? RenderCamera::Tentacle : RenderCamera::Player);
        const float hitR = PortalPlayer::DamageRadius();
        Novice::SetBlendMode(kBlendModeAdd);
        for (Vector2 hitCenter : hitPlayer.DamageCenters()) {
            for (int i = 3; i >= 1; --i) PortalDraw::Circle(hitCenter, hitR + i * 2.0f, 0xFF282800u | static_cast<unsigned int>(48.0f * lookBlend));   // にじむ光
            PortalDraw::Circle(hitCenter, hitR, 0xFF303000u | static_cast<unsigned int>(255.0f * lookBlend));                                       // 輪郭
        }
        Novice::SetBlendMode(kBlendModeNormal);
    }
    DrawEffectAsUI();
    MiniUnityEditor::DrawWorld(int(GetStageId()), 2);
    camera.Set(RenderCamera::Text);
    if (battleContext.showDebugOverlay) { battleContext.arena.DrawHUD(); battleContext.creatorRuntime.DrawHUD(); }
    if (battleContext.showDebugOverlay && battleContext.reloadIndicatorFrames > 0)RenderCameraDraw::Print(18, 210, "BOSS EDITOR DATA RELOADED (F8)");
    else if (battleContext.showDebugOverlay && battleContext.reloadIndicatorFrames < 0)RenderCameraDraw::Print(18, 210, "NO VALID bossbattle_stage1.txt");
    // HUDはシーンのカメラに影響されないスクリーン座標で描く。
    const int playerHp = battleContext.arena.GetPlayer().GetHp();
    const int bossHp = battleContext.boss.GetHp();
    GameHudEditor::Draw(playerHp, battleContext.arena.GetPlayer().GetMaxHp(),
        bossHp, battleContext.boss.GetMaxHp(), battleContext.boss.GetArmorPlates(), battleContext.boss.GetMaxArmorPlates(), battleContext.boss.IsEnraged());

    if (battleContext.showDebugOverlay) {
        // 【ゲームの流れ】操作を覚えるため、目的を画面上に常時短文で表示する。
        // 攻略順：ジェット・パイプ → プロペラ3本 → 本体と目は残して弱点攻撃。
        bool hasAccessory = false;
        for (int i = 0; i < Boss::kAccessoryGripCount - 1; ++i) {
            if (battleContext.boss.IsAccessoryGripEnabled(i)) { hasAccessory = true; break; }
        }
        if (battleContext.boss.IsCoasterStage() && !battleContext.boss.IsDefeated()) {
            RenderCameraDraw::Print(18, 145, "STAGE 2: COASTER / GRAPPLE ABOVE THE RUSH!");
            if (battleContext.boss.GetState() == BossState::Dizzy)
                RenderCameraDraw::Print(18, 168, "COUNTER NOW! AIM FOR THE EYE!");
        }
        else if (hasAccessory) {
            RenderCameraDraw::Print(18, 145, "STEP 1: REMOVE JETS AND PIPES!");
        }
        else if (battleContext.boss.GetArmorPlates() > 0) {
            RenderCameraDraw::Print(18, 145, "STEP 2: REMOVE THREE PROPELLERS!");
        }
        else if (!battleContext.boss.IsDefeated()) {
            RenderCameraDraw::Print(18, 145, "STEP 3: BODY AND EYE REMAIN! ATTACK THE EYE!");
        }
        else {
            RenderCameraDraw::Print(18, 145, "COPTER DOWN! STAGE CLEAR IN A MOMENT!");
        }
        // 【読みやすさ優先】技ごとに避け方を教える。予兆だけ1行表示、追加BOXゼロ。
        // 単調な攻撃ではなく「予兆を読む→対処を選ぶ」遊びにする。
        if (battleContext.boss.GetState() == BossState::Warning) {
            const char* guide = "DODGE!";
            // 【分岐表】現在の状態/攻撃種類に応じて、実行する処理を分ける。
            switch (battleContext.boss.GetSelectedAttack()) {
            case BossAttack::Rush: guide = battleContext.boss.IsCoasterStage() ? "RUSH: GRAPPLE UP NOW!" : "RUSH: FLOOR LANE - JUMP / WIRE!";break;
            case BossAttack::Shot: guide = "SHOT: TWO TRIPLE VOLLEYS - KEEP MOVING!";break;
            case BossAttack::Press:guide = "PRESS: LEAVE THE RED FLOOR MARK!";break;
            case BossAttack::Top:  guide = "TOP: JUMP OVER THE SPINNING TOP!";break;
            case BossAttack::YoYo: guide = "YOYO: OUT AND BACK - CHANGE HEIGHT!";break;
            }
            RenderCameraDraw::Print(18, 168, "%s", guide);
        }
    }
    // 【連打タイム】既存ScreenPrintfとBOX2枚だけのUI。追加パーティクルなし。
    camera.Set(RenderCamera::Hud);
    if (battleContext.boss.IsMashActive()) {
        const int hits = battleContext.boss.GetMashCount();
        const int remaining = battleContext.boss.GetMashTimeLeft();
        const int bar = remaining * 320 / BossStage1::kMashTimeFrames;
        RenderCameraDraw::Box(430, 145, 420, 106, 0, 0x131526D9, kFillModeSolid);
        RenderCameraDraw::Print(492, 160, "RENDA!! RIGHT STICK / J !!");
        RenderCameraDraw::Print(515, 188, "COMBO %d HITS", hits);
        RenderCameraDraw::Box(480, 215, 320, 12, 0, 0x292E44FF, kFillModeSolid);
        RenderCameraDraw::Box(480, 215, bar, 12, 0, 0xFFD35CFF, kFillModeSolid);
    }
    else if (battleContext.boss.IsArmorFalling()) {
        RenderCameraDraw::Print(490, 157, "ARMOR BROKEN! COPTER FALLING!");
    }
    if (battleContext.boss.IsArmorStun()) RenderCameraDraw::Print(975, 155, "ARMOR OPEN! MASH NOW!");
    else if (battleContext.boss.IsWaking()) RenderCameraDraw::Print(975, 155, "WAKE BLAST! FALL BACK!");
    else if (battleContext.boss.IsDizzy())
        RenderCameraDraw::Print(975, 155, "WIRE DODGE SUCCESS! COUNTER CHANCE!");
    //else if (battleContext.boss.IsWeakPointOpen())
    //    RenderCameraDraw::Print(975, 155, "CORE BONUS DAMAGE!");
    camera.Set(RenderCamera::Text);
    // クリア表示(STAGE n CLEAR! / COPTER DOWN!)は出さない。撃破後はStage.cppが演出を自動で始める
#ifdef _DEBUG
    const char* attack = "SHOT";
    // 【分岐表】現在の状態/攻撃種類に応じて、実行する処理を分ける。
    switch (battleContext.boss.GetSelectedAttack()) {
    case BossAttack::Press:attack = "PRESS";break;
    case BossAttack::Shot:attack = "SHOT";break;
    case BossAttack::Rush:attack = "RUSH";break;
    case BossAttack::Top:attack = "TOP";break;
    case BossAttack::YoYo:attack = "YOYO";break;
    }
    RenderCameraDraw::Print(18, 189, "AI attack: %s, cycle: %d", attack, battleContext.boss.GetAttackCount());
#endif
    camera.Set(RenderCamera::None);
    // ゲームオーバーの赤い幕は、HP・スコアなどのUIより手前に出すため DrawPlay() の最後で描く
}
