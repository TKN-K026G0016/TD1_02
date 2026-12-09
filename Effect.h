#pragma once
#include "Vector2.h"
#include "Timer.h"
#include "Tool.h"
#include "Texture.h"

//#include "BossBase.h"

#define _USE_MATH_DEFINES
#include <math.h>

//エフェクトの描画タイプ
enum class TypeDrawEffect {
	Obj,
	UI,
};

#pragma region データ: TriangleEffect

class TriangleEffect {
public:
	TriangleEffect(Vector2 pos, float sizeValue, float moveSpeed, float moveTheta, float easingSpeed, unsigned int color, TypeDrawEffect typeDraw);

	void Update();
	void Draw(TypeDrawEffect typeDraw);

	void Move();
	void Easing();

	bool GetIsShoot() const;

private:
	Vector2 pos_ = {};

	bool isShoot_ = false;
	TypeDrawEffect typeDraw_ = TypeDrawEffect::Obj;

	float sizeValue_ = 0.0f;

	//<移動関係>
	float moveTheta_ = 0.0f;
	float moveSpeed_ = 0.0f;

	//<回転関係>
	float rotateTheta_ = 0.0f;

	//<easing関係>
	float easingT_ = 0.0f;
	float easingSpeed_ = 0.0f;

	//不透明度
	int alpha_ = 0;

	//色
	unsigned int color_ = { };
};

#pragma endregion

#pragma region データ: ScaleUpCircleEffect

class CircleEffect {
public:
	CircleEffect(Vector2 pos, float endSizeValue, float easingSpeed, unsigned int color, TypeDrawEffect typeDraw);

	void Update(void);
	void Draw(TypeDrawEffect typeDraw);

	bool GetIsShoot(void) const;

private:
	Vector2 pos_ = {};
	bool isShoot_ = false;
	TypeDrawEffect typeDraw_ = TypeDrawEffect::Obj;

	//<サイズ関係>
	float sizeValue_ = 0.0f;
	float endSizeValue_ = 0.0f;

	//<イージング関係>
	float easingT_ = 0.0f;
	float easingSpeed_ = 0.0f;

	int alpha_ = 0;

	unsigned int color_ = WHITE;
};

#pragma endregion

#pragma region データ: PeelOffBackground

class PeelOffBackground {
public:
	PeelOffBackground();

	void Update(void);
	void Draw(void);

	bool GetIsShoot(void) const;

private:
	Vector2 pos_ = {};
	bool isShoot_ = false;

	//<イージング関係>
	float easingT_ = 0.0f;

	int alpha_ = 0;
};

#pragma endregion

#pragma region データ: Form2BackgroundEffect

enum class TackleForm2BackgroundSide {
	Up = 0,
	Down = 1,
	Left = 2,
	Right = 3,

	Center = 4,

	Count
};

class TackleForm2BackgroundEffect {
public:
	TackleForm2BackgroundEffect(TackleForm2BackgroundSide tackleSide);

	void Update(void);
	void Draw(void);

	bool GetIsShoot(void) const;

private:
	Vector2 pos_ = {};
	Vector2 velocity_ = {};

	bool isShoot_ = false;

	Timer breakTimer_{ 120 };

	//突進方向(0~4)
	TackleForm2BackgroundSide nowSide_ = TackleForm2BackgroundSide::Up;

	Texture texture_ = {};
};

#pragma endregion

#pragma region データ: FinishRushScreenEffect

class FinishRushScreenEffect {
public:
	FinishRushScreenEffect(void);

	void Update(void);
	void Draw(void);

	void LoadTexture(void);
	bool GetIsShoot(void) const;
	bool GetIsStandby(void) const;
	void SetIsShoot(bool enable);

	float easingT_ = 0.0f;
	EasingMode easingMode_ = EasingMode::EaseInOut;

private:
	bool isShoot_ = false;

	Vector2 pos_ = { 640, 360 };
	Vector2 size_ = { 1280, 720 };

	float easingSpeed_ = 0.1f;

	//透明度
	int alpha_ = 0;

	Vector2 standbySize_ = { 2560, 1440 };
	Vector2 showSize_ = { 1280, 720 };

	Texture texture_ = {};
};

#pragma endregion

#pragma region データ: AnimEffect

class AnimEffect {
public:
	AnimEffect(Vector2 pos, Texture texture, Vector2 size, TypeDrawEffect typeDraw);

	void Update(void);
	void Draw(TypeDrawEffect typeDraw);

	bool GetIsShoot(void) const;

protected:
	Vector2 pos_ = {};
	Vector2 size_ = {};
	Texture texture_ = {};

	bool isShoot_ = true;

	TypeDrawEffect typeDraw_ = TypeDrawEffect::Obj;
};

#pragma endregion

#pragma region データ: PieceEffect

enum class TypePieceEffect {
	L,
	M,
	S,
	XS,

	Count
};

class PieceEffect {
public:
	PieceEffect(Vector2 pos, TypePieceEffect typePiece, unsigned int color, bool firstSpeedSwitch, TypeDrawEffect typeDraw);

	void Update(void);
	void Draw(void);

	bool GetIsShoot(void) const;

private:
	Vector2 pos_ = {};
	TypePieceEffect typePiece_ = TypePieceEffect::L;

	bool isShoot_ = false;

	TypeDrawEffect typeDraw_ = TypeDrawEffect::Obj;

	Vector2 velocity_ = {};
	float rotateTheta_ = 0.0f;

	Timer breakTimer_{ 100 };

	unsigned int color_ = {};
};

#pragma endregion

void InitEffect(void);
void UpdateEffect(void);
void DrawEffectAsBG(void);
void DrawEffectAsObj(void);
void DrawEffectAsUI(void);

void CreateTriangleEffect(Vector2 pos, float sizeValue, float moveSpeed, float moveTheta, float easingSpeed, unsigned int color, TypeDrawEffect typeDraw);
void CreateCircleEffect(Vector2 pos, float endSizeValue, float easingSpeed, unsigned int color, TypeDrawEffect typeDraw);

void CreatePeelOffBackground(void);
void CreateTackleForm2Background(int side);

void CreateExplosionEffect(Vector2 pos, TypeDrawEffect typeDraw);
void CreateWindScrewEffect(Vector2 pos, TypeDrawEffect typeDraw);
void CreatePeelOffEffect(Vector2 pos, TypeDrawEffect typeDraw);
void CreatePlayerDamageEffect(Vector2 pos, TypeDrawEffect typeDraw);
void CreateFinishRushHitEffect(Vector2 pos, TypeDrawEffect typeDraw);

void TriggerFinishRushScreenEffect(bool enable);


void CreatePieceEffect(Vector2 pos, unsigned int color, TypePieceEffect typePiece, TypeDrawEffect typeDraw);
void CreateFallPieceEffect(Vector2 pos, unsigned int color, TypePieceEffect typePiece, TypeDrawEffect typeDraw);

void TriggerHitStopEffect(int time);
bool GetIsHitStop(void);

void CreateEnemyAfterimage(Vector2 pos, const Texture& texture, Vector2 size, float rotateTheta, bool isFlipX);
void TriggerFlashPanel(void);

void CreateChargeEffect(Vector2 pos, float sizeValueMax, float easingSpeed, unsigned int color);