#include "GameViewport.h"
#include "Pause.h"
#include "Input.h"
#include "Scene_Manager.h"
#include "Stage.h"
#include "common.h"
#include "Se.h"
#include "Bgm.h"

#include <Novice.h>
#include <cmath>
#include <string>

namespace {

	const float kPi = 3.14159265f;
	const float kOpenTime = 0.34f;     // 開く(秒)
	const float kCloseTime = 0.14f;    // 閉じる(秒)
	const char kTexDir[] = "./resources/texture/pause/";

	enum class PauseMode { Opening, Paused, Closing };

	//イージング
	float Clamp01(float t) {
		if (t < 0.0f) {
			t = 0.0f;
		}
		if (t > 1.0f) {
			t = 1.0f;
		}
		return t;
	}
	float Lerp(float a, float b, float t) { return a + (b - a) * t; }
	float EaseOut(float t) {
		float u = 1.0f - Clamp01(t);
		return 1.0f - u * u * u;
	}
	float EaseIn(float t) {
		t = Clamp01(t);
		return t * t * t;
	}
	float EaseOutBack(float t) {
		t = Clamp01(t);
		const float c1 = 1.70158f, c3 = c1 + 1.0f;
		float u = t - 1.0f;
		return 1.0f + c3 * u * u * u + c1 * u * u;
	}

	// 画像を中心基準で、拡大・回転して描く
	void DrawSpriteCenter(float cx, float cy, int w, int h, float scale, float angle, int tex, unsigned int color) {
		float hw = w * 0.5f * scale;
		float hh = h * 0.5f * scale;
		float c = cosf(angle), s = sinf(angle);
		float px[4] = { -hw, hw, -hw, hw };
		float py[4] = { -hh, -hh, hh, hh };
		float x[4], y[4];
		for (int i = 0; i < 4; i++) {
			x[i] = cx + px[i] * c - py[i] * s;
			y[i] = cy + px[i] * s + py[i] * c;
		}
		GameViewport::DrawQuad(static_cast<int>(x[0]), static_cast<int>(y[0]), static_cast<int>(x[1]), static_cast<int>(y[1]),
			static_cast<int>(x[2]), static_cast<int>(y[2]), static_cast<int>(x[3]), static_cast<int>(y[3]),
			0, 0, w, h, tex, color);
	}

	// 画像(最初の1回だけ読む)
	bool loaded = false;
	bool imagesOk = false;     // 全部の画像が見つかったか
	int texPanelRed = -1;
	int texPanelWhite = -1;
	int texPanelBlack = -1;
	int texTitleBack = -1;
	int texLetter[5] = { -1, -1, -1, -1, -1 };
	int texItemBg = -1;
	int texItemSel = -1;
	int texTextW[3] = { -1, -1, -1 };
	int texTextB[3] = { -1, -1, -1 };
	int texCursorArrow = -1;
	int texHint = -1;

	const int letterW[5] = { 128, 133, 127, 128, 118 };
	const int letterH[5] = { 193, 193, 194, 195, 193 };
	const float letterAngle[5] = { 4.0f, -3.0f, 3.0f, -4.0f, 2.0f }; // 度
	const int textH[3] = { 45, 42, 42 };
	const float menuX[3] = { 860, 880, 900 };
	const float menuY[3] = { 440, 532, 624 };

	// 状態
	PauseMode state = PauseMode::Opening;
	float stateTime = 0.0f;
	float pauseAnimationTime = 0.0f;
	int selected = 0;
	bool decided = false;          // 決定後は操作を受けない
	float selAnim[3] = { 1.0f, 0.0f, 0.0f };
	float cursorX = 0.0f;
	float cursorY = 0.0f;
	float selPunch = 0.0f;         // 選択を切り替えた瞬間のポンッという動き

}



//  ポーズに入るたびに呼ばれる。画像は最初の1回だけ読み、状態は毎回最初に戻す。
void InitPause(void) {
	if (!loaded) {
		loaded = true;
		texPanelRed = Novice::LoadTexture((std::string(kTexDir) + "panel_red.png").c_str());
		texPanelWhite = Novice::LoadTexture((std::string(kTexDir) + "panel_white.png").c_str());
		texPanelBlack = Novice::LoadTexture((std::string(kTexDir) + "panel_black.png").c_str());
		texTitleBack = Novice::LoadTexture((std::string(kTexDir) + "ttl_back.png").c_str());
		for (int i = 0; i < 5; i++) {
			texLetter[i] = Novice::LoadTexture((std::string(kTexDir) + "ttl_" + std::to_string(i) + ".png").c_str());
		}
		texItemBg = Novice::LoadTexture((std::string(kTexDir) + "item_bg.png").c_str());
		texItemSel = Novice::LoadTexture((std::string(kTexDir) + "item_sel.png").c_str());
		texTextW[0] = Novice::LoadTexture((std::string(kTexDir) + "menu_continue_w.png").c_str());
		texTextW[1] = Novice::LoadTexture((std::string(kTexDir) + "menu_retry_w.png").c_str());
		texTextW[2] = Novice::LoadTexture((std::string(kTexDir) + "menu_quit_w.png").c_str());
		texTextB[0] = Novice::LoadTexture((std::string(kTexDir) + "menu_continue_b.png").c_str());
		texTextB[1] = Novice::LoadTexture((std::string(kTexDir) + "menu_retry_b.png").c_str());
		texTextB[2] = Novice::LoadTexture((std::string(kTexDir) + "menu_quit_b.png").c_str());
		texCursorArrow = Novice::LoadTexture((std::string(kTexDir) + "Cursor_arrow.png").c_str());
		texHint = Novice::LoadTexture((std::string(kTexDir) + "hint_esc.png").c_str());

		imagesOk = texPanelRed >= 0 && texPanelWhite >= 0 && texPanelBlack >= 0 && texTitleBack >= 0 &&
			texItemBg >= 0 && texItemSel >= 0 && texCursorArrow >= 0 && texHint >= 0;
		for (int i = 0; i < 5; i++) {
			if (texLetter[i] < 0) {
				imagesOk = false;
			}
		}
		for (int i = 0; i < 3; i++) {
			if (texTextW[i] < 0 || texTextB[i] < 0) {
				imagesOk = false;
			}
		}
	}

	state = PauseMode::Opening;
	stateTime = 0.0f;
	selected = 0;
	decided = false;
	selAnim[0] = 1.0f;
	selAnim[1] = 0.0f;
	selAnim[2] = 0.0f;
	cursorX = menuX[0] - 56.0f;
	cursorY = menuY[0] + 38.0f;
	selPunch = 0.0f;

	//Se
	PlaySe(SeType::Pause);

	//Bgm一時停止
	PauseBgm();
}


//  開く→選ぶ→閉じる の状態を進め、入力を受ける。ゲーム本体(Stage)は更新されないので止まったまま。
void UpdatePause(void) {
	const float dt = 1.0f / 60.0f;
	pauseAnimationTime += dt;
	stateTime += dt;

	// ポーズボタンでも閉じられる。閉じ始めたあとやタイトルへ決定した後は受けない
	if (!decided && state != PauseMode::Closing && CheckInputAction(InputAction::Pause)) {
		state = PauseMode::Closing;
		stateTime = 0.0f;

		PlaySe(SeType::Cancel);

	}

	// 選ぶ・決定
	if (state == PauseMode::Paused && !decided && GetNowModeFade() == ModeFade::Standby) {
		if (CheckInputAction(InputAction::SelectUp)) {
			selected = (selected + 2) % 3;

			PlaySe(SeType::MoveCursor);

			selPunch = 1.0f;
		}
		if (CheckInputAction(InputAction::SelectDown)) {
			selected = (selected + 1) % 3;
			selPunch = 1.0f;

			PlaySe(SeType::MoveCursor);
		}
		if (CheckInputAction(InputAction::Confirm)) {
			if (selected == 0) {
				// 再開: 閉じるアニメーションのあとゲームへ
				state = PauseMode::Closing;
				stateTime = 0.0f;

				PlaySe(SeType::Cancel);

			}
			else if (selected == 1) {
				// リスタート: フェードアウト後、今いるボス部屋を最初から
				decided = true;
				ChangeModeFade(ModeFade::FadeOut);
				ChangeFadeTarget(FadeTarget::Continue);
				ResumeBgm();

				PlaySe(SeType::Confirm);
			}
			else {
				// タイトルへ: フェードアウト後にタイトルへ
				decided = true;
				ChangeModeFade(ModeFade::FadeOut);
				ChangeFadeTarget(FadeTarget::Title);

				PlaySe(SeType::Confirm);
			}
		}
	}

	if (state == PauseMode::Opening && stateTime >= kOpenTime) {
		state = PauseMode::Paused;
		stateTime = 0.0f;
	}
	if (state == PauseMode::Closing && stateTime >= kCloseTime) {
		// 閉じ終わったらゲームへ(Playの初期化は通さないので、止まっていた続きから動く)
		ChangeSceneImmediate(Scene::Play);

		ResumeBgm();

		return;
	}

	// 選択に追従
	selPunch = Lerp(selPunch, 0.0f, 0.2f);
	for (int i = 0; i < 3; i++) {
		if (i == selected) {
			selAnim[i] = Lerp(selAnim[i], 1.0f, 0.35f);
		}
		else {
			selAnim[i] = Lerp(selAnim[i], 0.0f, 0.35f);
		}
	}
	cursorX = Lerp(cursorX, menuX[selected] - 56.0f, 0.35f);
	cursorY = Lerp(cursorY, menuY[selected] + 38.0f, 0.35f);
}


//  止まったゲーム画面(DrawPlay)の上に、暗転・パネル・タイトル文字・メニューを重ねる。
void DrawPause(void) {
	// 使い回す変数
	float t = 0.0f;         // 進行度(0~1)
	float p = 0.0f;         // イージング後
	float a = 0.0f;         // アルファ(0~1)
	float x = 0.0f;         // 描画x
	float y = 0.0f;         // 描画y
	unsigned int col = 0;   // 色

	// 閉じる進行 / 開いてからの経過秒
	const float eClose = 1.0f - EaseIn(stateTime / kCloseTime);
	float openT = 99.0f;
	if (state == PauseMode::Opening) {
		openT = stateTime;
	}

	// 画像が足りない時の代わりの表示(文字だけのメニュー)
	if (!imagesOk) {
		GameViewport::DrawBox(0, 0, kWindowSize.x, kWindowSize.y, 0.0f, 0x000000AA, kFillModeSolid);
		GameViewport::DrawBox(480, 220, 320, 220, 0.0f, 0x202030DD, kFillModeSolid);
		GameViewport::ScreenPrintf(600, 240, "PAUSE");
		const char* fallbackText[3] = { "RESUME", "RESTART", "TITLE" };
		for (int i = 0; i < 3; i++) {
			const char* marker = " ";
			if (selected == i) {
				marker = ">";
			}
			GameViewport::ScreenPrintf(570, 300 + i * 40, "%s %s", marker, fallbackText[i]);
		}
		return;
	}

	// 止まっているゲームを暗くする
	t = Clamp01(openT / 0.20f);
	if (state == PauseMode::Closing) {
		t = eClose;
	}
	col = 0x00000000 | static_cast<unsigned int>(t * 150.0f);
	GameViewport::DrawBox(0, 0, kWindowSize.x, kWindowSize.y, 0.0f, col, kFillModeSolid);

	// 右のパネル: ピンク → 白 → 黒
	t = (openT - 0.00f) / 0.18f;
	if (state == PauseMode::Closing) {
		t = eClose;
	}
	p = EaseOutBack(t);
	GameViewport::DrawSprite(560 + static_cast<int>((1.0f - p) * 760) + static_cast<int>((sinf(pauseAnimationTime * 1.3f) - 1.0f) * 6.0f), 0, texPanelRed, 1.0f, 1.0f, 0.0f, 0xFFFFFFFF);

	// 白
	t = (openT - 0.04f) / 0.18f;
	if (state == PauseMode::Closing) {
		t = eClose;
	}
	p = EaseOutBack(t);
	GameViewport::DrawSprite(560 + static_cast<int>((1.0f - p) * 760) + static_cast<int>((sinf(pauseAnimationTime * 1.3f - 0.6f) - 1.0f) * 3.0f), 0, texPanelWhite, 1.0f, 1.0f, 0.0f, 0xFFFFFFFF);

	// 黒
	t = (openT - 0.08f) / 0.20f;
	if (state == PauseMode::Closing) {
		t = eClose;
	}
	p = EaseOutBack(t);
	GameViewport::DrawSprite(560 + static_cast<int>((1.0f - p) * 760), 0, texPanelBlack, 1.0f, 1.0f, 0.0f, 0xFFFFFFFF);

	// タイトルの赤い破片(ふわふわ揺れる)
	t = (openT - 0.04f) / 0.20f;
	if (state == PauseMode::Closing) {
		t = eClose;
	}
	p = EaseOutBack(t);
	GameViewport::DrawSprite(20 - static_cast<int>((1.0f - p) * 700) + static_cast<int>(sinf(pauseAnimationTime * 1.5f) * 6.0f), 50 + static_cast<int>(sinf(pauseAnimationTime * 2.0f) * 3.0f), texTitleBack, 1.0f, 1.0f, 0.0f, 0xFFFFFFFF);

	// 1文字ずつ位置と角度がゆらゆら動く
	x = 70.0f; // 文字の左端(回転前)
	for (int i = 0; i < 5; i++) {
		t = (openT - (0.14f + 0.05f * i)) / 0.16f;
		if (state == PauseMode::Closing) {
			t = eClose;
		}
		t = Clamp01(t);

		// 拡大率(p) とアルファ(a)
		p = 1.0f;
		a = eClose;
		if (state != PauseMode::Closing) {
			p = Lerp(2.0f, 1.0f, EaseOutBack(t));
			a = t * 4.0f;
			if (a > 1.0f) {
				a = 1.0f;
			}
		}
		col = 0xFFFFFF00 | static_cast<unsigned int>(a * 255.0f);

		y = letterAngle[i] * kPi / 180.0f + (1.0f - t) * 0.5f + sinf(pauseAnimationTime * 2.5f + i * 0.9f) * 0.05f; // 角度
		DrawSpriteCenter(x + letterW[i] * 0.5f, 74.0f + letterH[i] * 0.5f + sinf(pauseAnimationTime * 3.0f + i * 1.1f) * 5.0f * t, letterW[i], letterH[i], p, y, texLetter[i], col);
		x += letterW[i] - 22.0f;
	}

	// メニュー
	for (int i = 0; i < 3; i++) {
		t = (openT - (0.18f + 0.06f * i)) / 0.20f;
		if (state == PauseMode::Closing) {
			t = eClose;
		}
		p = EaseOutBack(t);

		// 帯のx(選択中は呼吸するように前後 + 切り替え時にポンッと出る)
		x = menuX[i] + (1.0f - p) * 640.0f + sinf(pauseAnimationTime * 3.0f) * 6.0f * selAnim[i] + selPunch * 24.0f * selAnim[i];
		y = sinf(pauseAnimationTime * 5.0f) * 1.5f * selAnim[i]; // ゆらぎ

		// 黒い帯(薄くなる)
		a = 1.0f - selAnim[i];
		col = 0xFFFFFF00 | static_cast<unsigned int>(a * 255.0f);
		GameViewport::DrawSprite(static_cast<int>(x), static_cast<int>(menuY[i]), texItemBg, 1.0f, 1.0f, 0.0f, col);

		// 白い帯(濃くなる)
		a = selAnim[i];
		col = 0xFFFFFF00 | static_cast<unsigned int>(a * 255.0f);
		GameViewport::DrawSprite(static_cast<int>(x - 30.0f * selAnim[i]), static_cast<int>(menuY[i] - 4.0f + y), texItemSel, 1.0f, 1.0f, 0.0f, col);

		// 文字: 非選択は白、選択は黒
		float tx = x + 66.0f - 30.0f * selAnim[i];
		float ty = menuY[i] + (76.0f - textH[i]) * 0.5f + y;
		a = 1.0f - selAnim[i];
		col = 0xFFFFFF00 | static_cast<unsigned int>(a * 255.0f);
		GameViewport::DrawSprite(static_cast<int>(tx), static_cast<int>(ty), texTextW[i], 1.0f, 1.0f, 0.0f, col);
		a = selAnim[i];
		col = 0xFFFFFF00 | static_cast<unsigned int>(a * 255.0f);
		GameViewport::DrawSprite(static_cast<int>(tx), static_cast<int>(ty), texTextB[i], 1.0f, 1.0f, 0.0f, col);
	}

	// ESCヒント(左下からスライドイン)
	t = (openT - 0.35f) / 0.20f;
	if (state == PauseMode::Closing) {
		t = eClose;
	}
	p = EaseOutBack(t);
	GameViewport::DrawSprite(30 - static_cast<int>((1.0f - p) * 300), 650 + static_cast<int>(sinf(pauseAnimationTime * 3.0f) * 3.0f), texHint, 1.0f, 1.0f, 0.0f, 0xFFFFFFFF);

	// カーソル: 画像の矢印を2つ並べて、波打つように動かす
	t = (openT - 0.30f) / 0.15f;
	if (state == PauseMode::Closing) {
		t = eClose;
	}
	p = EaseOut(t);
	col = 0xFFFFFF00 | static_cast<unsigned int>(p * 255.0f);
	for (int k = 0; k < 2; k++) {
		x = cursorX + (1.0f - p) * 640.0f + k * 24.0f + sinf(pauseAnimationTime * 9.0f - k * 1.2f) * 5.0f;
		y = cursorY;
		GameViewport::DrawSprite(static_cast<int>(x - 32.0f), static_cast<int>(y - 32.0f), texCursorArrow, 1.0f, 1.0f, 0.0f, col);
	}
}
