#pragma once
#include "vector2.h"
#include "timer.h"
#include <Novice.h>

/// テクスチャの登録から描画までの手順
/// 
/// 0. 使いたいファイルで #include "texture.h" をする
/// 
/// 1. texture.hのTextureTypeにテクスチャの名前を追加(他と混ざらないように)
/// 
/// 2. texture.cppのTextureInit内に例に沿って中身を記述(テクスチャ同士の順番に気を付けて)
/// 
/// 3. 使いたいファイルで変数を宣言
///		static Texture sample1Texture = {};
/// 
/// 4. 使いたいファイルのInit内で初期化
///		sample1Texture = GetTexture(TextureType::Sample1);
/// 
/// 5. 使いたいファイルのDraw内で描画(用途によって関数を使い分ける)
///		DrawTextureObj(sample1Texture, pos, size);

//テクスチャの種類
enum class TextureType {
	//===============
	//Common
	//===============
	White1x1,

	//===============
	//Title
	//===============


	//===============
	//Play
	//===============
	//Player
	PlayerBody,
	PlayerArm,

	//Enemy

	//Common
	Bolt,
	BoltMeter,

	//form1
	BossForm1Body,

	BossForm1Propeller1,
	BossForm1Propeller2,
	BossForm1Propeller3,
	BossForm1Jet1,
	BossForm1Jet2,
	BossForm1Jet3,
	BossForm1Jet4,

	BossForm1Pipe,

	BossForm1EyeNormal,
	BossForm1EyeDown,
	BossForm1EyeUp,
	BossForm1EyeStun,
	BossForm1EyeDamage,
	BossForm1EyeLess,

	BossForm1Arm,
	BossForm1Gyro,
	BossForm1YoYo,
	BossForm1WarnSign,
	BossForm1Dryer,
	BossForm1Shot,

	//form2
	BossForm2,
	BossForm2Body,

	BossForm2Propeller,
	BossForm2WingSide,
	BossForm2WingRear,
	BossForm2WingRearSide,
	BossForm2WingTop,

	BossForm2EyeNormal,

	BossForm2Missile,
	BossForm2Cutter,

	//form3


	//form4
	BossForm4Eye,
	BossForm4WarnSign,
	BossForm4ExplosionBullet,
	BossForm4NapalmBullet,
	BossForm4NapalmFlame,
	BossForm4Cutter,


	//MapChip
	SampleMapChip,

	//background
	BackgroundForm1,

	Background1Form2,
	Background2Form2,
	Background3Form2,

	Coaster,

	Background1Form3,
	Background2Form3,
	Background3Form3,

	//Effect
	ParticleTriangle,
	ParticleCircle,
	ParticleSquare,

	ExplosionEffect,
	WindScrewEffect,
	PeelOffEffect,
	PeelOffBackground,
	TackleForm2Background,
	PlayerDamageEffect,
	FinishRushHitEffect,
	ActionLine,
	PartsPieceL,
	PartsPieceM,
	PartsPieceS,

	//UI
	PlayerHpGaugeFrame,
	PlayerHpGaugeMeter,
	PlayerHpGaugeDelayMeter,

	BossHpGaugeFrame,
	BossHpGaugeMeter,
	BossHpGaugeDelayMeter,

	TentacleGuideL,
	TentacleGuideR,
	TentacleGuideJ,
	TentacleGuideK,

	FinishRushGuide,


	ControllerGuideBody,
	ControllerGuideStick,
	ControllerGuideButtonA,
	ControllerGuideButtonX,
	ControllerGuideButtonL,
	ControllerGuideButtonR,

	KeyboardGuideBody,
	KeyboardGuideW,
	KeyboardGuideA,
	KeyboardGuideS,
	KeyboardGuideD,
	KeyboardGuideSpace,
	KeyboardGuideJ,
	KeyboardGuideK,
	KeyboardGuideI,

	PeelOffGuide,

	//===============
	//Gameover
	//===============

	Count
};

//テクスチャデータ
struct Texture {
	int tHandle = -1;
	Vector2i refSize = { 0, 0 };
	//<animation>
	Timer animChangeTimer{ 0 };
	//アニメーションのコマ数
	int animLimit = 0;
	//現在のコマ数
	int animNum = 0;
	//色関係
	unsigned int color = WHITE;
};

// 負のテクスチャIDや不正な切り出しサイズは描画ライブラリへ渡さない。
inline bool CanDrawTexture(const Texture& texture) {
	return texture.tHandle >= 0 && texture.refSize.x > 0 && texture.refSize.y > 0 &&
		texture.animLimit >= 0 && texture.animNum >= 0 && texture.animNum <= texture.animLimit;
}

/// <summary>
/// テクスチャの読み込み処理
/// </summary>
void InitTexture(void);

/// <summary>
/// テクスチャデータの取得
/// </summary>
/// <param name="type">テクスチャの種類</param>
/// <returns>テクスチャデータ</returns>
Texture GetTexture(TextureType type);


void DrawTextureAsObj(Texture texture, Vector2 pos, Vector2 size, float rotateTheta, bool reverseSwitch);
void DrawTextureAsUI(Texture texture, Vector2 pos, Vector2 size, float rotateTheta);


void DrawGaugeAsObj(Texture texture, Vector2 centerPos, Vector2 size, float rate);
void DrawGaugeYAsObj(Texture texture, Vector2 centerPos, Vector2 size, float rate);
void DrawGaugeAsUI(Texture texture, Vector2 centerPos, Vector2 size, float rate, int leftInset = 0, int rightInset = 0);
void DrawGaugeYAsUI(Texture texture, Vector2 centerPos, Vector2 size, float rate);

void UpdateAnimation(Texture& texture);