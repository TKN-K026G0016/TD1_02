#include "RenderCamera.h"
#include "Effect.h"

#include "Texture.h"
#include "Se.h"
#include "Common.h"

#include <vector>
#include <algorithm>
#include <stdexcept>
#include <cstdio>

#pragma region データ: Common

//透明度の最大
static constexpr int kAlphaMax = 255;
//透明度の最小
static constexpr int kAlphaMin = 0;

#pragma endregion

#pragma region データ: TriangleEffect

struct DataTriangleEffect {
	//回転速度
	float rotateSpeed = ToFloat(M_PI) / 12.0f;

	//透明化が始まるタイミング
	float startFadeEasingT = 0.1f;

	//通常のイージング速度
	float basicEasingSpeed = 0.085f;
	//イージングモード
	EasingMode easingMode = EasingMode::EaseOut;

	Texture texture = {};
};
static DataTriangleEffect dataTriangleEffect;


static std::vector<TriangleEffect> triangleEffects;

#pragma endregion

#pragma region データ: CircleEffect

struct DataCircleEffect {
	float startSizeValue = 0.0f;

	//透明化が始まるタイミング
	float startFadeEasingT = 0.1f;

	//通常のイージング速度
	float basicEasingSpeed = 0.01f;
	//イージングモード
	EasingMode easingMode = EasingMode::EaseOut;

	Texture texture = {};
};
static DataCircleEffect dataCircleEffect;

static std::vector<CircleEffect> circleEffects;

#pragma endregion

#pragma region データ: PeelOffBackground

struct DataPeelOffBackground {
	Vector2 pos = { 640, 360 };

	Vector2 size = { 1280, 720 };

	float easingSpeed = 0.05f;
	float startFadeEasingT = 0.1f;
	EasingMode easingMode = EasingMode::EaseIn;

	Texture texture = {};
};
static DataPeelOffBackground dataPeelOffBackground;

static std::vector<PeelOffBackground> peelOffBackgrounds;

#pragma endregion

#pragma region データ: TackleForm2Background

struct DataTackleForm2BackgroundEffect {
	Vector2 size = { 128, 128 };

	//移動関係
	float firstMoveSpeed = 8.0f;
	float accelerationSpeed = 1.3f;

	//開始地点
	Vector2 startPos[5] = {
		//Up
		{-200, 240},
		//Down
		{-200, 500},
		//Left
		{400, -200},
		//Right
		{840, -200},
		//Center
		{-200, -200},
	};

	//ヨコに飛ぶ際の傾き
	float rotateTheta = -ToFloat(M_PI) / 2.0f;

	Texture texture = {};
};
static DataTackleForm2BackgroundEffect dataTackleForm2BackgroundEffect;
static std::vector<TackleForm2BackgroundEffect> tackleForm2BackgroundEffects;

#pragma endregion

#pragma region データ: AnimEffect

static std::vector<AnimEffect> animEffects;

#pragma endregion

#pragma region データ: ExplosionEffect

struct DataExplosionEffect {
	Vector2 size = { 128, 128 };

	Texture texture = {};
};
static DataExplosionEffect dataExplosionEffect;

#pragma endregion

#pragma region データ: WindScrewEffect

struct DataWindScrewEffect {
	Vector2 size = { 128, 128 };

	Texture texture = {};
};
static DataWindScrewEffect dataWindScrewEffect;

#pragma endregion

#pragma region データ: PeelOffEffect

struct DataPeelOffEffect {
	Vector2 size = { 256, 256 };

	Texture texture = {};
};
static DataPeelOffEffect dataPeelOffEffect;

#pragma endregion

#pragma region データ: PlayerDamageEffect

struct DataPlayerDamageEffect {
	Vector2 size = { 256, 256 };

	Texture texture = {};
};
static DataPlayerDamageEffect dataPlayerDamageEffect;

#pragma endregion

#pragma region データ: FinishRushHitEffect

struct DataFinishRushHitEffect {
	Vector2 size = { 512, 512 };

	Texture texture = {};
};
static DataFinishRushHitEffect dataFinishRushHitEffect;

#pragma endregion

#pragma region データ: FinishRushScreenEffect

static FinishRushScreenEffect finishRushScreenEffect;

#pragma endregion

#pragma region データ: FinishRushBackgroundEffect

struct FinishRushBackgroundEffect {
	Vector2 pos = { 640, 360 };
	Vector2 size = { 1280, 720 };

	int alpha = 0;
	int alphaMax = 180;

	Texture texture = {};
};
static FinishRushBackgroundEffect finishRushBackgroundEffect;

#pragma endregion

#pragma region Data: PieceEffect

struct DataPieceEffect {
	int firstSpeed[2] = { 1, 20 };
	float gravityScale = 0.8f;

	//rotateSpeed
	float rotateSpeed = ToFloat(M_PI) / 12.0f;

	//サイズ
	Vector2 size[ToInt(TypePieceEffect::Count)] = {
		{64, 64},
		{32, 32},
		{16, 16},
		{10, 10},
	};

	//テクスチャ
	Texture texture[ToInt(TypePieceEffect::Count)] = {};

};
static DataPieceEffect dataPieceEffect;

static std::vector<PieceEffect> pieceEffects;


#pragma endregion

#pragma region データ: HitStopEffect

struct HitStopEffect {
	int time = 0;
	int count = 0;

	int basicTime = 10;

	bool isHitStop = false;
};
static HitStopEffect hitStopEffect;

#pragma endregion

#pragma region データ: AfterimageEffect

struct DataAfterimageEffect {
	float easingSpeed = 0.08f;
	EasingMode easingMode = EasingMode::EaseIn;

	int alphaMax = 150;

	unsigned int enemyColor = RED;

};
static DataAfterimageEffect dataAfterimageEffect;

class AfterimageEffect {
public:
	AfterimageEffect(Vector2 pos, const Texture& texture, Vector2 size, float rotateTheta, bool isFlipX, unsigned int color);

	void Update(void);
	void Draw(void);

	bool GetIsShoot(void) const;

private:
	bool isShoot_ = false;

	Vector2 pos_ = {};
	Vector2 size_ = {};
	float rotateTheta_ = 0.0f;
	bool isFlipX_ = false;

	Texture texture_ = {};

	unsigned int color_ = WHITE;

	float easingT_ = 0.0f;
	int alpha_ = dataAfterimageEffect.alphaMax;
};
static std::vector<AfterimageEffect> afterimageEffects;

#pragma endregion

#pragma region データ: FlushPanel

class FlashPanel {
private:
	Vector2 pos_ = kWindowCenter;
	Vector2 size_ = { 1280, 720 };

	bool isShoot_ = false;

	int alpha_ = 0;

	//<イージング>
	float easingT_ = 0.0f;
	float easingSpeed_ = 0.05f;
	float startFadeOutEasingT_ = 0.1f;
	EasingMode easingMode_ = EasingMode::EaseOut;

	Texture texture_ = {};

public:
	void Init(void);
	void Update(void);
	void Draw(void);

	void Trigger(void);

	bool GetIsShoot(void) const;
};
static FlashPanel flashPanel;

#pragma endregion

#pragma region データ: ChargeEffect

struct DataChargeEffect {
	float easingSpeed = 0.05f;
	float easingTStartFade = 0.4f;
	EasingMode easingMode = EasingMode::EaseOut;

	int alphaMax = 180;

	Texture texture = {};
};
static DataChargeEffect dataChargeEffect;

class ChargeEffect {
private:
	bool isShoot_ = false;

	Vector2 pos_ = {};
	
	//<イージング用>
	float easingT_ = 0.0f;
	float easingSpeed_ = 0.0f;

	//<サイズ関係>
	float sizeValue_ = 0.0f;
	float sizeValueMax_ = 0.0f;

	//<透明度関係>
	int alpha_ = kAlphaMin;

	unsigned int color_ = {};

public:
	ChargeEffect(Vector2 pos, float scaleValueMax, float easingSpeed, unsigned int color);

	void Update(void);
	void Draw(void);

	bool GetIsShoot(void) const { return isShoot_; }
};
static std::vector<ChargeEffect> chargeEffects;


#pragma endregion

#pragma region 宣言: 関数

static void InitTriangleEffect(void);
static void UpdateTriangleEffect(void);
static void DrawTriangleEffectAsObj(void);
static void DrawTriangleEffectAsUI(void);

static void InitCircleEffect(void);
static void UpdateCircleEffect(void);
static void DrawCircleEffectAsObj(void);
static void DrawCircleEffectAsUI(void);

static void InitPeelOffBackground(void);
static void UpdatePeelOffBackground(void);
static void DrawPeelOffBackground(void);

static void InitTackleForm2Background(void);
static void UpdateTackleForm2Background(void);
static void DrawTackleForm2Background(void);

static void InitAnimEffect();
static void UpdateAnimEffect();
static void DrawAnimEffectAsObj();
static void DrawAnimEffectAsUI();

static void InitExplosionEffect(void);
static void InitWindScrewEffect(void);
static void InitPeelOffEffect(void);
static void InitPlayerDamageEffect(void);
static void InitFinishRushHitEffect(void);

static void InitFinishRushScreenEffect(void);
static void UpdateFinishRushScreenEffect(void);
static void DrawFinishRushScreenEffect(void);

static void InitFinishRushBackgroundEffect(void);
static void UpdateFinishRushBackgroundEffect(void);
static void DrawFinishRushBackgroundEffect(void);

static void InitPieceEffect(void);
static void UpdatePieceEffect(void);
static void DrawPieceEffect(void);

static void InitHitStop(void);
static void UpdateHitStop(void);

static void InitAfterimageEffect(void);
static void UpdateAfterimageEffect(void);
static void DrawAfterimageEffect(void);

static void InitChargeEffect(void);
static void UpdateChargeEffect(void);
static void DrawChargeEffect(void);

#pragma endregion

void InitEffect(void) {
	InitTriangleEffect();
	InitCircleEffect();
	InitPeelOffBackground();
	InitTackleForm2Background();

	InitAnimEffect();
	InitExplosionEffect();
	InitWindScrewEffect();
	InitPeelOffEffect();
	InitPlayerDamageEffect();
	InitFinishRushHitEffect();

	InitFinishRushScreenEffect();
	InitFinishRushBackgroundEffect();

	InitPieceEffect();

	InitHitStop();

	InitAfterimageEffect();
	flashPanel.Init();

	InitChargeEffect();
}

void UpdateEffect(void) {
	UpdateTriangleEffect();
	UpdateCircleEffect();
	UpdatePeelOffBackground();
	UpdateTackleForm2Background();

	UpdateAnimEffect();

	UpdateFinishRushScreenEffect();
	UpdateFinishRushBackgroundEffect();

	UpdatePieceEffect();
	UpdateHitStop();

	UpdateAfterimageEffect();
	flashPanel.Update();

	UpdateChargeEffect();
}

void DrawEffectAsBG(void) {
	RenderCamera::Scope camera(RenderCamera::Effect);

	DrawTackleForm2Background();
	DrawPeelOffBackground();
	DrawFinishRushBackgroundEffect();

	DrawAfterimageEffect();
}

void DrawEffectAsObj(void) {
	RenderCamera::Scope camera(RenderCamera::Effect);

	DrawTriangleEffectAsObj();
	DrawCircleEffectAsObj();

	DrawAnimEffectAsObj();
	DrawPieceEffect();

	DrawChargeEffect();
}

void DrawEffectAsUI(void) {
	RenderCamera::Scope camera(RenderCamera::Effect);
	DrawTriangleEffectAsUI();
	DrawCircleEffectAsUI();

	DrawAnimEffectAsUI();
	DrawFinishRushScreenEffect();

	flashPanel.Draw();
}

#pragma region 関数: TriangleEffect

/// <summary>
/// TriangleEffectの初期化処理
/// </summary>
static void InitTriangleEffect(void) {
	//テクスチャの読み込み
	dataTriangleEffect.texture = GetTexture(TextureType::ParticleTriangle);

	//全削除処理
	triangleEffects.clear();

}

/// <summary>
/// TriangleEffectの更新処理
/// </summary>
static void UpdateTriangleEffect(void) {
	for (std::size_t i = 0; i < triangleEffects.size();) {
		triangleEffects[i].Update();

		if (!triangleEffects[i].GetIsShoot()) {
			//削除
			triangleEffects.erase(triangleEffects.begin() + i);

			continue;
		}

		i++;
	}
}

/// <summary>
/// TriangleEffectの描画処理
/// </summary>
static void DrawTriangleEffectAsObj(void) {
	for (std::size_t i = 0; i < triangleEffects.size();) {
		triangleEffects[i].Draw(TypeDrawEffect::Obj);
		i++;
	}
}

/// <summary>
/// TriangleEffectの描画処理
/// </summary>
static void DrawTriangleEffectAsUI(void) {
	for (std::size_t i = 0; i < triangleEffects.size();) {
		triangleEffects[i].Draw(TypeDrawEffect::UI);
		i++;
	}
}

/// <summary>
/// TriangleEffectの生成処理
/// </summary>
/// <param name="pos">生成座標</param>
/// <param name="sizeValue">サイズ</param>
/// <param name="moveSpeed">移動速度</param>
/// <param name="moveTheta">移動方向</param>
/// <param name="easingSpeed">フェード速度</param>
/// <param name="color">色</param>
/// <param name="typeDraw">描画タイプ</param>
void CreateTriangleEffect(Vector2 pos, float sizeValue, float moveSpeed, float moveTheta, float easingSpeed, unsigned int color, TypeDrawEffect typeDraw) {
	triangleEffects.push_back(TriangleEffect(pos, sizeValue, moveSpeed, moveTheta, easingSpeed, color, typeDraw));
}

#pragma region 関数: TriangleEffectクラス

/// <summary>
/// 生成処理
/// </summary>
/// <param name="pos">生成座標</param>
/// <param name="moveSpeed">移動速度</param>
/// <param name="moveTheta">移動方向</param>
/// <param name="easingSpeed">イージング速度</param>
/// <param name="typeDraw">描画形式</param>
TriangleEffect::TriangleEffect(Vector2 pos, float sizeValue, float moveSpeed, float moveTheta, float easingSpeed, unsigned int color, TypeDrawEffect typeDraw) {
	isShoot_ = true;
	alpha_ = kAlphaMax;

	if (easingSpeed <= 0.0f) {
		easingSpeed = dataTriangleEffect.basicEasingSpeed;
	}

	pos_ = pos;
	sizeValue_ = sizeValue;
	moveSpeed_ = moveSpeed;
	moveTheta_ = moveTheta;
	easingSpeed_ = easingSpeed;
	typeDraw_ = typeDraw;
	color_ = color;
}

void TriangleEffect::Update(void) {
	Move();
	Easing();
}

void TriangleEffect::Draw(TypeDrawEffect typeDraw) {
	if (typeDraw_ != typeDraw) return;

	Vector2 size = { sizeValue_, sizeValue_ };
	Texture texture = dataTriangleEffect.texture;
	texture.color = (color_ & 0xFFFFFF00) | alpha_;

	if (typeDraw_ == TypeDrawEffect::Obj) {
		DrawTextureAsObj(texture, pos_, size, rotateTheta_, false);
	}
	else {
		DrawTextureAsUI(texture, pos_, size, rotateTheta_);
	}
}

/// <summary>
/// 移動や回転処理
/// </summary>
void TriangleEffect::Move(void) {
	pos_.x += cosf(moveTheta_) * moveSpeed_;
	pos_.y += sinf(moveTheta_) * moveSpeed_;

	rotateTheta_ += dataTriangleEffect.rotateSpeed;

}

/// <summary>
/// イージング&フェード処理
/// </summary>
void TriangleEffect::Easing(void) {
	//easingT増加処理
	easingT_ += easingSpeed_;
	if (easingT_ >= 1.0f) {
		easingT_ = 1.0f;
		isShoot_ = false;
	}

	//透明化処理
	if (easingT_ >= dataTriangleEffect.startFadeEasingT) {
		float localT = (easingT_ - dataTriangleEffect.startFadeEasingT) / (1.0f - dataTriangleEffect.startFadeEasingT);
		float easedT = CreateEasedT(localT, dataTriangleEffect.easingMode);
		alpha_ = UpdateValueByEasing(kAlphaMax, kAlphaMin, easedT);
	}
}

bool TriangleEffect::GetIsShoot(void) const {
	return isShoot_;
}

#pragma endregion

#pragma endregion

#pragma region 関数: CircleEffect

/// <summary>
/// CircleEffectの初期化処理
/// </summary>
static void InitCircleEffect(void) {
	//テクスチャの取得
	dataCircleEffect.texture = GetTexture(TextureType::ParticleCircle);

	//全消去
	circleEffects.clear();
}

/// <summary>
/// CircleEffectの更新処理
/// </summary>
static void UpdateCircleEffect(void) {
	for (std::size_t i = 0; i < circleEffects.size();) {
		circleEffects[i].Update();

		if (!circleEffects[i].GetIsShoot()) {
			circleEffects.erase(circleEffects.begin() + i);

			continue;
		}

		i++;
	}
}

/// <summary>
/// CircleEffectの描画処理(Obj)
/// </summary>
static void DrawCircleEffectAsObj(void) {
	for (std::size_t i = 0; i < circleEffects.size();) {
		circleEffects[i].Draw(TypeDrawEffect::Obj);

		i++;
	}
}

/// <summary>
/// CircleEffectの描画処理(UI)
/// </summary>
static void DrawCircleEffectAsUI(void) {
	for (std::size_t i = 0; i < circleEffects.size();) {
		circleEffects[i].Draw(TypeDrawEffect::UI);

		i++;
	}
}

/// <summary>
/// CircleEffectの生成処理
/// </summary>
/// <param name="pos">生成座標</param>
/// <param name="endSizeValue">最終的なサイズ</param>
/// <param name="easingSpeed">イージング速度</param>
/// <param name="color">色</param>
/// <param name="typeDraw">表示タイプ</param>
void CreateCircleEffect(Vector2 pos, float endSizeValue, float easingSpeed, unsigned int color, TypeDrawEffect typeDraw) {
	circleEffects.push_back(CircleEffect(pos, endSizeValue, easingSpeed, color, typeDraw));
}

#pragma region 関数: CircleEffectクラス

/// <summary>
/// 生成処理
/// </summary>
/// <param name="pos">生成座標</param>
/// <param name="endSizeValue">最終的なサイズ</param>
/// <param name="easingSpeed">イージング速度</param>
/// <param name="color">色</param>
/// <param name="typeDraw">表示タイプ</param>
CircleEffect::CircleEffect(Vector2 pos, float endSizeValue, float easingSpeed, unsigned int color, TypeDrawEffect typeDraw) {
	isShoot_ = true;
	alpha_ = kAlphaMax;

	if (easingSpeed <= 0.0f) {
		easingSpeed = dataCircleEffect.basicEasingSpeed;
	}

	pos_ = pos;
	endSizeValue_ = endSizeValue;
	easingSpeed_ = easingSpeed;
	color_ = color;
	typeDraw_ = typeDraw;
}

/// <summary>
/// 更新処理
/// </summary>
void CircleEffect::Update(void) {
	//easingT増加処理
	easingT_ += easingSpeed_;
	if (easingT_ >= 1.0f) {
		easingT_ = 1.0f;
		isShoot_ = false;
	}

	//拡大処理
	{
		float easedT = CreateEasedT(easingT_, dataCircleEffect.easingMode);
		sizeValue_ = UpdateValueByEasing(dataCircleEffect.startSizeValue, endSizeValue_, easedT);
	}

	if (easingT_ >= dataCircleEffect.startFadeEasingT) {

		float localT = (easingT_ - dataCircleEffect.startFadeEasingT) / (1.0f - dataCircleEffect.startFadeEasingT);
		float easedT = CreateEasedT(localT, dataCircleEffect.easingMode);
		alpha_ = UpdateValueByEasing(kAlphaMax, kAlphaMin, easedT);
	}
}

/// <summary>
/// 描画処理
/// </summary>
void CircleEffect::Draw(TypeDrawEffect typeDraw) {
	if (typeDraw_ != typeDraw) return;

	Vector2 size = { sizeValue_, sizeValue_ };

	Texture texture = dataCircleEffect.texture;
	texture.color = (color_ & 0xFFFFFF00) | alpha_;

	if (typeDraw_ == TypeDrawEffect::Obj) {
		DrawTextureAsObj(texture, pos_, size, 0.0f, false);
	}
	else {
		DrawTextureAsUI(texture, pos_, size, 0.0f);
	}

}

bool CircleEffect::GetIsShoot(void) const {
	return isShoot_;
}

#pragma endregion

#pragma endregion

#pragma region 関数: PeelOffBackground

static void InitPeelOffBackground(void) {
	//データの取得
	dataPeelOffBackground.texture = GetTexture(TextureType::PeelOffBackground);

	//全削除
	peelOffBackgrounds.clear();
}

static void UpdatePeelOffBackground(void) {
	for (std::size_t i = 0; i < peelOffBackgrounds.size();) {
		peelOffBackgrounds[i].Update();

		if (!peelOffBackgrounds[i].GetIsShoot()) {
			peelOffBackgrounds.erase(peelOffBackgrounds.begin() + i);

			continue;
		}

		i++;
	}
}

static void DrawPeelOffBackground(void) {
	for (std::size_t i = 0; i < peelOffBackgrounds.size();) {
		peelOffBackgrounds[i].Draw();

		i++;
	}
}

/// <summary>
/// 引き剝がし背景演出の生成処理
/// </summary>
void CreatePeelOffBackground(void) {
	if (!CanDrawTexture(dataPeelOffBackground.texture)) return;
	peelOffBackgrounds.push_back(PeelOffBackground());
}

#pragma region 関数: PeelOffBackgroundクラス

PeelOffBackground::PeelOffBackground() {
	isShoot_ = true;
	alpha_ = kAlphaMin;
}

void PeelOffBackground::Update(void) {
	if (!isShoot_) return;
	easingT_ += dataPeelOffBackground.easingSpeed;
	if (easingT_ >= 1.0f) {
		easingT_ = 1.0f;
		isShoot_ = false;
	}

	//フェードイン
	if (easingT_ < dataPeelOffBackground.startFadeEasingT) {
		float localT = easingT_ / dataPeelOffBackground.startFadeEasingT;
		float easedT = CreateEasedT(localT, dataPeelOffBackground.easingMode);
		alpha_ = UpdateValueByEasing(kAlphaMin, kAlphaMax, easedT);
	}
	//フェードアウト
	else {
		float localT = (easingT_ - dataPeelOffBackground.startFadeEasingT) / (1.0f - dataPeelOffBackground.startFadeEasingT);
		float easedT = CreateEasedT(localT, dataPeelOffBackground.easingMode);
		alpha_ = UpdateValueByEasing(kAlphaMax, kAlphaMin, easedT);
	}

}

void PeelOffBackground::Draw(void) {
	if (!isShoot_) return;
	Texture texture = dataPeelOffBackground.texture;
	texture.color = (WHITE & 0xFFFFFF00) | alpha_;

	if (!CanDrawTexture(texture)) { isShoot_ = false; return; }
	try {
		DrawTextureAsUI(texture, dataPeelOffBackground.pos, dataPeelOffBackground.size, 0.0f);
	}
	catch (const std::out_of_range& e) {
		// 描画ライブラリの無効ハンドル等で背景演出だけ失敗した場合。
		std::fprintf(stderr, "[PeelOffBackground] handle=%d: %s\n", texture.tHandle, e.what());
		isShoot_ = false;
	}
}

bool PeelOffBackground::GetIsShoot(void) const {
	return isShoot_;
}

#pragma endregion

#pragma endregion

#pragma region 関数: TackleForm2Background

static void InitTackleForm2Background(void) {
	dataTackleForm2BackgroundEffect.texture = GetTexture(TextureType::TackleForm2Background);

	tackleForm2BackgroundEffects.clear();
}

static void UpdateTackleForm2Background(void) {
	for (std::size_t i = 0; i < tackleForm2BackgroundEffects.size();) {

		tackleForm2BackgroundEffects[i].Update();

		if (!tackleForm2BackgroundEffects[i].GetIsShoot()) {
			tackleForm2BackgroundEffects.erase(tackleForm2BackgroundEffects.begin() + i);

			continue;
		}

		i++;
	}

}

static void DrawTackleForm2Background(void) {
	for (std::size_t i = 0; i < tackleForm2BackgroundEffects.size();) {

		tackleForm2BackgroundEffects[i].Draw();

		i++;
	}
}

/// <summary>
/// Tackle(Form2)の背景演出生成処理
/// </summary>
/// <param name="side">タックルの方向(TackleSideをToIntにしてね)</param>
void CreateTackleForm2Background(int side) {
	tackleForm2BackgroundEffects.push_back(TackleForm2BackgroundEffect(static_cast<TackleForm2BackgroundSide>(side)));
}

#pragma region 関数: TackleForm2Backgroundクラス関係

TackleForm2BackgroundEffect::TackleForm2BackgroundEffect(TackleForm2BackgroundSide tackleSide) {
	isShoot_ = true;
	nowSide_ = tackleSide;

	pos_ = dataTackleForm2BackgroundEffect.startPos[ToInt(tackleSide)];

	//ヨコの初速度
	if (nowSide_ == TackleForm2BackgroundSide::Up || nowSide_ == TackleForm2BackgroundSide::Down) {
		velocity_ = { dataTackleForm2BackgroundEffect.firstMoveSpeed, 0 };
	}
	//タテの初速度
	else {
		velocity_ = { 0, dataTackleForm2BackgroundEffect.firstMoveSpeed };
	}

	texture_ = dataTackleForm2BackgroundEffect.texture;
}

/// <summary>
/// 移動と自壊処理
/// </summary>
void TackleForm2BackgroundEffect::Update(void) {
	//ヨコ
	if (nowSide_ == TackleForm2BackgroundSide::Up || nowSide_ == TackleForm2BackgroundSide::Down) {
		velocity_.x += dataTackleForm2BackgroundEffect.accelerationSpeed;
	}
	//タテ
	else {
		velocity_.y += dataTackleForm2BackgroundEffect.accelerationSpeed;
	}

	//座標に反映
	pos_ = AddVector2(pos_, velocity_);

#pragma region 自壊処理

	breakTimer_.CountUp();
	if (breakTimer_.IsReady()) {
		breakTimer_.Reset();
		isShoot_ = false;
	}

#pragma endregion

	UpdateAnimation(texture_);
}

/// <summary>
/// 描画処理
/// </summary>
void TackleForm2BackgroundEffect::Draw(void) {
	float angle = (nowSide_ == TackleForm2BackgroundSide::Up || nowSide_ == TackleForm2BackgroundSide::Down) ? dataTackleForm2BackgroundEffect.rotateTheta : 0.0f;

	DrawTextureAsObj(texture_, pos_, dataTackleForm2BackgroundEffect.size, angle, false);
}

bool TackleForm2BackgroundEffect::GetIsShoot(void) const {
	return isShoot_;
}

#pragma endregion

#pragma endregion

#pragma region 関数: AnimEffect

/// <summary>
/// animEffect初期化処理
/// </summary>
static void InitAnimEffect(void) {
	animEffects.clear();
}

/// <summary>
/// animEffect更新処理
/// </summary>
static void UpdateAnimEffect(void) {
	for (std::size_t i = 0; i < animEffects.size();) {
		animEffects[i].Update();

		//消去処理
		if (!animEffects[i].GetIsShoot()) {
			animEffects.erase(animEffects.begin() + i);

			continue;
		}

		i++;
	}
}

/// <summary>
/// animEffect描画処理(obj)
/// </summary>
static void DrawAnimEffectAsObj(void) {
	for (std::size_t i = 0; i < animEffects.size();) {
		animEffects[i].Draw(TypeDrawEffect::Obj);

		i++;
	}
}

/// <summary>
/// animEffect描画処理(UI)
/// </summary>
static void DrawAnimEffectAsUI(void) {
	for (std::size_t i = 0; i < animEffects.size();) {
		animEffects[i].Draw(TypeDrawEffect::UI);

		i++;
	}
}

#pragma region 関数: AnimEffectクラス

AnimEffect::AnimEffect(Vector2 pos, Texture texture, Vector2 size, TypeDrawEffect typeDraw) {
	isShoot_ = true;

	pos_ = pos;
	texture_ = texture;
	size_ = size;
	typeDraw_ = typeDraw;

}

//更新処理
void AnimEffect::Update(void) {
	if (!isShoot_) return;
	UpdateAnimation(texture_);

	//最後のアニメーションまでいったら削除
	if (texture_.animNum >= texture_.animLimit) {
		isShoot_ = false;
	}
}

/// <summary>
/// 描画処理
/// </summary>
/// <param name="typeDraw"></param>
void AnimEffect::Draw(TypeDrawEffect typeDraw) {
	if (!isShoot_ || typeDraw_ != typeDraw) return;
	if (!CanDrawTexture(texture_)) { isShoot_ = false; return; }
	try {
		if (typeDraw_ == TypeDrawEffect::Obj) {
			DrawTextureAsObj(texture_, pos_, size_, 0.0f, false);
		}
		else {
			DrawTextureAsUI(texture_, pos_, size_, 0.0f);
		}
	}
	catch (const std::out_of_range& e) {
		// 描画だけが失敗した時は該当エフェクトを終了。ネジ破壊とゲーム進行は維持。
		std::fprintf(stderr, "[AnimEffect] handle=%d frame=%d: %s\n",
			texture_.tHandle, texture_.animNum, e.what());
		isShoot_ = false;
	}
}

bool AnimEffect::GetIsShoot(void) const {
	return isShoot_;
}

#pragma endregion

#pragma endregion

#pragma region 関数: ExplosionEffect

/// <summary>
/// ExplosionEffectの初期化処理
/// </summary>
static void InitExplosionEffect(void) {
	//データ読み込み
	dataExplosionEffect.texture = GetTexture(TextureType::ExplosionEffect);
}

/// <summary>
/// ExplosionEffectの生成処理
/// </summary>
/// <param name="pos">生成座標</param>
/// <param name="color">色</param>
/// <param name="typeDraw">表示タイプ</param>
void CreateExplosionEffect(Vector2 pos, TypeDrawEffect typeDraw) {
	if (!CanDrawTexture(dataExplosionEffect.texture)) return;
	animEffects.push_back(AnimEffect(pos, dataExplosionEffect.texture, dataExplosionEffect.size, typeDraw));

	PlaySe(SeType::Explosion);
}


#pragma endregion

#pragma region 関数: WindScrewEffect

/// <summary>
/// windScrewEffectの初期化処理
/// </summary>
static void InitWindScrewEffect(void) {
	//データ読み込み
	dataWindScrewEffect.texture = GetTexture(TextureType::WindScrewEffect);
}

/// <summary>
/// windScrewEffectの生成処理
/// </summary>
/// <param name="pos">生成座標</param>
/// <param name="typeDraw">表示タイプ</param>
void CreateWindScrewEffect(Vector2 pos, TypeDrawEffect typeDraw) {
	if (!CanDrawTexture(dataWindScrewEffect.texture)) return;
	animEffects.push_back(AnimEffect(pos, dataWindScrewEffect.texture, dataWindScrewEffect.size, typeDraw));
}

#pragma endregion

#pragma region 関数: PeelOffEffect

/// <summary>
/// PeelOffEffectのデータ読み込み処理
/// </summary>
static void InitPeelOffEffect(void) {
	dataPeelOffEffect.texture = GetTexture(TextureType::PeelOffEffect);
}

/// <summary>
/// PeelOffEffectの生成処理
/// </summary>
/// <param name="pos">生成座標</param>
/// <param name="typeDraw">表示タイプ</param>
void CreatePeelOffEffect(Vector2 pos, TypeDrawEffect typeDraw) {
	if (!CanDrawTexture(dataPeelOffEffect.texture)) return;
	animEffects.push_back(AnimEffect(pos, dataPeelOffEffect.texture, dataPeelOffEffect.size, typeDraw));
}

#pragma endregion

#pragma region 関数: PlayerDamageEffect

/// <summary>
/// PlayerDamageEffectのテクスチャ読み込み処理
/// </summary>
static void InitPlayerDamageEffect(void) {
	dataPlayerDamageEffect.texture = GetTexture(TextureType::PlayerDamageEffect);
}

/// <summary>
/// PlayerDamageEffectの生成処理
/// </summary>
/// <param name="pos">生成座標</param>
/// <param name="typeDraw">表示タイプ</param>
void CreatePlayerDamageEffect(Vector2 pos, TypeDrawEffect typeDraw) {
	animEffects.push_back(AnimEffect(pos, dataPlayerDamageEffect.texture, dataPlayerDamageEffect.size, typeDraw));
}

#pragma endregion

#pragma region 関数: FinishRushHitEffect

static void InitFinishRushHitEffect(void) {
	dataFinishRushHitEffect.texture = GetTexture(TextureType::FinishRushHitEffect);
}

/// <summary>
/// FinishRushHitEffectの生成処理
/// </summary>
/// <param name="pos">生成座標</param>
/// <param name="typeDraw">座標タイプ</param>
void CreateFinishRushHitEffect(Vector2 pos, TypeDrawEffect typeDraw) {
	animEffects.push_back(AnimEffect(pos, dataFinishRushHitEffect.texture, dataFinishRushHitEffect.size, typeDraw));
}

#pragma endregion

#pragma region 関数: FinishRushScreenEffect

static void InitFinishRushScreenEffect(void) {
	finishRushScreenEffect.LoadTexture();
}

static void UpdateFinishRushScreenEffect(void) {
	//格納中はキップ
	if (finishRushScreenEffect.GetIsStandby()) return;

	finishRushScreenEffect.Update();
}

static void DrawFinishRushScreenEffect(void) {
	//格納中は表示をスキップ
	if (finishRushScreenEffect.GetIsStandby()) return;

	finishRushScreenEffect.Draw();
}

/// <summary>
/// 集中線エフェクトの切り替え処理
/// </summary>
/// <param name="enable">フラグ</param>
void TriggerFinishRushScreenEffect(bool enable) {
	finishRushScreenEffect.SetIsShoot(enable);
}

#pragma region FinishRushScreenEffectクラス

FinishRushScreenEffect::FinishRushScreenEffect(void) {

}

void FinishRushScreenEffect::LoadTexture(void) {
	texture_ = GetTexture(TextureType::ActionLine);
}

void FinishRushScreenEffect::Update(void) {
	//出現時の処理
	if (isShoot_) {
		if (easingT_ < 1.0f) {
			easingT_ += easingSpeed_;
			if (easingT_ >= 1.0f) {
				easingT_ = 1.0f;
			}
		}
	}
	//退場時の処理
	else {
		if (easingT_ > 0.0f) {
			easingT_ -= easingSpeed_;
			if (easingT_ <= 0.0f) {
				easingT_ = 0.0f;
			}
		}
	}

	float easedT = CreateEasedT(easingT_, easingMode_);
	size_ = UpdateValueByEasing(standbySize_, showSize_, easedT);
	alpha_ = UpdateValueByEasing(kAlphaMin, kAlphaMax, easedT);

	UpdateAnimation(texture_);
}

void FinishRushScreenEffect::Draw(void) {
	// 画面全体を覆う集中線は、ボス戦の拡大やカメラの追従で移動させない。
	RenderCamera::Scope camera(RenderCamera::None);
	Texture texture = texture_;
	texture.color = (texture_.color & 0xFFFFFF00) | alpha_;

	DrawTextureAsUI(texture, pos_, size_, 0.0f);
}

bool FinishRushScreenEffect::GetIsShoot(void) const {
	return isShoot_;
}

bool FinishRushScreenEffect::GetIsStandby(void) const {
	return (!isShoot_ && easingT_ <= 0.0f);
}

/// <summary>
/// isShoot切り替え処理
/// </summary>
/// <param name="enable"></param>
void FinishRushScreenEffect::SetIsShoot(bool enable) {
	isShoot_ = enable;
}

#pragma endregion

#pragma endregion

#pragma region 関数: FinishRushBackgroundEffect

static void InitFinishRushBackgroundEffect(void) {
	finishRushBackgroundEffect = {};
	finishRushBackgroundEffect.texture = GetTexture(TextureType::White1x1);
}

static void UpdateFinishRushBackgroundEffect(void) {
	if (finishRushScreenEffect.GetIsStandby()) return;

	float easedT = CreateEasedT(finishRushScreenEffect.easingT_, finishRushScreenEffect.easingMode_);
	finishRushBackgroundEffect.alpha = UpdateValueByEasing(kAlphaMin, finishRushBackgroundEffect.alphaMax, easedT);
}

static void DrawFinishRushBackgroundEffect(void) {
	if (finishRushScreenEffect.GetIsStandby()) return;

	Texture texture = finishRushBackgroundEffect.texture;
	texture.color = (BLACK & 0xFFFFFF00) | finishRushBackgroundEffect.alpha;

	DrawTextureAsUI(texture, finishRushBackgroundEffect.pos, finishRushBackgroundEffect.size, 0.0f);
}

#pragma endregion

#pragma region 関数: PieceEffect

static void InitPieceEffect(void) {
	dataPieceEffect.texture[0] = GetTexture(TextureType::PartsPieceL);
	dataPieceEffect.texture[1] = GetTexture(TextureType::PartsPieceM);
	dataPieceEffect.texture[2] = GetTexture(TextureType::PartsPieceS);
	dataPieceEffect.texture[3] = GetTexture(TextureType::PartsPieceS);

	pieceEffects.clear();
}

static void UpdatePieceEffect(void) {
	for (std::size_t i = 0; i < pieceEffects.size();) {

		pieceEffects[i].Update();

		if (!pieceEffects[i].GetIsShoot()) {
			pieceEffects.erase(pieceEffects.begin() + i);

			continue;
		}

		i++;
	}
}

static void DrawPieceEffect(void) {
	for (std::size_t i = 0; i < pieceEffects.size();) {
		pieceEffects[i].Draw();

		i++;
	}
}

/// <summary>
/// PieceEffectの生成処理
/// </summary>
/// <param name="pos">生成座標</param>
/// <param name="color">色</param>
/// <param name="typePiece">破片の種類</param>
/// <param name="typeDraw">表示タイプ</param>
void CreatePieceEffect(Vector2 pos, unsigned int color, TypePieceEffect typePiece, TypeDrawEffect typeDraw) {
	pieceEffects.push_back(PieceEffect(pos, typePiece, color, true, typeDraw));
}

void CreateFallPieceEffect(Vector2 pos, unsigned int color, TypePieceEffect typePiece, TypeDrawEffect typeDraw) {
	pieceEffects.push_back(PieceEffect(pos, typePiece, color, false, typeDraw));
}

#pragma region 関数: PieceEffectクラス

PieceEffect::PieceEffect(Vector2 pos, TypePieceEffect typePiece, unsigned int color, bool firstSpeedSwitch, TypeDrawEffect typeDraw) {
	isShoot_ = true;

	pos_ = pos;
	typePiece_ = typePiece;
	color_ = color;
	typeDraw_ = typeDraw;

	//ランダムな方向設定
	if (firstSpeedSwitch) {
		float randomTheta = ToFloat(GetRand(45, 135)) * ToFloat(M_PI) / 180.0f;

		float randomSpeed =
			ToFloat(GetRand(
				dataPieceEffect.firstSpeed[0],
				dataPieceEffect.firstSpeed[1]));

		velocity_.x = cosf(randomTheta) * randomSpeed;
		velocity_.y = sinf(randomTheta) * randomSpeed;
	}
	else {
		float randomVelocityX = ToFloat(GetRand(-6, 6));
		velocity_.x = randomVelocityX;
	}

}

void PieceEffect::Update(void) {

	//重力による低下処理
	velocity_.y -= dataPieceEffect.gravityScale;

	pos_.x += velocity_.x;
	pos_.y += velocity_.y;

	rotateTheta_ += dataPieceEffect.rotateSpeed;

#pragma region 自壊処理

	breakTimer_.CountUp();
	if (breakTimer_.IsReady()) {
		breakTimer_.Reset();
		isShoot_ = false;
	}

#pragma endregion
}

void PieceEffect::Draw(void) {
	Texture texture = dataPieceEffect.texture[ToInt(typePiece_)];
	texture.color = color_;

	Vector2 size = dataPieceEffect.size[ToInt(typePiece_)];

	DrawTextureAsObj(texture, pos_, size, rotateTheta_, 0.0f);
}

bool PieceEffect::GetIsShoot(void) const {
	return isShoot_;
}

#pragma endregion

#pragma endregion

#pragma region 関数: HitStopEffect

static void InitHitStop(void) {
	hitStopEffect.isHitStop = false;
	hitStopEffect.time = 0;
	hitStopEffect.count = 0;
}

static void UpdateHitStop(void) {
	if (!hitStopEffect.isHitStop) return;

	hitStopEffect.count++;
	if (hitStopEffect.count >= hitStopEffect.time) {
		hitStopEffect.time = 0;
		hitStopEffect.count = 0;
		hitStopEffect.isHitStop = false;
	}

}

/// <summary>
/// ヒットストップ発生処理
/// </summary>
/// <param name="time">持続時間</param>
void TriggerHitStopEffect(int time) {
	hitStopEffect.isHitStop = true;

	if (time <= 0) {
		time = hitStopEffect.basicTime;
	}

	hitStopEffect.time = time;
	hitStopEffect.count = 0;
}

/// <summary>
/// HitStop状態化の確認処理
/// </summary>
/// <returns>hitStopEffect.isHitStop</returns>
bool GetIsHitStop(void) {
	return hitStopEffect.isHitStop;
}

#pragma endregion

#pragma region 関数: AfterimageEffect

static void InitAfterimageEffect(void) {
	afterimageEffects.clear();
}

static void UpdateAfterimageEffect(void) {
	for (std::size_t i = 0; i < afterimageEffects.size();) {
		afterimageEffects[i].Update();

		if (!afterimageEffects[i].GetIsShoot()) {
			afterimageEffects.erase(afterimageEffects.begin() + i);

			continue;
		}
		i++;
	}
}

static void DrawAfterimageEffect(void) {
	for (std::size_t i = 0; i < afterimageEffects.size();) {
		afterimageEffects[i].Draw();

		i++;
	}
}

/// <summary>
/// 敵の残像エフェクト生成
/// </summary>
/// <param name="pos">生成座標</param>
/// <param name="texture">テクスチャデータ</param>
/// <param name="size">サイズ</param>
/// <param name="rotateTheta">回転量</param>
/// <param name="isFlipX">反転フラグ</param>
void CreateEnemyAfterimage(Vector2 pos, const Texture& texture, Vector2 size, float rotateTheta, bool isFlipX) {
	afterimageEffects.push_back(AfterimageEffect(pos, texture, size, rotateTheta, isFlipX, dataAfterimageEffect.enemyColor));
}

AfterimageEffect::AfterimageEffect(Vector2 pos, const Texture& texture, Vector2 size, float rotateTheta, bool isFlipX, unsigned int color) {
	isShoot_ = true;

	pos_ = pos;
	texture_ = texture;
	size_ = size;
	rotateTheta_ = rotateTheta;
	isFlipX_ = isFlipX;
	color_ = color;
}

void AfterimageEffect::Update(void) {
	if (!isShoot_) return;

	easingT_ += dataAfterimageEffect.easingSpeed;
	if (easingT_ >= 1.0f) {
		easingT_ = 1.0f;
		isShoot_ = false;
	}

	float easedT = CreateEasedT(easingT_, dataAfterimageEffect.easingMode);
	alpha_ = UpdateValueByEasing(dataAfterimageEffect.alphaMax, kAlphaMin, easedT);

}

void AfterimageEffect::Draw(void) {
	Texture texture = texture_;
	texture.color = (color_ & 0xFFFFFF00) | alpha_;
	DrawTextureAsObj(texture, pos_, size_, rotateTheta_, isFlipX_);
}

bool AfterimageEffect::GetIsShoot(void) const {
	return isShoot_;
}

#pragma endregion

#pragma region 関数: FlushPanel

void FlashPanel::Init(void) {
	texture_ = GetTexture(TextureType::White1x1);
	alpha_ = kAlphaMin;
}

void FlashPanel::Update(void) {
	if (!isShoot_) return;

	easingT_ += easingSpeed_;
	if (easingT_ >= 1.0f) {
		easingT_ = 1.0f;
		isShoot_ = false;
	}

	if (easingT_ < startFadeOutEasingT_) {
		float local = easingT_ - startFadeOutEasingT_;
		float easedT = CreateEasedT(local, easingMode_);
		alpha_ = UpdateValueByEasing(kAlphaMin, kAlphaMax, easedT);
	}
	else {
		float local = (easingT_ - startFadeOutEasingT_) / (1.0f - startFadeOutEasingT_);
		float easedT = CreateEasedT(local, easingMode_);
		alpha_ = UpdateValueByEasing(kAlphaMax, kAlphaMin, easedT);
	}
}

void FlashPanel::Draw(void) {
	Texture texture = texture_;
	texture.color = (texture.color & 0xFFFFFF00) | alpha_;

	DrawTextureAsUI(texture, pos_, size_, 0.0f);
}

void FlashPanel::Trigger(void) {
	isShoot_ = true;
	easingT_ = 0.0f;
}

void TriggerFlashPanel(void) {
	flashPanel.Trigger();
}

#pragma endregion

#pragma region 関数: ChargeEffect

static void InitChargeEffect(void) {
	chargeEffects.clear();

	dataChargeEffect.texture = GetTexture(TextureType::ParticleCircle);
}

static void UpdateChargeEffect(void) {
	for (std::size_t i = 0; i < chargeEffects.size();) {
		if (!chargeEffects[i].GetIsShoot()) {
			chargeEffects.erase(chargeEffects.begin() + i);
			continue;
		}

		chargeEffects[i].Update();

		i++;
	}
}

static void DrawChargeEffect(void) {
	for (std::size_t i = 0; i < chargeEffects.size();) {
		chargeEffects[i].Draw();

		i++;
	}
}

/// <summary>
/// チャージエフェクト(縮小する円)の生成処理
/// </summary>
/// <param name="pos">生成座標</param>
/// <param name="sizeValueMax">最大時の大きさ</param>
/// <param name="color">色</param>
void CreateChargeEffect(Vector2 pos, float sizeValueMax, float easingSpeed, unsigned int color) {
	chargeEffects.push_back(ChargeEffect(pos, sizeValueMax, easingSpeed, color));
}

ChargeEffect::ChargeEffect(Vector2 pos, float sizeValueMax, float easingSpeed, unsigned int color) {
	isShoot_ = true;

	pos_ = pos;
	sizeValueMax_ = sizeValueMax;
	sizeValue_ = sizeValueMax_;

	if (easingSpeed > 0.0f) {
		easingSpeed_ = easingSpeed;
	}
	else {
		easingSpeed_ = dataChargeEffect.easingSpeed;
	}

	color_ = color;

}

void ChargeEffect::Update(void) {
	easingT_ += easingSpeed_;
	if (easingT_ >= 1.0f) {
		easingT_ = 1.0f;
		isShoot_ = false;
	}

#pragma region 透明度

	//フェードイン
	if (easingT_ < dataChargeEffect.easingTStartFade) {
		float localT = easingT_ / dataChargeEffect.easingTStartFade;
		float easedT = CreateEasedT(localT, dataChargeEffect.easingMode);
		alpha_ = UpdateValueByEasing(kAlphaMin, dataChargeEffect.alphaMax, easedT);
	}
	//フェードアウト
	else {
		float localT = (easingT_ - dataChargeEffect.easingTStartFade) / (1.0f - dataChargeEffect.easingTStartFade);
		float easedT = CreateEasedT(localT, dataChargeEffect.easingMode);
		alpha_ = UpdateValueByEasing(dataChargeEffect.alphaMax, kAlphaMin, easedT);
	}

#pragma endregion


#pragma region サイズ

	float easedT = CreateEasedT(easingT_, dataChargeEffect.easingMode);
	sizeValue_ = UpdateValueByEasing(sizeValueMax_, 0.0f, easedT);

#pragma endregion

}

void ChargeEffect::Draw(void) {
	Texture texture = dataChargeEffect.texture;
	texture.color = (color_ & 0xFFFFFF00) | alpha_;

	Vector2 size = { sizeValue_, sizeValue_ };

	DrawTextureAsObj(texture, pos_, size, 0.0f, false);
}

#pragma endregion
