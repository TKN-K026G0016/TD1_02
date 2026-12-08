#include "GameViewport.h"

#include "Tutorial.h"
#include "Camera.h"
#include "Effect.h"
#include "ExactPlayerBattle.h"
#include "PeelEditorSettings.h"
#include "PlayerTuning.h"
#include "PortalPlayer.h"
#include "RenderCamera.h"
#include "CameraBackgroundTuning.h"
#include "PortalDraw.h"
#include "AssetEditor.h"
#include "GripPathMath.h"
#include "TextureLoad.h"
#include "Texture.h"
#include "Se.h"
#include "Bgm.h"
#include <Novice.h>
#include <dinput.h>
#include <cmath>
#include <cstdio>
#include <cstring>

// Camera.cpp 側の定義(Camera.h には宣言が無いのでここで宣言する)
void SetCameraZoomOverride(float zoom);
void SetLargeArenaCameraFree(bool enabled);

namespace {

    // ------------------------------------------------------------------
    // 定数
    // ------------------------------------------------------------------
    constexpr float kPi = 3.14159265f;
    constexpr int kStepNum = 6;                  // 0〜5
    constexpr int kStepHit = 5;                  // 当たり判定デモ
    constexpr int kLineMax = 3;                  // 1ステップのセリフ最大数
    constexpr int kLineRowH = 40;                // セリフ1行の高さ
    constexpr int kRevealSpeed = 22;             // 文字送りの速さ
    constexpr int kMsgBoxX = 160, kMsgBoxY = 16, kMsgBoxW = 960, kMsgBoxH = 190;
    constexpr int kLineX = 190, kLineY = 78, kLineW = 900;
    constexpr int kTransHalf = 26;               // 幕が閉じ切るまで
    constexpr int kTransLen = 52;                // 幕の転換の長さ
    constexpr int kPriorityNeed = 2;             // 「後に出した触手が勝つ」を何回見せるか
    constexpr int kPeelRounds = 6;               // 引きはがしを何回成功させるか(数をこなして覚えさせる)
    constexpr int kStakeRespawnWait = 180;       // 取れた杭が復活するまで(3秒)
    constexpr int kPeelRoundWait = kStakeRespawnWait;   // 成功してから次のラウンドが始まるまで(杭の復活と同時にやり直す)
    constexpr int kPeelPopLen = 50;              // 「お見事!」を出している長さ
    constexpr float kPeelNeedPx = 400.0f;        // 引きはがしに必要な杭の距離(本編 kPeelNeedLen と同じ)
    constexpr float kLaunchGoalDist = 150.0f;    // 「飛び出し」で、この距離以上巻き取ってから離す
    constexpr int kReelGoalFrames = 30;          // 「巻き取り」で、巻き取り続けるフレーム数
    constexpr int kFreeTentMoveFrames = 20;      // 「自由練習」で、触手の巻き取りで動くフレーム数(合計)
    constexpr int kOkOutFrames = 14;             // 「OK!」が縮んで消えるまで
    constexpr int kHitDemoLen = 840;             // 当たり判定デモ1周
    constexpr int kHitBossStart = 540;           // ボス本体が横切り始める
    constexpr int kHitBossFrames = 270;          // 横切る長さ(ゆっくり=突進ではない)
    constexpr float kHitBossFromX = 1600.0f, kHitBossToX = -250.0f;   // 全パーツが画面外から画面外へ
    constexpr int kHitNextT = 760;               // ボスが通り抜けるのを見てから「次へ」を出す
    constexpr float kPeelRingMinRatio = 0.35f;   // 耐久が尽きる直前の円の大きさ(最初の半径に対する割合)
    constexpr float kPeelGuideEase = 0.08f;      // 円が広がる速さ(Play_Ui の PeelOffGuide と同じ)
    constexpr int kAutoNextFrames = 420;         // 「OK!」から自動で進むまで(60fpsで7秒)
    constexpr int kAutoNextGaugeStart = 30;      // 自動で進むゲージを出し始める(OK!から)フレーム
    constexpr int kSkipKey = DIK_TAB;            // スキップのキー
    constexpr PadButton kPadSkip = kPadButton4;  // スキップのボタン(スタート)

    // 本編と同じ並び: [0,kAnchorSlots)=背景の杭 / その後ろ=ボス側ターゲット(ネジ)
    constexpr int kAnchorSlots = 3;
    constexpr int kTotal = kAnchorSlots + PeelEditor::kTargetCount;

    // 画像のファイル番号。最後の要素は終了メッセージ(旧チュートリアルの画像と混ざらないよう 31 から)
    const int kFileNo[kStepNum + 1] = { 31, 32, 33, 35, 34, 36, 37 };   // 4番目(引きはがし)=35 / 5番目(自由練習)=34 の画像を使う

    enum Phase { kTalk, kPractice, kEnd };
    enum Step { kStepReel = 1, kStepLaunch = 2, kStepPeel = 3, kStepFree = 4 };

    // 画面座標系(Y下向き)の寸法
    constexpr float kFloorY = 656.0f;
    constexpr float kPlayerHalfW = 32.0f, kPlayerHalfH = 64.0f;
    constexpr int kPlayerSpriteW = 32, kPlayerSpriteH = 64, kAnimFrames = 6, kAnimSpeed = 5;
    constexpr int kPixelScale = 2, kTileSize = 64;
    constexpr int kTentacleSeg = 96, kTentacleSpriteW = 32, kTentacleSpriteH = 64, kTentacleMaxSample = 192;
    constexpr float kTentacleBaseHalfSrc = 8.0f, kTentacleTipHalfSrc = 1.0f;
    constexpr int kTentacleStepRows = 4;
    constexpr float kTentacleStep = 8.0f;
    constexpr float kGateBackX = 96.0f, kGateBackY = 112.0f, kGateSplit = 30.0f;
    constexpr int kGateSpriteW = 64, kGateSpriteH = 192;
    constexpr float kGateHalfW = 32.0f, kGateHalfLen = 96.0f;
    constexpr float kGripRadius = 18.0f, kGripWireHalf = 4.0f, kGripCoilGap = 4.0f, kGripTurns = 1.0f;
    constexpr float kGripMarkSize = 72.0f, kLRMarkSize = 26.0f;
    constexpr int kGripMarkSpriteSize = 64, kLRSpriteSize = 32;
    constexpr float kGravity = 0.8f;
    constexpr unsigned int kTentColor[2] = { 0xFF78BCFF, 0x62E07AFF };   // 0=L(ピンク) 1=R(緑)

    // 操作ボード
    constexpr int kBoardX = 16, kBoardY = 16, kBoardW = 428, kBoardPad = 12, kBoardRowGap = 8;
    constexpr int kBoardKeyGap = 4, kBoardKeyAreaW = 152, kBoardArrowSize = 32;
    constexpr int kBoardLabelW = 200, kBoardLabelH = 40;
    constexpr int kFrameSize = 48, kFrameCorner = 12;

    // 当たり判定デモ
    constexpr float kDemoPlayerX = 300.0f, kDemoPlayerY = 436.0f, kDemoGpY = 240.0f, kDemoEnemyX = 1000.0f;
    constexpr int kDemoEnemyW = 96, kDemoEnemyH = 128, kDemoBulletSprite = 24;
    constexpr float kDemoBulletSpeed = 8.0f, kDemoBarrelDy = 6.0f, kDemoMuzzleDx = 56.0f;
    constexpr float kBulletRadius = 12.0f;

    // 確認画面
    constexpr int kWakabaW = 130, kWakabaH = 290, kWakabaInFrames = 18;
    constexpr float kWakabaY = 85.0f;
    constexpr int kConfirmTextT = 22, kConfirmChoiceT = 32, kConfirmInputT = 40, kConfirmOutFrames = 22;
    constexpr float kConfirmTextY = 470.0f, kConfirmChoiceY = 590.0f, kConfirmYesX = 520.0f, kConfirmNoX = 760.0f;

    // キー/ボタンの識別(お手本・操作ボード用)
    constexpr int kKeyLeft = 1, kKeyRight = 2, kKeyUp = 4, kKeyDown = 8;
    constexpr int kKeyJump = 16, kKeyTentL = 32, kKeyTentR = 64, kKeyRelease = 128;

    // ステップごとの配置(画面座標。Y下向き)
    constexpr Vector2 kGpReel = { 820.0f, 300.0f };        // 1 巻き取り
    constexpr Vector2 kGpLaunch = { 820.0f, 220.0f };      // 2 飛び出し
    constexpr Vector2 kGpSwing1 = { 320.0f, 520.0f };      // 5 自由練習(優先ルール)
    constexpr Vector2 kGpSwing2 = { 560.0f, 230.0f };
    constexpr Vector2 kGpSwing3 = { 800.0f, 520.0f };
    // 開始位置(x=560)から左右に等距離。2本の間は 480px(半径 400px の円からはっきり外に出る)にして、立ったまま両方に届くようにする
    constexpr Vector2 kStakePeelA = { 800.0f, 520.0f };    // 4 引きはがし: 右の杭
    constexpr Vector2 kStakePeelB = { 320.0f, 520.0f };    // 4 引きはがし: 左の杭(Aから480px=円の外)

    struct StepDef { float startX; int count; Vector2 gp[3]; };
    constexpr Vector2 kNone = { 0.0f, 0.0f };
    const StepDef kSteps[kStepNum] = {
        { 200.0f, 0, { kNone, kNone, kNone } },                              // 0 移動・ジャンプ
        { 560.0f, 1, { kGpReel, kNone, kNone } },                            // 1 触手を撃って巻き取る
        { 640.0f, 1, { kGpLaunch, kNone, kNone } },                          // 2 巻き取ってから離して飛び出す
        { 560.0f, 2, { kStakePeelA, kStakePeelB, kNone } },                  // 3 引きはがし(数をこなす)
        { 560.0f, 3, { kGpSwing1, kGpSwing2, kGpSwing3 } },                  // 4 自由に動き回る(後に出した触手が優先)
        { 200.0f, 0, { kNone, kNone, kNone } },                              // 5 当たり判定デモ(本体は隠す)
    };

    // ------------------------------------------------------------------
    // お手本(ghost)・操作ボードの台本
    // ------------------------------------------------------------------
    struct GhostPose {
        Vector2 pos;
        bool faceRight;
        int keys;
        bool tentOn[2];
        Vector2 tentTo[2];
        float tentP[2];
        Vector2 tentTarget[2];
    };
    const int kGhostLoop[kStepNum] = { 240, 240, 300, 280, 260, 1 };
    const int kStepKeyMask[kStepNum] = {
        kKeyLeft | kKeyRight | kKeyJump,
        kKeyUp | kKeyDown | kKeyLeft | kKeyRight | kKeyTentL | kKeyTentR,
        kKeyUp | kKeyDown | kKeyLeft | kKeyRight | kKeyTentL | kKeyTentR,
        kKeyUp | kKeyDown | kKeyLeft | kKeyRight | kKeyTentL | kKeyTentR,
        kKeyUp | kKeyDown | kKeyLeft | kKeyRight | kKeyTentL | kKeyTentR,
        0,
    };

    float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
    float Lerpf(float a, float b, float t) { return a + (b - a) * t; }

    // 手本の動きを計算する。
    void GhostCompute(int step, int t, GhostPose& g) {
        const float gy = kFloorY - kPlayerHalfH;
        const float sx0 = kSteps[step].startX;
        g.pos = { sx0, gy };
        g.faceRight = true;
        g.keys = 0;
        for (int h = 0; h < 2; ++h) { g.tentOn[h] = false; g.tentTo[h] = g.pos; g.tentP[h] = 0.0f; g.tentTarget[h] = g.pos; }
        auto Shot = [&](int h, Vector2 target, int tt, int t0, int t1) {
            if (tt < t0 || tt >= t1) return;
            float p = Clamp01((tt - t0) / 6.0f);
            if (tt > t1 - 5) p = Clamp01((t1 - tt) / 5.0f);
            g.tentOn[h] = true;
            g.tentTo[h].x = Lerpf(g.pos.x, target.x, p);
            g.tentTo[h].y = Lerpf(g.pos.y, target.y, p);
            g.tentP[h] = p;
            g.tentTarget[h] = target;
            };
        switch (step) {
        case 0:
            if (t < 80) { g.pos.x = Lerpf(250.0f, 500.0f, t / 80.0f); g.keys |= kKeyRight; }
            else if (t < 100) { g.pos.x = 500.0f; }
            else if (t < 160) {
                g.pos.x = 500.0f;
                g.pos.y = gy - 140.0f * std::sin(kPi * (t - 100) / 60.0f);
                if (t < 130) g.keys |= kKeyJump;
            }
            else { g.pos.x = Lerpf(500.0f, 250.0f, (t - 160) / 80.0f); g.faceRight = false; g.keys |= kKeyLeft; }
            break;
        case 1: {
            const float dx = kGpReel.x - sx0, dy = kGpReel.y - gy;
            const float dl = std::sqrt(dx * dx + dy * dy);
            if (t >= 15 && t < 135) g.keys |= kKeyUp | kKeyRight;
            if (t >= 30 && t < 135) g.keys |= kKeyTentR;
            if (t >= 45 && t < 100) {
                const float p = Clamp01((t - 45) / 55.0f);
                g.pos.x = Lerpf(sx0, kGpReel.x, p);
                g.pos.y = Lerpf(gy, kGpReel.y, p);
            }
            else if (t >= 135) {
                const float q = Clamp01((t - 135) / 35.0f);
                g.pos.x = kGpReel.x + dx / dl * 90.0f * q;
                g.pos.y = kGpReel.y + dy / dl * 90.0f * q - 40.0f * std::sin(kPi * q);
            }
            Shot(1, kGpReel, t, 30, 150);
            break;
        }
        case 2:
            if (t >= 15 && t < 72) g.keys |= kKeyUp | kKeyRight;
            if (t >= 30 && t < 72) g.keys |= kKeyTentR;
            if (t >= 42) {
                const float p = Clamp01((t - 42) / 30.0f) * 0.5f;
                const float q = Clamp01((t - 72) / 28.0f);
                g.pos.x = Lerpf(sx0, kGpLaunch.x, p) + 95.0f * q;
                g.pos.y = Lerpf(gy, kGpLaunch.y, p) - 70.0f * std::sin(kPi * q);
            }
            Shot(1, kGpLaunch, t, 30, 82);
            break;
        case kStepFree: {
            // 左の杭→右の杭の順につかみ、両方押したまま引き合う。後に出した右が勝ち、先の左は外れる
            const Vector2 s1 = kGpSwing1, s3 = kGpSwing3;
            const Vector2 nearL = { s1.x + 130.0f, s1.y + 50.0f };
            const Vector2 nearR = { s3.x - 130.0f, s3.y + 50.0f };
            if (t >= 20 && t < 70) g.keys |= kKeyUp | kKeyLeft;
            if (t >= 75 && t < 170) g.keys |= kKeyUp | kKeyRight;
            if (t >= 20 && t < 170) g.keys |= kKeyTentL;
            if (t >= 75 && t < 170) g.keys |= kKeyTentR;
            if (t >= 30 && t < 75) {
                const float p = Clamp01((t - 30) / 45.0f);
                g.pos = { Lerpf(sx0, nearL.x, p), Lerpf(gy, nearL.y, p) };
            }
            else if (t >= 75 && t < 170) {
                const float p = Clamp01((t - 90) / 80.0f);
                g.pos = { Lerpf(nearL.x, nearR.x, p), Lerpf(nearL.y, nearR.y, p) };
            }
            else if (t >= 170) {
                const float p = Clamp01((t - 190) / 60.0f);
                g.pos = { Lerpf(nearR.x, sx0, p), Lerpf(nearR.y, gy, p) };
                g.faceRight = false;
            }
            else g.pos = { sx0, gy };
            Shot(0, s1, t, 20, 125);       // 先に出した左は途中で外れる
            Shot(1, s3, t, 75, 175);
            break;
        }
        case kStepPeel: {
            // 立ったまま左右の杭を続けてつかみ、Bを巻き続ける。Aの縄が張って止まると、Aが抜ける
            const Vector2 pullP = { sx0 + (kStakePeelA.x - sx0) * 0.12f, gy + (kStakePeelA.y - gy) * 0.12f };
            if (t >= 10 && t < 30) g.keys |= kKeyUp | kKeyRight;
            if (t >= 20 && t < 200) g.keys |= kKeyTentL;
            if (t >= 40 && t < 200) g.keys |= kKeyUp | kKeyLeft;
            if (t >= 50 && t < 200) g.keys |= kKeyTentR;
            if (t >= 40 && t < 200) {
                const float p = Clamp01((t - 40) / 40.0f);
                g.pos = { Lerpf(sx0, pullP.x, p), Lerpf(gy, pullP.y, p) };
            }
            else if (t >= 200) {
                const float p = Clamp01((t - 200) / 60.0f);
                g.pos = { Lerpf(pullP.x, sx0, p), Lerpf(pullP.y, gy, p) };
                g.faceRight = false;
            }
            Shot(0, kStakePeelA, t, 20, 200);
            Shot(1, kStakePeelB, t, 50, 200);
            break;
        }
        default: break;
        }
    }

    // 操作パネルのキー
    struct KeyLayout { const char* file; int mask; int dik; int w; int h; };
    const KeyLayout kKeyLayout[8] = {
        { "Q", kKeyTentL, DIK_Q, 48, 48 }, { "W", kKeyUp, DIK_W, 48, 48 }, { "E", kKeyTentR, DIK_E, 48, 48 },
        { "A", kKeyLeft, DIK_A, 48, 48 }, { "S", kKeyDown, DIK_S, 48, 48 }, { "D", kKeyRight, DIK_D, 48, 48 },
        { "SPACE", kKeyJump, DIK_SPACE, 150, 48 }, { "SHIFT", kKeyRelease, DIK_LSHIFT, 150, 48 },
    };
    // コントローラー: 本編の割り当て(ジャンプ=X(12)、解除=A(10))に合わせてA/Xの意味を入れ替えている
    struct PadLayout { const char* file; int mask; int pad; };
    const PadLayout kPadLayout[5] = {
        { "L", kKeyTentL, 8 }, { "R", kKeyTentR, 9 },
        { "STICK", kKeyLeft | kKeyRight | kKeyUp | kKeyDown, -1 },
        { "A", kKeyJump, 10 }, { "X", kKeyRelease, 12 },
    };
    const int kLabelMask[4] = { kKeyTentL | kKeyTentR, kKeyLeft | kKeyRight | kKeyUp | kKeyDown, kKeyJump, kKeyRelease };

    // ------------------------------------------------------------------
    // 画像
    // ------------------------------------------------------------------
    struct Line { int tex; int rows; };

    bool loaded = false;
    int texWall = -1, texCurtainBg = -1, texFloor = -1, texMsgBox = -1;
    int texOk = -1, texNext = -1, texNextPad = -1, texTry = -1, texWipe = -1, texComplete = -1;
    int texSkipKey = -1, texSkipPad = -1, texBtnB = -1;
    int texFrame = -1, texArrow = -1, texPad = -1, texGhostLabel = -1;
    int texHitBody = -1, texHitRing = -1, texBullet = -1, texEnemy = -1, texPopHit = -1, texPopThrough = -1;
    int texPeelNow = -1, texPeelNeed = -1, texPeelSlash = -1, texPeelPx = -1;
    int texWakabaL = -1, texWakabaR = -1, texConfirmText = -1, texChoiceYes = -1, texChoiceNo = -1, texCursor = -1;
    int texOkBurst = -1, texOkSpark = -1, texPeelNice = -1, texStampOn = -1, texStampOff = -1;   // 「OK!」演出・引きはがしの回数表示
    int texPriNice = -1, texBadgeFirst = -1, texBadgeSecond = -1;   // 優先ルール練習の表示
    int freeHintTex[3] = { -1, -1, -1 };
    int peelFlowTex[3] = { -1, -1, -1 };
    int texGripMark = -1, texLR = -1, texBlock = -1, texStake = -1, texNumber = -1;
    int hitCapTex[3] = { -1, -1, -1 };
    int texHitBossCap = -1, texPeelOutHint = -1, texPeelOutMark = -1, texGoalFree = -1;
    int peelGuideTex[6] = { -1, -1, -1, -1, -1, -1 };
    int keyTex[8] = {};
    int padKeyTex[5] = {};
    int labelTex[2][4] = {};
    int stepTex[kStepNum] = {};
    int goalTex[kStepNum] = {};
    Line lines[2][kStepNum + 1][kLineMax] = {};   // [0]=キーボード [1]=コントローラー
    int lineCount[kStepNum + 1] = {};

    // PNGの高さを読む(セリフの行数を求める)
    int ReadPngHeight(const char* path) {
        FILE* f = nullptr;
        fopen_s(&f, path, "rb");
        if (!f) return 0;
        unsigned char head[24];
        const size_t n = fread(head, 1, sizeof(head), f);
        fclose(f);
        if (n < sizeof(head)) return 0;
        return (head[20] << 24) | (head[21] << 16) | (head[22] << 8) | head[23];
    }

    void LoadAssets() {
        if (loaded) return;
        loaded = true;
        const char* dir = "./resources/tutorial/";
        char path[160];
        auto Tex = [&](const char* name) {
            std::snprintf(path, sizeof(path), "%s%s", dir, name);
            return Novice::LoadTexture(path);
            };
        texWall = Tex("stage/stage_wall.png");
        texCurtainBg = Tex("stage/stage_curtain.png");
        texFloor = Tex("stage/stage_floor.png");
        texMsgBox = Tex("stage/stage_msgbox.png");
        texFrame = Tex("stage/stage_frame.png");
        texArrow = Tex("stage/stage_arrow.png");
        texPad = Tex("stage/stage_pad.png");
        texOk = Tex("ok_banner.png");                 // 256x256(中心に帯)
        texOkBurst = Tex("ok_burst.png");             // 256x256 放射状の光
        texOkSpark = Tex("ok_spark.png");             // 64x64 きらめき
        texPeelNice = Tex("peel_nice.png");           // 256x256 「お見事!」
        texPriNice = Tex("pri_nice.png");             // 256x256 「後が勝ち!」
        texBadgeFirst = Tex("ui/badge_first.png");    // 190x40 「先に出した触手」
        texBadgeSecond = Tex("ui/badge_second.png");  // 190x40 「後に出した触手(優先)」
        for (int i = 0; i < 3; ++i) {
            char n[48];
            std::snprintf(n, sizeof(n), "ui/free_hint_%d.png", i + 1); freeHintTex[i] = Tex(n);   // 460x40
            std::snprintf(n, sizeof(n), "ui/peel_flow_%d.png", i + 1); peelFlowTex[i] = Tex(n);   // 250x44
        }
        texStampOn = Tex("peel_stamp_on.png");        // 64x64 引きはがし成功の印
        texStampOff = Tex("peel_stamp_off.png");      // 64x64 まだの印
        texNext = Tex("prompt_next.png");
        texNextPad = Tex("prompt_next_pad.png");
        texTry = Tex("prompt_try.png");
        texWipe = Tex("curtain.png");
        texComplete = Tex("ui/tutorial_complete.png");
        texSkipKey = Tex("ui/skip_key.png");          // 330x64 「SKIP: TAB」
        texSkipPad = Tex("ui/skip_pad.png");          // 330x64 「SKIP: (START)」
        texBtnB = Tex("ui/btn_b.png");                // 48x48 セリフ窓右下のBボタン
        texGhostLabel = Tex("ghost_label.png");
        // 追加画像
        texHitBossCap = Tex("hit_cap_boss.png");           // 620x72
        texPeelOutHint = Tex("ui/peel_outside_hint.png");  // 620x56
        texPeelOutMark = Tex("ui/peel_outside_mark.png");  // 160x40
        texGoalFree = Tex("goal_free_move.png");           // 640x52
        texHitBody = Tex("hit_body.png");
        texHitRing = Tex("hit_ring.png");
        texBullet = Tex("hit_bullet.png");
        texEnemy = Tex("hit_enemy.png");
        texPopHit = Tex("hit_pop_hit.png");
        texPopThrough = Tex("hit_pop_through.png");
        texPeelNow = Tex("peel_now.png");
        texPeelNeed = Tex("peel_need.png");
        texPeelSlash = Tex("peel_slash.png");
        texPeelPx = Tex("peel_px.png");
        texWakabaL = Tex("wakaba_l.png");
        texWakabaR = Tex("wakaba_r.png");
        texConfirmText = Tex("confirm_text.png");
        texChoiceYes = Tex("choice_yes.png");
        texChoiceNo = Tex("choice_no.png");
        texCursor = Tex("confirm_cursor.png");
        const char* peelGuide[6] = { "ui/guide_peel_1.png", "ui/guide_peel_2_L.png", "ui/guide_peel_2_R.png",
                                     "ui/guide_peel_2_Q.png", "ui/guide_peel_2_E.png", "ui/guide_peel_3.png" };
        for (int i = 0; i < 6; ++i) peelGuideTex[i] = Tex(peelGuide[i]);
        for (int i = 0; i < 3; ++i) { char n[32]; std::snprintf(n, sizeof(n), "hit_cap_%d.png", i + 1); hitCapTex[i] = Tex(n); }
        for (int i = 0; i < 8; ++i) { char n[48]; std::snprintf(n, sizeof(n), "key_%s.png", kKeyLayout[i].file); keyTex[i] = Tex(n); }
        for (int i = 0; i < 5; ++i) { char n[48]; std::snprintf(n, sizeof(n), "pad_%s.png", kPadLayout[i].file); padKeyTex[i] = Tex(n); }
        labelTex[0][0] = Tex("label_tent.png");  labelTex[0][1] = Tex("label_move.png");
        labelTex[0][2] = Tex("label_jump.png");  labelTex[0][3] = Tex("label_release.png");
        labelTex[1][0] = Tex("label_tent_pad.png");
        labelTex[1][1] = labelTex[0][1]; labelTex[1][2] = labelTex[0][2]; labelTex[1][3] = labelTex[0][3];

        // 本編側と共通の画像(プレイヤーの絵・触手・ゲートは AssetEditor のものを描画時に使う)
        const char* sample = "./resources/texture/player/video_sample/";
        auto Sample = [&](const char* name) { std::snprintf(path, sizeof(path), "%s%s", sample, name); return TextureLoad::Optional(path); };
        texGripMark = Sample("grip_mark.png");
        texLR = Sample("ui_lr.png");
        texBlock = Sample("chip_block.png");
        texStake = Sample("chip_grip.png");
        texNumber = Sample("ui_number.png");

        for (int i = 0; i < kStepNum; ++i) {
            char n1[48], n2[48];
            std::snprintf(n1, sizeof(n1), "step_%02d.png", kFileNo[i]);
            std::snprintf(n2, sizeof(n2), "goal_%02d.png", kFileNo[i]);
            stepTex[i] = Tex(n1);
            goalTex[i] = Tex(n2);
        }
        for (int s = 0; s <= kStepNum; ++s) {
            lineCount[s] = 0;
            for (int l = 0; l < kLineMax; ++l) {
                char pk[160], pp[160];
                std::snprintf(pk, sizeof(pk), "%slines/line_%02d_%02d_k.png", dir, kFileNo[s], l + 1);
                std::snprintf(pp, sizeof(pp), "%slines/line_%02d_%02d_p.png", dir, kFileNo[s], l + 1);
                lines[0][s][l].rows = ReadPngHeight(pk) / kLineRowH;
                lines[0][s][l].tex = lines[0][s][l].rows > 0 ? Novice::LoadTexture(pk) : -1;
                lines[1][s][l] = lines[0][s][l];                 // コントローラー用が無ければキーボード用を使う
                const int padRows = ReadPngHeight(pp) / kLineRowH;
                if (padRows > 0) { lines[1][s][l].rows = padRows; lines[1][s][l].tex = Novice::LoadTexture(pp); }
                if (lines[0][s][l].tex >= 0) lineCount[s] = l + 1;
            }
            if (lineCount[s] == 0) lineCount[s] = 1;             // 止まらないように
        }
    }

    // ------------------------------------------------------------------
    // 状態
    // ------------------------------------------------------------------
    char curKeys[256] = {};
    char preKeys[256] = {};
    bool preNextHold = false;
    bool isPadMode = false;
    bool preSkipHold = false;
    int stakeRespawnT[kAnchorSlots] = { -1, -1, -1 };   // 取れた杭の復活までの残りフレーム(-1=待っていない)
    bool finished = false;             // チュートリアル終了(Story側が IsFinished() を見て次へ進む)
    int frameCount = 0;
    float padX = 0.0f, padY = 0.0f;    // 左スティック(上が-、画面基準)

    // 最初の「はい/いいえ」確認画面
    bool inConfirm = true;
    int cT = 0, cChoice = 0, cDecided = -1, cOutT = 0;
    float cCursorX = kConfirmYesX;
    bool cPreStick = false, cPreDecide = true;

    // 配置(ワールド座標。Y上向き)
    Vector2 anchors[kAnchorSlots] = {};
    bool anchorOn[kAnchorSlots] = {};
    // 進行
    int step = 0, phase = kTalk, line = 0, timer = 0;
    int msgOpenT = 0, lineRevealT = 0, practiceT = 0, okT = -1;
    int transT = -1, transNext = 0;
    bool goalDone = false;

    // 達成イベント
    bool evMoved, evJumped, evReeled, evReelLaunch;
    int moveFrames = 0;
    int tentMoveFrames = 0;            // 触手の巻き取りで動いたフレーム数
    int reelFrames = 0;                // 巻き取っているフレーム数
    float reelDist = 0.0f;             // いまの巻き取りで進んだ距離(目安)
    int peelCount = 0;                 // 引きはがしの成功回数
    int peelWait = 0;                  // 成功してから次のラウンドまでの待ち
    int peelPopT = -1;                 // 「お見事!」の経過フレーム(-1=出していない)
    int heldIdx[2] = { -1, -1 };       // 各手が掴んでいる杭(-1=なし)
    int priorityCount = 0;             // 「後に出した触手が勝つ」を見た回数
    int priPopT = -1;                  // 「後が勝ち!」の経過フレーム(-1=出していない)
    int grabOrder[2] = { 0, 0 };       // 掴んだ順(大きいほど後)
    int grabCounter = 0;
    int prevGrip[2] = { -1, -1 };
    bool wasReeling[2] = { false, false };
    const Vector2 kHidden = { 100000.0f, 100000.0f };
    // ネジの円(手ごと)。t: 0=閉じている 1=広がり切った
    float peelRingT[2] = { 0.0f, 0.0f };
    Vector2 peelRingPos[2] = {};      // 画面座標
    float stakeWear[kAnchorSlots] = {};   // 杭の消耗(0=新品 1=耐久切れ)
    int peelRingStake[2] = { -1, -1 };    // 円の中心にしている杭

    Vector2 ToScr(Vector2 w) { return { w.x, 720.0f - w.y }; }
    int RoundPx(float v) { return static_cast<int>(std::floor(v + 0.5f)); }
    float EaseOutBack(float t) {
        if (t <= 0.0f) return 0.0f;
        if (t >= 1.0f) return 1.0f;
        const float c1 = 1.70158f, c3 = c1 + 1.0f, u = t - 1.0f;
        return 1.0f + c3 * u * u * u + c1 * u * u;
    }
    float EaseOutElastic(float t) {
        if (t <= 0.0f) return 0.0f;
        if (t >= 1.0f) return 1.0f;
        return std::pow(2.0f, -10.0f * t) * std::sin((t * 10.0f - 0.75f) * (2.0f * kPi / 3.0f)) + 1.0f;
    }

    // ------------------------------------------------------------------
    // 描画ヘルパー(画面座標)
    // ------------------------------------------------------------------
    // 中心を基準に拡大して描く
    void DrawSpr(int tex, float cx, float cy, int sw, int sh, float sx, float sy, unsigned int col) {
        if (sx <= 0.001f || sy <= 0.001f || tex < 0) return;
        const float hw = sw * 0.5f * sx, hh = sh * 0.5f * sy;
        GameViewport::DrawQuad(int(cx - hw), int(cy - hh), int(cx + hw), int(cy - hh),
            int(cx - hw), int(cy + hh), int(cx + hw), int(cy + hh), 0, 0, sw, sh, tex, col);
    }
    void DrawRotSprite(int tex, float cx, float cy, float size, float ang, int srcX, int srcY, int srcW, int srcH, unsigned int col) {
        if (tex < 0) return;
        const float half = size * 0.5f, c = std::cos(ang), sn = std::sin(ang);
        GameViewport::DrawQuad(
            RoundPx(cx + (-half) * c - (-half) * sn), RoundPx(cy + (-half) * sn + (-half) * c),
            RoundPx(cx + half * c - (-half) * sn), RoundPx(cy + half * sn + (-half) * c),
            RoundPx(cx + (-half) * c - half * sn), RoundPx(cy + (-half) * sn + half * c),
            RoundPx(cx + half * c - half * sn), RoundPx(cy + half * sn + half * c),
            srcX, srcY, srcW, srcH, tex, col);
    }
    void DrawLRBadge(int setIdx, float cx, float cy, float size, unsigned int col) {
        DrawRotSprite(texLR, cx, cy, size, 0.0f, setIdx * kLRSpriteSize, 0, kLRSpriteSize, kLRSpriteSize, col);
    }
    void DrawDashRing(float cx, float cy, float r, float rot, unsigned int col) {
        const int dashN = 16;
        for (int i = 0; i < dashN; ++i) {
            const float a0 = rot + i * (2.0f * kPi / dashN);
            const float a1 = a0 + (2.0f * kPi / dashN) * 0.55f;
            for (int th = 0; th < 2; ++th) {
                const float rr = r + th;
                GameViewport::DrawStrip(RoundPx(cx + std::cos(a0) * rr), RoundPx(cy + std::sin(a0) * rr),
                    RoundPx(cx + std::cos(a1) * rr), RoundPx(cy + std::sin(a1) * rr), col);
            }
        }
    }
    void DrawCurtain(float cover) {
        const int cw = static_cast<int>(1280 * 0.5f * cover) + (cover > 0.98f ? 2 : 0);
        if (cw <= 0) return;
        GameViewport::DrawQuad(cw - 640, 0, cw, 0, cw - 640, 720, cw, 720, 0, 0, 640, 720, texWipe, 0xFFFFFFFF);
        GameViewport::DrawQuad(1280 - cw + 640, 0, 1280 - cw, 0, 1280 - cw + 640, 720, 1280 - cw, 720, 0, 0, 640, 720, texWipe, 0xFFFFFFFF);
    }
    void DrawFrame9(int x, int y, int w, int h, unsigned int col) {
        const int c = kFrameCorner, s = kFrameSize;
        const int dx[4] = { x, x + c, x + w - c, x + w };
        const int dy[4] = { y, y + c, y + h - c, y + h };
        const int sx[4] = { 0, c, s - c, s };
        for (int j = 0; j < 3; ++j) for (int i = 0; i < 3; ++i)
            GameViewport::DrawQuad(dx[i], dy[j], dx[i + 1], dy[j], dx[i], dy[j + 1], dx[i + 1], dy[j + 1],
                sx[i], sx[j], sx[i + 1] - sx[i], sx[j + 1] - sx[j], texFrame, col);
    }
    int NumberWidth(int value, int scale) {
        char nb[16]; std::snprintf(nb, sizeof(nb), "%d", value);
        return static_cast<int>(std::strlen(nb)) * 7 * scale;
    }
    int DrawNumber(int value, int x, int y, int scale, unsigned int col) {
        char nb[16]; std::snprintf(nb, sizeof(nb), "%d", value);
        const int n = static_cast<int>(std::strlen(nb));
        for (int i = 0; i < n; ++i) {
            const int d = nb[i] - '0', nx = x + i * 7 * scale;
            GameViewport::DrawQuad(nx, y, nx + 7 * scale, y, nx, y + 9 * scale, nx + 7 * scale, y + 9 * scale, d * 7, 0, 7, 9, texNumber, col);
        }
        return n * 7 * scale;
    }
    // 引き剥がしの距離表示(now<0なら「必要」だけ)。いまは使っていない
    [[maybe_unused]] void DrawPeelGauge(int cx, int cy, int now, int need, bool isOk) {
        const int sc = 2, labelH = 36, nowW = 64, needW = 104, slashW = 24, pxW = 36;
        const bool withNow = now >= 0;
        int total = needW + NumberWidth(need, sc) + 2 + pxW;
        if (withNow) total += nowW + NumberWidth(now, sc) + 4 + slashW;
        int x = cx - total / 2;
        DrawFrame9(x - 12, cy - labelH / 2 - 6, total + 24, labelH + 12, 0xFFFFFFFF);
        const int numY = cy - 9 * sc / 2;
        auto PutLabel = [&](int tex, int w) {
            GameViewport::DrawQuad(x, cy - labelH / 2, x + w, cy - labelH / 2, x, cy + labelH / 2, x + w, cy + labelH / 2, 0, 0, w, labelH, tex, 0xFFFFFFFF);
            x += w;
            };
        if (withNow) {
            PutLabel(texPeelNow, nowW);
            x += DrawNumber(now, x, numY, sc, isOk ? 0x80FF80FFu : 0xFF8080FFu) + 4;
            PutLabel(texPeelSlash, slashW);
        }
        PutLabel(texPeelNeed, needW);
        x += DrawNumber(need, x, numY, sc, 0xFFFFFFFF) + 2;
        PutLabel(texPeelPx, pxW);
    }

    // 触手の曲線を画像で描く(お手本・デモ用。本物の触手は ExactPlayerBattle が描く)
    void DrawTentacleCurve(const Vector2* path, float len, unsigned int tentCol) {
        const int tentacleTex = AssetEditor::Handle(AssetEditor::Tentacle);
        if (len < 2.0f || tentacleTex < 0) return;
        float widthRate = len / 80.0f;
        if (widthRate > 1.0f) widthRate = 1.0f;
        float sampleX[kTentacleMaxSample], sampleY[kTentacleMaxSample];
        int sampleCount = 1;
        sampleX[0] = path[0].x; sampleY[0] = path[0].y;
        float pathLen = 0.0f, need = kTentacleStep;
        for (int i = 0; i < kTentacleSeg; ++i) {
            const float ax = path[i].x, ay = path[i].y, bx = path[i + 1].x, by = path[i + 1].y;
            const float segLen = std::sqrt((bx - ax) * (bx - ax) + (by - ay) * (by - ay));
            pathLen += segLen;
            float used = 0.0f;
            while (segLen - used >= need && sampleCount < kTentacleMaxSample - 2) {
                used += need;
                sampleX[sampleCount] = ax + (bx - ax) * (used / segLen);
                sampleY[sampleCount] = ay + (by - ay) * (used / segLen);
                ++sampleCount;
                need = kTentacleStep;
            }
            need -= segLen - used;
        }
        int lastRows = static_cast<int>((kTentacleStep - need) / kPixelScale + 0.5f);
        if (lastRows > kTentacleStepRows) lastRows = kTentacleStepRows;
        int stepCount = sampleCount - 1;
        if (lastRows >= 1) {
            sampleX[sampleCount] = path[kTentacleSeg].x; sampleY[sampleCount] = path[kTentacleSeg].y;
            ++sampleCount; ++stepCount;
        }
        float perpX[kTentacleMaxSample], perpY[kTentacleMaxSample], halfSrcF[kTentacleMaxSample];
        for (int n = 0; n < sampleCount; ++n) {
            const int prev = n > 0 ? n - 1 : 0, next = n + 1 < sampleCount ? n + 1 : sampleCount - 1;
            float vx = sampleX[next] - sampleX[prev], vy = sampleY[next] - sampleY[prev];
            float vl = std::sqrt(vx * vx + vy * vy);
            if (vl < 0.001f) { vx = 1.0f; vy = 0.0f; vl = 1.0f; }
            perpX[n] = -vy / vl; perpY[n] = vx / vl;
            float t = pathLen > 1.0f ? (n * kTentacleStep) / pathLen : 1.0f;
            if (t > 1.0f) t = 1.0f;
            float h = (kTentacleBaseHalfSrc * (1.0f - t) + kTentacleTipHalfSrc * t) * widthRate;
            if (h < 1.0f) h = 1.0f;
            halfSrcF[n] = h;
        }
        for (int n = 0; n < stepCount; ++n) {
            const float wTop = halfSrcF[n] * kPixelScale, wBot = halfSrcF[n + 1] * kPixelScale;
            int halfSrc = static_cast<int>((halfSrcF[n] + halfSrcF[n + 1]) * 0.5f + 0.5f);
            if (halfSrc < 1) halfSrc = 1;
            const int srcHalfW = halfSrc * kPixelScale;
            const int srcY = (n * kTentacleStepRows * kPixelScale) % kTentacleSpriteH;
            int rows = kTentacleStepRows;
            if (n == stepCount - 1 && lastRows >= 1) rows = lastRows;
            const int srcRows = rows * kPixelScale;
            const float cx0 = sampleX[n], cy0 = sampleY[n], cx1 = sampleX[n + 1], cy1 = sampleY[n + 1];
            GameViewport::DrawQuad(RoundPx(cx0 - perpX[n] * wTop), RoundPx(cy0 - perpY[n] * wTop), RoundPx(cx0), RoundPx(cy0),
                RoundPx(cx1 - perpX[n + 1] * wBot), RoundPx(cy1 - perpY[n + 1] * wBot), RoundPx(cx1), RoundPx(cy1),
                0, srcY, srcHalfW, srcRows, tentacleTex, tentCol);
            GameViewport::DrawQuad(RoundPx(cx0), RoundPx(cy0), RoundPx(cx0 + perpX[n] * wTop), RoundPx(cy0 + perpY[n] * wTop),
                RoundPx(cx1), RoundPx(cy1), RoundPx(cx1 + perpX[n + 1] * wBot), RoundPx(cy1 + perpY[n + 1] * wBot),
                kTentacleSpriteW - srcHalfW, srcY, srcHalfW, srcRows, tentacleTex, tentCol);
        }
    }

    Vector2 GateOffsetFor(int setIdx, float dx, float dy) {
        const float side = setIdx == 0 ? -1.0f : 1.0f;
        return { -dx * kGateBackX - dy * side * kGateSplit, -dy * kGateBackY + dx * side * kGateSplit };
    }

    // 触手の経路(ゲート→先端)。p<1は飛んでいる途中、p>=1は杭に巻き付いた形(本編と共通の GripPathMath)
    void MakeTentaclePath(int h, Vector2 base, Vector2 target, float p, Vector2* out, float& outLen, Vector2& outGate, Vector2& outDir) {
        float dx = target.x - base.x, dy = target.y - base.y;
        float dl = std::sqrt(dx * dx + dy * dy);
        if (dl < 0.001f) { dx = 1.0f; dy = 0.0f; dl = 1.0f; }
        outDir = { dx / dl, dy / dl };
        const Vector2 gOff = GateOffsetFor(h, outDir.x, outDir.y);
        outGate = { base.x + gOff.x, base.y + gOff.y };
        if (p < 1.0f) {
            const float tx = base.x + dx * p - outGate.x, ty = base.y + dy * p - outGate.y;
            float tl = std::sqrt(tx * tx + ty * ty);
            if (tl < 0.001f) tl = 0.001f;
            outLen = tl;
            for (int i = 0; i <= kTentacleSeg; ++i) {
                const float u = static_cast<float>(i) / kTentacleSeg;
                const float side = std::sin(frameCount * 0.3f + u * 8.0f) * 5.0f * std::sin(kPi * u);
                out[i] = { outGate.x + tx * u - (ty / tl) * side, outGate.y + ty * u + (tx / tl) * side };
            }
            return;
        }
        GripPathMath::Path<Vector2> gp;
        GripPathMath::Build(outGate, target, outDir.x >= 0.0f ? 1.0f : -1.0f, gp, kGripRadius, kGripWireHalf, kGripTurns, kGripCoilGap, kPi);
        outLen = gp.total;
        for (int i = 0; i <= kTentacleSeg; ++i) out[i] = GripPathMath::Point(gp, gp.total * static_cast<float>(i) / kTentacleSeg);
    }

    void DrawGateAt(Vector2 gpos, Vector2 dir, float open, unsigned int col) {
        const int gateTex = AssetEditor::Handle(AssetEditor::Gate);
        if (gateTex < 0) return;
        const float gbx = -dir.y, gby = dir.x;
        const float hw = kGateHalfW * (0.3f + 0.7f * open), hh = kGateHalfLen * open;
        GameViewport::DrawQuad(
            int(gpos.x - dir.x * hw - gbx * hh), int(gpos.y - dir.y * hw - gby * hh),
            int(gpos.x + dir.x * hw - gbx * hh), int(gpos.y + dir.y * hw - gby * hh),
            int(gpos.x - dir.x * hw + gbx * hh), int(gpos.y - dir.y * hw + gby * hh),
            int(gpos.x + dir.x * hw + gbx * hh), int(gpos.y + dir.y * hw + gby * hh),
            0, 0, kGateSpriteW, kGateSpriteH, gateTex, col);
    }

    void DrawBodyAnim(float cx, float cy, bool faceRight, int tex, int frame, unsigned int col) {
        if (tex < 0) return;
        // 本編(ExactPlayerBattle)と同じ: セルサイズと表示倍率はAssetEditorの設定を使い、足元を固定する
        const AssetEditor::Slot slot = AssetEditor::PlayerSlotForHandle(tex);
        const AssetEditor::FrameSource fs = AssetEditor::GetFrame(slot, frame);
        const float sc = AssetEditor::Scale(slot);
        const float hw = fs.w * sc * 0.5f;
        const float sideX = faceRight ? hw : -hw;
        const float bottom = cy + kPlayerHalfH;
        const float top = bottom - fs.h * sc;
        GameViewport::DrawQuad(RoundPx(cx - sideX), RoundPx(top), RoundPx(cx + sideX), RoundPx(top),
            RoundPx(cx - sideX), RoundPx(bottom), RoundPx(cx + sideX), RoundPx(bottom),
            fs.x, fs.y, fs.w, fs.h, tex, col);
    }

    // ------------------------------------------------------------------
    // ステップの最初の状態にする
    // ------------------------------------------------------------------
    // 引きはがした瞬間の「どぉーん!」。pos は杭のワールド座標
    void PlayPeelImpact(Vector2 pos) {
        CreatePeelOffBackground();                          // 画面全体の集中演出
        CreatePeelOffEffect(pos, TypeDrawEffect::Obj);
        CreateExplosionEffect(pos, TypeDrawEffect::Obj);    // 爆発(爆発音もここで鳴る)
        for (int i = 0; i < 9; ++i)                         // 破片(大・中・小を3個ずつ)
            CreatePieceEffect(pos, WHITE, static_cast<TypePieceEffect>(i % 3), TypeDrawEffect::Obj);
        TriggerHitStopEffect(0);                            // 0=本編と同じ標準の長さ
        ShakeCamera(9.0f, 13);
    }

    void SetupStep(int s) {
        step = s; phase = kTalk; line = 0; timer = 0; goalDone = false;
        msgOpenT = 0; lineRevealT = 0; practiceT = 0; okT = -1;
        evMoved = evJumped = evReeled = evReelLaunch = false;
        moveFrames = 0; tentMoveFrames = 0; reelFrames = 0; reelDist = 0.0f;
        priorityCount = 0; priPopT = -1; grabOrder[0] = grabOrder[1] = 0; grabCounter = 0;
        peelCount = 0; peelWait = 0; peelPopT = -1;
        for (int h = 0; h < 2; ++h) { prevGrip[h] = -1; wasReeling[h] = false; heldIdx[h] = -1; }
        for (int i = 0; i < kAnchorSlots; ++i) stakeRespawnT[i] = -1;
        peelRingT[0] = peelRingT[1] = 0.0f;
        peelRingStake[0] = peelRingStake[1] = -1;
        for (int i = 0; i < kAnchorSlots; ++i) stakeWear[i] = 0.0f;

        const StepDef& d = kSteps[s];
        ExactPlayerBattle::SetStartX(d.startX);        // 開始位置
        ExactPlayerBattle::Reset();

        for (int i = 0; i < kAnchorSlots; ++i) anchorOn[i] = false;
        for (int i = 0; i < d.count && i < kAnchorSlots; ++i) {
            anchors[i] = { d.gp[i].x, 720.0f - d.gp[i].y };   // 画面座標 → ワールド座標
            anchorOn[i] = true;
        }
    }

    // 引きはがしの練習: 1回成功したら最初の位置・杭の状態に戻して、もう一度
    void ResetPeelRound() {
        ExactPlayerBattle::SetStartX(kSteps[kStepPeel].startX);
        ExactPlayerBattle::Reset();                    // プレイヤー・触手・杭の耐久/外れ状態を最初に戻す
        for (int h = 0; h < 2; ++h) { prevGrip[h] = -1; wasReeling[h] = false; heldIdx[h] = -1; }
        for (int i = 0; i < kAnchorSlots; ++i) { stakeRespawnT[i] = -1; stakeWear[i] = 0.0f; }
    }

    // スナップショットから達成状況を調べる(tentHold: 各触手のボタンを押しているか)
    void EvaluateEvents(const ExactPlayerBattle::Snapshot& snap, const bool* tentHold) {
        bool grip[2];
        bool anyPulling = false;
        for (int h = 0; h < 2; ++h) grip[h] = snap.handGripIndex[h] >= 0;

        // 後に出した触手が勝つ: 前のフレームは両方掴んでいたのに、先に掛けた方だけが外れた(ボタンは押したまま)
        if (prevGrip[0] >= 0 && prevGrip[1] >= 0) {
            const int older = grabOrder[0] < grabOrder[1] ? 0 : 1, newer = 1 - older;
            if (!grip[older] && grip[newer] && tentHold[older] && phase == kPractice) {
                ++priorityCount;
                priPopT = 0;
            }
        }

        for (int h = 0; h < 2; ++h) {
            const int idx = snap.handGripIndex[h];
            heldIdx[h] = idx;
            if (snap.handPulling[h]) anyPulling = true;
            if (grip[h] && idx != prevGrip[h]) { grabOrder[h] = ++grabCounter; reelDist = 0.0f; }   // 新しく掴んだ
            if (snap.releasedGrip[h] >= 0) {
                // 巻き取りの途中で離して、十分な距離を巻き取っていた → 飛び出し成功
                if (wasReeling[h] && reelDist >= kLaunchGoalDist) evReelLaunch = true;
                reelDist = 0.0f;
            }
            wasReeling[h] = snap.handPulling[h];
            prevGrip[h] = idx;
        }
        if (anyPulling) {
            ++reelFrames;
            reelDist += std::sqrt(snap.velocity.x * snap.velocity.x + snap.velocity.y * snap.velocity.y);
        }
        else if (!(grip[0] || grip[1])) {
            reelFrames = 0;
        }
        if (reelFrames >= kReelGoalFrames) evReeled = true;

        if (std::fabs(snap.velocity.x) > 1.0f) ++moveFrames;
        if (moveFrames >= 40) evMoved = true;
        // 歩き・ジャンプだけでは増えない。触手が巻き取っていて、実際に体が動いている時だけ数える
        if (anyPulling && std::sqrt(snap.velocity.x * snap.velocity.x + snap.velocity.y * snap.velocity.y) > 1.0f) ++tentMoveFrames;
        if (snap.velocity.y > 10.0f) evJumped = true;                         // ワールドは上が+

        // 解説中の操作は数えない
        if (phase != kPractice) {
            evMoved = evJumped = evReeled = evReelLaunch = false;
            moveFrames = 0; tentMoveFrames = 0; reelFrames = 0; reelDist = 0.0f;
            priorityCount = 0;
        }
    }

    // 表記(キーボード/コントローラー)の切り替えと、左スティックの読み取り
    void UpdateInputMode() {
        bool pad = false;
        padX = padY = 0.0f;
        if (Novice::GetNumberOfJoysticks() > 0) {
            int lx = 0, ly = 0;
            Novice::GetAnalogInputLeft(0, &lx, &ly);
            if (std::abs(lx) > 8000 || std::abs(ly) > 8000) pad = true;
            padX = lx / 32768.0f; padY = ly / 32768.0f;
            if (std::sqrt(padX * padX + padY * padY) < 0.25f) { padX = 0.0f; padY = 0.0f; }
            for (int b = 0; b < 16 && !pad; ++b)
                if (Novice::IsPressButton(0, static_cast<PadButton>(b))) pad = true;
        }
        bool key = false;
        for (int k = 0; k < 256; ++k) if (curKeys[k] && !preKeys[k]) { key = true; break; }
        if (pad) isPadMode = true;
        else if (key) isPadMode = false;
    }

    // チュートリアルを終える。次の画面(OP)へ渡す前に、本編が使う状態へ戻す
    void Finish() {
        if (finished) return;
        finished = true;
        SetCameraZoomOverride(0.0f);                   // 固定を解除(本編へ持ち越さない)
        ExactPlayerBattle::SetStartX(420.0f);          // 本編の開始位置へ戻す
        ExactPlayerBattle::SetBattleLook(true);        // 本編は戦闘の見た目へ(Reset後に0からフェードで切り替わる)
        ExactPlayerBattle::SetPlayerTint(0xFFFFFFFF);
        ExactPlayerBattle::SetPlayerShake(0.0f, 0.0f);
        ExactPlayerBattle::SetDrawHidden(false);
        ExactPlayerBattle::SetScriptedInput(false, false);
        ExactPlayerBattle::RequestReleaseAllGrips();
        ExactPlayerBattle::Reset();                    // チュートリアルの位置・触手・演出状態を残さない
        InitEffect();                                  // ネジの火花などを持ち越さない
    }

    // ------------------------------------------------------------------
    // 「チュートリアルをやりますか?」
    // ------------------------------------------------------------------
    void UpdateConfirm() {
        ++cT;
        int sx = 0, sy = 0;
        Novice::GetAnalogInputLeft(0, &sx, &sy);
        const float fx = sx / 32768.0f;
        const bool stickSide = std::fabs(fx) > 0.5f;
        const bool goLeft = (curKeys[DIK_A] && !preKeys[DIK_A]) || (curKeys[DIK_LEFT] && !preKeys[DIK_LEFT]) ||
            (stickSide && !cPreStick && fx < 0.0f);
        const bool goRight = (curKeys[DIK_D] && !preKeys[DIK_D]) || (curKeys[DIK_RIGHT] && !preKeys[DIK_RIGHT]) ||
            (stickSide && !cPreStick && fx > 0.0f);
        cPreStick = stickSide;
        const bool decideHold = curKeys[DIK_RETURN] || curKeys[DIK_Z] || curKeys[DIK_SPACE] ||
            Novice::IsPressButton(0, kPadButton10) || Novice::IsPressButton(0, kPadButton11) || Novice::IsPressButton(0, kPadButton12);
        const bool decidePress = decideHold && !cPreDecide;
        cPreDecide = decideHold;

        if (cDecided < 0 && cT >= kConfirmInputT) {
            if (goLeft) {
                cChoice = 0;
                PlaySe(SeType::MoveCursor);
            }

            if (goRight) {
                cChoice = 1;
                PlaySe(SeType::MoveCursor);
            }
            if (decidePress) {
                cDecided = cChoice; cOutT = 0;
                PlaySe(SeType::Confirm);
            }
        }
        cCursorX += ((cChoice == 0 ? kConfirmYesX : kConfirmNoX) - cCursorX) * 0.3f;
        if (cDecided >= 0 && ++cOutT >= kConfirmOutFrames) {
            if (cDecided == 0) {                       // はい: チュートリアルへ(幕が開くところから)
                inConfirm = false;
                transT = kTransHalf; transNext = 0;
                preNextHold = true;                    // 押しっぱなしで最初のセリフを飛ばさない
                PlayBgmFade(BgmType::Tutorial);            // 「はい」: ここからチュートリアルBGM(最初の選択までは無音)

            }
            else Finish();                             // いいえ: 本編へ
        }
        if (curKeys[DIK_ESCAPE] && !preKeys[DIK_ESCAPE]) {
            Finish();
            PlaySe(SeType::Confirm);
        };
    }

    void DrawConfirm() {
        GameViewport::FillRect(0, 0, 1280, 720, 0x10142AFF);
        const float inT = Clamp01(static_cast<float>(cT) / kWakabaInFrames);
        const float inP = 1.0f - (1.0f - inT) * (1.0f - inT) * (1.0f - inT);
        float offX = (1.0f - inP) * (1280 * 0.5f + kWakabaW);
        float alphaAll = 1.0f;
        if (cDecided == 1) {                           // いいえ: 左右に割れる
            const float o = Clamp01(static_cast<float>(cOutT) / (kConfirmOutFrames * 0.8f));
            offX += o * o * (1280 * 0.5f + kWakabaW);
            alphaAll = 1.0f - o;
        }
        const float wcy = kWakabaY + kWakabaH * 0.5f;
        DrawSpr(texWakabaL, 640.0f - offX - kWakabaW * 0.5f, wcy, kWakabaW, kWakabaH, 1.0f, 1.0f, 0xFFFFFFFF);
        DrawSpr(texWakabaR, 640.0f + offX + kWakabaW * 0.5f, wcy, kWakabaW, kWakabaH, 1.0f, 1.0f, 0xFFFFFFFF);
        if (cT >= kWakabaInFrames && cT < kWakabaInFrames + 5 && cDecided < 0) {   // 合体した時に光る(音)
            Novice::SetBlendMode(kBlendModeAdd);
            GameViewport::FillRect(0, 0, 1280, 720, 0xFFFFFF00u | static_cast<unsigned int>(70.0f * (1.0f - (cT - kWakabaInFrames) / 5.0f)));
            Novice::SetBlendMode(kBlendModeNormal);

            if (!CheckIsPlayingSe(SeType::WakabaCombine)) {
                PlaySe(SeType::WakabaCombine);
            }
        }
        const unsigned int aAll = static_cast<unsigned int>(255.0f * alphaAll);
        if (cT >= kConfirmTextT) {
            const float tp = Clamp01((cT - kConfirmTextT) / 12.0f);
            const float rise = (1.0f - EaseOutBack(Clamp01((cT - kConfirmTextT) / 10.0f))) * 12.0f;
            const int revealW = static_cast<int>(760.0f * tp), tx = 640 - 380, ty = static_cast<int>(kConfirmTextY - 55.0f + rise);
            GameViewport::DrawQuad(tx, ty, tx + revealW, ty, tx, ty + 110, tx + revealW, ty + 110, 0, 0, revealW, 110, texConfirmText, 0xFFFFFF00u | aAll);
        }
        if (cT >= kConfirmChoiceT) {
            const float cp = EaseOutElastic(Clamp01((cT - kConfirmChoiceT) / 16.0f));
            const float csx = 1.0f + 0.35f * (1.0f - cp);
            for (int c = 0; c < 2; ++c) {
                const float cx = c == 0 ? kConfirmYesX : kConfirmNoX;
                const unsigned int col = c == cChoice ? (0xFFFFFF00u | aAll) : (0x9098B800u | static_cast<unsigned int>(aAll * 0.9f));
                DrawSpr(c == 0 ? texChoiceYes : texChoiceNo, cx, kConfirmChoiceY, 180, 70, csx, cp, col);
            }
            if (cT >= kConfirmInputT - 6 && (cDecided < 0 || (cOutT / 3) % 2 == 0)) {
                const float cup = EaseOutBack(Clamp01((cT - (kConfirmInputT - 6)) / 8.0f));
                DrawSpr(texCursor, cCursorX, kConfirmChoiceY, 260, 90, cup, cup, 0xFFFFFF00u | aAll);
            }
        }
        if (cDecided == 0) { const float p = Clamp01(static_cast<float>(cOutT) / kConfirmOutFrames); DrawCurtain(p * p); }
    }

    // ------------------------------------------------------------------
    // お手本(ghost)
    // ------------------------------------------------------------------
    void DrawGhost() {
        const int loopLen = kGhostLoop[step];
        const int nowT = practiceT % loopLen;
        const float fadeIn = Clamp01(practiceT / 20.0f);
        const float floorCy = kFloorY - kPlayerHalfH;
        GhostPose g0;
        GhostCompute(step, nowT, g0);
        for (int h = 0; h < 2; ++h) {                  // 触手
            if (!g0.tentOn[h]) continue;
            Vector2 path[kTentacleSeg + 1];
            float plen = 0.0f;
            Vector2 gpos = { 0.0f, 0.0f }, gdir = { 1.0f, 0.0f };
            MakeTentaclePath(h, g0.pos, g0.tentTarget[h], g0.tentP[h], path, plen, gpos, gdir);
            const unsigned int col = (kTentColor[h] & 0xFFFFFF00u) | static_cast<unsigned int>(170.0f * fadeIn);
            DrawGateAt(gpos, gdir, 1.0f, col);
            DrawTentacleCurve(path, plen, col);
            DrawRotSprite(texGripMark, g0.tentTarget[h].x, g0.tentTarget[h].y, kGripMarkSize, frameCount * 0.04f, 0, 0,
                kGripMarkSpriteSize, kGripMarkSpriteSize, 0x90D0FF00u | static_cast<unsigned int>(200.0f * fadeIn));
            DrawLRBadge(h, g0.tentTarget[h].x, g0.tentTarget[h].y + kGripMarkSize * 0.5f + kLRMarkSize * 0.5f + 2.0f, kLRMarkSize,
                (kTentColor[h] & 0xFFFFFF00u) | static_cast<unsigned int>(220.0f * fadeIn));
        }
        for (int k = 3; k >= 0; --k) {                 // 本体の残像
            const int tk = nowT - k * 5;
            if (tk < 0) continue;
            GhostPose gk, gkPrev;
            GhostCompute(step, tk, gk);
            GhostCompute(step, tk > 0 ? tk - 1 : 0, gkPrev);
            int tex = AssetEditor::Handle(AssetEditor::PlayerIdle), frame = 0;
            if (gk.pos.y < floorCy - 1.0f) {
                tex = AssetEditor::Handle(gk.pos.y < gkPrev.pos.y ? AssetEditor::PlayerJump : AssetEditor::PlayerFall);
                frame = (tk / kAnimSpeed) % kAnimFrames;
            }
            else if (std::fabs(gk.pos.x - gkPrev.pos.x) > 0.1f) {
                tex = AssetEditor::Handle(AssetEditor::PlayerWalk);
                frame = (tk / kAnimSpeed) % kAnimFrames;
            }
            const float base = k == 0 ? 170.0f : (110.0f - k * 28.0f);
            DrawBodyAnim(gk.pos.x, gk.pos.y, gk.faceRight, tex, frame, 0x90D0FF00u | static_cast<unsigned int>(base * fadeIn));
        }
        float labelY = g0.pos.y - kPlayerHalfH - 26.0f;
        if (labelY < 24.0f) labelY = 24.0f;
        DrawSpr(texGhostLabel, g0.pos.x, labelY, 112, 44, 1.0f, 1.0f, 0xFFFFFF00u | static_cast<unsigned int>(255.0f * fadeIn));
    }

    // ------------------------------------------------------------------
    // ステップ10: 当たり判定デモ(台本どおりの再生。本物のプレイヤーは使わない)
    // ------------------------------------------------------------------
    // ボス本体のフル描画(見た目だけ)。配置と重ね順は本編の Boss::DrawCopterArt と同じ。
    // left/top は完成絵(512x512)内の左上座標。cx,cy は完成絵の中心を置く画面座標。
    void DrawDemoBoss(float cx, float cy) {
        struct Part { TextureType type; float left, top; int interval; };
        static const Part kParts[] = {
            { TextureType::BossForm1Pipe,       208.0f,  99.0f, 0 },
            { TextureType::BossForm1Jet1,        45.0f, 243.0f, 6 },
            { TextureType::BossForm1Jet2,       115.0f, 247.0f, 6 },
            { TextureType::BossForm1Jet3,       116.0f, 236.0f, 6 },
            { TextureType::BossForm1Jet4,       304.0f, 216.0f, 6 },
            { TextureType::BossForm1Propeller1, 231.0f, 107.0f, 5 },
            { TextureType::BossForm1Propeller2,  91.0f,  75.0f, 6 },
            { TextureType::BossForm1Propeller3, -47.0f, 108.0f, 7 },
            { TextureType::BossForm1Body,        79.0f, 111.0f, 0 },
            { TextureType::BossForm1EyeNormal,   82.0f, 204.0f, 0 },
        };
        for (const Part& part : kParts) {
            const Texture tex = GetTexture(part.type);
            if (!CanDrawTexture(tex)) continue;
            const float w = float(tex.refSize.x), h = float(tex.refSize.y);
            const float x = cx + part.left + w * 0.5f - 256.0f;
            const float y = cy + part.top + h * 0.5f - 256.0f;
            if (part.type == TextureType::BossForm1Body) {   // 本体は本編と同じく差し替え画像・倍率を使う
                const int handle = AssetEditor::Handle(AssetEditor::BossBody);
                const auto& asset = AssetEditor::assets[AssetEditor::BossBody];
                if (handle >= 0 && asset.width > 0 && asset.height > 0) {
                    const float sc = AssetEditor::Scale(AssetEditor::BossBody);
                    DrawSpr(handle, x, y, asset.width, asset.height, sc, sc, 0xFFFFFFFF);
                    continue;
                }
            }
            const int frame = part.interval > 0 ? (frameCount / part.interval) % (tex.animLimit + 1) : 0;
            const int left = RoundPx(x - w * 0.5f), top = RoundPx(y - h * 0.5f);
            const int right = left + tex.refSize.x, bottom = top + tex.refSize.y;
            GameViewport::DrawQuad(left, top, right, top, left, bottom, right, bottom,
                tex.refSize.x * frame, 0, tex.refSize.x, tex.refSize.y, tex.tHandle, 0xFFFFFFFF);
        }
    }

    void DrawHitDemo() {
        const int dt = timer % kHitDemoLen;
        const float dpx = kDemoPlayerX, dpy = kDemoPlayerY;
        const Vector2 base = { dpx, dpy }, gpPos = { dpx, kDemoGpY };
        const bool demoOut = dt >= 170 && dt < 420;
        const bool bodyActive = dt < 170 || dt >= 420;
        float ext = 0.0f;
        if (dt >= 170 && dt < 410) ext = Clamp01((dt - 170) / 10.0f);     // 触手はすばやく伸びる
        else if (dt >= 410 && dt < 420) ext = 1.0f - (dt - 410) / 10.0f;

        // 本編の被弾円の中心: 足元から絵の高さの半分だけ上(ExactPlayerBattle::BodyDamageCenter と同じ)
        float bodyCy = dpy;
        {
            const int idleTex = AssetEditor::Handle(AssetEditor::PlayerIdle);
            if (idleTex >= 0) {
                const AssetEditor::Slot slot = AssetEditor::PlayerSlotForHandle(idleTex);
                const AssetEditor::FrameSource fs = AssetEditor::GetFrame(slot, 0);
                bodyCy = dpy + kPlayerHalfH - fs.h * AssetEditor::Scale(slot) * 0.5f;
            }
        }

        Vector2 dPath[kTentacleSeg + 1], fPath[kTentacleSeg + 1];
        float dLen = 0.0f, fLen = 0.0f;
        Vector2 dGate = { 0, 0 }, dDir = { 0, -1 }, fGate = { 0, 0 }, fDir = { 0, -1 };
        MakeTentaclePath(0, base, gpPos, 1.0f, fPath, fLen, fGate, fDir);
        const Vector2 fullTip = fPath[kTentacleSeg];
        if (ext > 0.0f) MakeTentaclePath(0, base, gpPos, ext, dPath, dLen, dGate, dDir);
        const Vector2 tipNow = ext > 0.0f ? dPath[kTentacleSeg] : fullTip;

        const float enemyX = kDemoEnemyX, lowEy = dpy, upEy = fullTip.y - kDemoBarrelDy;
        const float lowBulletY = lowEy + kDemoBarrelDy, upBulletY = fullTip.y;
        const float muzzleX = enemyX - kDemoMuzzleDx;

        for (int ti = -2; ti < 2; ++ti) {              // 足場
            const int tx = RoundPx(dpx) + ti * kTileSize, ty = RoundPx(dpy + kPlayerHalfH);
            GameViewport::DrawQuad(tx, ty, tx + kTileSize, ty, tx, ty + kTileSize, tx + kTileSize, ty + kTileSize, 0, 0, kTileSize, kTileSize, texBlock, 0xFFFFFFFF);
        }
        for (int e = 0; e < 2; ++e) {
            const float ey = e == 0 ? lowEy : upEy;
            for (int ti = -1; ti < 1; ++ti) {
                const int tx = RoundPx(enemyX) + ti * kTileSize, ty = RoundPx(ey + kDemoEnemyH * 0.5f);
                GameViewport::DrawQuad(tx, ty, tx + kTileSize, ty, tx, ty + kTileSize, tx + kTileSize, ty + kTileSize, 0, 0, kTileSize, kTileSize, texBlock, 0xFFFFFFFF);
            }
        }
        const int fireA = 30, fireB = 230, fireC = 330;
        const float damageRadius = PortalPlayer::DamageRadius();
        const float bodyContactR = damageRadius + kBulletRadius;          // 弾が本体の円に触れる位置(円どうしの当たり)
        const float bodyDy = lowBulletY - bodyCy;
        const float bodyHitX = dpx + std::sqrt(bodyContactR * bodyContactR > bodyDy * bodyDy ? bodyContactR * bodyContactR - bodyDy * bodyDy : 0.0f);
        const float tipHitX = fullTip.x + damageRadius + kBulletRadius;
        const int hitA = fireA + static_cast<int>((muzzleX - bodyHitX) / kDemoBulletSpeed);
        const int passB = fireB + static_cast<int>((muzzleX - dpx) / kDemoBulletSpeed);
        const int hitC = fireC + static_cast<int>((muzzleX - tipHitX) / kDemoBulletSpeed);
        const int fireT[3] = { fireA, fireB, fireC };
        for (int e = 0; e < 2; ++e) {                  // ミニ敵
            const float ey = e == 0 ? lowEy : upEy;
            float recoil = 0.0f;
            for (int bi = 0; bi < 3; ++bi) {
                const bool fromLow = bi < 2;
                if (fromLow == (e == 0) && dt >= fireT[bi] && dt < fireT[bi] + 5) recoil = 4.0f;
            }
            DrawSpr(texEnemy, enemyX + recoil, ey, kDemoEnemyW, kDemoEnemyH, 1.0f, 1.0f, 0xFFFFFFFF);
        }
        if (texStake >= 0) {                           // 杭
            const int x = RoundPx(gpPos.x) - kTileSize / 2, y = RoundPx(gpPos.y) - kTileSize / 2;
            GameViewport::DrawQuad(x, y, x + kTileSize, y, x, y + kTileSize, x + kTileSize, y + kTileSize, 0, 0, kTileSize, kTileSize, texStake, 0x9CB8FFFF);
        }
        if (ext > 0.0f) {                              // 触手
            DrawGateAt(dGate, dDir, Clamp01(ext * 4.0f), kTentColor[0]);
            DrawTentacleCurve(dPath, dLen, kTentColor[0]);
        }
        // 最後の念押し: ボス本体がゆっくり横切る(突進していないので当たらない)
        const bool bossScene = dt >= kHitBossStart;
        const float bossX = Lerpf(kHitBossFromX, kHitBossToX, Clamp01(float(dt - kHitBossStart) / kHitBossFrames));
        if (bossScene) DrawDemoBoss(bossX, bodyCy);
        float shake = 0.0f;
        if (dt >= hitA && dt < hitA + 10) shake = dt % 2 == 0 ? 3.0f : -3.0f;
        ExactPlayerBattle::DrawBattlePlayerAt({ dpx + shake, dpy }, true,
            AssetEditor::Handle(AssetEditor::PlayerIdle), 0);
        ExactPlayerBattle::SetDrawHidden(false);
        if (bodyActive) {
            ExactPlayerBattle::DrawPlayerHitbox({ dpx + shake, 720.0f - bodyCy }, damageRadius, 0xFF0000FF);
        }
        if (demoOut) {
            ExactPlayerBattle::DrawPlayerHitbox({ tipNow.x, 720.0f - tipNow.y }, damageRadius, 0xFF0000FF, true);
        }
        auto DrawHitboxGlow = [&](Vector2 center) {
            Novice::SetBlendMode(kBlendModeAdd);
            for (int i = 3; i >= 1; --i) {
                PortalDraw::Circle(center, damageRadius + i * 2.0f, 0xFF282830u);
            }
            PortalDraw::Circle(center, damageRadius, 0xFF3030FFu);
            Novice::SetBlendMode(kBlendModeNormal);
            };
        if (bodyActive) DrawHitboxGlow({ dpx + shake, 720.0f - bodyCy });
        if (demoOut) DrawHitboxGlow({ tipNow.x, 720.0f - tipNow.y });
        ExactPlayerBattle::SetDrawHidden(true);
        const float bulletY[3] = { lowBulletY, lowBulletY, upBulletY };
        for (int bi = 0; bi < 3; ++bi) {               // 弾 A:本体 B:すり抜け C:先端
            const float bx = muzzleX - kDemoBulletSpeed * (dt - fireT[bi]);
            if (dt < fireT[bi] || bx < -20.0f) continue;
            if (bi == 0 && dt >= hitA) continue;
            if (bi == 2 && dt >= hitC) continue;
            DrawSpr(texBullet, bx, bulletY[bi], kDemoBulletSprite, kDemoBulletSprite, 1.0f, 1.0f, 0xFFFFFFFF);
        }
        auto DrawBurst = [&](float cx, float cy, int since, unsigned int rgb) {
            if (since < 0 || since >= 24) return;
            const float size = 40.0f + since * 5.0f;
            const unsigned int a = static_cast<unsigned int>(255.0f * (1.0f - since / 24.0f));
            DrawRotSprite(texGripMark, cx, cy, size, since * 0.1f, 0, 0, kGripMarkSpriteSize, kGripMarkSpriteSize, (rgb << 8) | a);
            };
        auto DrawPop = [&](int tex, float cx, float cy, int since) {
            if (since < 0 || since >= 56) return;
            const float pop = EaseOutElastic(Clamp01(since / 22.0f));
            const unsigned int a = static_cast<unsigned int>(255.0f * (since > 44 ? (1.0f - (since - 44) / 12.0f) : 1.0f));
            DrawSpr(tex, cx, cy, 256, 88, 1.0f + 0.35f * (1.0f - pop), pop, 0xFFFFFF00u | a);
            };
        DrawBurst(dpx, dpy, dt - hitA, 0xFF5050u);
        DrawBurst(dpx, dpy, dt - passB, 0x60C8FFu);
        DrawBurst(tipNow.x, tipNow.y, dt - hitC, 0xFF5050u);
        DrawPop(texPopHit, dpx + 190.0f, dpy - 110.0f, dt - hitA);
        DrawPop(texPopThrough, dpx + 190.0f, dpy - 110.0f, dt - passB);
        DrawPop(texPopHit, fullTip.x + 190.0f, fullTip.y + 50.0f, dt - hitC);
        if (bossScene) {
            const int passBoss = kHitBossStart + static_cast<int>(kHitBossFrames * (kHitBossFromX - dpx) / (kHitBossFromX - kHitBossToX));
            DrawBurst(dpx, dpy, dt - passBoss, 0x60C8FFu);
            DrawPop(texPopThrough, dpx + 190.0f, dpy - 170.0f, dt - passBoss);
            const float capPop = EaseOutBack(Clamp01((dt - kHitBossStart) / 14.0f));
            DrawSpr(texHitBossCap, 860.0f, 604.0f, 620, 72, capPop, capPop, 0xFFFFFFFF);
        }
        int capIdx = -1, capStart = 0;
        if (dt < 170) { capIdx = 0; capStart = 0; }
        else if (dt < 330) { capIdx = 1; capStart = 170; }
        else if (dt < 470) { capIdx = 2; capStart = 330; }
        if (capIdx >= 0) {
            const float capPop = EaseOutBack(Clamp01((dt - capStart) / 14.0f));
            DrawSpr(hitCapTex[capIdx], 860.0f, 604.0f, 620, 72, capPop, capPop, 0xFFFFFFFF);
        }
    }

    // ------------------------------------------------------------------
    // ステップ9: 引き剥がしの距離表示と案内
    // ------------------------------------------------------------------
    void DrawPeelHelp() {
        if (!anchorOn[0] || !anchorOn[1]) return;
        const Vector2 pa = ToScr(anchors[0]), pb = ToScr(anchors[1]);
        const bool holdA = heldIdx[0] == 0 || heldIdx[1] == 0;
        const bool holdB = heldIdx[0] == 1 || heldIdx[1] == 1;

        if (holdA && holdB) {                          // 両方掴んでいる: 線と距離
            const float dx = pa.x - pb.x, dy = pa.y - pb.y;
            const float ld = std::sqrt(dx * dx + dy * dy);
            const bool ok = ld >= kPeelNeedPx;
            GameViewport::DrawStrip(RoundPx(pa.x), RoundPx(pa.y), RoundPx(pb.x), RoundPx(pb.y), ok ? 0x60FF60FF : 0xFF6060FF);
            // 距離(px)の数値表示は出さない。線の色(赤→緑)だけで知らせる
        }
        if (phase != kPractice || peelWait > 0) return;

        // 手順の表示(①杭をつかむ → ②遠い杭を別の触手で → ③巻き続ける)。いまの手順だけ明るくする
        {
            const int cur = (!holdA && !holdB) ? 0 : ((holdA && holdB) ? 2 : 1);
            for (int i = 0; i < 3; ++i) {
                const float x = 840.0f + (i - 1) * 270.0f;
                const bool now = i == cur;
                const float sc = now ? 1.08f + 0.04f * std::sin(frameCount * 0.2f) : 1.0f;
                DrawSpr(peelFlowTex[i], x, 250.0f, 250, 44, sc, sc, now ? 0xFFFFFFFFu : 0x909090FFu);
            }
        }

        // 今やることを順番に光らせる(1:杭をつかむ → 2:遠い杭を別の触手で → 3:巻き続ける)
        const float wave = 0.5f + 0.5f * std::sin(frameCount * 0.15f);
        int gx = 0, gy = 0, guideTexIdx = 0;
        unsigned int gcol = 0xFFE040FF;
        if (!holdA && !holdB) { gx = RoundPx(pa.x); gy = RoundPx(pa.y); guideTexIdx = 0; }
        else if (!(holdA && holdB)) {
            const Vector2 target = holdA ? pb : pa;                           // まだ掴んでいない方の杭
            const int holdHand = (heldIdx[0] >= 0) ? 0 : 1;
            const int other = 1 - holdHand;                                   // 杭を掴んでいない方の手
            gx = RoundPx(target.x); gy = RoundPx(target.y); gcol = 0x60FF60FF;
            guideTexIdx = isPadMode ? 1 + other : 3 + other;                  // 1:L 2:R 3:Q 4:E
        }
        else { gx = RoundPx((pa.x + pb.x) * 0.5f); gy = RoundPx((pa.y + pb.y) * 0.5f) - 70; gcol = 0x60FF60FF; guideTexIdx = 5; }
        if (!(holdA && holdB)) {
            const int r = 44 + static_cast<int>(8.0f * wave);
            GameViewport::DrawEllipse(gx, gy, r, r, 0.0f, gcol, kFillModeWireFrame);
            GameViewport::DrawEllipse(gx, gy, r - 4, r - 4, 0.0f, gcol, kFillModeWireFrame);
            gy = gy - r - 28;
        }
        int gcx = gx;
        if (gcx < 250) gcx = 250;
        if (gcx > 1280 - 250) gcx = 1280 - 250;
        DrawSpr(peelGuideTex[guideTexIdx], float(gcx), float(gy + 10), 460, 40, 1.0f, 1.0f, 0xFFFFFFFF);
    }

    // ---- ネジを掴んだ時の円(本編の PeelOffGuide と同じ画像・色・広がり方) ----
    // 耐久の減り具合を数える(巻き取っている間だけ減る)
    void UpdateStakeWear(const ExactPlayerBattle::Snapshot& snap) {
        for (int h = 0; h < 2; ++h) {
            const int idx = snap.handGripIndex[h];
            if (idx < 0 || idx >= kAnchorSlots) continue;
            float delta = 0.0f;
            if (snap.loosenTarget[h] == idx) delta = snap.loosenDelta[h];
            if (delta <= 0.0f && snap.handPulling[h]) delta = PlayerTuning::LoosenPerFrame();
            stakeWear[idx] = Clamp01(stakeWear[idx] + delta);
        }
    }

    // いまの耐久に合わせた円の半径
    float PeelRadius(int stake) {
        const float wear = (stake >= 0 && stake < kAnchorSlots) ? stakeWear[stake] : 0.0f;
        return kPeelNeedPx * Lerpf(1.0f, kPeelRingMinRatio, wear);
    }

    void UpdatePeelRings() {
        for (int h = 0; h < 2; ++h) {
            const int idx = heldIdx[h];
            const bool on = (step == kStepPeel || step == kStepFree) && phase != kEnd && idx >= 0 && idx < kAnchorSlots;
            if (on) { peelRingPos[h] = ToScr(anchors[idx]); peelRingStake[h] = idx; }
            peelRingT[h] = Clamp01(peelRingT[h] + (on ? kPeelGuideEase : -kPeelGuideEase));
        }
    }

    void DrawPeelRings() {
        const Texture tex = GetTexture(TextureType::PeelOffGuide);
        const unsigned int rgb[2] = { RED & 0xFFFFFF00u, GREEN & 0xFFFFFF00u };
        for (int h = 0; h < 2; ++h) {
            if (peelRingT[h] <= 0.0f) continue;
            const float u = 1.0f - peelRingT[h];
            const float r = PeelRadius(peelRingStake[h]) * (1.0f - u * u);
            const int x = RoundPx(peelRingPos[h].x), y = RoundPx(peelRingPos[h].y), ir = RoundPx(r);
            if (CanDrawTexture(tex)) {
                GameViewport::DrawQuad(x - ir, y - ir, x + ir, y - ir, x - ir, y + ir, x + ir, y + ir,
                    0, 0, tex.refSize.x, tex.refSize.y, tex.tHandle, rgb[h] | 50u);
            }
            // 境目をはっきり見せる縁取り(先に掴んだ手の円だけ濃く)
            const bool first = heldIdx[1 - h] < 0 || grabOrder[h] < grabOrder[1 - h];
            for (int k = 0; k < 3; ++k)
                GameViewport::DrawEllipse(x, y, ir - k, ir - k, 0.0f, rgb[h] | (first ? 0xE0u : 0x50u), kFillModeWireFrame);
        }
    }

    // 「円の外の杭に引っかけて引く」の強調
    void DrawPeelOutsideHint() {
        if (phase != kPractice || peelWait > 0) return;
        const bool held0 = heldIdx[0] >= 0 && heldIdx[0] < kAnchorSlots;
        const bool held1 = heldIdx[1] >= 0 && heldIdx[1] < kAnchorSlots;
        const bool oneHeld = held0 != held1;
        const float wave = std::sin(frameCount * 0.2f);
        const float sc = 1.0f + 0.05f * wave;
        // 引きはがし練習は常に、自由練習は1本掴んだ時だけ帯を出す
        if (step == kStepPeel || oneHeld) DrawSpr(texPeelOutHint, 640.0f, 320.0f, 620, 56, sc, sc, 0xFFFFFFFF);
        if (!oneHeld) return;                          // 1本だけ掴んでいる時に、円の外の杭を指す
        const int center = heldIdx[held0 ? 0 : 1];
        const Vector2 c = ToScr(anchors[center]);
        for (int i = 0; i < kAnchorSlots; ++i) {
            if (i == center || !anchorOn[i] || stakeRespawnT[i] >= 0) continue;
            const Vector2 p = ToScr(anchors[i]);
            const float dx = p.x - c.x, dy = p.y - c.y;
            if (std::sqrt(dx * dx + dy * dy) < PeelRadius(center)) continue;
            DrawSpr(texPeelOutMark, p.x, p.y + 68.0f + 4.0f * wave, 160, 40, 1.0f, 1.0f, 0xFFFFFFFF);
        }
    }

    // 成功回数の印(1つずつ弾んで埋まる)
    void DrawStamps(int count, int total, int popT) {
        const float spacing = 62.0f;
        for (int i = 0; i < total; ++i) {
            const float x = 760.0f + (i - (total - 1) * 0.5f) * spacing, y = 194.0f;
            const bool on = i < count;
            float s = 0.9f;
            if (on && i == count - 1 && popT >= 0) s = 0.9f * (0.4f + 0.6f * EaseOutElastic(Clamp01(popT / 22.0f)));
            DrawSpr(on ? texStampOn : texStampOff, x, y, 64, 64, s, s, 0xFFFFFFFF);
        }
    }

    // 自由練習: 掴んだ順の表示(先/後)と、次にやることの案内
    void DrawFreeHelp() {
        int held = 0;
        for (int h = 0; h < 2; ++h) if (heldIdx[h] >= 0 && heldIdx[h] < kAnchorSlots) ++held;
        if (held == 2) {
            const int newer = grabOrder[0] > grabOrder[1] ? 0 : 1, older = 1 - newer;
            const Vector2 po = ToScr(anchors[heldIdx[older]]), pn = ToScr(anchors[heldIdx[newer]]);
            DrawSpr(texBadgeFirst, po.x, po.y - 62.0f, 190, 40, 1.0f, 1.0f, 0xFFFFFFFF);
            const float bob = 3.0f * std::sin(frameCount * 0.2f);
            DrawSpr(texBadgeSecond, pn.x, pn.y - 62.0f + bob, 190, 40, 1.15f, 1.15f, 0xFFFFFFFF);
        }
        else if (held == 1) {
            const int h = heldIdx[0] >= 0 ? 0 : 1;
            const Vector2 p = ToScr(anchors[heldIdx[h]]);
            DrawSpr(texBadgeFirst, p.x, p.y - 62.0f, 190, 40, 1.0f, 1.0f, 0xFFFFFFFF);
        }
    }

    // 引きはがし1回ごとの「お見事!」(フェードではなく、弾んで現れて縮んで消える)
    void DrawPeelNice() {
        if (peelPopT < 0 || peelCount >= kPeelRounds) return;       // 最後の1回は大きな「OK!」が出る
        const float cx = 640.0f, cy = 360.0f;
        float s = EaseOutElastic(Clamp01(peelPopT / 18.0f));
        const int outStart = kPeelPopLen - 10;
        if (peelPopT >= outStart) { const float u = Clamp01(float(peelPopT - outStart) / 10.0f); s *= 1.0f - u * u; }
        const float ang = std::sin(peelPopT * 0.35f) * 0.08f * (1.0f - Clamp01(peelPopT / 30.0f));
        DrawRotSprite(texPeelNice, cx, cy, 300.0f * s, ang, 0, 0, 256, 256, 0xFFFFFFFF);
        for (int i = 0; i < 8; ++i) {                              // きらめき(小さくなって消える)
            const int life = 24 + (i % 3) * 6;
            if (peelPopT >= life) continue;
            const float a = i * 2.0f * kPi / 8.0f + 0.3f;
            const float dist = (6.0f + (i % 2) * 3.0f) * peelPopT;
            const float sz = 30.0f * (1.0f - float(peelPopT) / life) + 4.0f;
            DrawRotSprite(texOkSpark, cx + std::cos(a) * dist, cy + std::sin(a) * dist * 0.8f, sz, peelPopT * 0.2f + i, 0, 0, 64, 64, 0xFFFFFFFF);
        }
    }

    // 目標達成の「OK!」: 控えめに。小さく弾んで現れ、少し待って縮んで消える(光・輪・きらめきは出さない)
    void DrawOkEffect(int t) {
        if (t < 0 || texOk < 0) return;
        const float cx = 640.0f, cy = 262.0f;
        const int outStart = kAutoNextFrames - kOkOutFrames;
        float out = 1.0f;
        if (t >= outStart) { const float u = Clamp01(float(t - outStart) / kOkOutFrames); out = 1.0f - u * u; }
        if (out <= 0.001f) return;
        const float pop = EaseOutBack(Clamp01(t / 12.0f));
        DrawRotSprite(texOk, cx, cy, 240.0f * pop * out, 0.0f, 0, 0, 256, 256, 0xFFFFFFFF);
    }

    // ------------------------------------------------------------------
    // 操作ボード
    // ------------------------------------------------------------------
    void DrawBoardKeyboard() {
        GhostPose pose;
        GhostCompute(step, practiceT % kGhostLoop[step], pose);
        const int useMask = kStepKeyMask[step];
        static const int kBoardOrder[4] = { 1, 0, 2, 3 };
        const bool isTallMove = (useMask & (kKeyUp | kKeyDown)) != 0;
        int rowGroup[4] = {}, rowH[4] = {}, rowCount = 0, totalH = kBoardPad * 2;
        for (int oi = 0; oi < 4; ++oi) {
            const int grp = kBoardOrder[oi];
            if ((useMask & kLabelMask[grp]) == 0) continue;   // 使わない操作は出さない
            int rh = 48;
            if (grp == 1 && isTallMove) rh = 48 * 2 + kBoardKeyGap;
            rowGroup[rowCount] = grp; rowH[rowCount] = rh;
            totalH += rh + (rowCount > 0 ? kBoardRowGap : 0);
            ++rowCount;
        }
        const float boardPop = EaseOutBack(Clamp01((practiceT - 2) / 20.0f));
        const int boardX = kBoardX + static_cast<int>((1.0f - boardPop) * -static_cast<float>(kBoardW + 40));
        DrawFrame9(boardX, kBoardY, kBoardW, totalH, 0xFFFFFFFF);

        auto DrawBoardKey = [&](int tex, int rowX, int rowY, int ox, int oy, int w, int h, bool ghostOn, bool youOn, int popIdx) {
            const float keyAlpha = Clamp01((practiceT - 10 - popIdx * 4) / 24.0f);
            const float keyX = float(rowX + ox) + w * 0.5f;
            const float keyY = float(rowY + oy) + h * 0.5f + ((ghostOn || youOn) ? 4.0f : 0.0f);
            const unsigned int baseCol = youOn ? 0xFFF08000u : (ghostOn ? 0x9AE6FF00u : 0xFFFFFF00u);
            const unsigned int keyCol = baseCol | static_cast<unsigned int>(255.0f * keyAlpha);
            if ((ghostOn || youOn) && keyAlpha >= 1.0f) {            // 押すキーの後ろをぱちぱち光らせる(手本=水色、自分=黄色)
                const float glowK = 0.5f + 0.5f * std::sin(frameCount * 0.25f);
                const unsigned int glowA = static_cast<unsigned int>(90.0f + 100.0f * glowK);
                const unsigned int glowC = youOn ? 0xFFE040u : 0x40D0FFu;
                GameViewport::FillRect(int(keyX - w * 0.5f) - 4, int(keyY - h * 0.5f) - 4, w + 8, h + 8, (glowC << 8) | glowA);
            }
            DrawSpr(tex, keyX, keyY, w, h, 1.0f, 1.0f, keyCol);
            };
        int rowY = kBoardY + kBoardPad, keyPopIdx = 0;
        for (int ri = 0; ri < rowCount; ++ri) {
            const int grp = rowGroup[ri], rh = rowH[ri], rowX = boardX + kBoardPad;
            static const int kKbGroup[8] = { 0, 1, 0, 1, 1, 1, 2, 3 };
            static const int kKbOx[8] = { 0, 52, 52, 0, 52, 104, 0, 0 };
            static const int kKbOy[8] = { 0, 0, 0, 52, 52, 52, 0, 0 };
            for (int i = 0; i < 8; ++i) {
                const KeyLayout& kl = kKeyLayout[i];
                if (kKbGroup[i] != grp || (useMask & kl.mask) == 0) continue;
                int ox = kKbOx[i], oy = kKbOy[i];
                if (grp == 1 && !isTallMove) { oy = 0; ox = i == 5 ? 52 : 0; }
                DrawBoardKey(keyTex[i], rowX, rowY, ox, oy, kl.w, kl.h, (pose.keys & kl.mask) != 0, curKeys[kl.dik] != 0, keyPopIdx);
                ++keyPopIdx;
            }
            const float rowPop = Clamp01((practiceT - 30 - ri * 4) / 16.0f);
            const unsigned int rowAlpha = static_cast<unsigned int>(rowPop * 255.0f);
            const float arrowCx = float(rowX + kBoardKeyAreaW + 10 + kBoardArrowSize / 2);
            const float rowCy = float(rowY) + rh * 0.5f;
            const float arrowBob = 4.0f * std::sin(frameCount * 0.2f + ri);
            DrawSpr(texArrow, arrowCx + arrowBob, rowCy, 32, 32, 1.0f, 1.0f, 0xFFFFFF00u | rowAlpha);
            const float labelCx = float(rowX + kBoardKeyAreaW + 10 + kBoardArrowSize + 8 + kBoardLabelW / 2) + (1.0f - rowPop) * 24.0f;
            DrawSpr(labelTex[0][grp], labelCx, rowCy, kBoardLabelW, kBoardLabelH, 1.0f, 1.0f, 0xFFFFFF00u | rowAlpha);
            rowY += rh + kBoardRowGap;
        }
    }

    void DrawBoardPad() {
        GhostPose pose;
        GhostCompute(step, practiceT % kGhostLoop[step], pose);
        const int padUse = kStepKeyMask[step];
        // stage_pad.png(400x270) 内の中心と半径。順番は L R 左スティック A(緑) X(青)
        static const float kCpX[5] = { 94.0f, 303.0f, 94.0f, 299.5f, 259.5f };
        static const float kCpY[5] = { 17.0f, 17.0f, 99.5f, 144.5f, 104.0f };
        static const float kCpRx[5] = { 48.0f, 48.0f, 32.0f, 17.0f, 17.0f };
        static const float kCpRy[5] = { 14.0f, 14.0f, 35.0f, 19.0f, 19.0f };
        const float cpScale = 0.5f;
        const bool hasTent = (padUse & (kKeyTentL | kKeyTentR)) != 0;
        int padTotalH = kBoardPad * 2 + 135 + 8 + kBoardLabelH;
        if (hasTent) padTotalH += kBoardLabelH + 8;
        const float padPop = EaseOutBack(Clamp01((practiceT - 2) / 20.0f));
        const int padBoardX = kBoardX + static_cast<int>((1.0f - padPop) * -static_cast<float>(kBoardW + 40));
        // 右側のラベル(ジャンプ/解除)が無い時は、コントローラーの幅に合わせて枠を詰める
        const int padBoardW = (padUse & (kKeyJump | kKeyRelease)) != 0 ? kBoardW : 200 + kBoardPad * 2;
        DrawFrame9(padBoardX, kBoardY, padBoardW, padTotalH, 0xFFFFFFFF);

        const unsigned int padLabelA = static_cast<unsigned int>(Clamp01((practiceT - 30) / 16.0f) * 255.0f);
        int ctrlTop = kBoardY + kBoardPad;
        if (hasTent) ctrlTop += kBoardLabelH + 8;
        const float cpCx = float(padBoardX + kBoardPad + 100), cpCy = float(ctrlTop) + 67.5f;
        DrawSpr(texPad, cpCx, cpCy, 400, 270, cpScale, cpScale, 0xFFFFFFFF);
        float btnX[5], btnY[5];
        for (int i = 0; i < 5; ++i) { btnX[i] = cpCx + (kCpX[i] - 200.0f) * cpScale; btnY[i] = cpCy + (kCpY[i] - 135.0f) * cpScale; }

        const unsigned int lineCol = (0x4F3344FFu & 0xFFFFFF00u) | padLabelA;
        const float tentLabelCy = float(kBoardY + kBoardPad + kBoardLabelH / 2);
        const float moveLabelCy = float(ctrlTop + 135 + 8 + kBoardLabelH / 2);
        const float sideLabelCx = float(padBoardX + 222) + 95.0f;
        // 本編のボタン配置に合わせ、解除=X(上側)、ジャンプ=A(下側)にする。
        const float jumpLabelCy = float(ctrlTop) + 70.0f;
        const float releaseLabelCy = float(ctrlTop) + 22.0f;
        if (hasTent) {
            DrawSpr(labelTex[1][0], cpCx, tentLabelCy, kBoardLabelW, kBoardLabelH, 1.0f, 1.0f, 0xFFFFFF00u | padLabelA);
            for (int i = 0; i < 2; ++i) {
                GameViewport::DrawStrip(RoundPx(btnX[i]), RoundPx(tentLabelCy) + kBoardLabelH / 2, RoundPx(btnX[i]), RoundPx(btnY[i]) - 7, lineCol);
                GameViewport::DrawEllipse(RoundPx(btnX[i]), RoundPx(btnY[i]) - 7, 3, 3, 0.0f, lineCol, kFillModeSolid);
            }
        }
        if ((padUse & (kKeyLeft | kKeyRight | kKeyUp | kKeyDown)) != 0) {
            DrawSpr(labelTex[1][1], cpCx, moveLabelCy, kBoardLabelW, kBoardLabelH, 1.0f, 1.0f, 0xFFFFFF00u | padLabelA);
            GameViewport::DrawStrip(RoundPx(btnX[2]), RoundPx(moveLabelCy) - kBoardLabelH / 2, RoundPx(btnX[2]), RoundPx(btnY[2]) + 18, lineCol);
            GameViewport::DrawEllipse(RoundPx(btnX[2]), RoundPx(btnY[2]) + 18, 3, 3, 0.0f, lineCol, kFillModeSolid);
        }
        if ((padUse & kKeyRelease) != 0) {             // X
            DrawSpr(labelTex[1][3], sideLabelCx, releaseLabelCy, kBoardLabelW, kBoardLabelH, 0.95f, 0.95f, 0xFFFFFF00u | padLabelA);
            GameViewport::DrawStrip(RoundPx(btnX[4]) + 8, RoundPx(btnY[4]), RoundPx(sideLabelCx) - 95, RoundPx(releaseLabelCy), lineCol);
            GameViewport::DrawEllipse(RoundPx(btnX[4]) + 8, RoundPx(btnY[4]), 3, 3, 0.0f, lineCol, kFillModeSolid);
        }
        if ((padUse & kKeyJump) != 0) {                // A
            DrawSpr(labelTex[1][2], sideLabelCx, jumpLabelCy, kBoardLabelW, kBoardLabelH, 0.95f, 0.95f, 0xFFFFFF00u | padLabelA);
            GameViewport::DrawStrip(RoundPx(btnX[3]) + 8, RoundPx(btnY[3]), RoundPx(sideLabelCx) - 95, RoundPx(jumpLabelCy), lineCol);
            GameViewport::DrawEllipse(RoundPx(btnX[3]) + 8, RoundPx(btnY[3]), 3, 3, 0.0f, lineCol, kFillModeSolid);
        }
        const float padWave = 0.5f + 0.5f * std::sin(frameCount * 0.25f);
        for (int i = 0; i < 5; ++i) {                  // 押すボタンを光らせる(手本=水色、自分=黄色)
            const PadLayout& pl = kPadLayout[i];
            if ((padUse & pl.mask) == 0) continue;
            const bool ghostOn = (pose.keys & pl.mask) != 0;
            bool youOn = false;
            float tiltX = 0.0f, tiltY = 0.0f;
            if (pl.pad < 0) {
                youOn = padX != 0.0f || padY != 0.0f;
                if (youOn) { tiltX = padX * 8.0f; tiltY = padY * 8.0f; }
                else if (ghostOn) {
                    if (pose.keys & kKeyLeft) tiltX -= 8.0f;
                    if (pose.keys & kKeyRight) tiltX += 8.0f;
                    if (pose.keys & kKeyUp) tiltY -= 8.0f;
                    if (pose.keys & kKeyDown) tiltY += 8.0f;
                }
            }
            else youOn = Novice::IsPressButton(0, static_cast<PadButton>(pl.pad)) != 0;
            const int ringX = RoundPx(kCpRx[i] * cpScale), ringY = RoundPx(kCpRy[i] * cpScale);
            if (!ghostOn && !youOn) {
                GameViewport::DrawEllipse(RoundPx(btnX[i]), RoundPx(btnY[i]), ringX, ringY, 0.0f, 0x4F334480, kFillModeWireFrame);
                continue;
            }
            const unsigned int onCol = youOn ? 0xFFE040u : 0x40D0FFu;
            const int grow = 2 + static_cast<int>(3.0f * padWave);
            GameViewport::DrawEllipse(RoundPx(btnX[i]), RoundPx(btnY[i]), ringX + grow, ringY + grow, 0.0f, (onCol << 8) | 0x70u, kFillModeSolid);
            GameViewport::DrawEllipse(RoundPx(btnX[i]), RoundPx(btnY[i]), ringX + grow, ringY + grow, 0.0f, (onCol << 8) | 0xFFu, kFillModeWireFrame);
            if (pl.pad < 0) GameViewport::DrawEllipse(RoundPx(btnX[i] + tiltX), RoundPx(btnY[i] + tiltY), 5, 5, 0.0f, (onCol << 8) | 0xFFu, kFillModeSolid);
        }
    }

} // namespace

// ============================================================================
// チュートリアル中のカメラは常に固定(等倍・中心)にする。
// 本編が残した追従先(CameraBackgroundTuning::targetX/Y)や倍率の演出を持ち込まない。
static void LockTutorialCamera() {
    SetCameraZoomOverride(1.0f);                  // 等倍 → カメラ中心は画面中央で固定される
    CameraBackgroundTuning::targetX = 640.0f;     // 本編のプレイヤー位置などの持ち越しを消す
    CameraBackgroundTuning::targetY = 360.0f;
}

namespace Tutorial {

    void Init() {
        LoadAssets();
        InitEffect();                      // 引きはがし演出の画像を取得(本編を一度も通っていなくても出るように)
        AssetEditor::FixSettingsLocation();
        PlayerTuning::Load((AssetEditor::resourceRoot + "\\player_tuning_settings.txt").c_str());

        // 直前のシーンの状態を持ち越さない
        InitCamera();
        RenderCamera::SelectStage(1);
        CameraBackgroundTuning::SelectStage(1);
        SetBossMashCamera(false, 640.0f, 360.0f);
        SetLargeArenaCamera(false);
        SetLargeArenaCameraFree(false);
        LockTutorialCamera();
        UpdateCamera();

        ExactPlayerBattle::SetLargeArena(false);
        ExactPlayerBattle::SetBattleLook(false);       // チュートリアル中は通常の見た目のまま
        ExactPlayerBattle::SetPlayerTint(0xFFFFFFFF);
        ExactPlayerBattle::SetPlayerShake(0.0f, 0.0f);
        ExactPlayerBattle::SetDrawHidden(false);

        std::memset(curKeys, 0, sizeof(curKeys));
        std::memset(preKeys, 0, sizeof(preKeys));
        preNextHold = true;                // タイトルで押していたボタンを「次へ」と誤認しない
        preSkipHold = true;                // 同じく「スキップ」も誤認しない
        isPadMode = false;
        finished = false;
        frameCount = 0;
        transT = -1; transNext = 0;

        inConfirm = true;                  // 最初に「はい/いいえ」
        cT = 0; cChoice = 0; cDecided = -1; cOutT = 0;
        cCursorX = kConfirmYesX; cPreStick = false; cPreDecide = true;
        SetupStep(0);
    }

    // ============================================================================
    void Update() {
        if (finished) return;
        ++frameCount;
        UpdateEffect();                    // ネジのエフェクトのタイマー
        std::memcpy(preKeys, curKeys, sizeof(curKeys));
        Novice::GetHitKeyStateAll(curKeys);
        UpdateInputMode();
        if (inConfirm) { UpdateConfirm(); return; }
        if (GetIsHitStop()) {              // ヒットストップ中はプレイヤーと進行を止め、揺れだけ進める
            LockTutorialCamera();
            UpdateCamera();
            return;
        }

        // ---- 本編と同じプレイヤー・杭の処理 ----
        Vector2 points[kTotal];
        for (int i = 0; i < kTotal; ++i) points[i] = kHidden;
        for (int i = 0; i < kAnchorSlots; ++i) if (anchorOn[i]) points[i] = anchors[i];
        ExactPlayerBattle::SetMovingAnchorCount(0);
        ExactPlayerBattle::SetBossAnchorStart(kAnchorSlots);
        ExactPlayerBattle::Update(points, kTotal);
        const ExactPlayerBattle::Snapshot snap = ExactPlayerBattle::GetSnapshot();
        LockTutorialCamera();
        UpdateCamera();
        for (int h = 0; h < 2; ++h) {                  // 取れた杭は3秒後に復活させる(練習を続けられるように)
            const int pi = snap.peeledBackground[h];
            if (pi < 0 || pi >= kAnchorSlots) continue;
            // 引っ張り合いで抜けた時だけ演出(耐久切れで手が離れた時は出さない)。同じ杭では1回だけ
            if (stakeRespawnT[pi] < 0 && snap.releasedGrip[h] < 0 && (step == kStepPeel || step == kStepFree))
                PlayPeelImpact(anchors[pi]);
            stakeRespawnT[pi] = kStakeRespawnWait;
        }
        for (int i = 0; i < kAnchorSlots; ++i)
            if (stakeRespawnT[i] >= 0 && --stakeRespawnT[i] < 0) { ExactPlayerBattle::RequestResetStake(i); stakeWear[i] = 0.0f; }
        ExactPlayerBattle::SetDrawHidden(step == kStepHit || phase == kEnd);   // デモ・終了メッセージ中は本体を出さない

        // ---- 引きはがしの練習: 成功したら数え、少し待ってから最初の状態に戻して繰り返す ----
        if (step == kStepPeel && phase == kPractice && !goalDone) {
            if (peelWait == 0) {
                // 数えるのは「離れた2本の杭の間で縄が張って抜けた」時だけ。杭の耐久が尽きて触手を離した時(releasedGrip が立つ)は数えない
                const bool peeledByTug = (snap.peeledBackground[0] >= 0 && snap.releasedGrip[0] < 0) ||
                    (snap.peeledBackground[1] >= 0 && snap.releasedGrip[1] < 0);
                if (peeledByTug) {
                    ++peelCount;
                    peelPopT = 0;
                    peelWait = kPeelRoundWait;
                }
            }
            else if (--peelWait == 0 && peelCount < kPeelRounds) {
                ResetPeelRound();
            }
        }
        // 自由練習でも、引きはがせたら「お見事!」(回数は数えない)
        if (step == kStepFree && phase == kPractice &&
            ((snap.peeledBackground[0] >= 0 && snap.releasedGrip[0] < 0) ||
                (snap.peeledBackground[1] >= 0 && snap.releasedGrip[1] < 0))) {
            peelPopT = 0;
        }
        if (peelPopT >= 0 && ++peelPopT > kPeelPopLen) peelPopT = -1;

        // ---- 目標の判定 ----
        const bool tentHold[2] = {
            curKeys[DIK_Q] || curKeys[DIK_J] || Novice::IsPressButton(0, kPadButton8) || Novice::IsPressButton(0, kPadButton14),
            curKeys[DIK_E] || curKeys[DIK_K] || Novice::IsPressButton(0, kPadButton9) || Novice::IsPressButton(0, kPadButton15) };
        EvaluateEvents(snap, tentHold);
        UpdateStakeWear(snap);
        UpdatePeelRings();
        if (priPopT >= 0 && ++priPopT > kPeelPopLen) priPopT = -1;

        switch (step) {
        case 0: goalDone = evMoved && evJumped; break;
        case kStepReel: goalDone = evReeled; break;
        case kStepLaunch: goalDone = evReelLaunch; break;
        case kStepFree: goalDone = tentMoveFrames >= kFreeTentMoveFrames; break;   // 触手で動けばOK(1本でよい)
        case kStepPeel: goalDone = peelCount >= kPeelRounds; break;
        default: goalDone = false; break;                      // 当たり判定デモは「次へ」を押すまで進まない(達成なし・自動で進まない)
        }
        if (goalDone && okT < 0 && phase == kPractice) okT = 0;

        // ---- 進行(次へ・幕の転換) ----
        const bool nextHold = curKeys[DIK_RETURN] || curKeys[DIK_Z] || Novice::IsPressButton(0, kPadButton11);
        const bool nextPress = nextHold && !preNextHold;
        preNextHold = nextHold;

        // スキップ(幕が閉じたあとに終了メッセージへ)
        const bool skipHold = curKeys[kSkipKey] || Novice::IsPressButton(0, kPadSkip);
        const bool skipPress = skipHold && !preSkipHold;
        preSkipHold = skipHold;
        if (!finished && skipPress && transT < 0 && phase != kEnd) {
            transT = 0; transNext = -1;
        }
        // 「OK!」から一定時間たったら自動で次へ
        if (!finished && phase == kPractice && step != kStepFree && okT >= kAutoNextFrames && transT < 0) {   // 自由練習は自分で「次へ」
            transT = 0;
            transNext = (step + 1 < kStepNum) ? step + 1 : -1;
        }

        if (!finished && nextPress && transT < 0) {
            if (phase == kTalk) {
                const int mode = isPadMode ? 1 : 0;
                const int rows = lines[mode][step][line].rows < 1 ? 1 : lines[mode][step][line].rows;
                if (lineRevealT * kRevealSpeed < kLineW * rows && msgOpenT > 20) {
                    lineRevealT = 9999;                   // 文字を全部出す
                }
                else {
                    ++line; lineRevealT = 0;
                    if (line >= lineCount[step]) {
                        phase = kPractice; line = lineCount[step] - 1; practiceT = 0;
                        if (step == kStepHit) timer = 0;   // デモは最初から見せる
                    }
                }
            }
            else if (phase == kPractice) {
                if (step != kStepHit || practiceT >= kHitNextT) {
                    transT = 0;
                    transNext = (step + 1 < kStepNum) ? step + 1 : -1; // -1=終了メッセージへ
                }
            }
            else {
                Finish();                                              // 終了メッセージで決定 → 本編へ
            }
        }
        if (transT >= 0) {
            ++transT;
            if (transT == kTransHalf) {
                if (transNext >= 0) SetupStep(transNext);
                else {
                    phase = kEnd; line = 0; msgOpenT = 0; lineRevealT = 0; practiceT = 0; okT = -1;
                    ExactPlayerBattle::RequestReleaseAllGrips();
                }
            }
            if (transT >= kTransLen) transT = -1;
        }
        if (!finished && curKeys[DIK_R] && !preKeys[DIK_R] && phase != kEnd) SetupStep(step);                 // やり直し
        if (!finished && curKeys[DIK_BACK] && !preKeys[DIK_BACK]) SetupStep(phase == kEnd ? kStepNum - 1 : (step > 0 ? step - 1 : 0));   // 1つ戻る
        if (!finished && curKeys[DIK_ESCAPE] && !preKeys[DIK_ESCAPE]) Finish();                                 // スキップ

        ++timer; ++msgOpenT; ++lineRevealT;
        if (phase == kPractice) ++practiceT;
        if (okT >= 0) ++okT;
    }

    // ============================================================================
    void Draw() {
        RenderCamera::Scope camera(RenderCamera::None);
        if (inConfirm) { DrawConfirm(); return; }

        // ---- 舞台(画面座標) ----
        GameViewport::DrawSprite(0, 0, texWall, 1.0f, 1.0f, 0.0f, 0xFFFFFFFF);
        GameViewport::DrawSprite(0, 0, texCurtainBg, 1.0f, 1.0f, 0.0f, 0xFFFFFFFF);
        GameViewport::DrawSprite(0, 656, texFloor, 1.0f, 1.0f, 0.0f, 0xFFFFFFFF);
        DrawEffectAsBG();
        if ((step == kStepPeel || step == kStepFree) && phase != kEnd) DrawPeelRings();

        if (step == kStepPeel && phase != kEnd) { DrawPeelHelp(); DrawPeelOutsideHint(); }
        if (step == kStepFree && phase != kEnd) { DrawFreeHelp(); DrawPeelOutsideHint(); }

        if (phase == kPractice && step < kStepHit) DrawGhost();            // お手本の残像
        if (phase != kEnd && step == kStepHit) DrawHitDemo();              // 当たり判定デモ

        DrawEffectAsObj();
        ExactPlayerBattle::Draw();         // プレイヤー・触手・背景の杭(本編と同じ描画)
        DrawEffectAsUI();

        // ---- ここから画面座標のUI ----
        const int mode = isPadMode ? 1 : 0;

        // 操作ボード
        if (phase == kPractice && step < kStepHit) { if (isPadMode) DrawBoardPad(); else DrawBoardKeyboard(); }

        // ステップ見出し
        if (phase == kTalk && step < kStepNum) {
            float pop = EaseOutElastic(Clamp01(timer / 24.0f));
            if (timer >= 170) pop *= Clamp01(1.0f - (timer - 170) / 14.0f);
            DrawSpr(stepTex[step], 640.0f, 650.0f, 560, 84, 1.0f + 0.35f * (1.0f - pop), pop, 0xFFFFFFFF);
        }
        // 目標
        if (phase == kPractice && practiceT >= 8) {
            DrawSpr(step == kStepFree ? texGoalFree : goalTex[step], 760.0f, 128.0f, 640, 52, 1.0f, 1.0f, goalDone ? 0xFFFFA0FFu : 0xFFFFFFFFu);
            if (step == kStepPeel) DrawStamps(peelCount, kPeelRounds, peelPopT);
        }

        // セリフ窓
        {
            const bool talking = (phase == kTalk || phase == kEnd);
            const bool closing = (phase == kPractice && practiceT < 14);
            if (talking || closing) {
                const int msgStep = (phase == kEnd) ? kStepNum : step;
                const int msgLine = (phase == kEnd) ? 0 : line;
                float slide;
                if (talking) slide = (1.0f - EaseOutBack(Clamp01(msgOpenT / 22.0f))) * -260.0f;
                else { const float c = practiceT / 14.0f; slide = c * c * -260.0f; }
                const Line& now = lines[mode][msgStep][msgLine];
                const int rows = now.rows < 1 ? 1 : now.rows;
                int reveal = talking ? lineRevealT * kRevealSpeed : kLineW * rows;
                if (reveal > kLineW * rows) reveal = kLineW * rows;

                const int boxY = kMsgBoxY + static_cast<int>(slide);
                GameViewport::DrawQuad(kMsgBoxX, boxY, kMsgBoxX + kMsgBoxW, boxY, kMsgBoxX, boxY + kMsgBoxH,
                    kMsgBoxX + kMsgBoxW, boxY + kMsgBoxH, 0, 0, kMsgBoxW, kMsgBoxH, texMsgBox, 0xFFFFFFFF);
                const int lineY = kLineY + static_cast<int>(slide);
                for (int r = 0; r < rows && now.tex >= 0; ++r) {
                    int w = reveal - r * kLineW;
                    if (w > kLineW) w = kLineW;
                    if (w <= 0) break;
                    const int y = lineY + r * kLineRowH;
                    GameViewport::DrawQuad(kLineX, y, kLineX + w, y, kLineX, y + kLineRowH, kLineX + w, y + kLineRowH,
                        0, r * kLineRowH, w, kLineRowH, now.tex, 0xFFFFFFFF);
                }
                if (talking && reveal >= kLineW * rows && std::fabs(slide) < 1.0f) {       // 次へ進む合図
                    const float ay = float(kMsgBoxY + kMsgBoxH - 34) + 4.0f * std::sin(frameCount * 0.12f);   // ふよふよ(上下に浮くだけ)
                    DrawSpr(texBtnB, float(kMsgBoxX + kMsgBoxW - 44), ay, 48, 48, 1.0f, 1.0f, 0xFFFFFFFF);
                }
            }
        }

        // 達成(引きはがしは1回ごとにも「お見事!」)
        if (phase == kPractice && (step == kStepPeel || step == kStepFree)) DrawPeelNice();
        if (phase == kPractice && okT >= 0) DrawOkEffect(okT);

        // 案内
        const int nextTex = isPadMode ? texNextPad : texNext;
        if (phase == kTalk || phase == kEnd) {
            const float floatY = 6.0f * std::sin(frameCount * 0.12f);      // ふよふよ(上下に浮くだけ)
            DrawSpr(nextTex, float(kMsgBoxX + kMsgBoxW) - 210.0f, float(kMsgBoxY + kMsgBoxH) + 36.0f + floatY, 420, 50, 1.0f, 1.0f, 0xFFFFFFFF);
        }
        if (phase == kPractice && practiceT > 40) {
            const bool showNext = (goalDone && okT >= 30) || (step == kStepHit && practiceT >= kHitNextT);
            if (showNext) {
                DrawSpr(nextTex, 1000.0f, 672.0f, 420, 50, 1.0f, 1.0f, 0xFFFFFFFF);   // 動かさない
                // 自動で進むまでのゲージ(右下。だんだん埋まり、最後は点滅)
                if (step != kStepFree && goalDone && okT >= kAutoNextGaugeStart) {
                    const float autoRate = Clamp01(float(okT - kAutoNextGaugeStart) / float(kAutoNextFrames - kAutoNextGaugeStart));
                    const int gaugeW = 360, gaugeH = 14;
                    const int gaugeX = 1000 - gaugeW / 2, gaugeY = 632;
                    const bool gaugeBlink = (autoRate > 0.8f && (frameCount / 4) % 2 == 0);
                    GameViewport::FillRect(gaugeX - 4, gaugeY - 4, gaugeW + 8, gaugeH + 8, 0x4F3344FF);   // 縁
                    GameViewport::FillRect(gaugeX, gaugeY, gaugeW, gaugeH, 0xFFF6E0FF);                 // 背景
                    GameViewport::FillRect(gaugeX, gaugeY, int(gaugeW * autoRate), gaugeH, gaugeBlink ? 0xFF8060FF : 0xFFC040FF);   // 中身
                }
            }
            else if (step != kStepHit) {
                DrawSpr(texTry, 1060.0f, 672.0f, 360, 50, 1.0f, 1.0f, 0xFFFFFFFF);
            }
        }
        if (phase == kEnd) DrawSpr(texComplete, 190.0f, 40.0f, 340, 52, 1.0f, 1.0f, 0xFFFFFFFF);

        // スキップの案内(左下。大きく点滅)
        if (phase != kEnd && transT < 0) {
            const float skipBlink = 0.5f + 0.5f * std::sin(frameCount * 0.2f);
            const unsigned int skipAlpha = static_cast<unsigned int>(110.0f + 145.0f * skipBlink);
            DrawSpr(isPadMode ? texSkipPad : texSkipKey, 185.0f, 620.0f, 330, 64, 1.0f, 1.0f, 0xFFFFFF00u | skipAlpha);
        }

        // 幕の転換(左右から閉じて開く)
        if (transT >= 0) {
            float cover;
            if (transT < kTransHalf) { const float p = float(transT) / kTransHalf; cover = p * p; }
            else { const float p = float(transT - kTransHalf) / (kTransLen - kTransHalf); cover = (1.0f - p) * (1.0f - p); }
            DrawCurtain(cover);
        }
    }

    bool IsFinished() { return finished; }

} // namespace Tutorial
