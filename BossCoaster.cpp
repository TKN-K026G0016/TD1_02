#include "GameViewport.h"
// このボス専用のAI・移動・攻撃処理。
#include "PeelEditorSettings.h"
#include "BossBase.h"
#include "BossCombatEditorSettings.h"
#include "Camera.h"
#include "PortalDraw.h"
#include <Novice.h>
#include "AssetEditor.h"
#include "Stage2Tuning.h"
#include <cmath>
#include <algorithm>


#include "BossHelpers.h"
using namespace BossHelpers;
using PortalMath::Clamp;
using PortalMath::Abs;
using PortalMath::Dist2;
using PortalMath::Approach;

#include "BossArms.h"

#include "Effect.h"
#include "Se.h"
#include "Input.h"

#pragma region 足場関連(Stageに移すかも)

//足場破壊済みフラグ
static bool isBreakCoaster = false;
//足場の高さ
static constexpr float kCoasterPosY = 50.0f;
//穴の肩幅
static constexpr float kPitHalfWidth = 200.0f;

//コースター破壊時のエフェクトの位置
static constexpr Vector2i kExplosionCreateRange = { 120, 30 };
static constexpr unsigned int kCoasterPieceColor = 0x323255FF;

static constexpr float kBreakCoasterShakeCameraPow = 30.0f;
static constexpr int kBreakCoasterShakeCameraTime = 30;
static constexpr float kBreakCoasterShakeGamepadPow = 0.4f;

#pragma endregion

#pragma region データ: Hovering

struct DataHovering {
	//居座る方向
	HoveringSide hoveringSide = HoveringSide::Right;

	Vector2 standbyPos[ToInt(HoveringSide::Count)] = {
		{300, 1000}, {980, 1000}
	};
	Vector2 hoveringPos[ToInt(HoveringSide::Count)] = {
		{300, 380}, {980, 380}
	};

	//画面の出入りに使う
	float hoveringEasingT = 0.0f;
	float easingSpeed = 0.04f;
	//入ってくる際のイージングモード
	EasingMode frameInEasingMode = EasingMode::EaseOutBack;
	//出ていく際のイージングモード
	EasingMode frameOutEasingMode = EasingMode::EaseInBack;

	//揺れの進行度
	float waveTheta = 0.0f;
	//揺れの速度
	float waveSpeed = ToFloat(M_PI) / 30.0f;
	//待機中の振れ幅
	float waveAmptitude = 1.0f;

};
static DataHovering dataHovering;

#pragma endregion

#pragma region データ: Tackle関係

struct TackleManager {
	//タックルの方向
	TackleForm2Side nowSide = TackleForm2Side::Right;

	//タックルの開始地点
	Vector2 startTacklePos[ToInt(TackleForm2Side::Count)] = {
		//Up
		{1500, 500},
		//Down
		{1500, 200},
		//Left
		{220, 1200},
		//Right
		{1050, 1200},
		//Center
		{640, 1200}
	};

	//タックルの速度
	float tackleSpeed = 30.0f;
	//タックルの持続時間
	Timer tackleTimer{ 60 };

};
static TackleManager tackleManager;


#pragma endregion

#pragma region データ: 攻撃選出

//前回の攻撃(0:突進(ヨコ)　1:突進(タテ) 2:反射カッター 3: ミサイル)
static int coolTime[4] = {0, 0, 0, 0};

#pragma endregion

#pragma region データ: BounceCutter

struct DataBounceCutter {
	Vector2 shootPos = {};

	int shootTime = 100;

	int nextModeTime = 240;

	Vector2 shootVec = { -1,1 };
};
static DataBounceCutter dataBounceCutter;

#pragma endregion

#pragma region データ: 攻撃予告

struct DataWarningEffect {
	int createChargeEffectTimeMax = 25;
	int createChargeEffectTimeMin = 6;
	int reduceShootTimeValue = 5;
	int createChargeEffectTime = createChargeEffectTimeMax;
	int nextChargeAge = 1;

	float sizeValueMax = 350.0f;
	float easingSpeed = 0.04f;

	unsigned int missileColor = 0x7c2727FF;
	unsigned int cutterColor = 0x586062FF;
};
static DataWarningEffect dataWarningEffect;

static void ResetWarningEffect() {
	dataWarningEffect.createChargeEffectTime = dataWarningEffect.createChargeEffectTimeMax;
	dataWarningEffect.nextChargeAge = 1;
}

#pragma endregion

// このステージ専用のボスAI（共通Bossクラスのメンバー関数）。
void Boss::ChooseAttackStage2() {

	if (hp_ <= GetMaxHp() * 2 / 3 + 1 && !isBreakCoaster) {
		nextAttack_ = BossAttack::BreakCoaster;

		return;
	}

	int randomNum = 0;

	//同じのが抽選されたらもう一度
	while (1) {
		randomNum = GetRand(0, 3);
		if (coolTime[randomNum] <= 0) {
			//クールタイムを下げる
			for (int i = 0; i < 4; i++) {
				coolTime[i]--;
			}

			coolTime[randomNum] = 2;
			break;
		}
	}
	if (randomNum == 0) {
		nextAttack_ = BossAttack::TackleHorizonForm2;
	}
	else if (randomNum == 1) {
		nextAttack_ = BossAttack::TackleVerticalForm2;
	}
	else if (randomNum == 2) {
		attackRestFrames_ = BossCombatEditor::values.attacks[1].rest[BossCombatEditor::CutterTiming];
		ChangeState(BossState::BounceCutter);

	}
	else {
		stage2SpecialMode_ = 1;
		ChangeState(BossState::Stage2Special);
	}
}

/// <summary>
/// プレス攻撃
/// </summary>
void Boss::UpdatePressStage2() {
	++pressFrame_;
	switch (pressPhase_) {
	case PressPhase::Align:
		position_.x = Approach(position_.x, pressTargetX_, Stage2Tuning::values.alignXSpeed);
		position_.y = Approach(position_.y, Stage2Tuning::values.verticalStartHeight + BossCombatEditor::values.startOffsetY[int(BossAttack::Press)], Stage2Tuning::values.alignYSpeed);
		if (Abs(position_.x - pressTargetX_) < 1.0f &&
			Abs(position_.y - (Stage2Tuning::values.verticalStartHeight + BossCombatEditor::values.startOffsetY[int(BossAttack::Press)])) < 1.0f)
			ChangePressPhase(PressPhase::Charge);
		break;
	case PressPhase::Charge:
		// A visible pause makes the vertical lane readable.
		if (pressFrame_ >= Stage2Tuning::values.verticalWaitFrames) ChangePressPhase(PressPhase::Dive);
		break;
	case PressPhase::Dive:
		pressFallSpeed_ = Clamp(pressFallSpeed_ + Stage2Tuning::values.verticalAccel,
			0.0f, Stage2Tuning::values.verticalMaxSpeed);
		position_.y -= pressFallSpeed_;
		// 機体全体が画面下へ抜けてから攻撃終了。床で急停止させない。
		// 画面外で復帰を始めるため、予兆なしの戻りに当たり判定はない。
		if (position_.y <= -Stage2VisualHalfHeight() - Stage2Tuning::values.flybyOutsideMargin) {
			ChangePressPhase(PressPhase::Impact);
			ShakeCamera(4.0f, 5);
		}
		break;
	case PressPhase::Impact:
		if (pressFrame_ >= 8) ChangePressPhase(PressPhase::Stun);
		break;
	case PressPhase::Stun:
		if (pressFrame_ >= Stage2Tuning::values.verticalRecoveryFrames)
			ChangePressPhase(PressPhase::Return);
		break;
	case PressPhase::Return: {
		// まず画面下を水平飛行し、その後画面外の側面を上昇。
		// 画面内にテレポートしたり、無警告で上昇衝突したりしない。
		const float sideX = pressTargetX_ < 640.0f ?
			-Stage2VisualHalfWidth() - Stage2Tuning::values.flybyOutsideMargin - 20.0f :
			1280.0f + Stage2VisualHalfWidth() + Stage2Tuning::values.flybyOutsideMargin + 20.0f;
		if (Abs(position_.x - sideX) > 1.0f) {
			position_.x = Approach(position_.x, sideX, 21.0f);
		}
		else {
			position_.y = Approach(position_.y, Stage2Tuning::values.verticalReturnHeight, 17.0f);
			if (Abs(position_.y - Stage2Tuning::values.verticalReturnHeight) < 1.0f) {
				flightDestination_ = { 640.0f, Stage2Tuning::values.verticalReturnHeight };
				flightTimer_ = 120;
				ChangeState(BossState::Idle);
			}
		}
		break;
	}
	}
}

#pragma region 関数: 移動関係

/// <summary>
/// 居座る方向の決定処理
/// </summary>
/// <param name=""></param>
void Boss::DecideHoveringSide(void) {
	//EasingTのリセット
	ResetHoveringEasingT();

	dataHovering.hoveringSide = static_cast<HoveringSide>(GetRand(0, 1));

}

/// <summary>
/// 画面外から侵入する処理(DecideHoveringSideも呼ぼう)
/// </summary>
void Boss::MoveFrameInHovering(void) {
	dataHovering.hoveringEasingT += dataHovering.easingSpeed;

	//終了したら通常移動にする
	if (dataHovering.hoveringEasingT >= 1.0f) {
		dataHovering.hoveringEasingT = 1.0f;
		ChangeState(BossState::Idle);
	}

	//座標移動
	float easedT = CreateEasedT(dataHovering.hoveringEasingT, dataHovering.frameInEasingMode);
	position_ = UpdateValueByEasing(dataHovering.standbyPos[ToInt(dataHovering.hoveringSide)], dataHovering.hoveringPos[ToInt(dataHovering.hoveringSide)], easedT);
}

/// <summary>
/// 画面外に飛んでいく処理(リセット処理も一緒にしよう)
/// </summary>
/// <returns>移動が終了したか</returns>
bool Boss::MoveFrameOutHovering(void) {
	dataHovering.hoveringEasingT += dataHovering.easingSpeed;

	//終了したら
	if (dataHovering.hoveringEasingT >= 1.0f) {
		dataHovering.hoveringEasingT = 1.0f;

		return true;
	}

	//座標移動
	float easedT = CreateEasedT(dataHovering.hoveringEasingT, dataHovering.frameOutEasingMode);
	position_ = UpdateValueByEasing(dataHovering.hoveringPos[ToInt(dataHovering.hoveringSide)], dataHovering.standbyPos[ToInt(dataHovering.hoveringSide)], easedT);

	return false;
}

/// <summary>
/// EasingTのリセット
/// </summary>
/// <param name=""></param>
void Boss::ResetHoveringEasingT(void) {
	dataHovering.hoveringEasingT = 0.0f;
}

/// <summary>
/// 移動処理
/// </summary>
void Boss::UpdateFlightStage2() {

	//ゆっくり揺れる処理
	dataHovering.waveTheta += dataHovering.waveSpeed;
	position_.y += sinf(dataHovering.waveTheta) * dataHovering.waveAmptitude;

#pragma region グルグル動く処理(只今ストップ中)
	//// Fighter-like patrol: long lateral passes with gradual banking,
	//// rather than small random hovering movements. No teleporting.
	//        390.0f + static_cast<float>((attackCount_ % 3) - 1) * 65.0f };
	//// 画面外への突進後は、毎フレーム移動して画面内へ再進入する。
	//// Clampで突然150/1130へワープさせない。
	//// 画面外からの帰還中も座標を突然クランプしない（不自然なワープの原因）。

#pragma endregion
}

#pragma endregion

#pragma region 関数: タックル関係

void Boss::DecideTackleSide(void) {

	int randomNum = GetRand(1, 4);

	//ヨコ
	if (nextAttack_ == BossAttack::TackleHorizonForm2) {
		tackleManager.nowSide = (randomNum <= 3) ? TackleForm2Side::Down : TackleForm2Side::Up;
	}
	//タテ
	else if (nextAttack_ == BossAttack::TackleVerticalForm2) {
		tackleManager.nowSide = (randomNum <= 2) ? TackleForm2Side::Right : TackleForm2Side::Left;
	}
	//コースター破壊
	else if (nextAttack_ == BossAttack::BreakCoaster) {
		tackleManager.nowSide = TackleForm2Side::Center;
	}

	//背景演出の生成
	CreateTackleForm2Background(ToInt(tackleManager.nowSide));

	PlaySe(SeType::PassForm2);

	tackleManager.tackleTimer.Reset();
}


void Boss::WarpToTackleStartPos(void) {
	position_ = tackleManager.startTacklePos[ToInt(tackleManager.nowSide)];

	PlaySe(SeType::PassForm2);
}

/// <summary>
/// タックル(ヨコ)の処理
/// </summary>
/// <param name=""></param>
void Boss::TackleHorzonForm2(void) {
	position_.x -= tackleManager.tackleSpeed;


	//終了処理
	tackleManager.tackleTimer.CountUp();
	if (tackleManager.tackleTimer.IsReady()) {
		tackleManager.tackleTimer.Reset();

		//舞い降りるように戻ってくる
		ChangeState(BossState::FrameInForm2);
	}

	//残像
	if (stateFrame_ % 2 == 0) {
		CreateEnemyAfterimage(position_, GetTexture(TextureType::BossForm2), { 512, 512 }, 0.0f, false);
	}

}

/// <summary>
/// タックル(タテ)の処理
/// </summary>
/// <param name=""></param>
void Boss::TackleVerticalForm2(void) {
	position_.y -= tackleManager.tackleSpeed;

	//終了処理
	tackleManager.tackleTimer.CountUp();
	if (tackleManager.tackleTimer.IsReady()) {
		tackleManager.tackleTimer.Reset();

		//舞い降りるように戻ってくる
		ChangeState(BossState::FrameInForm2);
	}

	//残像
	if (stateFrame_ % 2 == 0) {
		CreateEnemyAfterimage(position_, GetTexture(TextureType::BossForm2), { 512, 512 }, ToFloat(M_PI) / 2.0f, false);
	}
}

void Boss::BreakCoaster(void) {
	position_.y -= tackleManager.tackleSpeed;

	//足場破壊処理
	if (!isBreakCoaster && position_.y <= kCoasterPosY) {
		isBreakCoaster = true;

		//Effect生成
		for (int i = 0; i < 7; i++) {
			Vector2 pos = position_;
			pos.x += ToFloat(GetRand(-kExplosionCreateRange.x, kExplosionCreateRange.x));
			pos.y += ToFloat(GetRand(-kExplosionCreateRange.y, kExplosionCreateRange.y));

			CreateExplosionEffect(pos, TypeDrawEffect::Obj);
			CreatePieceEffect(pos, kCoasterPieceColor, TypePieceEffect::L, TypeDrawEffect::Obj);
			CreatePieceEffect(pos, kCoasterPieceColor, TypePieceEffect::M, TypeDrawEffect::Obj);
			CreatePieceEffect(pos, kCoasterPieceColor, TypePieceEffect::S, TypeDrawEffect::Obj);
		}

		PlaySe(SeType::BreakPartsByPeelOff1);
		PlaySe(SeType::Explosion);

		//穴を生成
		ExactPlayerBattle::SetCenterPit(true, kPitHalfWidth);

		ShakeCamera(kBreakCoasterShakeCameraPow, kBreakCoasterShakeCameraTime);
		StartVibration(kBreakCoasterShakeGamepadPow, kBreakCoasterShakeCameraTime);

		//残像
		if (stateFrame_ % 2 == 0) {
			CreateEnemyAfterimage(position_, GetTexture(TextureType::BossForm2), { 512, 512 }, ToFloat(M_PI) / 2.0f, false);
		}
	}

	//終了処理
	tackleManager.tackleTimer.CountUp();
	if (tackleManager.tackleTimer.IsReady()) {
		tackleManager.tackleTimer.Reset();

		//舞い降りるように戻ってくる
		ChangeState(BossState::FrameInForm2);
	}
}

#pragma endregion

#pragma region 関数: カッター関係

void Boss::UpdateBounceCutter(void) {

	if (stateFrame_ == 1) {
		ResetWarningEffect();
	}
#pragma region 予告演出

	if (stateFrame_ < dataBounceCutter.shootTime) {
		if (stateFrame_ >= dataWarningEffect.nextChargeAge) {
			Vector2 effectPos = AddVector2(position_, dataBounceCutter.shootPos);
			CreateChargeEffect(effectPos, dataWarningEffect.sizeValueMax, dataWarningEffect.easingSpeed, dataWarningEffect.cutterColor);
			PlaySe(SeType::ReadyCutter);

			dataWarningEffect.nextChargeAge = stateFrame_ + dataWarningEffect.createChargeEffectTime;
			if (dataWarningEffect.createChargeEffectTime > dataWarningEffect.createChargeEffectTimeMin) {
				dataWarningEffect.createChargeEffectTime = (std::max)(
					dataWarningEffect.createChargeEffectTimeMin,
					dataWarningEffect.createChargeEffectTime - dataWarningEffect.reduceShootTimeValue
				);
			}
		}
	}

#pragma endregion

	const auto& config = BossCombatEditor::values;
	const int elapsed = stateFrame_ - dataBounceCutter.shootTime;
	const int lastShot = (config.stage2CutterCount - 1) * config.stage2CutterInterval;
	if (elapsed >= 0 && elapsed <= lastShot && elapsed % config.stage2CutterInterval == 0) {
		Vector2 shootVec = dataBounceCutter.shootVec;
		if (dataHovering.hoveringSide != HoveringSide::Right) {
			shootVec.x *= -1;
		}

		ShootBounceCutter(AddVector2(position_, dataBounceCutter.shootPos), { shootVec });
	}

	if (stateFrame_ >= dataBounceCutter.nextModeTime + lastShot) {
		stateFrame_ = 0;
		ChangeState(BossState::Idle);
	}
}

#pragma endregion

/// <summary>
/// Form2の開始処理
/// </summary>
void Boss::StartCoasterStage() {
	position_ = { 640, 900 };

	coasterStage_ = true;
	isBreakCoaster = false;

	PeelEditor::Apply(1);
	ApplyPeelProfile();

	//装甲の設定
	armorPlates_ = 3;
	for (int i = 1; i < BossStage1::kArmorPlates; ++i) armorAttached_[i] = true;

	for (int i = 0; i < 4; i++) {
		coolTime[i] = 0;
	}

	//最初はFlameInから
	ChangeState(BossState::FrameInForm2);
}

bool Boss::TriggerFlybyForEditor(int style) {
	if (!coasterStage_ || style < 0 || style > 3) return false;
	forcedFlybyStyle_ = style;
	if (TriggerAttackForEditor(BossAttack::Rush)) return true;
	forcedFlybyStyle_ = -1;
	return false;
}

void Boss::UpdateStage2Special() {
	// 画面外からは安全に中央付近へ戻ってから予兆を開始する。
	// 帰還が終わるまでタイマーを進めないため、ミサイルだけ場外発射されない。
	if (position_.x < 270.0f || position_.x > 1010.0f ||
		position_.y < 290.0f || position_.y > 520.0f) {
		// 戦闘機は画面外から滑らかに帰還。ワープせず戻りきってから警告を開始。
		const float wantedX = Clamp((640.0f - position_.x) * 0.055f, -14.0f, 14.0f);
		const float wantedY = Clamp((410.0f - position_.y) * 0.06f, -10.0f, 10.0f);
		flightVelocity_.x += (wantedX - flightVelocity_.x) * 0.14f;
		flightVelocity_.y += (wantedY - flightVelocity_.y) * 0.14f;
		position_.x += flightVelocity_.x;
		position_.y += flightVelocity_.y;
		if (Abs(flightVelocity_.x) > 0.6f) stage2FacingLeft_ = flightVelocity_.x < 0.0f;
		stateFrame_ = 0;
		return;
	}
	flightVelocity_ = {};
	// ミサイルは実際の機首側から出るよう、攻撃前に狙う方向へ向ける。
	if (stage2SpecialMode_ == 1 && targetPosition_)
		stage2FacingLeft_ = targetPosition_->x < position_.x;


#pragma region 予告演出
	if (stage2SpecialMode_ == 1) {
		if (stateFrame_ == 1) {
			ResetWarningEffect();
		}
		if (stateFrame_ < Stage2Tuning::kMissileFirstShot && stateFrame_ >= dataWarningEffect.nextChargeAge) {
			CreateChargeEffect(position_, dataWarningEffect.sizeValueMax, dataWarningEffect.easingSpeed, dataWarningEffect.missileColor);
			PlaySe(SeType::SearchAlarm);

			dataWarningEffect.nextChargeAge = stateFrame_ + dataWarningEffect.createChargeEffectTime;
			if (dataWarningEffect.createChargeEffectTime > dataWarningEffect.createChargeEffectTimeMin) {
				dataWarningEffect.createChargeEffectTime = (std::max)(
					dataWarningEffect.createChargeEffectTimeMin,
					dataWarningEffect.createChargeEffectTime - dataWarningEffect.reduceShootTimeValue
				);
			}
		}
	}

#pragma endregion


	// 0〜30F: 予兆 / 30F以降: 武装使用 / 終了後: 復帰。
	// ミサイル・カッターの生成/当たり判定はStage2Gimmicks側で同期更新。
	const int total = stage2SpecialMode_ == 1 ?
		Stage2Tuning::MissileAttackFrames(BossCombatEditor::values.stage2MissileCount) :
		40 + Stage2Tuning::values.cutterDuration + 25;



	if (stateFrame_ >= total) { stage2SpecialMode_ = 0; ChangeState(BossState::Recovery); }
}

void Boss::UpdateRushStage2() {
	const float maxSpeed = (battleSettings_.rushSpeed > 1.0f ? battleSettings_.rushSpeed : 1.0f) *
		(Stage2Tuning::values.rushSpeedMultiplier * Stage2Tuning::values.flybySpeed);
	const float accel = battleSettings_.rushAccel > 0.1f ? battleSettings_.rushAccel : 0.1f;
	rushVelocity_ = Clamp(rushVelocity_ + accel, 0.0f, maxSpeed);
	position_.x += rushDirection_ * rushVelocity_;
	// 前方から後方まで滑らかに高度を変える。画面内でワープしない。
	const float startX = rushDirection_ > 0 ?
		-Stage2VisualHalfWidth() - Stage2Tuning::values.flybyOutsideMargin :
		1280.0f + Stage2VisualHalfWidth() + Stage2Tuning::values.flybyOutsideMargin;
	const float span = (std::max)(1.0f, std::fabs(rushTargetX_ - startX));
	flybyProgress_ = Clamp(std::fabs(position_.x - startX) / span, 0.0f, 1.0f);
	const float arc = Stage2Tuning::values.flybyArcHeight;
	constexpr float pi = 3.14159265f;
	switch (flybyStyle_) {
	case 1: position_.y = flybyStartY_; break; // 上空を水平通過
	case 2: position_.y = flybyStartY_ + arc * flybyProgress_; break; // 急上昇
	case 3: position_.y = flybyStartY_ + arc * std::sin(flybyProgress_ * pi * 2.0f); break; // S字
	default: position_.y = flybyStartY_; break; // 低空水平
	}
}

bool Boss::IsForm2Diving() const {
	return coasterStage_ && (state_ == BossState::TackleVerticalForm2 ||
		state_ == BossState::BreakCoaster || (state_ == BossState::Press && pressPhase_ == PressPhase::Dive));
}

void Boss::DrawCoasterArt(float bodyLean) const {
	const auto& a = AssetEditor::assets[AssetEditor::BossForm2];
	const float scale = GetCameraZoom() * AssetEditor::Scale(AssetEditor::BossForm2);
	const Vector2i point = PortalDraw::ToScreen(position_);
	const int w = static_cast<int>(a.width * scale);
	const int h = static_cast<int>(a.height * scale);
	float bank = 0.0f;
	if (state_ == BossState::Rush) {
		if (flybyStyle_ == 2) bank = rushDirection_ * 0.20f;
		if (flybyStyle_ == 3) bank = rushDirection_ * 0.18f *
			std::cos(flybyProgress_ * 6.2831853f);
	}
	// 戦闘機らしい機体の傾きは見た目のみ。ネジ/GPの座標はそのまま。
	// 画像は左向きが基準。進行方向と機首の向きを一致させる。
	// ステージ2で縦急降下中は必ず機首を真下へ向ける。
	const bool dive = IsForm2Diving();
	const bool faceLeft = dive ? true :
		(state_ == BossState::Rush ? rushDirection_ < 0 : stage2FacingLeft_);
	if (dive) {
		// 機首を進行方向（画面下）へ90度回す。
		bank = 1.5707963f;
	}
	// 反転・回転は画像中心を基準とする4頂点で描画する。
	// DrawSpriteの負倍率と回転を混ぜると原点がずれ、画面端で「尻尾」が残る。
	const float angle = -bodyLean - bank;
	const float ca = std::cos(angle), sa = std::sin(angle);
	const float flipX = faceLeft ? 1.0f : -1.0f;
	auto vertex = [&](float px, float py) -> Vector2i
		{
			px *= flipX;
			return { static_cast<int>(std::lround(point.x + px * ca - py * sa)),
					 static_cast<int>(std::lround(point.y + px * sa + py * ca)) };
		};
	const float halfW = w * 0.5f, halfH = h * 0.5f;
	const Vector2i lt = vertex(-halfW, -halfH);
	const Vector2i rt = vertex(halfW, -halfH);
	const Vector2i lb = vertex(-halfW, halfH);
	const Vector2i rb = vertex(halfW, halfH);
	GameViewport::DrawQuad(lt.x, lt.y, rt.x, rt.y, lb.x, lb.y, rb.x, rb.y,
		0, 0, a.width, a.height, a.handle, 0xFFFFFFFF);
}

#pragma region 関数: 外部参照

/// <summary>
/// 待機している側を取得
/// </summary>
/// <returns>dataHovering.hoveringSide</returns>
HoveringSide Boss::GetNowHoveringSide(void) const {
	return dataHovering.hoveringSide;
}

/// <summary>
/// TackleForm2の方向取得
/// </summary>
/// <returns>tackleManager.nowSide</returns>
TackleForm2Side Boss::GetTackleForm2Side(void) const {
	return tackleManager.nowSide;
};
Vector2* Boss::GetTackleForm2StartPos(void) const {
	return tackleManager.startTacklePos;
};

/// <summary>
/// コースター破壊フラグ取得
/// </summary>
/// <returns>isBreakCoaster</returns>
bool Boss::GetIsCoasterBroken(void) const {
	return isBreakCoaster;
}

bool GetIsCoasterBroken(void) {
	return isBreakCoaster;
}

#pragma endregion