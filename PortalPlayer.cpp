#include "PlayerTuning.h"
#include "PortalPlayer.h"
#include "ExactPlayerBattle.h"
#include "PortalDraw.h"
#include "PortalMath.h"
#include "ScoreSystem.h"

#include "Effect.h"
#include "Input.h"
#include "Se.h"

#include <Novice.h>
#include <cmath>
using namespace PortalMath;

#pragma region データ: FinishRash

//タコ殴りラッシュ中か
static bool isFinishRush = false;
#pragma endregion

#pragma region データ: 被弾演出

//カメラの振動量
static constexpr  float kDamageShakeCameraPow = 20.0f;
//カメラの振動時間
static constexpr int kDamageShakeCameraTime = 20;
//コントローラの振動量
static float kDamageShakeGamepadPow = 0.5f;

#pragma endregion

namespace {
    float MaxF(float a, float b) { return a > b ? a : b; }
}

void PortalPlayer::Initialize(Vector2 position) {
    position_ = position;
    damageBodyCenter_ = position;
    sampleGripping_ = samplePulling_ = false;
    damageTipCount_ = 0;
    nextArmorPeelRequest_ = -1;
    payoutFrames_ = 0; activeTentacleSlot_ = -1;
    velocity_ = {}; aim_ = { 1,0 }; facing_ = 1;
    cooldown_ = 0; grounded_ = (position.y <= PortalConfig::kFloor + 30.01f); selectedAnchor_ = -1; animationFrame_ = 0;
    coyoteFrames_ = 0; attackBufferFrames_ = 0; jumpBufferFrames_ = 0; attackIntentTarget_ = -1;
    stickLockTarget_ = -1; stickLockFrames_ = 0; stickLockConsumed_ = false; grappleSpinTick_ = 0;
    launchMomentumFrames_ = 0; lastLaunchedAnchor_ = -1; activeGripAnchor_ = -1; airTilt_ = 0.0f;
    launchVisualFrames_ = 0; regripLockFrames_ = 0; grappleForwardSign_ = 1.0f; grappleTravelDirection_ = { 1.0f,0.0f };
    grappleAge_ = 0; grappleLastDistance_ = 0.0f;
    armorPeelFrames_ = 0; armorPeelTarget_ = -1; armorPeelRequest_ = -1; armorTetherSlot_ = -1;
    armorPullFailFrames_ = 0; normalAttackFrames_ = 0; normalAttackDirection_ = { 1.0f,0.0f };
    spinFrames_ = 0; hurtFrames_ = 0; hitConfirmFrames_ = 0; hp_ = maxHp_;
    sourceKnockX_ = 0.0f; sourceKnockHold_ = 0; sourceAirDownUsed_ = false;
    jumpCutArmed_ = false;
    castPulse_ = landingBounce_ = gripStretch_ = bodyLean_ = 0.0f;
    for (auto& gate : gates_) gate = PortalTentacle{};
}

float PortalPlayer::GetArmorPullProgress() const {
    if (armorPeelFrames_ <= 0) return 0.0f;
    return Clamp(armorPeelFrames_ / static_cast<float>(PortalConfig::kArmorPullMaxFrames), 0.0f, 1.0f);
}

int PortalPlayer::ConsumeArmorPeelRequest() {
    const int result = armorPeelRequest_;
    armorPeelRequest_ = nextArmorPeelRequest_;
    nextArmorPeelRequest_ = -1;
    return result;
}

void PortalPlayer::QueueSampleArmorPeel(int armorIndex) {
    if (armorPeelRequest_ < 0) armorPeelRequest_ = armorIndex;
    else nextArmorPeelRequest_ = armorIndex;
}

bool PortalPlayer::IsGripping() const {
    if (sampleGripping_)return true;
    for (const auto& gate : gates_) if (gate.IsGripping()) return true;
    return false;
}
void PortalPlayer::ReleaseAll() {
    for (auto& gate : gates_) gate.Release();
}

// ================================================================
// 【ロック対象の選択】照準方向から一定の角度・横ずれに収まる杭だけ選ぶ。
// 右スティックを短く倒すと攻撃、同じロックへ9F保持するとグラップル。
// 見た目もロック中のみ緑/白の表示になるので、Jを押す前に結果が分かる。
// A/D移動だけならUpdate側でFindAnchorを呼ばない（右スティックで狙う）。
// ================================================================
int PortalPlayer::FindAnchor(Vector2 direction, const Vector2* anchors,
    int count, int fixedCount, int breakableCount) const {
    if (anchors == nullptr || count <= 0) return -1;
    const Vector2 aimDir = Unit(direction);
    int best = -1;
    float bestScore = 100000.0f;
    int bestBoss = -1;
    float bestBossScore = 100000.0f;
    for (int i = 0;i < count;++i) {
        if (regripLockFrames_ > 0 && i == lastLaunchedAnchor_) continue;
        const Vector2 delta = Sub(anchors[i], position_);
        const float distance = Length(delta);
        if (distance<30.0f || distance>PortalConfig::kReach) continue;
        const float forward = PortalMath::Dot(delta, aimDir);
        if (forward <= 0.0f) continue;
        const float alignment = forward / distance;
        // 横ずれ距離：方向ベクトルに垂直な方向への投影量。
        const float sideways = std::fabs(delta.x * aimDir.y - delta.y * aimDir.x);
        const float tolerance = Clamp(distance * PortalConfig::kAnchorLockSideRatio,
            PortalConfig::kAnchorLockSideMin, PortalConfig::kAnchorLockSideMax);
        // ボス外装のフックは、固定杭より意図的に照準しないとロックしない。
        // 通常攻撃がボスの黄色い3点へ勝手に吸われるのを防ぐ。
        const bool isBoss = i >= fixedCount;
        const bool isBreakable = isBoss && i < fixedCount + breakableCount;
        const float requiredDot = isBoss ? PortalConfig::kArmorAimDot : PortalConfig::kAnchorAimDot;
        // ボス外装だけは少し広い補正。固定杭の誤グリップ判定は据え置く。
        const float allowedSide = isBoss ? PortalConfig::kArmorAimSideMax : tolerance;
        if (alignment<requiredDot || sideways>allowedSide) continue;
        // ピッタリ狙えたポイントを優先。同一直線上なら近い方を選ぶ。
        // 【四隅ネジ】遠いネジをぴったり狙ったのに近い別のネジに吸われないようにする。
        // ネジは角度を優先、移動用杭は距離も考慮する。
        float score = isBoss ? (sideways * 7.0f + distance * 0.02f)
            : (sideways * 2.1f + distance * 0.16f);
        // 本体→プロペラ→目の順でポイントを解放。
        // 破壊可能な部位が狙える場合、その他のボス部品より先に選択する。
        if (isBoss && !isBreakable) score += 120.0f;
        if (i == selectedAnchor_) score -= 12.0f; // ロック対象が毎フレーム振れないように
        if (isBoss) {
            if (score < bestBossScore) { bestBossScore = score; bestBoss = i; }
        }
        else if (score < bestScore) { bestScore = score; best = i; }
    }
    // 目標方向が重なるか、画面上で近い場合はボス側を優先する。
    if (bestBoss < 0) return best;
    if (best < 0) return bestBoss;
    const Vector2 toBoss = Sub(anchors[bestBoss], position_);
    const Vector2 toScene = Sub(anchors[best], position_);
    const float bossAngle = std::fabs(toBoss.x * aimDir.y - toBoss.y * aimDir.x) /
        (Length(toBoss) + 0.001f);
    const float sceneAngle = std::fabs(toScene.x * aimDir.y - toScene.y * aimDir.x) /
        (Length(toScene) + 0.001f);
    const bool overlapping = Length(Sub(anchors[bestBoss], anchors[best])) < 90.0f;
    return (overlapping || bossAngle <= sceneAngle + 0.035f) ? bestBoss : best;
}

// 空中で右スティックを倒すと回転攻撃。キーボードのJも従来通り。
// 攻撃の当たり判定はHitTestEnemy()、見た目はDraw()で管理する。
// 【ヒット確認】Boss::TakeDamageがtrueのときだけ呼ばれる。
// 手触りは速度を急停止させるのではなく、既存BOXの色変化＋軽い反動＋
// 攻撃用触手のポーズ保持で出す。ワイヤーは一切止めない。
void PortalPlayer::OnAttackHit(PortalAttackKind kind) {
    if (kind == PortalAttackKind::None) return;
    hitConfirmFrames_ = PortalConfig::kHitConfirmFrames;
    // ここでパーティクルも追加BOXも生成しない。既存のプレイヤー色だけを変更。
    if (kind == PortalAttackKind::Normal) {
        for (auto& gate : gates_) if (gate.IsActive() && !gate.IsGrapple())
            gate.HoldAttackPose(PortalConfig::kHitPoseHoldFrames);
        // 【反動】射程を短く感じないよう0.8px/Fだけ。グラップル/射出を止めない。
        if (!IsGripping()) velocity_.x -= aim_.x * PortalConfig::kNormalHitRecoil;
    }
    else if (kind == PortalAttackKind::Spin) {
        // 大技は少し上へ押し返される。上限を小さくして連打浮遊を防ぐ。
        if (!IsGripping()) velocity_.y = Clamp(velocity_.y + PortalConfig::kSpinHitLift, -18.0f, 20.0f);
    }
}

void PortalPlayer::OnArmorPeeled() {
    // 【外装破壊】ボスの破片はBoss側で描画。Player側は既存BOXの発色だけを変える。
    hitConfirmFrames_ = PortalConfig::kArmorPeelConfirmFrames;
}

void PortalPlayer::StartSpin() {
    spinFrames_ = PortalConfig::kSpinFrames;
    // 落下しているときだけ少しブレーキ。完全な空中停止にはしない。
    // 回転中は重力だけを35%にし、追加上昇は与えない。
    // ヒット判定と4π(2回転)演出を行う。
    castPulse_ = 1.0f;
}

//void PortalPlayer::Update(const PortalCommands& input, const Vector2* anchors,
//    int anchorCount, int fixedCount, int breakableCount) {

    //// ================================================================
    //// 【旧版互換】現在はネジ接続時に即座に取り外すので通常は通らない。
    //// 【外装剥がしの詰み防止】
    //// 以前は「26～39Fで離す」「ボスが510+80px離れたら失敗」の2条件があり、
    //// 素早く移動するボスでは、Jを押しても一度も外装を剥がせなかった。
    //// 現在は、装甲への接続が成功したらボスに触手が追従し続ける。
    //// 22F以上引いてからJを離すと剥がれる。緑の間はずっと成功受付。
    //// ただし早離しは失敗するので、狙って引っ張る操作自体は維持する。
    //// ================================================================
    //if (armorPeelFrames_ > 0) {
    //    const int targetIndex = fixedCount + armorPeelTarget_;
    //    const bool valid = anchors && armorTetherSlot_ >= 0 && armorPeelTarget_ >= 0 &&
    //        targetIndex >= fixedCount && targetIndex < anchorCount &&
    //        anchors[targetIndex].x < 10000.0f; // 外装がまだ存在するかだけ確認
    //    if (valid) {
    //        // ボスが左右に動いても触手先端が外装についていく。
    //        gates_[armorTetherSlot_].SetArmorTarget(anchors[targetIndex]);
    //    }
    //    const bool released = !input.attackHeld;
    //    const bool ready = armorPeelFrames_ >= PortalConfig::kArmorPullMinFrames;
    //    if (!valid || released) {
    //        if (valid && released && ready) armorPeelRequest_ = armorPeelTarget_;
    //        else armorPullFailFrames_ = 12;
    //        gates_[armorTetherSlot_ >= 0 ? armorTetherSlot_ : 0].Release();
    //        armorPeelFrames_ = 0;
    //        armorPeelTarget_ = -1;
    //        armorTetherSlot_ = -1;
    //        // 長押し中の連続攻撃パルスが残っても、剥がした直後に誤攻撃しない。
    //        attackBufferFrames_ = 0;
    //        attackIntentTarget_ = -1;
    //        if (valid && released && ready) castPulse_ = 1.0f;
    //        else cooldown_ = PortalConfig::kArmorPullFailCooldown;
    //    }
    //    else if (armorPeelFrames_ < PortalConfig::kArmorPullMaxFrames) {
    //        ++armorPeelFrames_;
    //    }
    //}
    //++animationFrame_;
    //castPulse_ *= 0.78f;
    //landingBounce_ *= 0.77f;
    //if (cooldown_ > 0) --cooldown_;
    //if (hurtFrames_ > 0) --hurtFrames_;
    //if (hitConfirmFrames_ > 0) --hitConfirmFrames_;
    //if (armorPullFailFrames_ > 0) --armorPullFailFrames_;
    //if (normalAttackFrames_ > 0) --normalAttackFrames_;
    //if (spinFrames_ > 0) --spinFrames_;
    //if (coyoteFrames_ > 0) --coyoteFrames_;
    //if (attackBufferFrames_ > 0) --attackBufferFrames_;
    //if (jumpBufferFrames_ > 0) --jumpBufferFrames_;
    //if (launchMomentumFrames_ > 0) --launchMomentumFrames_;
    //if (launchVisualFrames_ > 0) --launchVisualFrames_;
    //if (regripLockFrames_ > 0) --regripLockFrames_;
    //if (grounded_) coyoteFrames_ = PortalConfig::kCoyoteFrames;
    //if (input.jump) jumpBufferFrames_ = PortalConfig::kJumpBufferFrames;

    //if (std::fabs(input.move) > 0.1f) facing_ = input.move > 0 ? 1 : -1;
    //aim_ = Length(input.aim) > 0.05f ? Unit(input.aim) : Vector2{ static_cast<float>(facing_),0 };
    //grappleMode_ = input.grappleMode;
    //requestedTentacleSlot_ = input.tentacleSlot;
    //if (input.releaseTentacle && IsGripping()) {
    //    ReleaseAll(); activeGripAnchor_ = -1; payoutFrames_ = 0;
    //}
    //// 【攻撃優先】右スティックの最初の入力は、ロックがあっても必ず触手攻撃。
    //// これにより「全部グラップルになって攻撃できない」問題を防ぐ。
    //selectedAnchor_ = input.aimExplicit ? FindAnchor(aim_, anchors, anchorCount, fixedCount, breakableCount) : -1;
    //if (input.attack) {
    //    attackBufferFrames_ = PortalConfig::kAttackBufferFrames;
    //    attackIntentTarget_ = input.stickAction ? -1 : selectedAnchor_;
    //}

    //// ================================================================
    //// 【操作の役割分担】パッドは左スティック左右移動・上ジャンプ、
    //// 右スティックで8方向攻撃 / ロック保持でワイヤー接続。
    //// キーボードは従来通りSPACEとJ。解除キーは不要。
    //// ================================================================
    //// 格納中の触手はグラップル扱いにしない（射出後にJが無効になる不具合を防ぐ）。
    //bool grappleRunning = IsGripping();

    //// SPACEを押した時にジャンプ可能なら実行（コヨーテタイム＋先行入力）。
    //// グラップル中のSPACEは任意の早期飛び出し。押さなくても自動で射出する。
    //if (jumpBufferFrames_ > 0 && grappleRunning) {
    //    lastLaunchedAnchor_ = activeGripAnchor_;
    //    activeGripAnchor_ = -1;
    //    ReleaseAll();
    //    grappleRunning = false;
    //    // 【SPACE早期離脱】ワイヤーで得た横速度を維持。A/Dでは射出方向を決めない。
    //    // 上方向だけジャンプ速度を与えるので、移動方向が突然反転しない。
    //    // x方向は既存速度のまま。ジャンプで突然逆へ飛ぶのを防ぐ。
    //    velocity_.x = Clamp(velocity_.x, -PortalConfig::kLaunchAirMaxX, PortalConfig::kLaunchAirMaxX);
    //    velocity_.y = MaxF(velocity_.y, PortalConfig::kJumpSpeed * 0.90f);
    //    jumpCutArmed_ = true;
    //    launchMomentumFrames_ = PortalConfig::kLaunchMomentumFrames;
    //    launchVisualFrames_ = PortalConfig::kLaunchVisualFrames;
    //    regripLockFrames_ = PortalConfig::kLaunchRegripLockFrames;
    //    jumpBufferFrames_ = 0;
    //    attackBufferFrames_ = 0;
    //    grounded_ = false;
    //    coyoteFrames_ = 0;
    //}
    //else if (jumpBufferFrames_ > 0 && (grounded_ || coyoteFrames_ > 0)) {
    //    velocity_.y = PortalConfig::kJumpSpeed;
    //    grounded_ = false;
    //    coyoteFrames_ = 0;
    //    jumpCutArmed_ = true;
    //    jumpBufferFrames_ = 0;
    //    landingBounce_ = 0.0f;
    //}
    //// ================================================================
    //// 【ロック保持でグラップル】短く倒しただけでは絶対にグラップルしない。
    //// 一度攻撃を出したあと、ロックの方向を9F保つと自動接続。
    //// ボスの外装も同様。接続後は右スティックを保持して引っ張り、
    //// ゲージが緑になったらニュートラルへ戻すと外装が剥がれる。
    //// ================================================================
    //if (!input.stickAction) {
    //    stickLockTarget_ = -1;
    //    stickLockFrames_ = 0;
    //    stickLockConsumed_ = false;
    //}
    //else if (!grappleRunning && armorPeelFrames_ == 0 && !stickLockConsumed_ &&
    //    selectedAnchor_ >= 0) {
    //    if (stickLockTarget_ == selectedAnchor_) ++stickLockFrames_;
    //    else { stickLockTarget_ = selectedAnchor_; stickLockFrames_ = 1; }
    //    if (stickLockFrames_ >= PortalConfig::kStickGrappleHoldFrames) {
    //        // 右スティックにボタンはないため、一定時間の方向保持を接続指示に変換。
    //        attackIntentTarget_ = selectedAnchor_;
    //        attackBufferFrames_ = PortalConfig::kAttackBufferFrames;
    //        stickLockConsumed_ = true;
    //        cooldown_ = 0;
    //        spinFrames_ = 0; // 空中スピン中でも確定したグラップルを優先する
    //        normalAttackFrames_ = 0;
    //    }
    //}
    //else if (selectedAnchor_ < 0) {
    //    stickLockTarget_ = -1;
    //    stickLockFrames_ = 0;
    //}

    //// グラップル中は自動で軽い回転攻撃。スティックの追加入力は不要。
    //// 既存の太いワイヤー判定に近距離の円判定を追加するだけ（描画増ゼロ）。
    //grappleSpinTick_ = grappleRunning ? grappleSpinTick_ + 1 : 0;
    //// 右スティックの連打パルスで重い空中スピンへ切り替わらないようにする。
    //if (grappleRunning && input.stickAction) attackBufferFrames_ = 0;
    //else if (grappleRunning && attackBufferFrames_ > 0) attackIntentTarget_ = -1;
    //if (attackBufferFrames_ > 0 && cooldown_ == 0 && spinFrames_ == 0 && armorPeelFrames_ == 0) {
    //    // グリップの判定はプレイヤーの狙いに対して自動補助する。
    //    const bool canGrip = !grappleRunning && attackIntentTarget_ >= 0 && anchors != nullptr &&
    //        attackIntentTarget_ < anchorCount &&
    //        Length(Sub(anchors[attackIntentTarget_], position_)) <= PortalConfig::kReach;
    //    // 空中で方向入力がない場合はスピンし、方向指定時は8方向攻撃。
    //    // 右スティックの下攻撃にも通常攻撃の反動を適用する。
    //    const bool willSpin = !canGrip && !grounded_ && coyoteFrames_ == 0 &&
    //        !input.aimExplicit && std::fabs(input.move) < 0.08f;
    //    // ボスから離れていても、Jを押した時点で攻撃が開始する。
    //    // 触手の空きスロット不足は「攻撃不可」の理由にしない。
    //    const bool normalAttack = !canGrip && !willSpin;
    //    if (normalAttack) {
    //        normalAttackFrames_ = PortalConfig::kNormalAttackFrames;
    //        normalAttackDirection_ = aim_; // 入力した瞬間の方向で攻撃する
    //        // 空中で下・斜め下に攻撃すると上昇反動が発生する。
    //        // Y軸が上向きのため、反動の符号を反転する。
    //        // 反動は着地まで1回。通常攻撃とグラップル攻撃は妨げない。
    //        if (!grounded_ && aim_.y < -0.5f && !sourceAirDownUsed_) {
    //            velocity_.y = PortalConfig::kSourceDownRecoil;
    //            sourceKnockX_ = -PortalConfig::kSourceDownRecoilX * aim_.x;
    //            sourceKnockHold_ = PortalConfig::kSourceKnockHoldFrames;
    //            sourceAirDownUsed_ = true;
    //        }
    //        cooldown_ = PortalConfig::kAttackCooldownFrames;
    //        attackBufferFrames_ = 0; attackIntentTarget_ = -1;
    //        castPulse_ = 1.0f;
    //    }
    //    if (normalAttack) {
    //        // 判定は独立して開始済み。以下の触手描画は空きがあれば使う。
    //        int freeSlot = -1;
    //        for (int n = 0;n < PortalConfig::kGateCount;++n) {
    //            const int i = (requestedTentacleSlot_ + n) % PortalConfig::kGateCount;
    //            if (!gates_[i].IsActive() || gates_[i].IsRetracting()) { freeSlot = i;break; }
    //        }
    //        if (freeSlot < 0) {
    //            // 描画枠がすべて使用中なら、非グリップの古い触手を再利用。
    //            // 固定杭へのグリップと装甲フックは絶対に切断しない。
    //            for (int n = 0;n < PortalConfig::kGateCount;++n) {
    //                const int i = (requestedTentacleSlot_ + n) % PortalConfig::kGateCount;
    //                if (!gates_[i].IsGrapple() && !gates_[i].IsArmorTether()) { freeSlot = i;break; }
    //            }
    //        }
    //        if (freeSlot >= 0) {
    //            const Vector2 origin = Sub(position_, Mul(aim_, 66.0f));
    //            gates_[freeSlot].Start(origin, aim_, nullptr);
    //        }
    //    }
    //    else if (willSpin) {
    //        StartSpin();
    //        cooldown_ = PortalConfig::kSpinFrames + 5;
    //        attackBufferFrames_ = 0;attackIntentTarget_ = -1;
    //    }
    //    else {
    //        int slot = -1;
    //        for (int n = 0;n < PortalConfig::kGateCount;++n) {
    //            const int i = (requestedTentacleSlot_ + n) % PortalConfig::kGateCount;
    //            if (!gates_[i].IsActive() || gates_[i].IsRetracting()) { slot = i;break; }
    //        }
    //        if (slot >= 0) {
    //            const Vector2* anchor = canGrip ? &anchors[attackIntentTarget_] : nullptr;
    //            const Vector2 shotDirection = anchor ? Unit(Sub(*anchor, position_)) : aim_;
    //            const Vector2 origin = Sub(position_, Mul(shotDirection, 66.0f));
    //            // 背景杭もボスのポイントもワイヤー移動。剥離は到着時に起こす。
    //            // これで本体とプロペラを掴んでもプレイヤー自身が引き寄せられる。
    //            gates_[slot].Start(origin, shotDirection, anchor);
    //            if (anchor) activeTentacleSlot_ = slot;
    //            if (anchor) {
    //                // 【射出方向の固定】Jを押してつないだ瞬間の杭方向を保存。
    //                // グラップル中のA/D入力で、射出方向を変更する処理は一切行わない。
    //                grappleTravelDirection_ = shotDirection;
    //                grappleForwardSign_ = std::fabs(shotDirection.x) > 0.12f
    //                    ? (shotDirection.x > 0.0f ? 1.0f : -1.0f)
    //                    : static_cast<float>(facing_);
    //                activeGripAnchor_ = attackIntentTarget_;
    //                grappleAge_ = 0;
    //                grappleLastDistance_ = Length(Sub(*anchor, position_));
    //            }
    //            castPulse_ = 1.0f;
    //            cooldown_ = PortalConfig::kAttackCooldownFrames;
    //            attackBufferFrames_ = 0;attackIntentTarget_ = -1;
    //            if (!anchor) {
    //                // 杭がないなら8方向攻撃。上+Jでもジャンプせず攻撃する。
    //                if (aim_.y < -0.5f) {
    //                    velocity_.y = MaxF(velocity_.y, PortalConfig::kDownAttackBoost);
    //                    grounded_ = false;
    //                }
    //                else {
    //                    velocity_ = Add(velocity_, Mul(aim_, -2.2f));
    //                }
    //            }
    //        }
    //    }
    //}

    //// ジャンプはSPACEの短押し/長押しで高さを調整する。
    //if (jumpCutArmed_ && !input.jumpHeld && velocity_.y > 0.0f) {
    //    velocity_.y = std::fmin(velocity_.y, PortalConfig::kJumpSpeed * PortalConfig::kJumpReleaseMultiplier);
    //    jumpCutArmed_ = false;
    //}
    //if (velocity_.y <= 0.0f) jumpCutArmed_ = false;

    //// ボスのパーツは毎フレーム動く。接続済みのワイヤー先端も追従させる。
    //if (activeGripAnchor_ >= fixedCount && activeGripAnchor_ < anchorCount && anchors &&
    //    anchors[activeGripAnchor_].x < 10000.0f) {
    //    for (auto& gate : gates_) if (gate.IsGripping())
    //        gate.SetGripTarget(anchors[activeGripAnchor_]);
    //}
    //for (auto& gate : gates_) gate.Update();
    //bool gripping = IsGripping();
    //bool justLaunched = false;
    //if (grappleMode_ == 0 && payoutFrames_ > 0) {
    //    payoutFrames_ = 0;
    //    ReleaseAll(); activeGripAnchor_ = -1; gripping = false;
    //}
    //gripStretch_ += ((gripping ? 1.0f : 0.0f) - gripStretch_) * 0.24f;

    //if (gripping) {
    //    // ================================================================
    //    // 【シームレスグラップル】毎フレーム「杭へ引く」だけを行い、
    //    // 杭でぴったり停止したり、杭を越えて逆向きに引き戻したりしない。
    //    // A/Dは巻き取り方向・射出方向に一切使わない。
    //    // ================================================================
    //    for (auto& gate : gates_) {
    //        if (!gate.IsGripping()) continue;
    //        if (payoutFrames_ > 0 && grappleMode_ == 1) {
    //            // 交互パターン: 杭を越えた後も触手を保持。減速後に再び杭へ引く。
    //            --payoutFrames_;
    //            const Vector2 outDir = Unit(Sub(position_, gate.GetAnchor()));
    //            const float outwardSpeed = PortalMath::Dot(velocity_, outDir);
    //            const float dist = Length(Sub(position_, gate.GetAnchor()));
    //            if ((outwardSpeed < 3.0f && payoutFrames_ < 42) || dist > 300.0f || payoutFrames_ == 0) {
    //                payoutFrames_ = 0;
    //                grappleAge_ = 0;
    //                grappleLastDistance_ = dist;
    //            }
    //            else {
    //                velocity_.y = Clamp(velocity_.y - PortalConfig::kGravity,
    //                    -PortalConfig::kSourceMaxFallSpeed, PortalConfig::kJumpSpeed + 6.0f);
    //                justLaunched = true; // 移動入力による上書きを防ぐ
    //                break;
    //            }
    //        }
    //        ++grappleAge_;
    //        const Vector2 toAnchor = Sub(gate.GetAnchor(), position_);
    //        const float distance = Length(toAnchor);
    //        const Vector2 direction = distance > 0.001f ? Mul(toAnchor, 1.0f / distance) : grappleTravelDirection_;

    //        // 引き寄せ中は重力と移動入力を無視する。
    //        // 杭に接近したら、引っ掛かりを防ぐため事前に解除する。
    //        Vector2 nextVelocity = Mul(direction, PortalConfig::kSourceGripPullSpeed);

    //        // 【停止/引っかかり防止】次の1Fで杭にどれだけ近づくかを予測。
    //        // 速度を反転してから解除するのでは遅いので、少し手前でロープを外す。
    //        const float approach = PortalMath::Dot(nextVelocity, direction);
    //        const float forward = PortalMath::Dot(toAnchor, nextVelocity);
    //        const float releaseRadius = PortalConfig::kAutoLaunchDistance +
    //            Clamp(approach * PortalConfig::kAutoLaunchLeadFrames,
    //                0.0f, PortalConfig::kAutoLaunchMaxLead);
    //        // 点と1フレームの移動線分の最短距離（跨ぐケースも検知する）。
    //        const float sweep = Clamp(forward / (PortalMath::Dot(nextVelocity, nextVelocity) + 0.0001f), 0.0f, 1.0f);
    //        const float sweptDistance = Length(Sub(toAnchor, Mul(nextVelocity, sweep)));
    //        const bool passedNearest = grappleAge_ > 2 &&
    //            distance > grappleLastDistance_ + 0.5f;
    //        const bool ready = grappleAge_ >= PortalConfig::kGrappleMinFrames;
    //        const bool nearPoint = (distance <= releaseRadius && approach > PortalConfig::kGrappleReleaseForwardDot) ||
    //            (forward > 0.0f && sweptDistance <= PortalConfig::kAutoLaunchDistance);
    //        const bool arriving = ready && (nearPoint || passedNearest);
    //        grappleLastDistance_ = distance;

    //        if (arriving) {
    //            // ボスの装甲/プロペラへワイヤーで到着した場合だけ剥がす。
    //            // 目とジェット・パイプはグラップル移動専用。
    //            if (activeGripAnchor_ >= fixedCount &&
    //                activeGripAnchor_ < fixedCount + breakableCount)
    //                armorPeelRequest_ = activeGripAnchor_ - fixedCount;
    //            // 接近直前の速度を引き継ぎ、速さを1px/Fだけ加える。
    //            // 射出方向は通過直前の速度に合わせる。
    //            Vector2 exitVelocity = Mul(direction, PortalConfig::kSourceGripReleaseSpeed);
    //            const float exitSpeed = Length(exitVelocity);
    //            if (exitSpeed < PortalConfig::kGrappleStallSpeed) {
    //                // 予想外に低速になった場合のみ、小さい補助を同方向へ。
    //                exitVelocity = Add(exitVelocity, Mul(grappleTravelDirection_,
    //                    PortalConfig::kGrappleStallImpulse));
    //            }
    //            velocity_ = Limit(exitVelocity, PortalConfig::kGrappleExitMaxSpeed);
    //            lastLaunchedAnchor_ = activeGripAnchor_;
    //            if (grappleMode_ == 1 && activeGripAnchor_ >= 0) {
    //                payoutFrames_ = 48;
    //                grappleAge_ = 0;
    //                launchMomentumFrames_ = PortalConfig::kLaunchMomentumFrames;
    //                launchVisualFrames_ = PortalConfig::kLaunchVisualFrames;
    //                justLaunched = true;
    //                break;
    //            }
    //            activeGripAnchor_ = -1;
    //            grappleAge_ = 0;
    //            ReleaseAll();
    //            attackBufferFrames_ = 0;
    //            launchMomentumFrames_ = PortalConfig::kLaunchMomentumFrames;
    //            launchVisualFrames_ = PortalConfig::kLaunchVisualFrames;
    //            regripLockFrames_ = PortalConfig::kLaunchRegripLockFrames;
    //            jumpCutArmed_ = false;
    //            castPulse_ = 1.0f;
    //            gripping = false;
    //            justLaunched = true;
    //        }
    //        else {
    //            velocity_ = nextVelocity;
    //        }
    //        break;
    //    }
    //}
    //if (!gripping && !justLaunched) {
    //    // const bool moving = std::fabs(input.move) > 0.08f;
    //    if (!grounded_ && launchMomentumFrames_ > 0) {
    //        // ワイヤー射出後は残りの横速度を短時間維持。
    //        // 横速度は0.92/Fで減衰し、A/Dは通常移動に使う。
    //        // A/D入力で射出方向を変えない。
    //        velocity_.x = velocity_.x * PortalConfig::kLaunchMomentumDrag +
    //            input.move * PortalConfig::kMoveSpeed * 0.08f;
    //    }
    //    else {
    //        // A/D・左スティックで加速度なしの左右移動を行う。
    //        // 下斜め攻撃の横反動は別変数で合成するため、急に消えない。
    //        float moveInput = input.move * PortalConfig::kMoveSpeed;
    //        if (sourceKnockX_ != 0.0f) {
    //            if (moveInput * sourceKnockX_ < 0.0f) {
    //                const float strength = Clamp(std::fabs(sourceKnockX_) /
    //                    PortalConfig::kSourceDownRecoilX, 0.0f, 1.0f);
    //                moveInput *= 1.0f - strength * (1.0f - PortalConfig::kSourceKnockInputRate);
    //            }
    //            velocity_.x = moveInput + sourceKnockX_;
    //            if (sourceKnockHold_ > 0) --sourceKnockHold_;
    //            else {
    //                sourceKnockX_ *= PortalConfig::kSourceKnockFriction;
    //                if (std::fabs(sourceKnockX_) < 0.5f) sourceKnockX_ = 0.0f;
    //            }
    //        }
    //        else velocity_.x = moveInput;
    //    }
    //    // 回転中の重力を弱める。
    //    // Y軸が上向きのため、下方向の加速度を引く。
    //    const float gravityRate = spinFrames_ > 0 ? PortalConfig::kSourceSpinGravityRate : 1.0f;
    //    velocity_.y = Clamp(velocity_.y - PortalConfig::kGravity * gravityRate,
    //        -PortalConfig::kSourceMaxFallSpeed, PortalConfig::kJumpSpeed + 6.0f);
    //}

    //const bool wasGrounded = grounded_;
    //const float impactVelocity = velocity_.y;
    //position_ = Add(position_, velocity_);
    //grounded_ = false;
    //if (position_.y < PortalConfig::kFloor + 30.0f) {
    //    position_.y = PortalConfig::kFloor + 30.0f;
    //    velocity_.y = 0.0f;
    //    grounded_ = true;
    //}
    //if (position_.y > PortalConfig::kWorldCeiling) { position_.y = PortalConfig::kWorldCeiling; if (velocity_.y > 0) velocity_.y = 0.0f; }
    //if (position_.x < 18.0f) { position_.x = 18.0f; velocity_.x = 0.0f; }
    //if (position_.x > 1262.0f) { position_.x = 1262.0f; velocity_.x = 0.0f; }
    //if (!wasGrounded && grounded_ && impactVelocity < -4.0f)
    //    landingBounce_ = Clamp(-impactVelocity / 18.0f, 0.0f, 1.0f);
    //if (grounded_) {
    //    launchMomentumFrames_ = 0;
    //    sourceAirDownUsed_ = false; // 着地したら下攻撃の反動を再使用可能
    //    if (sourceKnockHold_ <= 0) sourceKnockX_ = 0.0f;
    //}
    //bodyLean_ += (Clamp(velocity_.x * 0.9f, -9.0f, 9.0f) - bodyLean_) * 0.2f;
    //// 【低コスト演出】BOXの角度だけ変えて飛行方向を表す（追加描画ゼロ）。
    //const float desiredTilt = grounded_ ? 0.0f : Clamp(-velocity_.x * 0.013f, -0.32f, 0.32f);
    //airTilt_ += (desiredTilt - airTilt_) * 0.16f;
    //for (auto& gate : gates_) gate.FollowOwner(position_);
//}


PortalAttackKind PortalPlayer::HitTestEnemy(Vector2 target, float radius) const {
    // 一度の空中回転中は半径で当たり判定。敵に近づくほどヒットしやすい。
    const int elapsed = PortalConfig::kSpinFrames - spinFrames_;
    if (spinFrames_ > 0 && elapsed >= PortalConfig::kSpinActiveStart &&
        elapsed <= PortalConfig::kSpinActiveEnd) {
        const Vector2 d = Sub(target, position_);
        const float hitRadius = radius + PortalConfig::kSpinRadius;
        if (PortalMath::Dot(d, d) <= hitRadius * hitRadius) return PortalAttackKind::Spin;
    }
    // 【通常攻撃の保証】触手表示のスロットが埋まっていてもJ入力から判定する。
    // ボスが大きくなっても攻撃しやすいよう、太い線分×円で判定。
    const int attackElapsed = PortalConfig::kNormalAttackFrames - normalAttackFrames_;
    if (normalAttackFrames_ > 0 &&
        attackElapsed >= PortalConfig::kNormalAttackActiveStart &&
        attackElapsed <= PortalConfig::kNormalAttackActiveEnd) {
        const Vector2 segment = Mul(normalAttackDirection_, PortalConfig::kAttackReach);
        const Vector2 a = position_;
        const Vector2 delta = Sub(target, a);
        const float t = Clamp(PortalMath::Dot(delta, segment) / (PortalMath::Dot(segment, segment) + 0.0001f), 0.0f, 1.0f);
        // Windowsのヘッダーではnearがマクロ定義されることがある。
        // そのため変数名をclosestOffsetにする（攻撃判定の計算は同じ）。
        const Vector2 closestOffset = Sub(delta, Mul(segment, t));
        const float r = radius + PortalConfig::kNormalAttackThickness;
        if (PortalMath::Dot(closestOffset, closestOffset) <= r * r) return PortalAttackKind::Normal;
    }
    // 【ボタン不要の軽い回転攻撃】グラップル中は近くの敵へ触手が当たる。
    // 強い空中スピンとは違い、低ダメージのGrapple判定。ボスの無敵時間も適用。
    if (IsGripping()) {
        const Vector2 d = Sub(target, position_);
        const float hitRadius = radius + PortalConfig::kGrappleSpinRadius;
        if (PortalMath::Dot(d, d) <= hitRadius * hitRadius) return PortalAttackKind::Grapple;
    }
    // グラップル中は「移動用の綱＝攻撃中」の判定にする。
    for (const auto& gate : gates_) {
        if (gate.IsGrapple() && gate.HitsCircle(target, radius)) return PortalAttackKind::Grapple;
    }
    for (const auto& gate : gates_) {
        if (!gate.IsGrapple() && !gate.IsArmorTether() && normalAttackFrames_ > 0 &&
            gate.HitsCircle(target, radius)) return PortalAttackKind::Normal;
    }
    return PortalAttackKind::None;
}

/// <summary>
/// Playerの被弾処理
/// </summary>
/// <param name="damage"></param>
/// <param name="source"></param>
/// <returns></returns>
float PortalPlayer::DamageRadius() { return PlayerTuning::values.damageRadius; }

bool PortalPlayer::TakeDamage(int damage, Vector2 source) {
    if (damage <= 0 || !CanTakeDamage()) return false;
    hp_ -= damage;
    if (hp_ < 0) hp_ = 0;
    ScoreSystem::OnPlayerDamaged();
    hurtFrames_ = 48;  // 同じ弾が連続ヒットしないよう無敵時間を設ける。
    velocity_.x = (position_.x < source.x) ? -7.0f : 7.0f;
    velocity_.y = 7.0f;
    ReleaseAll();
    ExactPlayerBattle::RequestReleaseAllGrips();
    armorPeelFrames_ = 0; armorPeelTarget_ = -1; armorTetherSlot_ = -1;
    normalAttackFrames_ = 0;

    //振動処理
    ShakeCamera(kDamageShakeCameraPow, kDamageShakeCameraTime);
    StartVibration(kDamageShakeGamepadPow, kDamageShakeCameraTime);

    //Effect
    CreatePlayerDamageEffect(position_, TypeDrawEffect::Obj);

    PlaySe(SeType::DamagePlayer);

    return true;
}



// 【起き上がり衝撃】追加の描画なし。プレイヤーを床側へ落とし、横にも押す。
void PortalPlayer::ApplyWakeBlast(Vector2 bossPosition, float pushX, float downSpeed) {
    ReleaseAll();
    activeGripAnchor_ = -1;
    launchMomentumFrames_ = 0;
    const float sign = position_.x < bossPosition.x ? -1.0f : 1.0f;
    velocity_.x = sign * pushX;
    velocity_.y = -downSpeed;
    grounded_ = false;
    coyoteFrames_ = 0;
    hitConfirmFrames_ = 12;
}


Vector2 PortalPlayer::DamageTargetNearest(Vector2 origin) const {
    const auto centers = DamageCenters();
    // 2本出ているときは近い方。同距離なら先に並んでいる手を選ぶ。
    if (centers.size() == 2) {
        const Vector2 first = Sub(centers[0], origin);
        const Vector2 second = Sub(centers[1], origin);
        if (PortalMath::Dot(second, second) < PortalMath::Dot(first, first)) return centers[1];
    }
    return centers.front();
}

void PortalPlayer::DrawDamageHitboxes(bool enabled) const {
    if (!PortalDraw::showPlayerHitbox || IsDefeated() || GetIsFinishRush()) return;
    const unsigned int color = enabled && CanTakeDamage() ? 0xFF0000FF : 0xB4B4B4FF;

    for (Vector2 point : DamageCenters())
        ExactPlayerBattle::DrawPlayerHitbox(point, DamageRadius(), color, UsesTentacleDamageHitboxes());
}

void PortalPlayer::DrawDamageHitboxGlow(bool visible) const {
    const float lookBlend = ExactPlayerBattle::GetLookBlend();
    if (!visible || GetIsFinishRush() || lookBlend <= 0.0f) return;

    RenderCamera::Scope hitCamera(UsesTentacleDamageHitboxes() ? RenderCamera::Tentacle : RenderCamera::Player);
    const float hitRadius = DamageRadius();
    Novice::SetBlendMode(kBlendModeAdd);
    for (Vector2 center : DamageCenters()) {
        for (int i = 3; i >= 1; --i) {
            PortalDraw::Circle(center, hitRadius + i * 2.0f,
                0xFF282800u | static_cast<unsigned int>(48.0f * lookBlend));
        }
        PortalDraw::Circle(center, hitRadius,
            0xFF303000u | static_cast<unsigned int>(255.0f * lookBlend));
    }
    Novice::SetBlendMode(kBlendModeNormal);
}

void PortalPlayer::SyncSamplePose(const ExactPlayerBattle::Snapshot& sample) {
    position_ = sample.position;
    damageBodyCenter_ = sample.bodyDamageCenter;
    velocity_ = sample.velocity;
    sampleGripping_ = sample.gripping;
    samplePulling_ = sample.pulling;
    damageTipCount_ = 0;
    for (int hand = 0; hand < 2; ++hand) {
        if (sample.handTipActive[hand]) damageTips_[damageTipCount_++] = sample.handTip[hand];
    }
    grounded_ = (position_.y <= 128.1f);
    if (hurtFrames_ > 0)--hurtFrames_;
}

// 【ステージエディター連携】シーン配置の床・壁にだけプレイヤーを押し戻す。
// 通常の移動・ジャンプ・触手の処理はUpdateで行う。
void PortalPlayer::ResolveStageColliders(Vector2 previousPosition,
    const StageCollision::Rect* rects, int count) {
    StageCollision::Resolve(previousPosition, position_, velocity_, grounded_, rects, count);
    if (grounded_) {
        coyoteFrames_ = PortalConfig::kCoyoteFrames;
        sourceAirDownUsed_ = false;
    }
}

/// <summary>
/// タコ殴り状態かの取得
/// </summary>
/// <returns>isFinishRush</returns>
bool GetIsFinishRush(void) {
    return isFinishRush;
}

/// <summary>
/// タコ殴り状態かの切替
/// </summary>
/// <param name="flag">true/false</param>
void SetIsFinishRush(bool flag) {
    isFinishRush = flag;
}
