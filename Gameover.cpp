#include "GameViewport.h"
#include "GameOver.h"
#include "Input.h"
#include "Scene_Manager.h"
#include "Se.h"
#include "ExactPlayerBattle.h"
#include "StageBattle.h"
#include "RenderCameraDraw.h"
#include "Se.h"
#include "Bgm.h"

#include <Novice.h>
#include <cmath>
#include <string>
#include "PortalDraw.h"
#include "Camera.h"

namespace {

	// 設定
	const char kTexDir[] = "./resources/texture/gameover/";

	const int kFreezeLen = 60;         // 固めてプレイヤーを揺らす時間
	const float kShakeAmp = 7.0f;      // 揺れの大きさ(px)
	const int kShakeFade = 20;         // 揺れが静かに止まるまでの最後の時間

	const int kRedStart = 60;          // 赤くなり始める(固め終わった後)
	const int kRedLen = 60;           // 完全な赤になるまで
	const int kBlackLen = 20;          // プレイヤーが真っ黒になるまで

	const int kDimStart = 120;         // 暗くなり始める
	const int kDimLen = 30;            // 暗くなりきるまで
	const float kDimAlpha = 90.0f;     // 暗さ(0〜255。大きいほど暗い)

	const int kScatterStart = 145;     // プレイヤーが赤い光の弾になって散る
	const int kOrbCount = 40;          // 光の弾の数
	const int kOrbLife = 160;          // 光の弾が消えるまで
	const float kOrbDist = 360.0f;     // 光の弾が散る距離(px)
	const float kOrbRise = 70.0f;      // 散りながら上へ浮かぶ量(px)
	const float kOrbSize = 11.0f;      // 光の弾の大きさ(画像はこの約5倍の幅で描く)
	const int kOrbTexSize = 64;        // orb.png の大きさ(正方形)
	const float kOrbOffsetY = 32.0f;   // 弾が出る位置を、プレイヤー画像の中心に合わせる量(px)

	const int kTitleStart = 135;       // GAME OVER が落ち始める
	const int kTitleDropLen = 40;      // 落ちきるまで
	const float kTitleDropHeight = 520.0f;  // 落ちてくる高さ(px)
	const int kMenuStart = 200;        // 選択肢が出始める
	const int kMenuFadeLen = 20;       // 選択肢が出きるまで
	const int kMenuReady = 230;        // 選べるようになる

	const float kTitleW = 640.0f;      // game_overの大きさ
	const float kTitleH = 120.0f;
	const float kTitleY = 210.0f;      // GAME OVER の中心y
	const float kMenuW = 360.0f;       // menuの大きさ
	const float kMenuH = 64.0f;
	const float kMenuY[3] = { 400.0f, 465.0f, 530.0f };   // 選択肢の中心y
	const float kMenuScale = 0.5f;     // 選んでいない選択肢の大きさ
	const float kMenuScaleSelected = 1.08f;   // 選んでいる選択肢の大きさ

	// 状態
	int handles[4] = { -1, -1, -1, -1 };   // 0=GAME OVER 1=CONTINUE 2=RESTART 3=TITLE
	int orbHandle = -1;                    // 光の弾のスプライト
	bool loaded = false;
	int frame = 0;            // ゲームオーバーに入ってからの経過
	float redRate = 0.0f;     // 画面の赤さ(0〜1)
	float blackRate = 0.0f;   // プレイヤーの黒さ(0〜1)
	float shakeX = 0.0f;      // プレイヤーの揺れ(px)
	float shakeY = 0.0f;
	bool playerHidden = false;   // 光の弾に変わった後はtrue
	float originX = 640.0f;   // 光の弾が散り始める位置(画面座標)
	float originY = 360.0f;
	float flash = 0.0f;       // 最初の白い閃光(0〜1)
	int selected = 0;         // 選んでいる選択肢(0=CONTINUE 1=RESTART 2=TITLE)
	bool decided = false;     // 決定済み(フェード中は操作を受けない)

}


// 値を最初に戻す。
void InitGameOver(void) {
	// 画像は最初の1回だけ読む
	if (!loaded) {
		loaded = true;
		handles[0] = Novice::LoadTexture((std::string(kTexDir) + "game_over.png").c_str());
		handles[1] = Novice::LoadTexture((std::string(kTexDir) + "menu_continue.png").c_str());
		handles[2] = Novice::LoadTexture((std::string(kTexDir) + "menu_restart.png").c_str());
		handles[3] = Novice::LoadTexture((std::string(kTexDir) + "menu_title.png").c_str());
		orbHandle = Novice::LoadTexture((std::string(kTexDir) + "orb.png").c_str());
	}
	frame = 0;
	redRate = 0.0f;
	blackRate = 0.0f;
	shakeX = 0.0f;
	shakeY = 0.0f;
	playerHidden = false;
	flash = 0.8f;
	selected = 0;
	decided = false;
}

//  赤・黒の進み具合を計算し、選択肢の入力を受ける。Stageはポーズの部分活用して更新しない(止まったまま)。
void UpdateGameOver(void) {
	// 倒された瞬間長めの振動。光の弾が散り始める位置を覚える
	if (frame == 0) {
		StartVibration(1.0f, 55);
		ChangeModeBgmFade(ModeBgmFade::FadeOut, 0.02f);   // 死亡演出が始まったらBGMをフェードアウト
		const ExactPlayerBattle::Snapshot snap = ExactPlayerBattle::GetSnapshot();

		// ステージ4ではワールド座標をカメラで画面座標へ変換する。
		const bool largeArena = GetStageId() == StageId::Form4;
		const int height = largeArena ? 1080 : 720;
		RenderCamera::Scope camera(RenderCamera::Player);
		const auto origin = RenderCameraDraw::Point(
			static_cast<int>(snap.position.x),
			static_cast<int>(height - snap.position.y + kOrbOffsetY),
			height, largeArena);
		originX = static_cast<float>(origin.x);
		originY = static_cast<float>(origin.y);

		const Vector2i screen = PortalDraw::ToScreen(snap.position);
		originX = static_cast<float>(screen.x);
		originY = static_cast<float>(screen.y) + kOrbOffsetY * GetCameraZoom();

	}

	// 固めている間だけプレイヤーを揺らす(最後は静かに止まる)
	shakeX = 0.0f;
	shakeY = 0.0f;
	if (frame < kFreezeLen) {
		float amp = kShakeAmp;
		if (frame > kFreezeLen - kShakeFade) {
			amp *= static_cast<float>(kFreezeLen - frame) / static_cast<float>(kShakeFade);
		}
		shakeX = std::sin(static_cast<float>(frame) * 2.7f) * amp;
		shakeY = std::cos(static_cast<float>(frame) * 3.3f) * amp * 0.6f;
	}

	// 赤は揺れが止まった後、ゆっくり始まってゆっくり完全な赤になる。黒はそのあいだに真っ黒へ
	float rate = static_cast<float>(frame - kRedStart) / static_cast<float>(kRedLen);
	if (rate < 0.0f) {
		rate = 0.0f;
	}
	if (rate > 1.0f) {
		rate = 1.0f;
	}
	redRate = rate * rate * (3.0f - 2.0f * rate);
	rate = static_cast<float>(frame - kRedStart) / static_cast<float>(kBlackLen);
	if (rate < 0.0f) {
		rate = 0.0f;
	}
	if (rate > 1.0f) {
		rate = 1.0f;
	}
	blackRate = rate;

	//爆発したらSEを鳴らす
	if (frame == kScatterStart) {
		PlaySe(SeType::DeadPlayer);
	}

	// GAME OVER が落ち始めたらBGM
	if (frame == kTitleStart) {
		PlayBgmFade(BgmType::GameOver);
	}

	// 光の弾になったら、プレイヤーは描かない
	if (frame >= kScatterStart) {
		playerHidden = true;
	}

	flash *= 0.85f;
	frame++;

	// 選択肢
	if (frame >= kMenuReady && !decided && GetNowModeFade() == ModeFade::Standby) {
		if (CheckInputAction(InputAction::SelectUp)) {
			selected--;
			if (selected < 0) {
				selected = 2;
			}

			PlaySe(SeType::MoveCursor);
		}
		if (CheckInputAction(InputAction::SelectDown)) {
			selected++;
			if (selected > 2) {
				selected = 0;
			}
			PlaySe(SeType::MoveCursor);
		}
		if (CheckInputAction(InputAction::Confirm)) {
			decided = true;

			PlaySe(SeType::Confirm);

			PlaySe(SeType::Sample);
			ChangeModeBgmFade(ModeBgmFade::FadeOut, 0.02f);   // 選んだらGAME OVERのBGMをフェードアウト
			ChangeModeFade(ModeFade::FadeOut);
			if (selected == 0) {
				ChangeFadeTarget(FadeTarget::Continue);   // 今のボス部屋をやり直す
			}
			else if (selected == 1) {
				ChangeFadeTarget(FadeTarget::Play);       // タイトルから入った時と同じ、最初のボスから
			}
			else {
				ChangeFadeTarget(FadeTarget::Title);
			}
		}
	}
}


//  止まったプレイ画面(DrawPlay)の上に、暗転と閃光と画像を重ねる。
void DrawGameOver(void) {
	// 少し暗くする
	float dim = static_cast<float>(frame - kDimStart) / static_cast<float>(kDimLen);
	if (dim < 0.0f) {
		dim = 0.0f;
	}
	if (dim > 1.0f) {
		dim = 1.0f;
	}
	if (dim > 0.0f) {
		GameViewport::DrawBox(0, 0, 1280, 720, 0.0f, 0x00000000 | static_cast<unsigned int>(kDimAlpha * dim), kFillModeSolid);
	}

	// 最初の閃光
	if (flash > 0.02f) {
		GameViewport::DrawBox(0, 0, 1280, 720, 0.0f, 0xFFFFFF00 | static_cast<unsigned int>(255.0f * flash), kFillModeSolid);
	}

	// 赤い光の弾(プレイヤーが散ったもの)。
	const int sinceScatter = frame - kScatterStart;
	if (sinceScatter >= 0) {
		Novice::SetBlendMode(kBlendModeAdd);
		// 散る瞬間の光(大きな光が広がって消える)
		if (sinceScatter < 16) {
			const float burst = 1.0f - static_cast<float>(sinceScatter) / 16.0f;
			const int burstHalf = static_cast<int>(60.0f + static_cast<float>(sinceScatter) * 14.0f);
			const unsigned int burstColor = 0xFFFFFF00 | static_cast<unsigned int>(255.0f * burst);
			if (orbHandle < 0) {
				GameViewport::DrawEllipse(static_cast<int>(originX), static_cast<int>(originY), burstHalf, burstHalf, 0.0f, burstColor, kFillModeSolid);
			}
			else {
				GameViewport::DrawQuad(
					static_cast<int>(originX) - burstHalf, static_cast<int>(originY) - burstHalf,
					static_cast<int>(originX) + burstHalf, static_cast<int>(originY) - burstHalf,
					static_cast<int>(originX) - burstHalf, static_cast<int>(originY) + burstHalf,
					static_cast<int>(originX) + burstHalf, static_cast<int>(originY) + burstHalf,
					0, 0, kOrbTexSize, kOrbTexSize, orbHandle, burstColor);
			}
		}
		for (int i = 0; i < kOrbCount; i++) {
			// 弾ごとに飛ぶ向き・距離・大きさ・出るタイミングを少しずつ変える
			float p = static_cast<float>(sinceScatter - (i % 6) * 3) / static_cast<float>(kOrbLife);
			if (p < 0.0f || p >= 1.0f) {
				continue;
			}
			const float angle = static_cast<float>(i) * 2.3999632f;
			const float reach = 0.4f + static_cast<float>((i * 7) % 10) * 0.06f;
			const float ease = 1.0f - (1.0f - p) * (1.0f - p);
			const float x = originX + std::cos(angle) * kOrbDist * reach * ease;
			const float y = originY + std::sin(angle) * kOrbDist * reach * ease - kOrbRise * p;
			const float size = kOrbSize * (0.6f + static_cast<float>((i * 3) % 5) * 0.1f) * (1.0f - p * 0.6f);
			const int half = static_cast<int>(size * 2.6f);   // 画像の半分の幅(後半ほど小さく、薄くなる)
			const unsigned int orbColor = 0xFFFFFF00 | static_cast<unsigned int>(255.0f * (1.0f - p));
			if (orbHandle < 0) {
				GameViewport::DrawEllipse(static_cast<int>(x), static_cast<int>(y), half / 2, half / 2, 0.0f, orbColor, kFillModeSolid);
			}
			else {
				GameViewport::DrawQuad(
					static_cast<int>(x) - half, static_cast<int>(y) - half,
					static_cast<int>(x) + half, static_cast<int>(y) - half,
					static_cast<int>(x) - half, static_cast<int>(y) + half,
					static_cast<int>(x) + half, static_cast<int>(y) + half,
					0, 0, kOrbTexSize, kOrbTexSize, orbHandle, orbColor);
			}
		}
		Novice::SetBlendMode(kBlendModeNormal);
	}

	// 選択肢の出現
	float menuRate = static_cast<float>(frame - kMenuStart) / static_cast<float>(kMenuFadeLen);
	if (menuRate > 1.0f) {
		menuRate = 1.0f;
	}

	// GAME OVER、選択肢
	for (int line = 0; line < 4; line++) {
		float w = kMenuW;
		float h = kMenuH;
		float centerY = 0.0f;
		unsigned int alpha = 255;
		unsigned int rgb = 0xFFFFFF00;
		const bool isSelectedLine = (line > 0 && line - 1 == selected);

		if (line == 0) {
			// 上から落ちてくる(少し行き過ぎてから戻る)。着地したらふよふよ浮かぶ
			float t = static_cast<float>(frame - kTitleStart) / static_cast<float>(kTitleDropLen);
			if (t < 0.0f) {
				continue;
			}
			if (t > 1.0f) {
				t = 1.0f;
			}
			const float u = t - 1.0f;
			const float ease = 1.0f + 2.70158f * u * u * u + 1.70158f * u * u;
			w = kTitleW;
			h = kTitleH;
			centerY = kTitleY - (1.0f - ease) * kTitleDropHeight;
			centerY += std::sin(static_cast<float>(frame) * 0.07f) * 8.0f * t;
		}
		else {
			if (menuRate <= 0.0f) {
				continue;
			}
			centerY = kMenuY[line - 1];
			alpha = static_cast<unsigned int>(255.0f * menuRate);
			w = kMenuW * kMenuScale;
			h = kMenuH * kMenuScale;
			rgb = 0x9AA0B000;             // 選んでいない選択肢は灰色
			if (isSelectedLine) {
				w = kMenuW * kMenuScaleSelected;
				h = kMenuH * kMenuScaleSelected;
				rgb = 0xFFFFFF00;         // 選択中の色
			}
		}

		const float left = 640.0f - w * 0.5f;

		// 画像の基準サイズ
		int srcW = static_cast<int>(kMenuW);
		int srcH = static_cast<int>(kMenuH);
		if (line == 0) {
			srcW = static_cast<int>(kTitleW);
			srcH = static_cast<int>(kTitleH);
		}

		// pass 0 = 影
		// pass 1 = 本体
		int firstPass = 1;
		if (line == 0) {
			firstPass = 0;
		}
		for (int pass = firstPass; pass < 2; pass++) {
			float shift = 0.0f;
			unsigned int color = rgb | alpha;
			if (pass == 0) {
				shift = 8.0f;
				color = 0x00000000 | static_cast<unsigned int>(static_cast<float>(alpha) * 0.65f);
			}
			const int x0 = static_cast<int>(left + shift);
			const int y0 = static_cast<int>(centerY - h * 0.5f + shift);
			const int x1 = static_cast<int>(left + w + shift);
			const int y1 = static_cast<int>(centerY + h * 0.5f + shift);
			if (handles[line] < 0) {
				// 画像が無い時は色付きの四角で代わりに描く
				GameViewport::DrawBox(x0, y0, x1 - x0, y1 - y0, 0.0f, color, kFillModeSolid);
			}
			else {
				// 頂点の順番は 左上・右上・左下・右下
				GameViewport::DrawQuad(x0, y0, x1, y0, x0, y1, x1, y1,
					0, 0, srcW, srcH,
					handles[line], color);
			}
		}

		// 選んでいる選択肢の左に三角
		if (isSelectedLine) {
			const float tx = left - 20.0f + std::sin(static_cast<float>(frame) * 0.2f) * 4.0f;
			GameViewport::DrawTriangle(
				static_cast<int>(tx), static_cast<int>(centerY - 14.0f),
				static_cast<int>(tx), static_cast<int>(centerY + 14.0f),
				static_cast<int>(tx + 22.0f), static_cast<int>(centerY),
				0xFFD35C00 | alpha, kFillModeSolid);
		}
	}
}

GameOverEffect GetGameOverEffect(void) {
	GameOverEffect effect;
	effect.red = redRate;
	effect.black = blackRate;
	effect.shakeX = shakeX;
	effect.shakeY = shakeY;
	effect.playerHidden = playerHidden;
	return effect;
}

void PrepareGameOverStagePlayerDraw(void) {
	const GameOverEffect effect = GetGameOverEffect();
	const unsigned int tintLevel = static_cast<unsigned int>(255.0f * (1.0f - effect.black));
	ExactPlayerBattle::SetPlayerTint((tintLevel << 24) | (tintLevel << 16) | (tintLevel << 8) | 0xFF);
	ExactPlayerBattle::SetPlayerShake(effect.shakeX, effect.shakeY);
	ExactPlayerBattle::SetDrawHidden(effect.playerHidden);
}

void DrawGameOverStageOverlay(void) {
	const GameOverEffect effect = GetGameOverEffect();
	if (effect.red > 0.0f) {
		GameViewport::DrawBox(0, 0, 1280, 720, 0.0f,
			0xC00A1400 | static_cast<unsigned int>(255.0f * effect.red), kFillModeSolid);
		ExactPlayerBattle::DrawPlayerBodyLast();
	}
}
