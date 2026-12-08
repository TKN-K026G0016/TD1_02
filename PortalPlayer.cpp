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
static float kDamageShakeGamepadPow = 0.9f;   // 被弾時のコントローラー振動(強め)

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
    // プレイヤー本体の赤点滅+揺れ(被弾したと一目で分かるように)
    ExactPlayerBattle::NotifyPlayerDamaged();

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
