#include "Play_Ui.h"

#include "Texture.h"

#include "Vector2.h"

#pragma region データ: PlayerHpGauge

class PlayerHpGauge {
public:

	void Init();
	void Update();
	void Draw();

private:
	Vector2 pos_ = { 160, 60 };
	Vector2 size_ = { 280, 140 };

	float meterRate = 100.0f;
	float delayMeterRate_ = 100.0f;

	//テクスチャ
	Texture frameTexture_ = {};
	Texture meterTexture_ = {};
	Texture delayMeterTexture_ = {};
};
static PlayerHpGauge playerHpGauge;

#pragma endregion

void InitPlayUi(void) {
	playerHpGauge.Init();
}

void UpdatePlayUi(void) {
	playerHpGauge.Update();
}

void DrawPlayUi(void) {
	playerHpGauge.Draw();
}

#pragma region 関数: PlayerHpGauge

void PlayerHpGauge::Init(void) {

	frameTexture_ = GetTexture(TextureType::PlayerHpGaugeFrame);
	meterTexture_ = GetTexture(TextureType::PlayerHpGaugeMeter);
	delayMeterTexture_ = GetTexture(TextureType::PlayerHpGaugeDelayMeter);
}

void PlayerHpGauge::Update(void) {

}

void PlayerHpGauge::Draw(void) {
	//Frame
	DrawTextureAsUI(frameTexture_, pos_, size_, 0.0f);

	//delayMeter
	DrawGaugeAsUI(delayMeterTexture_, pos_, size_, delayMeterRate_);

	//Meter
	DrawGaugeAsUI(meterTexture_, pos_, size_, meterRate);

}

#pragma endregion
