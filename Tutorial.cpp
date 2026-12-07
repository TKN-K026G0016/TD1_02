#include "GameViewport.h"

#include "Tutorial.h"
#include "Camera.h"
#include "Effect.h"
#include "ExactPlayerBattle.h"
#include "ArmorTensionSystem.h"
#include "PeelEditorSettings.h"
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

namespace {

    // ------------------------------------------------------------------
    // 定数
    // ------------------------------------------------------------------
    constexpr float kPi = 3.14159265f;
    constexpr int kStepNum = 11;                 // 0〜10
    constexpr int kStepHit = 10;                 // 当たり判定デモ
    constexpr int kLineMax = 3;                  // 1ステップのセリフ最大数
    constexpr int kLineRowH = 40;                // セリフ1行の高さ
    constexpr int kRevealSpeed = 22;             // 文字送りの速さ
    constexpr int kMsgBoxX = 160, kMsgBoxY = 16, kMsgBoxW = 960, kMsgBoxH = 190;
    constexpr int kLineX = 190, kLineY = 78, kLineW = 900;
    constexpr int kTransHalf = 26;               // 幕が閉じ切るまで
    constexpr int kTransLen = 52;                // 幕の転換の長さ
    constexpr int kSwingNeed = 3;                // 交互に掴む杭の数
    constexpr int kScrewRespawnFrames = 240;     // 外れたネジが戻るまで
    constexpr int kHitDemoLen = 540;             // 当たり判定デモ1周
    constexpr int kAutoNextFrames = 420;         // 「OK!」から自動で進むまで(60fpsで7秒)
    constexpr int kAutoNextGaugeStart = 30;      // 自動で進むゲージを出し始める(OK!から)フレーム
    constexpr int kSkipKey = DIK_TAB;            // スキップのキー
    constexpr PadButton kPadSkip = kPadButton4;  // スキップのボタン(スタート)

    // 本編と同じ並び: [0,kAnchorSlots)=背景の杭 / その後ろ=ボス側ターゲット(ネジ)
    constexpr int kAnchorSlots = 3;
    constexpr int kTotal = kAnchorSlots + PeelEditor::kTargetCount;
    constexpr int kScrewPart = 1;                // 練習用ネジの部位番号(0と9は本編で除外されている)

    // 画像のファイル番号。最後の要素は終了メッセージ
    const int kFileNo[kStepNum + 1] = { 1, 2, 3, 4, 5, 6, 7, 12, 8, 9, 10, 11 };

    enum Phase { kTalk, kPractice, kEnd };
    enum Step { kStepLoose = 5, kStepSwing = 7, kStepRelease = 8, kStepPeel = 9 };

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
    constexpr float kTipHitRadius = 24.0f, kBulletRadius = 12.0f;

    // 確認画面
    constexpr int kWakabaW = 130, kWakabaH = 290, kWakabaInFrames = 18;
    constexpr float kWakabaY = 85.0f;
    constexpr int kConfirmTextT = 22, kConfirmChoiceT = 32, kConfirmInputT = 40, kConfirmOutFrames = 22;
    constexpr float kConfirmTextY = 470.0f, kConfirmChoiceY = 590.0f, kConfirmYesX = 520.0f, kConfirmNoX = 760.0f;

    // キー/ボタンの識別(お手本・操作ボード用)
    constexpr int kKeyLeft = 1, kKeyRight = 2, kKeyUp = 4, kKeyDown = 8;
    constexpr int kKeyJump = 16, kKeyTentL = 32, kKeyTentR = 64, kKeyRelease = 128;

    // ステップごとの配置
    // screwがtrueの杭は緩めて引きはがせる。
    constexpr Vector2 kGpStep1 = { 760.0f, 260.0f };
    constexpr Vector2 kGpStep2 = { 820.0f, 300.0f };
    constexpr Vector2 kGpStep3 = { 820.0f, 220.0f };
    constexpr Vector2 kGpStep4 = { 820.0f, 220.0f };
    constexpr Vector2 kStakeStep5 = { 820.0f, 300.0f };
    constexpr Vector2 kGpStep6L = { 440.0f, 230.0f };
    constexpr Vector2 kGpStep6R = { 840.0f, 230.0f };
    constexpr Vector2 kGpStepRelease = { 820.0f, 220.0f };
    constexpr Vector2 kGpSwing1 = { 300.0f, 300.0f };
    constexpr Vector2 kGpSwing2 = { 620.0f, 230.0f };
    constexpr Vector2 kGpSwing3 = { 940.0f, 310.0f };
    constexpr Vector2 kStakeStep7B = { 800.0f, 520.0f };   // 剥がす杭(耐久は半分)
    constexpr float kStakeStep7BLoose = 0.5f;
    constexpr Vector2 kGpStep7Far = { 320.0f, 520.0f };    // 杭から480px離れたGP

    struct Gp { float x, y; bool screw; float loose; };
    struct StepDef { float startX; int count; Gp gp[3]; };
    constexpr Gp kNone = { 0.0f, 0.0f, false, 0.0f };
    const StepDef kSteps[kStepNum] = {
        { 200.0f, 0, { kNone, kNone, kNone } },                                                           // 0 移動・ジャンプ
        { 500.0f, 1, { { kGpStep1.x, kGpStep1.y, false, 0.0f }, kNone, kNone } },                         // 1 触手を撃つ
        { 560.0f, 1, { { kGpStep2.x, kGpStep2.y, false, 0.0f }, kNone, kNone } },                         // 2 巻き取り
        { 640.0f, 1, { { kGpStep3.x, kGpStep3.y, false, 0.0f }, kNone, kNone } },                         // 3 GPを離す
        { 640.0f, 1, { { kGpStep4.x, kGpStep4.y, false, 0.0f }, kNone, kNone } },                         // 4 巻き取りから飛び出す
        { 560.0f, 1, { { kStakeStep5.x, kStakeStep5.y, true, 0.0f }, kNone, kNone } },                    // 5 緩ませ
        { 640.0f, 2, { { kGpStep6L.x, kGpStep6L.y, false, 0.0f }, { kGpStep6R.x, kGpStep6R.y, false, 0.0f }, kNone } },   // 6 2本目
        { 140.0f, 3, { { kGpSwing1.x, kGpSwing1.y, false, 0.0f }, { kGpSwing2.x, kGpSwing2.y, false, 0.0f }, { kGpSwing3.x, kGpSwing3.y, false, 0.0f } } },  // 7 渡る
        { 520.0f, 1, { { kGpStepRelease.x, kGpStepRelease.y, false, 0.0f }, kNone, kNone } },             // 8 緊急解除
        { 560.0f, 2, { { kStakeStep7B.x, kStakeStep7B.y, true, kStakeStep7BLoose }, { kGpStep7Far.x, kGpStep7Far.y, false, 0.0f }, kNone } },   // 9 引き剥がし
        { 200.0f, 0, { kNone, kNone, kNone } },                                                           // 10 当たり判定デモ(本体は隠す)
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
    const int kGhostLoop[kStepNum] = { 240, 200, 240, 240, 300, 360, 300, 260, 240, 400, 1 };
    const int kStepKeyMask[kStepNum] = {
        kKeyLeft | kKeyRight | kKeyJump,
        kKeyUp | kKeyDown | kKeyLeft | kKeyRight | kKeyTentL | kKeyTentR,
        kKeyUp | kKeyDown | kKeyLeft | kKeyRight | kKeyTentL | kKeyTentR,
        kKeyUp | kKeyDown | kKeyLeft | kKeyRight | kKeyTentL | kKeyTentR,
        kKeyUp | kKeyDown | kKeyLeft | kKeyRight | kKeyTentL | kKeyTentR,
        kKeyUp | kKeyDown | kKeyLeft | kKeyRight | kKeyTentL | kKeyTentR,
        kKeyUp | kKeyDown | kKeyLeft | kKeyRight | kKeyTentL | kKeyTentR,
        kKeyUp | kKeyDown | kKeyLeft | kKeyRight | kKeyTentL | kKeyTentR,
        kKeyUp | kKeyDown | kKeyLeft | kKeyRight | kKeyTentL | kKeyTentR | kKeyRelease,
        kKeyUp | kKeyDown | kKeyLeft | kKeyRight | kKeyTentL | kKeyTentR | kKeyRelease,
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
            float p = Clamp01((tt - t0) / 12.0f);
            if (tt > t1 - 10) p = Clamp01((t1 - tt) / 10.0f);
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
        case 1:
            if (t >= 15 && t < 45) g.keys |= kKeyUp | kKeyRight;
            if (t >= 30 && t < 40) g.keys |= kKeyTentR;
            Shot(1, kGpStep1, t, 30, 50);
            break;
        case 2: {
            const float dx = kGpStep2.x - sx0, dy = kGpStep2.y - gy;
            const float dl = std::sqrt(dx * dx + dy * dy);
            if (t >= 15 && t < 135) g.keys |= kKeyUp | kKeyRight;
            if (t >= 30 && t < 135) g.keys |= kKeyTentR;
            if (t >= 45 && t < 100) {
                const float p = Clamp01((t - 45) / 55.0f);
                g.pos.x = Lerpf(sx0, kGpStep2.x, p);
                g.pos.y = Lerpf(gy, kGpStep2.y, p);
            }
            else if (t >= 135) {
                const float q = Clamp01((t - 135) / 35.0f);
                g.pos.x = kGpStep2.x + dx / dl * 90.0f * q;
                g.pos.y = kGpStep2.y + dy / dl * 90.0f * q - 40.0f * std::sin(kPi * q);
            }
            Shot(1, kGpStep2, t, 30, 150);
            break;
        }
        case 3:
            if (t >= 15 && t < 45) g.keys |= kKeyUp | kKeyRight;
            if (t >= 30 && t < 48) g.keys |= kKeyTentR;
            if (t >= 40) {
                const float p = Clamp01((t - 40) / 12.0f) * 0.18f;
                g.pos = { Lerpf(sx0, kGpStep3.x, p), Lerpf(gy, kGpStep3.y, p) };
            }
            Shot(1, kGpStep3, t, 30, 58);
            break;
        case 4:
            if (t >= 15 && t < 72) g.keys |= kKeyUp | kKeyRight;
            if (t >= 30 && t < 72) g.keys |= kKeyTentR;
            if (t >= 42) {
                const float p = Clamp01((t - 42) / 30.0f) * 0.5f;
                const float q = Clamp01((t - 72) / 28.0f);
                g.pos.x = Lerpf(sx0, kGpStep4.x, p) + 95.0f * q;
                g.pos.y = Lerpf(gy, kGpStep4.y, p) - 70.0f * std::sin(kPi * q);
            }
            Shot(1, kGpStep4, t, 30, 82);
            break;
        case 5: {
            const int ct = t % 90;
            const Vector2 mid = { sx0 + (kStakeStep5.x - sx0) * 0.55f, gy + (kStakeStep5.y - gy) * 0.55f };
            if (ct >= 5 && ct < 65) g.keys |= kKeyUp | kKeyRight;
            if (ct >= 15 && ct < 65) g.keys |= kKeyTentR;
            if (ct >= 25 && ct < 60) {
                const float p = Clamp01((ct - 25) / 35.0f);
                g.pos.x = Lerpf(sx0, mid.x, p); g.pos.y = Lerpf(gy, mid.y, p);
            }
            else if (ct >= 60 && ct < 75) g.pos = mid;
            else if (ct >= 75) {
                const float p = Clamp01((ct - 75) / 15.0f);
                g.pos.x = Lerpf(mid.x, sx0, p); g.pos.y = Lerpf(mid.y, gy, p);
            }
            Shot(1, kStakeStep5, ct, 15, 80);
            break;
        }
        case 6:
            g.pos.x = 640.0f;
            if (t >= 10 && t < 40) g.keys |= kKeyUp | kKeyLeft;
            if (t >= 25 && t < 110) g.keys |= kKeyTentL;
            if (t >= 70 && t < 100) g.keys |= kKeyUp | kKeyRight;
            if (t >= 85 && t < 110) g.keys |= kKeyTentR;
            Shot(0, kGpStep6L, t, 25, 120);
            Shot(1, kGpStep6R, t, 85, 120);
            break;
        case 7: {
            auto Dir = [](Vector2 from, Vector2 to, float& nx, float& ny) {
                nx = to.x - from.x; ny = to.y - from.y;
                const float l = std::sqrt(nx * nx + ny * ny);
                nx /= l; ny /= l;
                };
            float n1x, n1y, n2x, n2y, n3x, n3y;
            Dir({ sx0, gy }, kGpSwing1, n1x, n1y);
            const Vector2 e1 = { kGpSwing1.x + n1x * 70.0f, kGpSwing1.y + n1y * 70.0f };
            Dir(e1, kGpSwing2, n2x, n2y);
            const Vector2 e2 = { kGpSwing2.x + n2x * 70.0f, kGpSwing2.y + n2y * 70.0f };
            Dir(e2, kGpSwing3, n3x, n3y);
            const Vector2 e3 = { kGpSwing3.x + n3x * 70.0f, kGpSwing3.y + n3y * 70.0f };
            if (t >= 15 && t < 220) g.keys |= kKeyUp | kKeyRight;
            if (t >= 25 && t < 75) g.keys |= kKeyTentL;
            if (t >= 85 && t < 135) g.keys |= kKeyTentR;
            if (t >= 145 && t < 200) g.keys |= kKeyTentL;
            if (t < 30) { g.pos = { sx0, gy }; }
            else if (t < 65) { const float p = (t - 30) / 35.0f; g.pos = { Lerpf(sx0, kGpSwing1.x, p), Lerpf(gy, kGpSwing1.y, p) }; }
            else if (t < 90) { const float q = (t - 65) / 25.0f; g.pos = { kGpSwing1.x + n1x * 70.0f * q, kGpSwing1.y + n1y * 70.0f * q - 35.0f * std::sin(kPi * q) }; }
            else if (t < 125) { const float p = (t - 90) / 35.0f; g.pos = { Lerpf(e1.x, kGpSwing2.x, p), Lerpf(e1.y, kGpSwing2.y, p) }; }
            else if (t < 150) { const float q = (t - 125) / 25.0f; g.pos = { kGpSwing2.x + n2x * 70.0f * q, kGpSwing2.y + n2y * 70.0f * q - 35.0f * std::sin(kPi * q) }; }
            else if (t < 185) { const float p = (t - 150) / 35.0f; g.pos = { Lerpf(e2.x, kGpSwing3.x, p), Lerpf(e2.y, kGpSwing3.y, p) }; }
            else if (t < 215) { const float q = (t - 185) / 30.0f; g.pos = { kGpSwing3.x + n3x * 70.0f * q, kGpSwing3.y + n3y * 70.0f * q - 35.0f * std::sin(kPi * q) }; }
            else g.pos = e3;
            Shot(0, kGpSwing1, t, 25, 90);
            Shot(1, kGpSwing2, t, 85, 150);
            Shot(0, kGpSwing3, t, 145, 215);
            break;
        }
        case 8: {
            const float dx = kGpStepRelease.x - sx0, dy = kGpStepRelease.y - gy;
            const float dl = std::sqrt(dx * dx + dy * dy);
            const Vector2 mid = { sx0 + dx * 0.45f, gy + dy * 0.45f };
            const float lvx = dx / dl * 7.0f, lvy = dy / dl * 14.0f;
            if (t >= 15 && t < 80) g.keys |= kKeyUp | kKeyRight;
            if (t >= 30 && t < 80) g.keys |= kKeyTentR;
            if (t >= 76 && t < 90) g.keys |= kKeyRelease;
            if (t >= 45 && t < 80) {
                const float p = Clamp01((t - 45) / 35.0f);
                g.pos = { Lerpf(sx0, mid.x, p), Lerpf(gy, mid.y, p) };
            }
            else if (t >= 80) {
                const float ft = static_cast<float>((t < 150 ? t : 150) - 80);
                g.pos.x = mid.x + lvx * ft;
                g.pos.y = mid.y + lvy * ft + 0.5f * kGravity * ft * ft;
                if (g.pos.y > gy) g.pos.y = gy;
                if (t >= 160) {
                    const float landX = mid.x + lvx * 70.0f;
                    g.pos.x = Lerpf(landX, sx0, Clamp01((t - 160) / 70.0f));
                    g.faceRight = false;
                    if (t < 230) g.keys |= kKeyLeft;
                }
            }
            Shot(1, kGpStepRelease, t, 30, 90);
            break;
        }
        case 9:
            g.pos.x = sx0;
            if (t >= 5 && t < 35) g.keys |= kKeyRight;
            if (t >= 20 && t < 190) g.keys |= kKeyTentL;
            if (t >= 80 && t < 190) g.keys |= kKeyLeft;
            if (t >= 90 && t < 190) g.keys |= kKeyTentR;
            if (t >= 110 && t < 160) {
                const float p = Clamp01((t - 110) / 50.0f);
                g.pos = { Lerpf(sx0, 400.0f, p), Lerpf(gy, 540.0f, p) };
            }
            else if (t >= 160) g.pos = { 400.0f, 540.0f };
            Shot(0, kStakeStep7B, t, 20, 200);
            Shot(1, kGpStep7Far, t, 90, 200);
            break;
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
        { "A", kKeyRelease, 10 }, { "X", kKeyJump, 12 },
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
    Texture boltTex = {}, boltMeterTex = {};   // ネジとゆるみゲージ
    int texGripMark = -1, texLR = -1, texBlock = -1, texStake = -1, texNumber = -1;
    int hitCapTex[3] = { -1, -1, -1 };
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
        texOk = Tex("ok_banner.png");
        texNext = Tex("prompt_next.png");
        texNextPad = Tex("prompt_next_pad.png");
        texTry = Tex("prompt_try.png");
        texWipe = Tex("curtain.png");
        texComplete = Tex("ui/tutorial_complete.png");
        texSkipKey = Tex("ui/skip_key.png");          // 330x64 「SKIP: TAB」
        texSkipPad = Tex("ui/skip_pad.png");          // 330x64 「SKIP: (START)」
        texBtnB = Tex("ui/btn_b.png");                // 48x48 セリフ窓右下のBボタン
        texGhostLabel = Tex("ghost_label.png");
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
        boltTex = GetTexture(TextureType::Bolt);
        boltMeterTex = GetTexture(TextureType::BoltMeter);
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
    ArmorTensionSystem tension;
    char curKeys[256] = {};
    char preKeys[256] = {};
    bool preNextHold = false;
    bool preReleaseHold = false;
    bool isPadMode = false;
    bool preSkipHold = false;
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
    Vector2 screwPos = {};
    bool screwHas = false;             // このステップにネジがあるか
    bool screwOn = false;              // いま取り付いているか
    float screwBaseLoose = 0.0f;
    int screwGone = 0;                 // 外れてから戻るまでの残りフレーム

    // 進行
    int step = 0, phase = kTalk, line = 0, timer = 0;
    int msgOpenT = 0, lineRevealT = 0, practiceT = 0, okT = -1;
    int transT = -1, transNext = 0;
    bool goalDone = false;

    // 達成イベント
    bool evMoved, evJumped, evCaught, evPull, evLetGo, evReelLaunch, evLoose, evTwo, evPeel, evRelease;
    int moveFrames = 0;
    int swingCount = 0, swingLastHand = -1, swingLastIdx = -1;
    int prevGrip[2] = { -1, -1 };
    bool wasReeling[2] = { false, false };
    bool prevAnyGrip = false;
    int holdHand = -1;                 // 練習用ネジを掴んでいる手(引き剥がし案内用)
    bool holdScrew = false, holdFar = false;
    float lastGapNow = -1.0f;

    const Vector2 kHidden = { 100000.0f, 100000.0f };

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
                GameViewport::DrawLine(RoundPx(cx + std::cos(a0) * rr), RoundPx(cy + std::sin(a0) * rr),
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
    // 引き剥がしの距離表示(now<0なら「必要」だけ)
    void DrawPeelGauge(int cx, int cy, int now, int need, bool isOk) {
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
    void SetupStep(int s) {
        step = s; phase = kTalk; line = 0; timer = 0; goalDone = false;
        msgOpenT = 0; lineRevealT = 0; practiceT = 0; okT = -1;
        evMoved = evJumped = evCaught = evPull = evLetGo = evReelLaunch = evLoose = evTwo = evPeel = evRelease = false;
        moveFrames = 0;
        swingCount = 0; swingLastHand = -1; swingLastIdx = -1;
        for (int h = 0; h < 2; ++h) { prevGrip[h] = -1; wasReeling[h] = false; }
        prevAnyGrip = false;
        holdHand = -1; holdScrew = holdFar = false; lastGapNow = -1.0f;

        const StepDef& d = kSteps[s];
        ExactPlayerBattle::SetStartX(d.startX);        // 開始位置(要パッチ。下記)
        ExactPlayerBattle::Reset();
        tension.Reset();

        for (int i = 0; i < kAnchorSlots; ++i) anchorOn[i] = false;
        screwHas = false; screwOn = false; screwGone = 0;
        int n = 0;
        for (int i = 0; i < d.count; ++i) {
            const Gp& g = d.gp[i];
            const Vector2 p = { g.x, 720.0f - g.y };   // 画面座標 → ワールド座標
            if (g.screw) {
                screwPos = p; screwHas = true; screwOn = true; screwBaseLoose = g.loose;
                tension.SetLoosen(kScrewPart, g.loose);
            }
            else if (n < kAnchorSlots) {
                anchors[n] = p; anchorOn[n] = true; ++n;
            }
        }
    }

    // 触手を出して違う杭を掴むたびに数える(同じ手が続く・同じ杭は数え直し)
    void OnGrab(int hand, int idx) {
        if (swingLastHand < 0) swingCount = 1;
        else if (hand != swingLastHand && idx != swingLastIdx) ++swingCount;
        else swingCount = 1;
        swingLastHand = hand;
        swingLastIdx = idx;
    }

    const char* GripLessonText(int lesson) {
        if (lesson == 3) return "Release the arm button to detach from a GP.";
        if (lesson == 4) return "Hold to reel in. Release while reeling to launch.";
        return nullptr;
    }

    // スナップショットから達成状況を調べる
    void EvaluateEvents(const ExactPlayerBattle::Snapshot& snap, bool releaseHeld) {
        bool grip[2];

        holdHand = -1; holdScrew = holdFar = false;
        for (int h = 0; h < 2; ++h) {
            const int idx = snap.handGripIndex[h];
            grip[h] = idx >= 0;
            if (snap.handPulling[h]) evPull = true;
            if (snap.releasedGrip[h] >= 0) {
                evLetGo = true;
                if (wasReeling[h]) evReelLaunch = true;
            }
            if (grip[h] && idx != prevGrip[h]) OnGrab(h, idx);                                  // 新しく掴んだ
            if (idx == kAnchorSlots + kScrewPart) { holdScrew = true; holdHand = h; }
            if (idx == 0) holdFar = true;
            wasReeling[h] = snap.handPulling[h];
            prevGrip[h] = idx;
        }
        if (grip[0] || grip[1]) evCaught = true;
        if (grip[0] && grip[1]) evTwo = true;

        // 掴んでいたのに、解除ボタンを押して外れた
        const bool anyGrip = grip[0] || grip[1];
        if (prevAnyGrip && !anyGrip && (releaseHeld || preReleaseHold)) evRelease = true;
        prevAnyGrip = anyGrip;

        if (std::fabs(snap.velocity.x) > 1.0f) ++moveFrames;
        if (moveFrames >= 40) evMoved = true;
        if (snap.velocity.y > 10.0f) evJumped = true;                         // ワールドは上が+
        if (step == kStepLoose && screwOn && tension.Loosen(kScrewPart) >= 0.5f) evLoose = true;

        // 解説中の操作は数えない
        if (phase != kPractice) {
            evMoved = evJumped = evCaught = evPull = evLetGo = evReelLaunch = evLoose = evTwo = evPeel = evRelease = false;
            moveFrames = 0; swingCount = 0; swingLastHand = -1; swingLastIdx = -1;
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
        GameViewport::DrawBox(0, 0, 1280, 720, 0.0f, 0x10142AFF, kFillModeSolid);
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
            GameViewport::DrawBox(0, 0, 1280, 720, 0.0f, 0xFFFFFF00u | static_cast<unsigned int>(70.0f * (1.0f - (cT - kWakabaInFrames) / 5.0f)), kFillModeSolid);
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
    void DrawHitDemo() {
        const int dt = timer % kHitDemoLen;
        const float dpx = kDemoPlayerX, dpy = kDemoPlayerY;
        const Vector2 base = { dpx, dpy }, gpPos = { dpx, kDemoGpY };
        const bool demoOut = dt >= 170 && dt < 430;
        const bool bodyActive = dt < 170 || dt >= 430;
        float ext = 0.0f;
        if (dt >= 170 && dt < 410) ext = Clamp01((dt - 170) / 20.0f);
        else if (dt >= 410 && dt < 430) ext = 1.0f - (dt - 410) / 20.0f;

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
        const float bodyHitX = dpx + kPlayerHalfW + kBulletRadius;
        const float tipHitX = fullTip.x + kTipHitRadius + kBulletRadius;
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
        float shake = 0.0f;
        if (dt >= hitA && dt < hitA + 10) shake = dt % 2 == 0 ? 3.0f : -3.0f;
        DrawBodyAnim(dpx + shake, dpy, true, AssetEditor::Handle(AssetEditor::PlayerIdle), 0, bodyActive ? 0xFFFFFFFF : 0xFFFFFF70);
        if (bodyActive) {                              // 本体の判定
            DrawSpr(texHitBody, dpx + shake, dpy, 64, 128, 1.0f, 1.0f, 0xFFFFFFFF);
            if (dt >= hitA && dt < hitA + 6) {
                Novice::SetBlendMode(kBlendModeAdd);
                DrawSpr(texHitBody, dpx + shake, dpy, 64, 128, 1.0f, 1.0f, 0xFFFFFFFF);
                Novice::SetBlendMode(kBlendModeNormal);
            }
        }
        if (demoOut) {                                 // 触手先端の判定
            DrawSpr(texHitRing, tipNow.x, tipNow.y, 48, 48, 1.0f, 1.0f, 0xFFFFFFFF);
            Novice::SetBlendMode(kBlendModeAdd);
            DrawSpr(texHitRing, tipNow.x, tipNow.y, 48, 48, 1.0f, 1.0f, 0xFFFFFF5A);
            Novice::SetBlendMode(kBlendModeNormal);
        }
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
        if (!screwOn) return;
        const Vector2 sp = ToScr(screwPos);
        const float loose = tension.Loosen(kScrewPart);
        const int need = static_cast<int>(tension.RequiredTension(kScrewPart));
        DrawPeelGauge(RoundPx(sp.x), RoundPx(sp.y) + kTileSize / 2 + 24, -1, need, true);
        Vector2 farPos = {}; bool hasFar = false;
        if (anchorOn[0]) { farPos = ToScr(anchors[0]); hasFar = true; }

        if (holdScrew && holdFar && hasFar) {          // 両方掴んでいる: 線と距離
            const float dx = sp.x - farPos.x, dy = sp.y - farPos.y;
            const float ld = std::sqrt(dx * dx + dy * dy);
            const bool ok = ld >= need;
            GameViewport::DrawLine(RoundPx(sp.x), RoundPx(sp.y), RoundPx(farPos.x), RoundPx(farPos.y), ok ? 0x60FF60FF : 0xFF6060FF);
            DrawPeelGauge(RoundPx((sp.x + farPos.x) * 0.5f), RoundPx((sp.y + farPos.y) * 0.5f) - 28, static_cast<int>(ld), need, ok);
        }
        (void)loose;
        if (phase != kPractice || !hasFar) return;

        // 今やることを順番に光らせる(1:杭をつかむ → 2:遠いGPを巻く → 3:巻き続ける)
        const float wave = 0.5f + 0.5f * std::sin(frameCount * 0.15f);
        int gx = 0, gy = 0, guideTexIdx = 0;
        unsigned int gcol = 0xFFE040FF;
        if (!holdScrew) { gx = RoundPx(sp.x); gy = RoundPx(sp.y); guideTexIdx = 0; }
        else if (!holdFar) {
            gx = RoundPx(farPos.x); gy = RoundPx(farPos.y); gcol = 0x60FF60FF;
            const int other = 1 - holdHand;                                   // 杭を掴んでいない方の手
            guideTexIdx = isPadMode ? 1 + other : 3 + other;                  // 1:L 2:R 3:Q 4:E
        }
        else { gx = RoundPx((sp.x + farPos.x) * 0.5f); gy = RoundPx(sp.y) - 70; gcol = 0x60FF60FF; guideTexIdx = 5; }
        if (!holdScrew || !holdFar) {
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
                GameViewport::DrawBox(int(keyX - w * 0.5f) - 4, int(keyY - h * 0.5f) - 4, w + 8, h + 8, 0.0f, (glowC << 8) | glowA, kFillModeSolid);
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
        static const float kCpX[5] = { 105.0f, 295.0f, 105.0f, 300.0f, 266.0f };   // L R スティック A X の絵の中の位置
        static const float kCpY[5] = { 30.0f, 30.0f, 98.0f, 126.0f, 96.0f };
        static const float kCpR[5] = { 40.0f, 40.0f, 36.0f, 20.0f, 20.0f };
        const float cpScale = 0.5f;
        const bool hasTent = (padUse & (kKeyTentL | kKeyTentR)) != 0;
        int padTotalH = kBoardPad * 2 + 135 + 8 + kBoardLabelH;
        if (hasTent) padTotalH += kBoardLabelH + 8;
        const float padPop = EaseOutBack(Clamp01((practiceT - 2) / 20.0f));
        const int padBoardX = kBoardX + static_cast<int>((1.0f - padPop) * -static_cast<float>(kBoardW + 40));
        DrawFrame9(padBoardX, kBoardY, kBoardW, padTotalH, 0xFFFFFFFF);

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
        // 本編のボタン配置に合わせ、解除=A(下側)、ジャンプ=X(上側)にする。
        const float jumpLabelCy = float(ctrlTop) + 22.0f;
        const float releaseLabelCy = float(ctrlTop) + 70.0f;
        if (hasTent) {
            DrawSpr(labelTex[1][0], cpCx, tentLabelCy, kBoardLabelW, kBoardLabelH, 1.0f, 1.0f, 0xFFFFFF00u | padLabelA);
            for (int i = 0; i < 2; ++i) {
                GameViewport::DrawLine(RoundPx(btnX[i]), RoundPx(tentLabelCy) + kBoardLabelH / 2, RoundPx(btnX[i]), RoundPx(btnY[i]) - 10, lineCol);
                GameViewport::DrawEllipse(RoundPx(btnX[i]), RoundPx(btnY[i]) - 10, 3, 3, 0.0f, lineCol, kFillModeSolid);
            }
        }
        if ((padUse & (kKeyLeft | kKeyRight | kKeyUp | kKeyDown)) != 0) {
            DrawSpr(labelTex[1][1], cpCx, moveLabelCy, kBoardLabelW, kBoardLabelH, 1.0f, 1.0f, 0xFFFFFF00u | padLabelA);
            GameViewport::DrawLine(RoundPx(btnX[2]), RoundPx(moveLabelCy) - kBoardLabelH / 2, RoundPx(btnX[2]), RoundPx(btnY[2]) + 16, lineCol);
            GameViewport::DrawEllipse(RoundPx(btnX[2]), RoundPx(btnY[2]) + 16, 3, 3, 0.0f, lineCol, kFillModeSolid);
        }
        if ((padUse & kKeyRelease) != 0) {             // A
            DrawSpr(labelTex[1][3], sideLabelCx, releaseLabelCy, kBoardLabelW, kBoardLabelH, 0.95f, 0.95f, 0xFFFFFF00u | padLabelA);
            GameViewport::DrawLine(RoundPx(btnX[3]) + 12, RoundPx(btnY[3]), RoundPx(sideLabelCx) - 95, RoundPx(releaseLabelCy), lineCol);
            GameViewport::DrawEllipse(RoundPx(btnX[3]) + 12, RoundPx(btnY[3]), 3, 3, 0.0f, lineCol, kFillModeSolid);
        }
        if ((padUse & kKeyJump) != 0) {                // X
            DrawSpr(labelTex[1][2], sideLabelCx, jumpLabelCy, kBoardLabelW, kBoardLabelH, 0.95f, 0.95f, 0xFFFFFF00u | padLabelA);
            GameViewport::DrawLine(RoundPx(btnX[4]) + 12, RoundPx(btnY[4]), RoundPx(sideLabelCx) - 95, RoundPx(jumpLabelCy), lineCol);
            GameViewport::DrawEllipse(RoundPx(btnX[4]) + 12, RoundPx(btnY[4]), 3, 3, 0.0f, lineCol, kFillModeSolid);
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
            const int ringR = static_cast<int>(kCpR[i] * cpScale);
            if (!ghostOn && !youOn) {
                GameViewport::DrawEllipse(RoundPx(btnX[i]), RoundPx(btnY[i]), ringR, ringR, 0.0f, 0x4F334480, kFillModeWireFrame);
                continue;
            }
            const unsigned int onCol = youOn ? 0xFFE040u : 0x40D0FFu;
            const int glowR = ringR + 2 + static_cast<int>(3.0f * padWave);
            GameViewport::DrawEllipse(RoundPx(btnX[i]), RoundPx(btnY[i]), glowR, glowR, 0.0f, (onCol << 8) | 0x70u, kFillModeSolid);
            GameViewport::DrawEllipse(RoundPx(btnX[i]), RoundPx(btnY[i]), glowR, glowR, 0.0f, (onCol << 8) | 0xFFu, kFillModeWireFrame);
            if (pl.pad < 0) GameViewport::DrawEllipse(RoundPx(btnX[i] + tiltX), RoundPx(btnY[i] + tiltY), 5, 5, 0.0f, (onCol << 8) | 0xFFu, kFillModeSolid);
        }
    }

} // namespace

// ============================================================================
namespace Tutorial {

    void Init() {
        LoadAssets();

        // 直前のシーンの状態を持ち越さない
        InitCamera();
        RenderCamera::SelectStage(1);
        CameraBackgroundTuning::SelectStage(1);
        SetBossMashCamera(false, 640.0f, 360.0f);
        SetLargeArenaCamera(false);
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
        preReleaseHold = false;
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

        // ---- 本編と同じプレイヤー・杭の処理 ----
        Vector2 points[kTotal];
        for (int i = 0; i < kTotal; ++i) points[i] = kHidden;
        for (int i = 0; i < kAnchorSlots; ++i) if (anchorOn[i]) points[i] = anchors[i];
        if (screwOn) points[kAnchorSlots + kScrewPart] = screwPos;
        ExactPlayerBattle::SetMovingAnchorCount(0);
        ExactPlayerBattle::SetBossAnchorStart(kAnchorSlots);
        ExactPlayerBattle::Update(points, kTotal);
        const ExactPlayerBattle::Snapshot snap = ExactPlayerBattle::GetSnapshot();
        UpdateCamera();
        ExactPlayerBattle::SetDrawHidden(step == kStepHit || phase == kEnd);   // デモ・終了メッセージ中は本体を出さない

        // ---- ネジ(緩み・引き剥がしは本編のArmorTensionSystem) ----
        if (screwOn) {
            bool peeledScrew = false;
            if (step == kStepPeel) {
                // 最後の練習は、背景GPを巻いてボス側のロープに張力をかける。
                peeledScrew = tension.Update(snap, kAnchorSlots, PeelEditor::kTargetCount, points, kTotal) == kScrewPart;
            }
            else {
                int peeled[2]{};
                const int count = tension.UpdateWhileHeld(snap, kAnchorSlots, points, kTotal, peeled);
                for (int i = 0; i < count; ++i) peeledScrew |= peeled[i] == kScrewPart;
            }
            if (peeledScrew) {
                screwOn = false;
                screwGone = kScrewRespawnFrames;
                if (step == kStepPeel && phase == kPractice) evPeel = true;
            }
        }
        else if (screwHas && screwGone > 0 && --screwGone == 0) {
            screwOn = true;                              // 練習を続けられるよう戻す
            tension.OnPartPeeled(kScrewPart);
            tension.SetLoosen(kScrewPart, screwBaseLoose);
        }

        // ---- 目標の判定 ----
        const bool releaseHold = curKeys[DIK_LSHIFT] || curKeys[DIK_RSHIFT] ||
            Novice::IsPressButton(0, kPadButton10);     // ExactPlayerBattle の解除ボタンに合わせる
        EvaluateEvents(snap, releaseHold);
        preReleaseHold = releaseHold;

        switch (step) {
        case 0: goalDone = evMoved && evJumped; break;
        case 1: goalDone = evCaught; break;
        case 2: goalDone = evPull; break;
        case 3: goalDone = evLetGo; break;
        case 4: goalDone = evReelLaunch; break;
        case kStepLoose: goalDone = evLoose; break;
        case 6: goalDone = evTwo; break;
        case kStepSwing: goalDone = swingCount >= kSwingNeed; break;
        case kStepRelease: goalDone = evRelease; break;
        case kStepPeel: goalDone = evPeel; break;
        default: goalDone = timer >= kHitDemoLen; break;       // 当たり判定デモは1周見たら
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
        if (!finished && phase == kPractice && okT >= kAutoNextFrames && transT < 0) {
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
                    if (line >= lineCount[step]) { phase = kPractice; line = lineCount[step] - 1; practiceT = 0; }
                }
            }
            else if (phase == kPractice) {
                transT = 0;
                transNext = (step + 1 < kStepNum) ? step + 1 : -1;     // -1=終了メッセージへ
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

        // ---- 練習用ネジ(背景の杭は ExactPlayerBattle::Draw が描く) ----
        if (screwOn) {
            const float loose = tension.Loosen(kScrewPart);
            PortalDraw::Circle(screwPos, 38.0f, 0xFFFFFF60);               // 壁の柄に埋もれない白いもや
            DrawTextureAsObj(boltTex, screwPos, { 32.0f, 32.0f }, 0.0f, false);              // ネジ
            DrawGaugeYAsObj(boltMeterTex, screwPos, { 32.0f, 32.0f }, loose);                 // ゆるみゲージ
            PortalDraw::Box({ screwPos.x, screwPos.y + 32.0f }, 42.0f, 5.0f, 0x303040FF);
            if (loose > 0.0f) PortalDraw::Box({ screwPos.x - 21.0f + 21.0f * loose, screwPos.y + 32.0f }, 42.0f * loose, 5.0f, 0xFFCB65FF);
        }
        else if (screwHas && screwGone > 0) {                              // 外れた跡: 点線の輪(戻る直前は点滅)
            const Vector2 sp = ToScr(screwPos);
            const unsigned int a = (screwGone <= 60 && (frameCount / 6) % 2 == 0) ? 255u : 150u;
            DrawDashRing(sp.x, sp.y, 30.0f, frameCount * 0.03f, 0xFFFFFF00u | a);
        }
        if (step == kStepPeel && phase != kEnd) DrawPeelHelp();

        if (phase == kPractice && step < kStepHit) DrawGhost();            // お手本の残像
        if (phase != kEnd && step == kStepHit) DrawHitDemo();              // 当たり判定デモ

        DrawEffectAsObj();
        ExactPlayerBattle::Draw();         // プレイヤー・触手・背景の杭(本編と同じ描画)
        DrawEffectAsUI();

        // ---- ここから画面座標のUI ----
        const int mode = isPadMode ? 1 : 0;

        // 操作ボード
        if (phase == kPractice && step < kStepHit) { if (isPadMode) DrawBoardPad(); else DrawBoardKeyboard(); }

        const char* gripLesson = GripLessonText(step);
        // ステップ見出し
        if (phase == kTalk && gripLesson) {
            GameViewport::ScreenPrintf(520, 650, "%s", step == 3 ? "Release a GP" : "Reel and launch");
        }
        else if (phase == kTalk && step < kStepNum) {
            float pop = EaseOutElastic(Clamp01(timer / 24.0f));
            if (timer >= 170) pop *= Clamp01(1.0f - (timer - 170) / 14.0f);
            DrawSpr(stepTex[step], 640.0f, 650.0f, 560, 84, 1.0f + 0.35f * (1.0f - pop), pop, 0xFFFFFFFF);
        }
        // 目標
        if (phase == kPractice && practiceT >= 8) {
            if (gripLesson) GameViewport::ScreenPrintf(420, 128, "%s", gripLesson);
            else DrawSpr(goalTex[step], 760.0f, 128.0f, 640, 52, 1.0f, 1.0f, goalDone ? 0xFFFFA0FFu : 0xFFFFFFFFu);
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
                if (gripLesson && phase != kEnd) GameViewport::ScreenPrintf(kLineX, lineY, "%s", gripLesson);
                for (int r = 0; r < rows && now.tex >= 0 && (!gripLesson || phase == kEnd); ++r) {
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

        // 達成
        if (phase == kPractice && okT >= 0) {
            float a = Clamp01(okT / 6.0f);
            if (okT > kAutoNextFrames - 20) a *= Clamp01(1.0f - (okT - (kAutoNextFrames - 20)) / 15.0f);   // 消える時だけ薄くする
            DrawSpr(texOk, 640.0f, 262.0f, 380, 130, 1.4f, 1.4f, 0xFFFFFF00u | static_cast<unsigned int>(255.0f * a));
        }

        // 案内
        const int nextTex = isPadMode ? texNextPad : texNext;
        if (phase == kTalk || phase == kEnd) {
            const float floatY = 6.0f * std::sin(frameCount * 0.12f);      // ふよふよ(上下に浮くだけ)
            DrawSpr(nextTex, float(kMsgBoxX + kMsgBoxW) - 210.0f, float(kMsgBoxY + kMsgBoxH) + 36.0f + floatY, 420, 50, 1.0f, 1.0f, 0xFFFFFFFF);
        }
        if (phase == kPractice && practiceT > 40) {
            const bool showNext = (goalDone && okT >= 30) || (step == kStepHit && practiceT > 60);
            if (showNext) {
                DrawSpr(nextTex, 1000.0f, 672.0f, 420, 50, 1.0f, 1.0f, 0xFFFFFFFF);   // 動かさない
                // 自動で進むまでのゲージ(右下。だんだん埋まり、最後は点滅)
                if (goalDone && okT >= kAutoNextGaugeStart) {
                    const float autoRate = Clamp01(float(okT - kAutoNextGaugeStart) / float(kAutoNextFrames - kAutoNextGaugeStart));
                    const int gaugeW = 360, gaugeH = 14;
                    const int gaugeX = 1000 - gaugeW / 2, gaugeY = 632;
                    const bool gaugeBlink = (autoRate > 0.8f && (frameCount / 4) % 2 == 0);
                    GameViewport::DrawBox(gaugeX - 4, gaugeY - 4, gaugeW + 8, gaugeH + 8, 0.0f, 0x4F3344FF, kFillModeSolid);   // 縁
                    GameViewport::DrawBox(gaugeX, gaugeY, gaugeW, gaugeH, 0.0f, 0xFFF6E0FF, kFillModeSolid);                 // 背景
                    GameViewport::DrawBox(gaugeX, gaugeY, int(gaugeW * autoRate), gaugeH, 0.0f, gaugeBlink ? 0xFF8060FF : 0xFFC040FF, kFillModeSolid);   // 中身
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
