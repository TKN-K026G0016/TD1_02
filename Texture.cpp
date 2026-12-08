#include "GameViewport.h"
#include "RenderCamera.h"
#include "TextureLoad.h"
#include "AssetEditor.h"
#include "Texture.h"
#include "Timer.h"
#include "Tool.h"
#include "Matrix.h"
#include "Camera.h"

#include <Novice.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

Texture textures[ToInt(TextureType::Count)] = {};

namespace {
	// 演出画像が差し替えられた場合にも、画像の範囲外を切り出さない。
	int LoadEffectTexture(const char* path, int frameW, int frameH, int lastFrame) {
		int w = 0, h = 0;
		if (!AssetEditor::ReadPNGSize(path, w, h) || w < frameW * (lastFrame + 1) || h < frameH)
			return -1;
		try {
			return TextureLoad::Optional(path);
		}
		catch (const std::out_of_range&) {
			std::fprintf(stderr, "[EffectTexture] load rejected: %s\n", path);
			return -1;
		}
	}
}

void InitTexture(void) {
	Texture temp[ToInt(TextureType::Count)] = {

		//サンプル
		//テクスチャデータ, 参照サイズ, animChangeTimer(time, count), animLimit, animNum, color

		//===============
		//Title
		//===============
		{ Novice::LoadTexture("./resources/common/white1x1.png"), { 1, 1 }, {0}, 0, 0, WHITE },

		//===============
		//Title
		//===============


		//===============
		//Play
		//===============
		//Player
		{ Novice::LoadTexture("./resources/texture/player/player_idle.png"), { 32, 64 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/player/player_arm.png"), { 64, 64 }, {0}, 0, 0, WHITE },

		//Enemy

		//Common
		{ Novice::LoadTexture("./resources/texture/boss/bolt.png"), { 32, 32 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/bolt_meter.png"), { 32, 32 }, {0}, 0, 0, WHITE },

		//form1
		{ Novice::LoadTexture("./resources/texture/boss/form1/boss_body.png"), { 256, 256 }, {0}, 0, 0, WHITE },

		{ Novice::LoadTexture("./resources/texture/boss/form1/parts/boss_propeller1.png"), { 256, 256 }, {5}, 2, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form1/parts/boss_propeller2.png"), { 256, 256 }, {6}, 2, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form1/parts/boss_propeller3.png"), { 256, 256 }, {7}, 2, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form1/parts/boss_jet1.png"), { 256, 256 }, {6}, 3, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form1/parts/boss_jet2.png"), { 256, 256 }, {6}, 3, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form1/parts/boss_jet3.png"), { 256, 256 }, {6}, 3, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form1/parts/boss_jet4.png"), { 256, 256 }, {6}, 3, 0, WHITE },

		{ Novice::LoadTexture("./resources/texture/boss/form1/boss_pipes.png"), { 256, 256 }, {0}, 0, 0, WHITE },

		{ Novice::LoadTexture("./resources/texture/boss/form1/eye/eye_normal.png"), { 128, 128 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form1/eye/eye_down.png"), { 128, 128 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form1/eye/eye_up.png"), { 128, 128 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form1/eye/eye_stun.png"), { 128, 128 }, {6}, 3, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form1/eye/eye_damage.png"), { 128, 128 }, {4}, 3, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form1/eye/eye_less.png"), { 128, 128 }, {0}, 0, 0, WHITE },

		{ Novice::LoadTexture("./resources/texture/boss/form1/arms/arm.png"), { 256, 256 }, {6}, 3, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form1/arms/gyro.png"), { 256, 256 }, {6}, 4, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form1/arms/yo-yo.png"), { 128, 128 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form1/arms/warn_sign.png"), { 256, 256 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form1/arms/dryer.png"), { 256, 256 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form1/arms/shot.png"), { 128, 128 }, {7}, 3, 0, WHITE },

		//form2
		{ Novice::LoadTexture("./resources/texture/boss/form2/boss_new.png"), { 512, 512 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form2/boss_body.png"), { 512, 256 }, {0}, 0, 0, WHITE },

		{ Novice::LoadTexture("./resources/texture/boss/form2/propeller_front.png"), { 256, 256 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form2/wing_side.png"), { 256, 256 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form2/wing_rear.png"), { 256, 256 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form2/wing_rear_side.png"), { 256, 256 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form2/wing_top.png"), { 256, 256 }, {0}, 0, 0, WHITE },

		{ Novice::LoadTexture("./resources/texture/boss/form2/eye/eye_normal.png"), { 128, 128 }, {0}, 0, 0, WHITE },

		{ Novice::LoadTexture("./resources/texture/boss/form2/arms/missile.png"), { 128, 128 }, {6}, 2, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form2/arms/cutter2.png"), { 128, 128 }, {0}, 0, 0, WHITE },


		//form3


		//form4
		{ Novice::LoadTexture("./resources/texture/boss/form4/boss_eye_anim.png"), { 512, 512 }, {7}, 3, 0, WHITE },

		{ Novice::LoadTexture("./resources/texture/boss/form4/arms/warn_sign.png"), { 256, 256 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form4/arms/explosion_bullet.png"), { 128, 128 }, {4}, 2, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form4/arms/napalm_bullet.png"), { 256, 256 }, {5}, 3, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form4/arms/napalm_flame.png"), { 256, 256 }, {5}, 3, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form4/arms/cutter.png"), { 256, 256 }, {0}, 0, 0, WHITE },

		//MapChip
		{ AssetEditor::Handle(AssetEditor::MapChip), { 32, 32 }, {0}, 0, 0, WHITE },

		//background
		{ Novice::LoadTexture("./resources/texture/stage/form1/background.png"), { 1280, 720 }, {0}, 0, 0, WHITE },

		{ Novice::LoadTexture("./resources/texture/stage/form2/background_1.png"), { 1280, 720 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/stage/form2/background_2.png"), { 1280, 720 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/stage/form2/background_3.png"), { 1280, 720 }, {0}, 0, 0, WHITE },

		{ Novice::LoadTexture("./resources/texture/stage/form2/coaster.png"), { 256, 128 }, {5}, 3, 0, WHITE },

		{ Novice::LoadTexture("./resources/texture/stage/form3/background_3.png"), { 1280, 720 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/stage/form3/background_2.png"), { 1280, 720 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/stage/form3/background_1.png"), { 1280, 720 }, {0}, 0, 0, WHITE },

		//Effect
		{ LoadEffectTexture("./resources/texture/effect/particle/triangle.png", 26, 22, 0), { 26, 22 }, {0}, 0, 0, WHITE },
		{ LoadEffectTexture("./resources/texture/effect/particle/circle.png", 256, 256, 0), { 256, 256 }, {0}, 0, 0, WHITE },
		{ LoadEffectTexture("./resources/texture/effect/particle/square.png", 128, 128, 0), { 128, 128 }, {0}, 0, 0, WHITE },

		{ LoadEffectTexture("./resources/texture/effect/explosion_effect.png", 128, 128, 7), { 128, 128 }, {3}, 7, 0, WHITE },
		{ LoadEffectTexture("./resources/texture/effect/wind_screw_effect.png", 128, 128, 10), { 128, 128 }, {2}, 10, 0, WHITE },
		{ LoadEffectTexture("./resources/texture/effect/peel_off_effect.png", 256, 256, 5), { 256, 256 }, {3}, 5, 0, WHITE },
		{ LoadEffectTexture("./resources/texture/effect/peel_off_background.png", 1280, 720, 0), { 1280, 720 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/boss/form2/arms/boss_shadow.png"), { 128, 128 }, {5}, 5, 0, WHITE },
		{ LoadEffectTexture("./resources/texture/effect/player_damage_effect.png", 256, 256, 5), { 256, 256 }, {3}, 5, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/effect/finish_rush_hit_effect.png"), { 512, 512 }, {1}, 5, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/effect/action_line.png"), { 1280, 720 }, {5}, 3, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/effect/parts_piece_l.png"), { 64, 64 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/effect/parts_piece_m.png"), { 32, 32 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/effect/parts_piece_s.png"), { 16, 16 }, {0}, 0, 0, WHITE },

		//UI
		{ Novice::LoadTexture("./resources/texture/ui/01_play/player_hp_gauge.png"), { 512, 256 }, {7}, 5, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/player_hp_gauge_meter.png"), { 512, 256 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/player_hp_gauge_delay_meter.png"), { 512, 256 }, {0}, 0, 0, WHITE },

		{ Novice::LoadTexture("./resources/texture/ui/01_play/boss_hp_gauge_frame.png"), { 512, 60 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/boss_hp_gauge_meter.png"), { 512, 60 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/boss_hp_gauge_delay_meter.png"), { 512, 60 }, {0}, 0, 0, WHITE },

		{ Novice::LoadTexture("./resources/texture/ui/01_play/tentacle_guide_l.png"), { 64, 64 }, {0}, 1, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/tentacle_guide_r.png"), { 64, 64 }, {0}, 1, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/tentacle_guide_j.png"), { 64, 64 }, {0}, 1, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/tentacle_guide_k.png"), { 64, 64 }, {0}, 1, 0, WHITE },

		{ Novice::LoadTexture("./resources/texture/ui/01_play/finish_rush_guide.png"), { 512, 512 }, {7}, 3, 0, WHITE },

		{ Novice::LoadTexture("./resources/texture/ui/01_play/controller_guide_body.png"), { 200, 200 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/controller_guide_stick.png"), { 200, 200 }, {0}, 8, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/controller_guide_button_a.png"), { 200, 200 }, {0}, 2, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/controller_guide_button_x.png"), { 200, 200 }, {0}, 2, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/controller_guide_button_l.png"), { 200, 200 }, {0}, 2, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/controller_guide_button_r.png"), { 200, 200 }, {0}, 2, 0, WHITE },

		{ Novice::LoadTexture("./resources/texture/ui/01_play/keyboard_guide_body.png"), { 200, 200 }, {0}, 0, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/keyboard_guide_w.png"), { 200, 200 }, {0}, 1, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/keyboard_guide_a.png"), { 200, 200 }, {0}, 1, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/keyboard_guide_s.png"), { 200, 200 }, {0}, 1, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/keyboard_guide_d.png"), { 200, 200 }, {0}, 1, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/keyboard_guide_space.png"), { 200, 200 }, {0}, 1, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/keyboard_guide_j.png"), { 200, 200 }, {0}, 1, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/keyboard_guide_k.png"), { 200, 200 }, {0}, 1, 0, WHITE },
		{ Novice::LoadTexture("./resources/texture/ui/01_play/keyboard_guide_i.png"), { 200, 200 }, {0}, 1, 0, WHITE },

		{ Novice::LoadTexture("./resources/texture/ui/01_play/peel_off_guide.png"), { 256, 256 }, {0}, 1, 0, WHITE },

		//===============
		//Gameover
		//===============

	};

	memcpy(textures, temp, sizeof(textures));

}


Texture GetTexture(TextureType type) {
	const int index = ToInt(type);
	if (index < 0 || index >= ToInt(TextureType::Count)) return Texture{};
	return textures[index];
}


#pragma region 関数: 描画処理

/// <summary>
/// Objの描画処理
/// </summary>
/// <param name="texture">テクスチャデータ</param>
/// <param name="pos">中心座標</param>
/// <param name="size">サイズ</param>
/// <param name="rotateTheta">回転量</param>
/// <param name="reverseSwitch">判定スイッチ</param>
void DrawTextureAsObj(Texture texture, Vector2 pos, Vector2 size, float rotateTheta, bool reverseSwitch) {
	if (!RenderCamera::Visible() || !CanDrawTexture(texture))return;
	Matrix3x3 worldMatrix = MakeWorldMatrix({ 1.0f,1.0f }, rotateTheta, pos);
	Matrix3x3 wvpVpMatrix = Multiply(worldMatrix, GetWorldToScreenMatrix());

	//ローカル頂点座標
	Vector2 localVertex[kVertexNum];
	//ワールド頂点座標
	Vector2 vertexW[kVertexNum];
	//スクリーン頂点座標
	Vector2i vertexS[kVertexNum];

	//ローカル頂点座標作成
	SetVertex({ 0, 0 }, size, 0.0f, localVertex);
	//スクリーン座標に変換
	for (int i = 0; i < kVertexNum; i++) {
		vertexW[i] = Transform(localVertex[i], wvpVpMatrix);
		vertexS[i] = ConvertVector2(vertexW[i]);
	}

	//通常
	if (!reverseSwitch) {
		GameViewport::DrawQuad(
			vertexS[0].x, vertexS[0].y,
			vertexS[1].x, vertexS[1].y,
			vertexS[2].x, vertexS[2].y,
			vertexS[3].x, vertexS[3].y,
			texture.refSize.x * texture.animNum, 0, texture.refSize.x, texture.refSize.y,
			texture.tHandle, texture.color
		);
	}
	//逆転
	else {
		GameViewport::DrawQuad(
			vertexS[0].x, vertexS[0].y,
			vertexS[1].x, vertexS[1].y,
			vertexS[2].x, vertexS[2].y,
			vertexS[3].x, vertexS[3].y,
			texture.refSize.x * (texture.animNum + 1), 0, -texture.refSize.x, texture.refSize.y,
			texture.tHandle, texture.color
		);
	}

}

/// <summary>
/// HUDの描画処理
/// </summary>
/// <param name="texture">テクスチャデータ</param>
/// <param name="pos">中心座標</param>
/// <param name="size">サイズ</param>
/// <param name="rotateTheta">回転量</param>
void DrawTextureAsUI(Texture texture, Vector2 pos, Vector2 size, float rotateTheta) {
	if (!RenderCamera::Visible() || !CanDrawTexture(texture))return;
	Matrix3x3 worldMatrix = MakeWorldMatrix({ 1.0f,1.0f }, rotateTheta, pos);

	//ローカル頂点座標
	Vector2 localVertex[kVertexNum];
	//ワールド頂点座標
	Vector2 vertexW[kVertexNum];
	//スクリーン頂点座標
	Vector2i vertexS[kVertexNum];

	//ローカル頂点座標作成
	SetVertex({ 0, 0 }, size, 0.0f, localVertex);
	for (int i = 0; i < kVertexNum; i++) {
		vertexW[i] = Transform(localVertex[i], worldMatrix);
		vertexS[i] = ConvertPosWToSUI(vertexW[i]);
	}

	GameViewport::DrawQuad(
		vertexS[0].x, vertexS[0].y,
		vertexS[1].x, vertexS[1].y,
		vertexS[2].x, vertexS[2].y,
		vertexS[3].x, vertexS[3].y,
		texture.refSize.x * texture.animNum, 0, texture.refSize.x, texture.refSize.y,
		texture.tHandle, texture.color
	);
}

/// <summary>
/// ゲージの描画処理(Obj)
/// </summary>
/// <param name="texture">テクスチャデータ</param>
/// <param name="centerPos">中心座標</param>
/// <param name="size">サイズ</param>
/// <param name="rate">ゲージの割合</param>
void DrawGaugeAsObj(Texture texture, Vector2 centerPos, Vector2 size, float rate) {
	if (!RenderCamera::Visible() || !CanDrawTexture(texture))return;
	if (rate <= 0.0f) return;

	//割合に補正を掛ける
	rate = std::clamp(rate, 0.0f, 1.0f);
	float gaugeWidth = size.x * rate;
	int gaugeRefWidth = ToInt(texture.refSize.x * rate);
	if (gaugeRefWidth <= 0) return;

	//ワールド行列作成
	Matrix3x3 worldMatrix = MakeWorldMatrix({ 1.0f,1.0f }, 0.0f, centerPos);
	Matrix3x3 wvpVpMatrix = Multiply(worldMatrix, GetWorldToScreenMatrix());

	Vector2 localVertex[kVertexNum] = {};
	Vector2 vertexW[kVertexNum] = {};
	Vector2i vertexS[kVertexNum] = {};
	//ローカル座標生成
	SetVertex({ 0, 0 }, size, 0.0f, localVertex);
	//右側の頂点をrateに合わせてx座標更新
	localVertex[1].x = localVertex[0].x + gaugeWidth;
	localVertex[3].x = localVertex[2].x + gaugeWidth;

	for (int i = 0; i < kVertexNum; i++) {
		//ワールド座標作成
		vertexW[i] = Transform(localVertex[i], wvpVpMatrix);
		//スクリーン座標に変更
		vertexS[i] = ConvertVector2(vertexW[i]);
	}

	GameViewport::DrawQuad(
		vertexS[0].x, vertexS[0].y,
		vertexS[1].x, vertexS[1].y,
		vertexS[2].x, vertexS[2].y,
		vertexS[3].x, vertexS[3].y,
		texture.refSize.x * texture.animNum, 0, gaugeRefWidth, texture.refSize.y,
		texture.tHandle, texture.color
	);
}

/// <summary>
/// 縦ゲージの描画処理(Obj)
/// </summary>
/// <param name="texture">テクスチャデータ</param>
/// <param name="centerPos">中心座標</param>
/// <param name="size">サイズ</param>
/// <param name="rate">ゲージの割合</param>
void DrawGaugeYAsObj(Texture texture, Vector2 centerPos, Vector2 size, float rate) {
	if (!RenderCamera::Visible() || !CanDrawTexture(texture))return;
	if (rate <= 0.0f) return;

	//割合に補正を掛ける
	rate = std::clamp(rate, 0.0f, 1.0f);
	float gaugeHeight = size.y * rate;
	int gaugeRefHeight = ToInt(texture.refSize.y * rate);
	if (gaugeRefHeight <= 0) return;

	//ワールド行列作成
	Matrix3x3 worldMatrix = MakeWorldMatrix({ 1.0f,1.0f }, 0.0f, centerPos);
	Matrix3x3 wvpVpMatrix = Multiply(worldMatrix, GetWorldToScreenMatrix());

	Vector2 localVertex[kVertexNum] = {};
	Vector2 vertexW[kVertexNum] = {};
	Vector2i vertexS[kVertexNum] = {};

	//ローカル座標作成
	SetVertex({ 0, 0 }, size, 0.0f, localVertex);
	// 上側の頂点を rate に合わせて y 座標更新
	// vertexW[0] = 左上, vertexW[1] = 右上
	localVertex[0].y = localVertex[2].y + gaugeHeight;  // 左上
	localVertex[1].y = localVertex[3].y + gaugeHeight;  // 右上

	for (int i = 0; i < kVertexNum; i++) {
		//ワールド座標作成
		vertexW[i] = Transform(localVertex[i], wvpVpMatrix);
		//スクリーン座標に変更
		vertexS[i] = ConvertVector2(vertexW[i]);
	}

	GameViewport::DrawQuad(
		vertexS[2].x, vertexS[2].y,
		vertexS[3].x, vertexS[3].y,
		vertexS[0].x, vertexS[0].y,
		vertexS[1].x, vertexS[1].y,
		texture.refSize.x * texture.animNum, 0, texture.refSize.x, gaugeRefHeight,
		texture.tHandle, texture.color
	);
}

/// <summary>
/// ゲージの描画処理(HUD)
/// </summary>
/// <param name="texture">テクスチャデータ</param>
/// <param name="centerPos">中心座標</param>
/// <param name="size">サイズ</param>
/// <param name="rate">ゲージの割合</param>
void DrawGaugeAsUI(Texture texture, Vector2 centerPos, Vector2 size, float rate, int leftInset, int rightInset) {
	if (!RenderCamera::Visible() || !CanDrawTexture(texture)) return;
	if (rate <= 0.0f || !std::isfinite(rate) || size.x <= 0.0f) return;

	const int refWidth = texture.refSize.x;
	leftInset = std::clamp(leftInset, 0, refWidth - 1);
	rightInset = std::clamp(rightInset, 0, refWidth - leftInset - 1);
	const int visibleRefWidth = refWidth - leftInset - rightInset;
	const float pixelScale = size.x / static_cast<float>(refWidth);
	rate = (std::min)(rate, 1.0f);

	// 透明な両端をゲージの割合から外し、残HPがあれば最小約2pxを残す。
	const float visibleWidth = static_cast<float>(visibleRefWidth);
	const float minRefWidth = (std::min)(visibleWidth, 2.0f / pixelScale);
	const float filledRefWidth = (std::max)(visibleWidth * rate, minRefWidth);
	const int gaugeRefWidth = static_cast<int>(std::ceil(filledRefWidth));
	const float gaugeOffset = static_cast<float>(leftInset) * pixelScale;
	const float gaugeWidth = filledRefWidth * pixelScale;

	//ワールド行列作成
	Matrix3x3 worldMatrix = MakeWorldMatrix({ 1.0f,1.0f }, 0.0f, centerPos);

	Vector2 localVertex[kVertexNum] = {};
	Vector2 vertexW[kVertexNum] = {};
	Vector2i vertexS[kVertexNum] = {};
	//ローカル座標生成
	SetVertex({ 0, 0 }, size, 0.0f, localVertex);
	localVertex[0].x += gaugeOffset;
	localVertex[2].x += gaugeOffset;
	localVertex[1].x = localVertex[0].x + gaugeWidth;
	localVertex[3].x = localVertex[2].x + gaugeWidth;

	for (int i = 0; i < kVertexNum; i++) {
		//ワールド座標作成
		vertexW[i] = Transform(localVertex[i], worldMatrix);
		//スクリーン座標に変更
		vertexS[i] = ConvertPosWToSUI(vertexW[i]);
	}

	GameViewport::DrawQuad(
		vertexS[0].x, vertexS[0].y,
		vertexS[1].x, vertexS[1].y,
		vertexS[2].x, vertexS[2].y,
		vertexS[3].x, vertexS[3].y,
		texture.refSize.x * texture.animNum + leftInset, 0, gaugeRefWidth, texture.refSize.y,
		texture.tHandle, texture.color
	);
}

/// <summary>
/// 縦ゲージの描画処理(UI)
/// </summary>
/// <param name="texture">テクスチャデータ</param>
/// <param name="centerPos">中心座標</param>
/// <param name="size">サイズ</param>
/// <param name="rate">ゲージの割合</param>
void DrawGaugeYAsUI(Texture texture, Vector2 centerPos, Vector2 size, float rate) {
	if (!RenderCamera::Visible() || !CanDrawTexture(texture))return;
	//割合に補正を掛ける
	rate = std::clamp(rate, 0.0f, 1.0f);
	float gaugeHeight = size.y * rate;
	int gaugeRefHeight = ToInt(texture.refSize.y * rate);
	if (gaugeRefHeight <= 0) return;

	Vector2 vertexW[kVertexNum] = {};
	Vector2i vertexS[kVertexNum] = {};

	SetVertex(centerPos, size, 0.0f, vertexW);

	// 上側の頂点を rate に合わせて y 座標更新
	// vertexW[0] = 左上, vertexW[1] = 右上
	vertexW[0].y = vertexW[2].y + gaugeHeight;  // 左上
	vertexW[1].y = vertexW[3].y + gaugeHeight;  // 右上

	for (int i = 0; i < kVertexNum; i++) {
		vertexS[i] = ConvertPosWToSUI(vertexW[i]);
	}

	GameViewport::DrawQuad(
		vertexS[2].x, vertexS[2].y,
		vertexS[3].x, vertexS[3].y,
		vertexS[0].x, vertexS[0].y,
		vertexS[1].x, vertexS[1].y,
		texture.refSize.x * texture.animNum, 0, texture.refSize.x, gaugeRefHeight,
		texture.tHandle, texture.color
	);
}

#pragma endregion

/// <summary>
/// アニメーション変更処理(通常)
/// </summary>
/// <param name="texture">テクスチャデータ</param>
void UpdateAnimation(Texture& texture) {
	texture.animChangeTimer.CountUp();
	if (texture.animChangeTimer.IsReady()) {
		texture.animChangeTimer.Reset();

		if (texture.animNum < texture.animLimit) {
			texture.animNum++;
		}
		else {
			texture.animNum = 0;
		}

	}
}