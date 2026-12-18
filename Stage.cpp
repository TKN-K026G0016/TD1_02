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
#include <cmath>
#include <dinput.h>
#include "GameOver.h"
#include "RoundIntro.h"
#include "ScoreSystem.h"
#include "Story.h"
#include "StageBattleContext.h"
#include "BossArms.h"
#include "Play_Ui.h"

#pragma region 黒背景

struct BlackPanel {
    Vector2 pos = { 640, 360 };
    Vector2 size = { 1500, 900 };

    unsigned int color = BLACK;

    Texture texture = {};
};
static BlackPanel blackPanel;

#pragma endregion

namespace {
    StageId currentStage = StageId::Copter;
#ifndef PORTAL_RELEASE
    bool f7Prev = false;
#endif
    bool spacePrev = false;
    constexpr Vector2 kGravityScale = { 0.0f, -1.2f };
    bool bossEnterIntroPending = false; // 第二ボス: 飛行機が完全に画面へ入ったらROUND2演出を出す
    int bossEnterT = 0;                 // その待ちの経過フレーム(念のための保険)
    int bossSettledT = 0;               // 飛行機が舞い降り終わってからのフレーム数
    constexpr int kRound2Delay = 15;    // 舞い降り終わってから、少し置いてROUND2
    constexpr int kRound2Timeout = 600; // 念のための保険(止まりを検出できなくても、この時間で出す)
    int clearWait = 0;                  // ボス撃破(クリア)後の経過フレーム。たまったら撃破後の演出が自動で始まる
    constexpr float kBossFullyInY = 580.0f;
    bool pauseBlocked = false;          // イベント中(+スキップボタンを離すまで)はポーズ禁止
    bool pauseLatched = false;
}

StageId GetStageId() { return currentStage; }

namespace {
    PortalPlayer& CurrentPlayer() {
        switch (currentStage) {
        case StageId::Cloud: return GetCloudPlayer();
        case StageId::Form4: return Stage4::GetPlayer();
        default: return StageBattleInternal::battleContext.arena.GetPlayer();
        }
    }

    void AdvanceStage(StageId next, int remainingHp) {
        ResetStageBattle(next);
        CurrentPlayer().SetCurrentHp(remainingHp);
    }
}


void ResetStageBattle(StageId stage) {
    const StageId prevStage = currentStage;   // 第三→第四の初回遷移だけ演出を入れる(リトライでは流さない)
    if (prevStage == StageId::Form4) TriggerFinishRushScreenEffect(false);
    currentStage = stage;
    bossEnterIntroPending = false;
    bossEnterT = 0;
    bossSettledT = 0;
    clearWait = 0;
    RenderCamera::SelectStage(int(stage));
    CameraBackgroundTuning::SelectStage(int(stage));
    CameraBackgroundTuning::ResetRuntime();
    SetBossMashCamera(false, 640, 360);
    InitGameOver();
    ScoreSystem::BeginStage(static_cast<int>(stage)); // コンティニュー時は開始時点の点数へ戻す
    ExactPlayerBattle::SetLargeArena(stage == StageId::Form4);
    SetLargeArenaCamera(stage == StageId::Form4);
    switch (currentStage) {
    case StageId::Copter: Stage1::Init(); break;
    case StageId::Coaster: Stage2::Init(); break;
    case StageId::Cloud: InitCloudStage(); break;
    case StageId::Form4: Stage4::Init(); break;
    }
    CurrentPlayer().SetMaxHp(StageBattleInternal::battleContext.liveBattleConfig.playerMaxHp);
    InitBossArms();
    InitPlayUi();
    // 戦闘開始前の演出
    // 雲ステージだけは雲が上に着いた時に BossCloud.cpp 側で流す
    if (stage == StageId::Cloud) {
        RoundIntro::Stop();
        // 第二ボス後だけ: 目玉を追う演出 → 終わると雲ステージ本来の登場(BossCloud側のROUND演出)へ
        if (Story::ConsumeBoss3PreRequest()) Story::StartBoss3Pre(nullptr);
    }
    else if (stage == StageId::Copter && Story::ConsumeBoss1PreRequest()) {
        // OP直後だけ: 第一ボス前の会話 → 白フェード → ROUND演出 → 戦闘
        auto& bc = StageBattleInternal::battleContext;
        RoundIntro::Stop();
        // 町に降り立つ位置(戦闘開始時の立ち位置)。xを固定し、演出の着地点と戦闘開始位置をそろえる
        constexpr float kBoss1LandX = 197.0f;
        Vector2 landPos = bc.arena.GetPlayerPosition();
        landPos.x = kBoss1LandX;
        Story::SetActors(landPos, bc.boss.GetPosition());
        Story::StartBoss1Pre([] { RoundIntro::Start(0); });
    }
    else if (stage == StageId::Coaster && Story::ConsumeBoss2PreRequest()) {
        // 第一ボス後のトランジション明け: 着地 → 黒丸が飛行機を乗っ取る → ボス入場でROUND2
        auto& bc = StageBattleInternal::battleContext;
        RoundIntro::Stop();
        Story::SetActors(bc.arena.GetPlayerPosition(), bc.boss.GetPosition());
        Story::StartBoss2Pre([] { bossEnterIntroPending = true; });
    }
    else if (stage == StageId::Form4 && prevStage == StageId::Cloud) {
        // 天空の城に到着 → 古代兵器 → 黒フェード。黒が明けてからROUND演出
        RoundIntro::Stop();
        Story::StartBoss4Pre([] { RoundIntro::Start(3); });
    }
    else {
        RoundIntro::Start(static_cast<int>(stage) - 1);
    }
}

void InitStage() {
    StageBattle::LoadSettings();
    ScoreSystem::ResetRun();
    ResetStageBattle(StageId::Copter);

    blackPanel.texture = GetTexture(TextureType::White1x1);
    blackPanel.texture.color = blackPanel.color;

    TriggerFinishRushScreenEffect(false);
}

void RetryStage(void) {
    Story::CancelBattleOverlay();
    InitCamera();
    ResetStageBattle(currentStage);

    TriggerFinishRushScreenEffect(false);
}

void UpdateStage() {
    UpdateEffect(); // ヒットストップ中も演出タイマーは進める。
    char liveKeys[256] = {};
    Novice::GetHitKeyStateAll(liveKeys);
    StageBattle::UpdateShortcuts(liveKeys);

    // ポーズ禁止の判定は毎フレーム更新する(ポーズ入力の有無に関係なく)。
    // Play.cppのPause()はUpdateStageより先に呼ばれるので、前フレームの結果を見る。
    {
        const bool eventNow = Story::IsPlaying() ||
            (currentStage == StageId::Form4 && Stage4::BlocksPause());
        const bool skipHeld = liveKeys[DIK_TAB] != 0 || Novice::IsPressButton(0, kPadButton4) != 0;
        if (eventNow) pauseLatched = true;
        else if (!skipHeld) pauseLatched = false;
        pauseBlocked = eventNow || pauseLatched;
    }

#ifndef PORTAL_RELEASE
    //const bool f7Now = liveKeys[DIK_F7] != 0;
    //const bool debugNext = f7Now && !f7Prev;
    //f7Prev = f7Now;
#else
    constexpr bool debugNext = false;
#endif
    const bool spaceNow = liveKeys[DIK_SPACE] != 0;
    const bool spacePressed = spaceNow && !spacePrev;
    spacePrev = spaceNow;
    // 会話・演出中は戦闘とクリア待機タイマーを止める。
    if (Story::UpdateOverlay()) return;
    // クリア表示は出さない。撃破してクリア状態になったら、少し置いて撃破後の演出が自動で始まる(Spaceで早送りも可)
    const bool clearedNow = StageBattle::IsCleared() && (currentStage == StageId::Copter || currentStage == StageId::Coaster);
    if (clearedNow) {
        ++clearWait;
        if (clearWait % 6 == 0) {
            Story::EmitBossClearExplosions(StageBattleInternal::battleContext.boss.GetPosition());
        }
    }
    else {
        clearWait = 0;
    }
    const bool clearNext = clearedNow && (spacePressed || clearWait >= 60);
    const bool nextStage = /*debugNext ||*/ clearNext;
    if (clearNext && currentStage == StageId::Coaster) {
        // 撃破演出の待機中にボスが落下しているため、イベント開始直前の位置を渡す。
        const auto& bc = StageBattleInternal::battleContext;
        Story::SetActors(bc.arena.GetPlayerPosition(), bc.boss.GetPosition());
        Story::StartBoss2Post([hp = CurrentPlayer().GetHp()] { AdvanceStage(StageId::Cloud, hp); });
        return;
    }
    if (clearNext && currentStage == StageId::Copter) {
        // 撃破演出の待機中にボスが落下しているため、イベント開始直前の位置を渡す。
        const auto& bc = StageBattleInternal::battleContext;
        Story::SetActors(bc.arena.GetPlayerPosition(), bc.boss.GetPosition());
        Story::StartBoss1Post([hp = CurrentPlayer().GetHp()] { AdvanceStage(StageId::Coaster, hp); });
        return;
    }
    if (nextStage) {
        switch (currentStage) {
        case StageId::Copter: AdvanceStage(StageId::Coaster, CurrentPlayer().GetHp()); break;
        case StageId::Coaster: AdvanceStage(StageId::Cloud, CurrentPlayer().GetHp()); break;
        case StageId::Cloud: AdvanceStage(StageId::Form4, CurrentPlayer().GetHp()); break;
        case StageId::Form4: ResetStageBattle(StageId::Copter); break;
        }
        return;
    }
    if (!StageBattleEditor::CanAdvanceBattle()) return;
    // 演出中は戦闘を止める。雲ステージだけは雲を動かし続ける
    if (RoundIntro::IsPlaying()) {
        RoundIntro::Update();
        if (currentStage == StageId::Cloud) UpdateCloudStage();
        return;
    }
    Story::ReleasePlayerHold(); // 戦闘が始まる: 演出の立ち絵をやめ、本物のプレイヤーへ
    ScoreSystem::Tick(); // 戦闘中のみ: 点数ポップアップと戦闘時間を進める

    switch (currentStage) {
    case StageId::Copter: Stage1::Update(liveKeys); break;
    case StageId::Coaster: Stage2::Update(liveKeys); break;
    case StageId::Cloud:
        UpdateCloudStage();
        // 第三ボス撃破 → 雲ステージ側のフェードアウトが終わったら、第四ステージへ(第四側はフェードインで始まる)
        if (IsCloudStageEnded()) AdvanceStage(StageId::Form4, CurrentPlayer().GetHp());
        break;
    case StageId::Form4: Stage4::Update(); break;
    }
    // 第二ボス(飛行機)が上から落ちてきて、完全に画面へ入ったら ROUND 2 の演出(Update後に判定するので初期位置では発動しない)
    if (bossEnterIntroPending && currentStage == StageId::Coaster) {
        ++bossEnterT;
        // 飛行機は FrameInForm2(舞い降りる)の間ずっと降りてくる。その状態を抜けたら「下がり切った」
        const bool arrived = bossEnterT > 1 &&
            StageBattleInternal::battleContext.boss.GetState() != BossState::FrameInForm2;
        if (arrived) ++bossSettledT; else bossSettledT = 0;
        if (bossSettledT >= kRound2Delay || bossEnterT > kRound2Timeout) {
            bossEnterIntroPending = false;
            bossEnterT = 0;
            bossSettledT = 0;
            RoundIntro::Start(1);
        }
    }
}

bool BlocksPause() { return pauseBlocked; }

static void DrawBlackPanel(void) {
    DrawTextureAsUI(blackPanel.texture, blackPanel.pos, blackPanel.size, 0.0f);
}

void DrawStage() {
    DrawBlackPanel();


    switch (currentStage) {
    case StageId::Copter: Stage1::Draw(); break;
    case StageId::Coaster: Stage2::Draw(); break;
    case StageId::Cloud: DrawCloudStage(); break;
    case StageId::Form4: Stage4::Draw(); break;
    }
    const bool storyActive = Story::IsPlaying() || (currentStage == StageId::Form4 && Stage4::IsEnding());
    if (!storyActive) DrawPlayUi();
    ScoreSystem::SetHudEvent(storyActive);   // 演出中はスコアをフェードアウト
    ScoreSystem::DrawPopups();
    ScoreSystem::DrawHud();
    if (currentStage == StageId::Form4) Stage4::DrawScreenFade();

    // 戦闘画面に開始演出と会話を重ね、最後にストーリーの暗転・白フェードを描く。
    RoundIntro::Draw();
    Story::DrawOverlay();
}

Vector2 GetGravityScale() { return kGravityScale; }