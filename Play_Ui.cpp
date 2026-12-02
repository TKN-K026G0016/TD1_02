#include "Play_Ui.h"

#include "Texture.h"

#include "Vector2.h"
#include "Tool.h"

#pragma region データ: PlayerHpGauge

class PlayerHpGauge {
public:

	void Init();
	void Update();
	void Draw();

private:
	Vector2 pos_ = { 160, 60 };
	Vector2 size_ = { 280, 140 };

	float meterRate_ = 100.0f;
	float delayMeterRate_ = 100.0f;

	bool isFollow_ = false;

	//追従速度
	float followSpeed_ = 0.007f;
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

private:

	Vector2 pos_ = { 1000, 680 };
	Vector2 size_ = { 512, 40 };

	float meterRate_ = 100.0f;
	float delayMeterRate_ = 100.0f;


#pragma region クローズアップ演出
	//拡縮関係
	float scale_ = 1.0f;
	float scaleMin_ = 1.0f;
	float scaleMax_ = 1.5f;

	Vector2 standbyPos_ = { pos_ };
	Vector2 closeUpPos_ = { 900, 600 };

	float closeUpEasingT_ = 0.0f;
	float closeUpEasingSpeed_ = 0.1f;
	EasingMode closeUpEasingMode_ = EasingMode::EaseInOut;

#pragma endregion

	//テクスチャ
	Texture frameTexture_ = {};
	Texture meterTexture_ = {};
	Texture delayMeterTexture_ = {};
};
static BossHpGauge bossHpGauge;

#pragma endregion

void InitPlayUi(void) {
	playerHpGauge.Init();
	bossHpGauge.Init();
	
}

void UpdatePlayUi(void) {
	playerHpGauge.Update();
	bossHpGauge.Update();
}

void DrawPlayUi(void) {
	playerHpGauge.Draw();
	bossHpGauge.Draw();
}

#pragma region 関数: PlayerHpGauge

void PlayerHpGauge::Init(void) {

	frameTexture_ = GetTexture(TextureType::PlayerHpGaugeFrame);
	meterTexture_ = GetTexture(TextureType::PlayerHpGaugeMeter);
	delayMeterTexture_ = GetTexture(TextureType::PlayerHpGaugeDelayMeter);
}

void PlayerHpGauge::Update(void) {
	
	meterRate_ = 1.0f;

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

		followEasingT_ += followSpeed_;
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

}

void BossHpGauge::Draw(void) {
	//Frame
	DrawTextureAsUI(frameTexture_, pos_, size_, 0.0f);

	//delayMeter
	DrawGaugeAsUI(delayMeterTexture_, pos_, size_, delayMeterRate_);

	//Meter
	DrawGaugeAsUI(meterTexture_, pos_, size_, meterRate_);

}

#pragma endregion
