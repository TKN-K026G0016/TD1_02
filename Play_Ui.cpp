#include "Play_Ui.h"

#include "Texture.h"
#include "PortalPlayer.h"
#include "StageBattleContext.h"
#include "BossBase.h"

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

	float focusEasingT_ = 0.0f;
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

class ControllerGuide {
public:
	void Init();
	void Update();
	void Draw();

private:
	Vector2 pos_ = { 1140, 90 };
	Vector2 size_ = { 200, 200 };

	int alpha_ = 190;

	Texture controllerTexture[kControllerTextureLimit] = {};

};
static ControllerGuide controllerGuide;

#pragma endregion

void InitPlayUi(void) {
	playerHpGauge.Init();
	bossHpGauge.Init();
	finishRushGuide.Init();
	controllerGuide.Init();
}

void UpdatePlayUi(void) {
	playerHpGauge.Update();
	bossHpGauge.Update();
	finishRushGuide.Update();
	controllerGuide.Update();
}

void DrawPlayUi(void) {
	finishRushGuide.Draw();
	playerHpGauge.Draw();
	bossHpGauge.Draw();
	controllerGuide.Draw();
}

#pragma region 関数: PlayerHpGauge

void PlayerHpGauge::Init(void) {
	frameTexture_ = GetTexture(TextureType::PlayerHpGaugeFrame);
	meterTexture_ = GetTexture(TextureType::PlayerHpGaugeMeter);
	delayMeterTexture_ = GetTexture(TextureType::PlayerHpGaugeDelayMeter);
}

void PlayerHpGauge::Update(void) {
	const auto& player = StageBattleInternal::battleContext.arena.GetPlayer();
	float hp = ToFloat(player.GetHp());
	float maxHp = ToFloat(player.GetMaxHp());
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
	DrawGaugeAsUI(delayMeterTexture_, pos_, size_, delayMeterRate_);

	//Meter
	DrawGaugeAsUI(meterTexture_, pos_, size_, meterRate_);

}

#pragma endregion

#pragma region 関数: BossHpGauge

void BossHpGauge::Init(void) {

	frameTexture_ = GetTexture(TextureType::BossHpGaugeFrame);
	meterTexture_ = GetTexture(TextureType::BossHpGaugeMeter);
	delayMeterTexture_ = GetTexture(TextureType::BossHpGaugeDelayMeter);
}

void BossHpGauge::Update(void) {

	const auto& boss = StageBattleInternal::battleContext.boss;
	float bossHp = ToFloat(boss.GetHp());
	float bossMaxHp = ToFloat(boss.GetMaxHp());

	meterRate_ = bossHp / bossMaxHp;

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
	DrawGaugeAsUI(delayMeterTexture_, pos_, size, delayMeterRate_);

	//Meter
	DrawGaugeAsUI(meterTexture_, pos_, size, meterRate_);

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
	controllerTexture[0] = GetTexture(TextureType::ControllerGuideBody);
	controllerTexture[1] = GetTexture(TextureType::ControllerGuideStick);
	controllerTexture[2] = GetTexture(TextureType::ControllerGuideButtonA);
	controllerTexture[3] = GetTexture(TextureType::ControllerGuideButtonX);
	controllerTexture[4] = GetTexture(TextureType::ControllerGuideButtonL);
	controllerTexture[5] = GetTexture(TextureType::ControllerGuideButtonR);

#pragma endregion
}

void ControllerGuide::Update(void) {
	//キーボード
	if (!GetIsConnectGamePad()) {

	}
	//コントローラ
	else {
#pragma region スティック入力

		Vector2i inputL = GetStickInputL();
		//右上
		if (inputL.x == 1 && inputL.y == 1) {
			controllerTexture[1].animNum = 2;
		}
		//右下
		else if (inputL.x == 1 && inputL.y == -1) {
			controllerTexture[1].animNum = 4;
		}
		//左下
		else if (inputL.x == -1 && inputL.y == -1) {
			controllerTexture[1].animNum = 6;
		}
		//左上
		else if (inputL.x == -1 && inputL.y == 1) {
			controllerTexture[1].animNum = 8;
		}
		//上
		else if (inputL.y == 1) {
			controllerTexture[1].animNum = 1;
		}
		//右
		else if (inputL.x == 1) {
			controllerTexture[1].animNum = 3;
		}
		//下
		else if (inputL.y == -1) {
			controllerTexture[1].animNum = 5;
		}
		//左
		else if (inputL.x == -1) {
			controllerTexture[1].animNum = 7;
		}
		//入力なし
		else {
			controllerTexture[1].animNum = 0;
		}

#pragma endregion

		//ジャンプボタン
		if (CheckInputAction(InputAction::PressJumpButton)) {
			controllerTexture[2].animNum = 1;
		}
		else {
			controllerTexture[2].animNum = 0;
		}
		//リセットボタン
		if (CheckInputAction(InputAction::PressResetButton)) {
			controllerTexture[3].animNum = 1;
		} else {
			controllerTexture[3].animNum = 0;
		}
		//リセットボタン
		if (CheckInputAction(InputAction::TentaclePressL)) {
			controllerTexture[4].animNum = 1;
		} else {
			controllerTexture[4].animNum = 0;
		}
		//リセットボタン
		if (CheckInputAction(InputAction::TentaclePressR)) {
			controllerTexture[5].animNum = 1;
		} else {
			controllerTexture[5].animNum = 0;
		}

	}


}

void ControllerGuide::Draw(void) {

	if (!GetIsConnectGamePad()) {


	}
	else {
		for (int i = 0; i < kControllerTextureLimit; i++) {
			Texture texture = controllerTexture[i];
			texture.color = (texture.color & 0xFFFFFF00) | alpha_;

			DrawTextureAsUI(texture, pos_, size_, 0.0f);
		}
	}

}

#pragma endregion