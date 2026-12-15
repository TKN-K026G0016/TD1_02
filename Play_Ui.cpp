#include "Play_Ui.h"

#include "Texture.h"
#include "PortalPlayer.h"
#include "StageBattleContext.h"
#include "BossBase.h"
#include "StageBattle.h"
#include "CloudStage.h"
#include "Stage4.h"
#include "GameHudEditor.h"

#include "Tool.h"
#include "Input.h"

#pragma region データ: PlayerHpGauge

class PlayerHpGauge {
public:

	void Init();
	void Update();
	void Draw();

private:
	Vector2 pos_ = { 160, 60 };
	Vector2 size_ = { 280, 140 };

	float meterRate_ = 1.0f;
	float delayMeterRate_ = 1.0f;

	bool isFollow_ = false;

	//追従速度
	float followEasingSpeed_ = 0.015f;
	float followEasingT_ = 0.0f;
	float startFollowRate_ = 0.0f;
	float endFollowRate_ = 0.0f;
	EasingMode followEasingMode_ = EasingMode::EaseIn;

	//テクスチャ
	Texture frameTexture_ = {};
	Texture meterTexture_ = {};
	Texture delayMeterTexture_ = {};
};
static PlayerHpGauge playerHpGauge;

#pragma endregion

#pragma region データ: BossHpGauge

class BossHpGauge {
public:
	void Init();
	void Update();
	void Draw();

	void TriggerFocus(bool enable);

private:

	Vector2 pos_ = { 1000, 680 };
	Vector2 size_ = { 512, 40 };

	float meterRate_ = 1.0f;
	float delayMeterRate_ = 1.0f;

#pragma region 追従処理

	bool isFollow_ = false;

	//追従速度
	float followEasingSpeed_ = 0.007f;
	float followEasingT_ = 0.0f;
	float startFollowRate_ = 0.0f;
	float endFollowRate_ = 0.0f;
	EasingMode followEasingMode_ = EasingMode::EaseIn;

#pragma endregion

#pragma region Focus演出
	bool isFocus_ = false;

	//拡縮関係
	float scale_ = 1.0f;
	float scaleMin_ = 1.0f;
	float scaleMax_ = 1.5f;

	Vector2 standbyPos_ = { pos_ };
	Vector2 focusPos_ = { 900, 600 };

	float focusEasingT_ = 1.0f; // 初期位置は待機位置。拡縮は演出開始時に進める
	float focusEasingSpeed_ = 0.08f;
	EasingMode focusEasingMode_ = EasingMode::EaseInOut;

#pragma endregion

	//テクスチャ
	Texture frameTexture_ = {};
	Texture meterTexture_ = {};
	Texture delayMeterTexture_ = {};
};
static BossHpGauge bossHpGauge;

#pragma endregion

#pragma region データ: FinishRushGuide

class FinishRushGuide {
public:
	void Init(void);
	void Update(void);
	void Draw(void);

	void Trigger(Vector2 pos, bool enable);

private:
	bool isShoot_ = false;

	Vector2 pos_ = {};
	Vector2 size_ = { 256, 256 };

	Texture texture_ = {};
};
static FinishRushGuide finishRushGuide;

#pragma endregion

#pragma region データ: ControllerGuide

static const int kControllerTextureLimit = 6;
static const int kKeyboardTextureLimit = 9;

class ControllerGuide {
public:
	void Init();
	void Update();
	void Draw();

private:
	Vector2 pos_ = { 1140, 90 };
	Vector2 size_ = { 200, 200 };

	int alpha_ = 190;

	//コントロールテクスチャ
	Texture controllerTexture_[kControllerTextureLimit] = {};
	//キーボードテクスチャ
	Texture keyboardTexture_[kKeyboardTextureLimit] = {};

};
static ControllerGuide controllerGuide;

#pragma endregion

#pragma region データ: PeelOffGuide

static constexpr int kPeelOffGuideLimit = 2;

static constexpr unsigned int kPeelOffGuideColor[kPeelOffGuideLimit] = { RED, GREEN };

class PeelOffGuide {
public:

	void Init();
	void Update();
	void Draw();

	void ChangeTargetRadius(float targetRadius);
	void ChangePos(Vector2 pos);
	void Trigger(bool enable);

	void ChangeColor(unsigned int color);

private:
	//表示フラグ
	bool isAlive_ = false;
	//展開フラグ
	bool isExpand_ = false;

	Vector2 pos_ = {};

	float radius_ = 0.0f;
	float startRadius_ = 0.0f;
	float targetRadius_ = 0.0f;

	float easingT_ = 0.0f;
	float easingSpeed_ = 0.08f;
	EasingMode easingMode_ = EasingMode::EaseOut;

	unsigned int color_ = WHITE;

	//透明度
	int alpha_ = 50;

	Texture texture_ = {};
};
static PeelOffGuide peelOffGuide[2];

#pragma endregion

void InitPlayUi(void) {
	playerHpGauge = PlayerHpGauge{};
	bossHpGauge = BossHpGauge{};
	playerHpGauge.Init();
	bossHpGauge.Init();
	finishRushGuide.Init();
	controllerGuide.Init();
	for (int i = 0; i < kPeelOffGuideLimit; i++) {
		peelOffGuide[i] = PeelOffGuide{};
		peelOffGuide[i].ChangeColor(kPeelOffGuideColor[i]);
		peelOffGuide[i].Init();
	}
}

void UpdatePlayUi(void) {
	playerHpGauge.Update();
	bossHpGauge.Update();
	finishRushGuide.Update();
	controllerGuide.Update();

	for (int i = 0; i < kPeelOffGuideLimit; i++) {
		peelOffGuide[i].Update();

	}
}

void DrawPlayUi(void) {
	finishRushGuide.Draw();
	RenderCamera::Scope camera(RenderCamera::Hud);
	// 雲ステージは独自のHP制。ほかのステージでは時間制のみの時にプレイヤーHPを隠す。
	if (GetStageId() == StageId::Cloud || GameHudEditor::UsesHp()) playerHpGauge.Draw();
	bossHpGauge.Draw();
	controllerGuide.Draw();
}

void DrawPlayUiAsBackground(void) {
	//for (int i = 0; i < kPeelOffGuideLimit; i++) {
	//	peelOffGuide[i].Draw();
	//}
}

#pragma region 関数: PlayerHpGauge

void PlayerHpGauge::Init(void) {
	frameTexture_ = GetTexture(TextureType::PlayerHpGaugeFrame);
	meterTexture_ = GetTexture(TextureType::PlayerHpGaugeMeter);
	delayMeterTexture_ = GetTexture(TextureType::PlayerHpGaugeDelayMeter);
}

void PlayerHpGauge::Update(void) {
	float hp = 0.0f;
	float maxHp = 1.0f;
	if (GetStageId() == StageId::Cloud) {
		// 雲ステージは専用のプレイヤー(PortalPlayer)のHPを見る
		const PortalPlayer& cloudPlayer = GetCloudPlayer();
		hp = ToFloat(cloudPlayer.GetHp());
		maxHp = ToFloat(cloudPlayer.GetMaxHp());
	}
	//最終ステージは専用のプレイヤーを見る
	else if (GetStageId() == StageId::Form4) {
		const PortalPlayer& form4Player = Stage4::GetPlayer();
		hp = ToFloat(form4Player.GetHp());
		maxHp = ToFloat(form4Player.GetMaxHp());
	}
	else {
		const PortalPlayer& player = StageBattleInternal::battleContext.arena.GetPlayer();
		hp = ToFloat(player.GetHp());
		maxHp = ToFloat(player.GetMaxHp());
	}
	meterRate_ = hp / maxHp;

#pragma region 減少演出処理

	//MeterがDelayより小さかったら
	if (delayMeterRate_ > meterRate_) {
		//まだ追従状態でなかったら
		if (!isFollow_) {
			isFollow_ = true;
			followEasingT_ = 0.0f;
			startFollowRate_ = delayMeterRate_;
		}

		//常に目的地を更新
		endFollowRate_ = meterRate_;

		followEasingT_ += followEasingSpeed_;
		if (followEasingT_ >= 1.0f) {
			followEasingT_ = 1.0f;
		}

		//ゲージ更新
		float easedT = CreateEasedT(followEasingT_, followEasingMode_);
		delayMeterRate_ = UpdateValueByEasing(startFollowRate_, endFollowRate_, easedT);
	}
	//
	else {
		delayMeterRate_ = meterRate_;
		followEasingT_ = 0.0f;
		isFollow_ = false;
	}

#pragma endregion

}

void PlayerHpGauge::Draw(void) {
	//Frame
	DrawTextureAsUI(frameTexture_, pos_, size_, 0.0f);

	//delayMeter
	// プレイヤー用のゲージ画像の左右にある透明な余白。
	constexpr int kLeftInset = 112, kRightInset = 26;
	DrawGaugeAsUI(delayMeterTexture_, pos_, size_, delayMeterRate_, kLeftInset, kRightInset);

	//Meter
	DrawGaugeAsUI(meterTexture_, pos_, size_, meterRate_, kLeftInset, kRightInset);

}

#pragma endregion

#pragma region 関数: BossHpGauge

void BossHpGauge::Init(void) {

	frameTexture_ = GetTexture(TextureType::BossHpGaugeFrame);
	meterTexture_ = GetTexture(TextureType::BossHpGaugeMeter);
	delayMeterTexture_ = GetTexture(TextureType::BossHpGaugeDelayMeter);
}

void BossHpGauge::Update(void) {

	if (GetStageId() == StageId::Cloud) {
		// 雲ボスの残りHP率
		meterRate_ = CloudBossHpRate();
	}
	else if (GetStageId() == StageId::Form4) {
		meterRate_ = ToFloat(Stage4::GetBossHp()) / ToFloat(Stage4::GetBossMaxHp());
	}
	else {
		const Boss& boss = StageBattleInternal::battleContext.boss;
		float bossHp = ToFloat(boss.GetHp());
		float bossMaxHp = ToFloat(boss.GetMaxHp());
		meterRate_ = bossHp / bossMaxHp;
	}

#pragma region 減少演出処理

	//MeterがDelayより小さかったら
	if (delayMeterRate_ > meterRate_) {
		//まだ追従状態でなかったら
		if (!isFollow_) {
			isFollow_ = true;
			followEasingT_ = 0.0f;
			startFollowRate_ = delayMeterRate_;
		}

		//常に目的地を更新
		endFollowRate_ = meterRate_;

		followEasingT_ += followEasingSpeed_;
		if (followEasingT_ >= 1.0f) {
			followEasingT_ = 1.0f;
		}

		//ゲージ更新
		float easedT = CreateEasedT(followEasingT_, followEasingMode_);
		delayMeterRate_ = UpdateValueByEasing(startFollowRate_, endFollowRate_, easedT);
	}
	//
	else {
		delayMeterRate_ = meterRate_;
		followEasingT_ = 0.0f;
		isFollow_ = false;
	}

#pragma endregion

#pragma region 拡大処理

	//拡大処理
	if (isFocus_) {
		if (focusEasingT_ < 1.0f) {
			focusEasingT_ += focusEasingSpeed_;
			if (focusEasingT_ >= 1.0f) {
				focusEasingT_ = 1.0f;
			}
		}

		float easedT = CreateEasedT(focusEasingT_, focusEasingMode_);
		pos_ = UpdateValueByEasing(standbyPos_, focusPos_, easedT);
		scale_ = UpdateValueByEasing(scaleMin_, scaleMax_, easedT);

	}
	//縮小処理
	else {
		if (focusEasingT_ < 1.0f) {
			focusEasingT_ += focusEasingSpeed_;
			if (focusEasingT_ >= 1.0f) {
				focusEasingT_ = 1.0f;
			}
		}

		float easedT = CreateEasedT(focusEasingT_, focusEasingMode_);
		pos_ = UpdateValueByEasing(focusPos_, standbyPos_, easedT);
		scale_ = UpdateValueByEasing(scaleMax_, scaleMin_, easedT);
	}

#pragma endregion
}

void BossHpGauge::Draw(void) {

	Vector2 size = { size_.x * scale_, size_.y * scale_ };

	//Frame
	DrawTextureAsUI(frameTexture_, pos_, size, 0.0f);

	//delayMeter
	// ボス用のゲージ画像の左右にある透明な余白。
	constexpr int kLeftInset = 22, kRightInset = 8;
	DrawGaugeAsUI(delayMeterTexture_, pos_, size, delayMeterRate_, kLeftInset, kRightInset);

	//Meter
	DrawGaugeAsUI(meterTexture_, pos_, size, meterRate_, kLeftInset, kRightInset);

}

/// <summary>
/// Focusモード切り替え処理
/// </summary>
/// <param name="enable"></param>
void BossHpGauge::TriggerFocus(bool enable) {
	isFocus_ = enable;
	focusEasingT_ = 0.0f;
}

/// <summary>
/// BossHpGaugeのFocus演出切り替え処理
/// </summary>
/// <param name="enable"></param>
void TriggerBossHpGaugeFocus(bool enable) {
	bossHpGauge.TriggerFocus(enable);
}

#pragma endregion

#pragma region 関数: FinishRushGuide

void FinishRushGuide::Init(void) {
	isShoot_ = false;

	texture_ = GetTexture(TextureType::FinishRushGuide);
}

void FinishRushGuide::Update(void) {
	if (!isShoot_) return;

	UpdateAnimation(texture_);
}

void FinishRushGuide::Draw(void) {
	if (!isShoot_) return;

	DrawTextureAsObj(texture_, pos_, size_, 0.0f, false);
}

void FinishRushGuide::Trigger(Vector2 pos, bool enable) {
	isShoot_ = enable;
	pos_ = pos;
}

/// <summary>
/// RushGuideの出現処理
/// </summary>
/// <param name="pos"></param>
void TriggerFinishRushGuide(Vector2 pos) {
	finishRushGuide.Trigger({ pos.x, pos.y + 100 }, true);
}

/// <summary>
/// RushGuideの消滅処理
/// </summary>
/// <param name=""></param>
void BreakFinishRushGuide(void) {
	finishRushGuide.Trigger({ 0, 0 }, false);
}


#pragma endregion

#pragma region 関数: ControllerGuide

void ControllerGuide::Init(void) {

#pragma region コントローラ
	controllerTexture_[0] = GetTexture(TextureType::ControllerGuideBody);
	controllerTexture_[1] = GetTexture(TextureType::ControllerGuideStick);
	controllerTexture_[2] = GetTexture(TextureType::ControllerGuideButtonA);
	controllerTexture_[3] = GetTexture(TextureType::ControllerGuideButtonX);
	controllerTexture_[4] = GetTexture(TextureType::ControllerGuideButtonL);
	controllerTexture_[5] = GetTexture(TextureType::ControllerGuideButtonR);

#pragma endregion

#pragma region キーボード

	keyboardTexture_[0] = GetTexture(TextureType::KeyboardGuideBody);
	keyboardTexture_[1] = GetTexture(TextureType::KeyboardGuideW);
	keyboardTexture_[2] = GetTexture(TextureType::KeyboardGuideA);
	keyboardTexture_[3] = GetTexture(TextureType::KeyboardGuideS);
	keyboardTexture_[4] = GetTexture(TextureType::KeyboardGuideD);
	keyboardTexture_[5] = GetTexture(TextureType::KeyboardGuideSpace);
	keyboardTexture_[6] = GetTexture(TextureType::KeyboardGuideJ);
	keyboardTexture_[7] = GetTexture(TextureType::KeyboardGuideK);
	keyboardTexture_[8] = GetTexture(TextureType::KeyboardGuideI);

#pragma endregion
}

void ControllerGuide::Update(void) {
	//キーボード
	if (!GetIsConnectGamePad()) {
		//Wキー
		if (CheckInputAction(InputAction::MoveUp)) {
			keyboardTexture_[1].animNum = 1;
		}
		else {
			keyboardTexture_[1].animNum = 0;
		}
		//Aキー
		if (CheckInputAction(InputAction::MoveLeft)) {
			keyboardTexture_[2].animNum = 1;
		}
		else {
			keyboardTexture_[2].animNum = 0;
		}
		//Sキー
		if (CheckInputAction(InputAction::MoveDown)) {
			keyboardTexture_[3].animNum = 1;
		}
		else {
			keyboardTexture_[3].animNum = 0;
		}
		//Dキー
		if (CheckInputAction(InputAction::MoveRight)) {
			keyboardTexture_[4].animNum = 1;
		}
		else {
			keyboardTexture_[4].animNum = 0;
		}
		//Spaceキー
		if (CheckInputAction(InputAction::PressJumpButton)) {
			keyboardTexture_[5].animNum = 1;
		}
		else {
			keyboardTexture_[5].animNum = 0;
		}
		//Jキー
		if (CheckInputAction(InputAction::TentaclePressL)) {
			keyboardTexture_[6].animNum = 1;
		}
		else {
			keyboardTexture_[6].animNum = 0;
		}
		//Kキー
		if (CheckInputAction(InputAction::TentaclePressR)) {
			keyboardTexture_[7].animNum = 1;
		}
		else {
			keyboardTexture_[7].animNum = 0;
		}
		////Iキー
		//if (CheckInputAction(InputAction::PressResetButton)) {
		//	keyboardTexture_[8].animNum = 1;
		//}
		//else {
		//	keyboardTexture_[8].animNum = 0;
		//}

	}
	//コントローラ
	else {
#pragma region スティック入力

		bool left = CheckInputAction(InputAction::MoveLeft);
		bool right = CheckInputAction(InputAction::MoveRight);
		bool up = CheckInputAction(InputAction::MoveUp);
		bool down = CheckInputAction(InputAction::MoveDown);

		//右上
		if (right && up) {
			controllerTexture_[1].animNum = 2;
		}
		//右下
		else if (right && down) {
			controllerTexture_[1].animNum = 4;
		}
		//左下
		else if (left && down) {
			controllerTexture_[1].animNum = 6;
		}
		//左上
		else if (left && up) {
			controllerTexture_[1].animNum = 8;
		}
		//上
		else if (up) {
			controllerTexture_[1].animNum = 1;
		}
		//右
		else if (right) {
			controllerTexture_[1].animNum = 3;
		}
		//下
		else if (down) {
			controllerTexture_[1].animNum = 5;
		}
		//左
		else if (left) {
			controllerTexture_[1].animNum = 7;
		}
		//入力なし
		else {
			controllerTexture_[1].animNum = 0;
		}

#pragma endregion

		//ジャンプボタン
		if (CheckInputAction(InputAction::PressJumpButton)) {
			controllerTexture_[2].animNum = 1;
		}
		else {
			controllerTexture_[2].animNum = 0;
		}
		////リセットボタン
		//if (CheckInputAction(InputAction::PressResetButton)) {
		//	controllerTexture_[3].animNum = 1;
		//}
		//else {
		//	controllerTexture_[3].animNum = 0;
		//}
		//リセットボタン
		if (CheckInputAction(InputAction::TentaclePressL)) {
			controllerTexture_[4].animNum = 1;
		}
		else {
			controllerTexture_[4].animNum = 0;
		}
		//リセットボタン
		if (CheckInputAction(InputAction::TentaclePressR)) {
			controllerTexture_[5].animNum = 1;
		}
		else {
			controllerTexture_[5].animNum = 0;
		}

	}


}

void ControllerGuide::Draw(void) {

	if (!GetIsConnectGamePad()) {
		for (int i = 0; i < kKeyboardTextureLimit; i++) {
			if (i == 8) continue;

			Texture texture = keyboardTexture_[i];
			texture.color = (texture.color & 0xFFFFFF00) | alpha_;

			DrawTextureAsUI(texture, pos_, size_, 0.0f);
		}

	}
	else {
		for (int i = 0; i < kControllerTextureLimit; i++) {
			if (i == 3) continue;

			Texture texture = controllerTexture_[i];
			texture.color = (texture.color & 0xFFFFFF00) | alpha_;

			DrawTextureAsUI(texture, pos_, size_, 0.0f);
		}
	}

}

#pragma endregion

#pragma region 関数: PeelOffGuide

void PeelOffGuide::Init(void) {
	texture_ = GetTexture(TextureType::PeelOffGuide);

	texture_.color = (color_ & 0xFFFFFF00) | alpha_;
}

void PeelOffGuide::Update(void) {
	if (!isAlive_) return;

	//展開中
	if (isExpand_) {
		easingT_ += easingSpeed_;
		if (easingT_ >= 1.0f) {
			easingT_ = 1.0f;
		}
	}
	//縮小中
	else {
		easingT_ -= easingSpeed_;
		if (easingT_ <= 0.0f) {
			easingT_ = 0.0f;

			isAlive_ = false;
		}
	}

	float easedT = CreateEasedT(easingT_, easingMode_);
	radius_ = UpdateValueByEasing(startRadius_, targetRadius_, easedT);
}

void PeelOffGuide::Draw(void) {
	if (!isAlive_) return;

	Vector2 size = { radius_ * 2.0f, radius_ * 2.0f };

	DrawTextureAsObj(texture_, pos_, size, 0.0f, false);
}



void PeelOffGuide::ChangePos(Vector2 pos) {
	pos_ = pos;
}

void PeelOffGuide::ChangeTargetRadius(float targetRadius) {
	targetRadius_ = targetRadius;
}

void PeelOffGuide::Trigger(bool enable) {
	isExpand_ = enable;
	if (enable == true) {
		isAlive_ = true;
		easingT_ = 0.0f;
		startRadius_ = 0.0f;
	}
	else {
		easingT_ = 1.0f;
		targetRadius_ = radius_;
		easingT_ = 1.0f;
	}
}

void PeelOffGuide::ChangeColor(unsigned int color) {
	color_ = color;
}

/// <summary>
/// 引き剝がしガイドの起動処理
/// </summary>
/// <param name="enable"></param>
void TriggerPeelOffGuide(int index, bool enable) {
	if (index < 0 || index >= kPeelOffGuideLimit) return;

	peelOffGuide[index].Trigger(enable);
}

/// <summary>
/// 引き剝がしガイドの位置変更処理
/// </summary>
/// <param name="pos"></param>
void SetPeelOffGuidePos(int index, Vector2 pos) {
	if (index < 0 || index >= kPeelOffGuideLimit) return;

	peelOffGuide[index].ChangePos(pos);
}

/// <summary>
/// 引き剝がしガイドの半径変更処理
/// </summary>
/// <param name="radius"></param>
void SetPeelOffGuideRadius(int index, float radius) {
	if (index < 0 || index >= kPeelOffGuideLimit) return;

	peelOffGuide[index].ChangeTargetRadius(radius);
}

#pragma endregion
