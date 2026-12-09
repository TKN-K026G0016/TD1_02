#include "GameViewport.h"
#include "Title.h"
#include "Input.h"
#include "Scene_Manager.h"
#include "Se.h"
#include "Bgm.h"
#include "Settings.h"
#include "Vector2.h"

#include <Novice.h>
#include <cmath>
#include <string>

namespace Story { void RequestOpening(bool openingOnly); }   // Story.cpp: 次のStoryシーンで流すもの(true=OP / false=チュートリアル)

namespace {

	// 設定
	const char kTexDir[] = "./resources/texture/title/";         // 画像の置き場所

	const unsigned int kPink = 0xFF78BCFF;                       // 触手L(ピンク)
	const unsigned int kViolet = 0xB07CFFFF;
	const unsigned int kMint = 0x62E07AFF;                       // 触手R(緑)
	const int kPlateCount = 3;
	const unsigned int kModeColor[kPlateCount] = { 0x62E07AFF, 0xFF78BCFF, 0xB07CFFFF };   // START=ミント / OPENING=ピンク / OPTION=紫
	const unsigned int kWhite = 0xFFFFFFFF;

	const float kPi = 3.14159265f;
	const float kScreenW = 1280.0f;
	const float kScreenH = 720.0f;

	// タイトルと外装
	const float kTitleX = 640.0f;
	const float kTitleY = 250.0f;
	const int kLogoCount = 5;                                    // タイトルの文字数(ハ・ガ・シ・タ・コ。1文字ずつ別の画像)
	const float kLogoSize = 220.0f;                              // 1文字の大きさ(画像と同じ)
	const float kLogoAdvance = 220.0f;                           // 文字の間隔(中心から中心まで)
	const float kTitleW = kLogoSize + kLogoAdvance * (kLogoCount - 1);   // タイトルぜんぶの横幅
	const float kPieceW = kLogoSize;                             // 外装1枚の大きさ(1文字に1枚。文字と同じ大きさ)
	const float kPieceH = kLogoSize;

	// 触手
	const char kTentacleTex[] = "./resources/texture/player/video_sample/tentacle.png";
	const int kTentPixelScale = 2;                               // 絵の拡大率
	const int kTentSeg = 96;                                     // 触手のパーツ数
	const int kTentSpriteW = 16 * kTentPixelScale;               // 触手の絵の大きさ
	const int kTentSpriteH = 32 * kTentPixelScale;
	const float kTentBaseHalfSrc = 8.0f;                         // 根元の太さ
	const float kTentTipHalfSrc = 1.0f;                          // 先端の太さ
	const int kTentStepRows = 4;                                 // 絵を縦に何行ずつ貼るか
	const float kTentStep = static_cast<float>(kTentStepRows * kTentPixelScale);
	const int kTentMaxSample = 192;
	const float kGripRadius = 18.0f;                             // 杭の半径
	const float kGripWireHalf = 2.0f * kTentPixelScale;          // 巻きついた部分の太さ
	const float kGripCoilGap = 4.0f;                             // 1周ごとに増える半径
	const float kGripTurns = 1.0f;                               // 杭に巻く周数

	// モード選択の板
	const float kPlateW = 360.0f;                                //画像を少し縮める
	const float kPlateH = kPlateW * 92.0f / 420.0f;
	const float kPlateY = 520.0f;
	const float kPlateX[kPlateCount] = { 250.0f, 640.0f, 1030.0f };
	const float kPlateRise = 320.0f;                             // 中央の板が画面の下から上がってくる距離
	const float kPlateSlide = 900.0f;                            // 板が画面の横から入ってくる距離
	const float kHangLen = kPlateH * 0.5f + 14.0f;               // GP(ぶら下がる点)から板の中心までの長さ

	// ハンガーの揺れ
	const float kSwingW0 = 0.21f;                                // 揺れの速さ(大きいほど細かく揺れる。0.21で約30Fに1往復)
	const float kSwingDamp = 0.05f;                              // 揺れが収まる速さ(大きいほど早く止まる)
	const float kSwingGain = 0.15f;                              // 揺れの強さ(大きいほど大きく振れる)
	const float kSwingMaxAcc = 6.0f;                             // 急な加速で暴れないための上限

	// 流れのタイミング(フレーム。60で1秒)
	const int kDropLen = 110;                                    // 外装を下ろす時間
	const int kRipStart = 150;                                   // 最初の引き剥がし
	const int kRipGap = 18;                                      // 次の1枚(となりの文字)を剥がすまで
	const int kRipLen = 40;                                      // 剥がれた外装が飛んでいく時間
	const int kMenuStart = kRipStart + kRipGap * (kLogoCount - 1) + kRipLen;   // 全部剥がれてメニューへ
	const int kMenuReady = 50;                                   // メニューが出きって選べるようになるまで
	const int kFadeInHold = 20;                                  // 最初、真っ黒のまま待つ時間
	const int kFadeInLen = 50;                                   // 黒から画面が現れるまでの時間
	const int kFadeInIntroStart = kFadeInHold + kFadeInLen - 10; // 外装の降下が始まるフレーム(フェードの終わり際に少し重ねる)

	// 外装が剥がれた文字を引っぱり、初期位置へ戻す。
	const float kKickDist = 22.0f;                               // 引っぱられる最大の距離(px)
	const float kKickSideRatio = 0.24f;                          // 横への寄り方(外装の飛んでいく向きと同じ割合。左右の文字ほど横へ)
	const float kKickTilt = 0.10f;                               // 引っぱられて傾く角度(ラジアン)
	const int kKickOut = 8;                                      // 引っぱられきるまでのフレーム(短いほど勢いよく)
	const int kKickBack = 26;                                    // 初期位置に戻るまでのフレーム(kRipLenより短くする)

	const int kPickReach = 24;                                   // 触手が選択肢のGPまで伸びる
	const int kPickGrab = 44;                                    // ぐっと引っぱって、ここで板が引き剥がされ、同時に画面ぜんぶ(外装)が一括で外れる
	const int kPickPullLen = 36;                                 // 引き剥がされた板が、触手のほうへ飛んでいく時間
	const int kFallLen = 54;                                     // 外れた画面が重みで落ちきるまで
	const int kPickEnd = kPickGrab + kFallLen + 14;              // 落ちきって少し待ってから、フェードして次のシーンへ
	const float kFallGravity = 0.9f;                             // 画面が落ちる重さ(大きいほど速く落ちる)

	// モード選択の板(板の番号と中身)
	const int kChoiceStart = 0;                                  // 左の板: ゲームスタート
	const int kChoiceOpening = 1;                                // 中央の板: OPをもう一度見る
	const int kChoiceOption = 2;                                 // 右の板: オプション
	const char kPlateFile[kPlateCount][24] = { "plate_normal.png", "plate_movie.png", "plate_option.png" };   // 板の画像(左から順)

	// オプション画面(画像はすべて kTexDir に置く)
	const int kOptRows = 5;                                      // 0=BGM 1=SE 2=VIBRATION 3=FULLSCREEN 4=BACK
	const float kOptRowY[kOptRows] = { 235.0f, 320.0f, 405.0f, 490.0f, 575.0f };
	const float kOptRowW = 900.0f;
	const float kOptRowH = 72.0f;
	const float kOptPanelY = 410.0f;
	const float kOptCursorX = 222.0f;                            // 選択中の行に出るGP(カーソル)のx
	const float kOptLabelX = 400.0f;                             // 項目名の中心x
	const float kOptCtrlX = 780.0f;                              // スライダー・スイッチの中心x
	const float kOptDigitRight = 1070.0f;                        // 数字の右端x
	const float kSliderW = 360.0f;
	const float kKnobSize = 40.0f;
	const int kDigitW = 28;                                      // 数字の画像1文字分の幅(opt_digits.png は 28x40 が10個)
	const int kDigitH = 40;
	const unsigned int kOptAccent[kOptRows] = { 0xFF78BCFF, 0x62E07AFF, 0xB07CFFFF, 0x5AC8FFFF, 0xFFFFFFFF };
	const int kOptOpenGuard = 12;                                // 開いた直後は、前の決定ボタンを拾わないための待ち
	const int kReturnLen = 44;                                   // 画面が戻ってきて落ち着くまで
	const int kPickOptionStart = kPickGrab + 100;                // OPTIONを選んだ時、外れた画面や散った文字が完全に画面外へ出てから設定画面の操作を始める
	const int kVibTestFrames = 24;                               // VIBRATIONをONにした時の試し振動

	// イージング
	float Clamp01(float t) { return t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t); }
	float EaseIn(float t) { t = Clamp01(t); return t * t * t; }
	float EaseOutCubic(float t) { t = Clamp01(t); return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); }
	float EaseOutBack(float t) {                                 // 行き過ぎてから戻る
		t = Clamp01(t);
		const float c1 = 1.70158f;
		const float c3 = c1 + 1.0f;
		return 1.0f + c3 * std::pow(t - 1.0f, 3.0f) + c1 * std::pow(t - 1.0f, 2.0f);
	}
	int Round(float v) { return static_cast<int>(std::lround(v)); }

	// 色
	unsigned int Alpha(unsigned int c, float a) {
		const unsigned int na = static_cast<unsigned int>((c & 0xFF) * Clamp01(a));
		return (c & 0xFFFFFF00u) | na;
	}

	// スプライト
	struct Spr {
		int handle = -1;
		float w = 1.0f;                  // 画像の大きさ(ピクセル)
		float h = 1.0f;
	};

	struct Sprites {
		bool loaded = false;
		Spr hintPad, bgTitle, bgNext, logo[5], armor, gp, bead, plate[kPlateCount], getReady, hint, exitInstKeyBoard, exitInstGamepad;
		Spr optBg, optDeco, optPanel, optTitle, optRow, optLabel[kOptRows], optHintPad, optTrack, optFill, optKnob, optOff, optOn, optDigits, optHint;   // オプション画面
		int tentacleTex = -1;            // 本編の触手の画像
	};
	Sprites spr;

	Spr LoadSpr(const char* file, float w, float h) {
		Spr s;
		s.handle = Novice::LoadTexture((std::string(kTexDir) + file).c_str());
		s.w = w;
		s.h = h;
		return s;
	}

	void LoadSprites() {
		if (spr.loaded) { return; }
		spr.loaded = true;
		spr.bgTitle = LoadSpr("bg_title.png", 1280.0f, 720.0f);
		for (int i = 0; i < 5; ++i) {
			spr.logo[i] = LoadSpr(("title_logo" + std::to_string(i + 1) + ".png").c_str(), 220.0f, 220.0f);
		}
		spr.armor = LoadSpr("armor_piece.png", 220.0f, 220.0f);
		spr.gp = LoadSpr("gp.png", 64.0f, 64.0f);
		for (int i = 0; i < kPlateCount; ++i) { spr.plate[i] = LoadSpr(kPlateFile[i], 420.0f, 92.0f); }
		// オプション画面の画像(仮絵は resources/texture/title/opt_*.png)
		spr.hint = LoadSpr("hint.png", 460.0f, 36.0f);
		spr.hintPad = LoadSpr("hint_pad.png", 460.0f, 36.0f);   // コントローラー接続中のヒント
		spr.exitInstKeyBoard = LoadSpr("exit_inst_keyboard.png", 256.0f, 36.0f);
		spr.exitInstGamepad = LoadSpr("exit_inst_gamepad.png", 256.0f, 36.0f);

		spr.optBg = LoadSpr("opt_bg.png", 1280.0f, 720.0f);
		spr.optDeco = LoadSpr("opt_deco.png", 600.0f, 600.0f);
		spr.optPanel = LoadSpr("opt_panel.png", 960.0f, 480.0f);
		spr.optTitle = LoadSpr("opt_title.png", 420.0f, 90.0f);
		spr.optRow = LoadSpr("opt_row.png", 900.0f, 72.0f);
		spr.optLabel[0] = LoadSpr("opt_label_bgm.png", 300.0f, 56.0f);
		spr.optLabel[1] = LoadSpr("opt_label_se.png", 300.0f, 56.0f);
		spr.optLabel[2] = LoadSpr("opt_label_vibration.png", 300.0f, 56.0f);
		spr.optLabel[3] = LoadSpr("opt_label_fullscreen.png", 300.0f, 56.0f);
		spr.optLabel[4] = LoadSpr("opt_label_back.png", 300.0f, 56.0f);
		spr.optTrack = LoadSpr("opt_slider_track.png", 360.0f, 24.0f);
		spr.optFill = LoadSpr("opt_slider_fill.png", 360.0f, 24.0f);
		spr.optKnob = LoadSpr("opt_knob.png", 40.0f, 40.0f);
		spr.optOff = LoadSpr("opt_toggle_off.png", 140.0f, 56.0f);
		spr.optOn = LoadSpr("opt_toggle_on.png", 140.0f, 56.0f);
		spr.optDigits = LoadSpr("opt_digits.png", 280.0f, 40.0f);
		spr.optHint = LoadSpr("opt_hint.png", 640.0f, 36.0f);
		spr.optHintPad = LoadSpr("opt_hint_pad.png", 640.0f, 36.0f);   // コントローラー接続中のヒント
		spr.tentacleTex = Novice::LoadTexture(kTentacleTex);
	}

	// タイトル画面ぜんぶを1枚の紙として動かすための変換
	struct Sheet {
		float ang = 0.0f;                          // 回転(ラジアン)
		Vector2 off = { 0.0f, 0.0f };              // ずれ
		Vector2 pivot = { 640.0f, 360.0f };        // 回転の軸
	};
	Sheet sheet;

	Vector2 ToSheet(float x, float y) {
		const float dx = x - sheet.pivot.x;
		const float dy = y - sheet.pivot.y;
		const float c = std::cos(sheet.ang);
		const float s = std::sin(sheet.ang);
		return { sheet.pivot.x + dx * c - dy * s + sheet.off.x, sheet.pivot.y + dx * s + dy * c + sheet.off.y };
	}

	// スプライトを中心基準で描く。w,hは画面上の大きさ、angは自分の回転、colorは色付け。
	// 画面シートの変形もかかる
	void DrawSpr(const Spr& s, float cx, float cy, float w, float h, float ang, unsigned int color) {
		const Vector2 p = ToSheet(cx, cy);
		const float t = ang + sheet.ang;
		if (s.handle < 0) {                                      // 画像が無い時は、色付きの四角で代わりに描く
			GameViewport::DrawBox(Round(p.x - w * 0.5f), Round(p.y - h * 0.5f), Round(w), Round(h), t, color, kFillModeSolid);
			return;
		}
		const float c = std::cos(t);
		const float sn = std::sin(t);
		const float hx = w * 0.5f;
		const float hy = h * 0.5f;
		// 頂点の順番は 左上・右上・左下・右下
		const float lx[4] = { -hx, hx, -hx, hx };
		const float ly[4] = { -hy, -hy, hy, hy };
		int vx[4], vy[4];
		for (int i = 0; i < 4; ++i) {
			vx[i] = Round(p.x + lx[i] * c - ly[i] * sn);
			vy[i] = Round(p.y + lx[i] * sn + ly[i] * c);
		}
		GameViewport::DrawQuad(vx[0], vy[0], vx[1], vy[1], vx[2], vy[2], vx[3], vy[3],
			0, 0, static_cast<int>(s.w), static_cast<int>(s.h), s.handle, color);
	}

	// スプライトの一部分(srcXからsrcW幅)を、左端基準・等倍で描く。スライダーの塗りと数字に使う
	void DrawSprPart(const Spr& s, float left, float cy, int srcX, int srcW, unsigned int color) {
		if (srcW <= 0) { return; }
		const int h = static_cast<int>(s.h);
		const Vector2 p = ToSheet(left + srcW * 0.5f, cy);
		const int x0 = Round(p.x - srcW * 0.5f);
		const int y0 = Round(p.y - h * 0.5f);
		if (s.handle < 0) {
			GameViewport::DrawBox(x0, y0, srcW, h, 0.0f, color, kFillModeSolid);
			return;
		}
		GameViewport::DrawQuad(x0, y0, x0 + srcW, y0, x0, y0 + h, x0 + srcW, y0 + h, srcX, 0, srcW, h, s.handle, color);
	}

	// 単色の四角
	void Box(float cx, float cy, float w, float h, float ang, unsigned int color) {
		const Vector2 p = ToSheet(cx, cy);
		GameViewport::DrawBox(Round(p.x - w * 0.5f), Round(p.y - h * 0.5f), Round(w), Round(h), ang + sheet.ang, color, kFillModeSolid);
	}
	void Circle(float cx, float cy, float r, unsigned int color, bool fill = true) {
		const Vector2 p = ToSheet(cx, cy);
		GameViewport::DrawEllipse(Round(p.x), Round(p.y), Round(r), Round(r), 0.0f, color, fill ? kFillModeSolid : kFillModeWireFrame);
	}

	// 白い丸のスプライトに色を付けて描く
	void Bead(float x, float y, float r, unsigned int color) {
		DrawSpr(spr.bead, x, y, r * 2.0f, r * 2.0f, 0.0f, color);
	}

	// 外装の中心から見た位置(lx,ly)を、部品の角度で回した場所
	struct Pose { float x, y, ang, alpha; };
	Vector2 Local(const Pose& p, float lx, float ly) {
		const float c = std::cos(p.ang);
		const float s = std::sin(p.ang);
		return { p.x + lx * c - ly * s, p.y + lx * s + ly * c };
	}


	// 触手の経路:根元 → 杭の接点まで直線 → 杭に渦を巻く
	struct GripPath {
		Vector2 gate, center, tangent;
		float spin, r0, rEntry, tauMax, thetaT, legLen, spiralLen, total;
	};

	void BuildGripPath(const Vector2& gate, const Vector2& center, float spin, GripPath& gp) {
		gp.gate = gate;
		gp.center = center;
		gp.spin = spin;
		gp.r0 = kGripRadius + kGripWireHalf;
		gp.tauMax = kGripTurns * 2.0f * kPi;
		gp.rEntry = gp.r0 + kGripTurns * kGripCoilGap;
		float ux = gate.x - center.x;
		float uy = gate.y - center.y;
		float d = std::sqrt(ux * ux + uy * uy);
		if (d < 0.001f) { ux = 1.0f; uy = 0.0f; d = 0.001f; }
		else { ux /= d; uy /= d; }
		float phi = 0.0f;
		if (d > gp.rEntry) { phi = std::acos(gp.rEntry / d); }
		gp.thetaT = std::atan2(uy, ux) + spin * phi;                      // 接点の角度
		gp.tangent = { center.x + gp.rEntry * std::cos(gp.thetaT), center.y + gp.rEntry * std::sin(gp.thetaT) };
		const float lx = gp.tangent.x - gate.x;
		const float ly = gp.tangent.y - gate.y;
		gp.legLen = std::sqrt(lx * lx + ly * ly);                         // 直線部分の長さ
		gp.spiralLen = gp.tauMax * (gp.rEntry + gp.r0) * 0.5f;            // 渦部分の長さ
		gp.total = gp.legLen + gp.spiralLen;
	}

	// 根元から s(px) 進んだ位置
	Vector2 GripPathPoint(const GripPath& gp, float s) {
		if (s <= gp.legLen) {
			const float t = (gp.legLen > 0.001f) ? s / gp.legLen : 1.0f;
			return { gp.gate.x + (gp.tangent.x - gp.gate.x) * t, gp.gate.y + (gp.tangent.y - gp.gate.y) * t };
		}
		float sp = s - gp.legLen;
		if (sp > gp.spiralLen) { sp = gp.spiralLen; }
		const float a = (gp.rEntry - gp.r0) / (2.0f * gp.tauMax);
		float tau = 0.0f;
		if (a < 0.00001f) { tau = sp / gp.rEntry; }
		else {
			float disc = gp.rEntry * gp.rEntry - 4.0f * a * sp;
			if (disc < 0.0f) { disc = 0.0f; }
			tau = (gp.rEntry - std::sqrt(disc)) / (2.0f * a);
		}
		const float r = gp.rEntry + (gp.r0 - gp.rEntry) * (tau / gp.tauMax);
		const float th = gp.thetaT + gp.spin * tau;
		return { gp.center.x + r * std::cos(th), gp.center.y + r * std::sin(th) };
	}

	// 触手。根元は太く、先へ行くほど細くなり、先端は杭(GP)に巻きつく。
	// root=根元 center=杭(GP)の中心 reach=伸びた割合(0〜1。1で杭に巻ききる)
	// spin=巻く向き(+1 / -1)。触手ごとに固定する
	// looseは「ゆるさ」。
	void Tentacle(Vector2 root, Vector2 center, float reach, float spin, float loose, unsigned int tint, int time) {
		GripPath gp;
		BuildGripPath(root, center, spin, gp);

		const float visLen = gp.total * Clamp01(reach);
		if (visLen < 2.0f) { return; }

		// 96個の点を並べる
		static Vector2 pts[kTentSeg + 1];
		for (int i = 0; i <= kTentSeg; ++i) {
			const float sArc = visLen * static_cast<float>(i) / kTentSeg;
			Vector2 p = GripPathPoint(gp, sArc);
			if (sArc < gp.legLen && gp.legLen > 1.0f) {
				const float u = sArc / gp.legLen;
				const float side = std::sin(u * 6.28318f + time * 0.11f) * std::sin(u * 3.14159f) * 9.0f * loose;
				const float lx = (gp.tangent.x - gp.gate.x) / gp.legLen;
				const float ly = (gp.tangent.y - gp.gate.y) / gp.legLen;
				p.x += -ly * side;
				p.y += lx * side;
			}
			pts[i] = ToSheet(p.x, p.y);                              // 以降は画面上の座標
		}

		if (spr.tentacleTex < 0) {                                   // もし画像が無い時は色付きの丸で代わりに
			for (int i = 0; i <= kTentSeg; i += 3) { GameViewport::DrawEllipse(Round(pts[i].x), Round(pts[i].y), 6, 6, 0.0f, tint, kFillModeSolid); }
			return;
		}

		// 曲線を根元から先端へ kTentStep px ごとに区切る
		static float sampleX[kTentMaxSample];
		static float sampleY[kTentMaxSample];
		int sampleCount = 1;
		sampleX[0] = pts[0].x;
		sampleY[0] = pts[0].y;
		float pathLen = 0.0f;
		float need = kTentStep;
		for (int i = 0; i < kTentSeg; ++i) {
			const float ax = pts[i].x, ay = pts[i].y;
			const float bx = pts[i + 1].x, by = pts[i + 1].y;
			const float segLen = std::sqrt((bx - ax) * (bx - ax) + (by - ay) * (by - ay));
			pathLen += segLen;
			float used = 0.0f;
			while (segLen - used >= need && sampleCount < kTentMaxSample - 2) {
				used += need;
				sampleX[sampleCount] = ax + (bx - ax) * (used / segLen);
				sampleY[sampleCount] = ay + (by - ay) * (used / segLen);
				++sampleCount;
				need = kTentStep;
			}
			need -= segLen - used;
		}
		// 最後の区切りから先端までの端数
		int lastRows = static_cast<int>((kTentStep - need) / kTentPixelScale + 0.5f);
		if (lastRows > kTentStepRows) { lastRows = kTentStepRows; }
		int stepCount = sampleCount - 1;
		if (lastRows >= 1) {
			sampleX[sampleCount] = pts[kTentSeg].x;
			sampleY[sampleCount] = pts[kTentSeg].y;
			++sampleCount;
			++stepCount;
		}

		// 区切りの点ごとの法線(曲線に直角)と太さ(根元から先端へ細くなる)
		static float perpX[kTentMaxSample];
		static float perpY[kTentMaxSample];
		static float halfSrcF[kTentMaxSample];
		for (int n = 0; n < sampleCount; ++n) {
			const int prev = (n > 0) ? n - 1 : 0;
			const int next = (n + 1 < sampleCount) ? n + 1 : sampleCount - 1;
			float vx = sampleX[next] - sampleX[prev];
			float vy = sampleY[next] - sampleY[prev];
			float vl = std::sqrt(vx * vx + vy * vy);
			if (vl < 0.001f) { vx = 1.0f; vy = 0.0f; vl = 1.0f; }
			perpX[n] = -vy / vl;
			perpY[n] = vx / vl;
			float t = (pathLen > 1.0f) ? (n * kTentStep) / pathLen : 1.0f;
			if (t > 1.0f) { t = 1.0f; }
			float h = kTentBaseHalfSrc * (1.0f - t) + kTentTipHalfSrc * t;
			if (h < 1.0f) { h = 1.0f; }
			halfSrcF[n] = h;
		}

		// 区切りごとに、絵を左右2枚の四角形で貼る(太さは絵の真ん中を削って変える)
		for (int n = 0; n < stepCount; ++n) {
			const float wTop = halfSrcF[n] * kTentPixelScale;
			const float wBot = halfSrcF[n + 1] * kTentPixelScale;
			int halfSrc = static_cast<int>((halfSrcF[n] + halfSrcF[n + 1]) * 0.5f + 0.5f);
			if (halfSrc < 1) { halfSrc = 1; }
			const int srcHalfW = halfSrc * kTentPixelScale;
			const int srcY = (n * kTentStepRows * kTentPixelScale) % kTentSpriteH;
			int rows = kTentStepRows;
			if (n == stepCount - 1 && lastRows >= 1) { rows = lastRows; }
			const int srcRows = rows * kTentPixelScale;
			const float cx0 = sampleX[n], cy0 = sampleY[n];
			const float cx1 = sampleX[n + 1], cy1 = sampleY[n + 1];
			GameViewport::DrawQuad(                                        // 左半分
				Round(cx0 - perpX[n] * wTop), Round(cy0 - perpY[n] * wTop), Round(cx0), Round(cy0),
				Round(cx1 - perpX[n + 1] * wBot), Round(cy1 - perpY[n + 1] * wBot), Round(cx1), Round(cy1),
				0, srcY, srcHalfW, srcRows, spr.tentacleTex, tint);
			GameViewport::DrawQuad(                                        // 右半分
				Round(cx0), Round(cy0), Round(cx0 + perpX[n] * wTop), Round(cy0 + perpY[n] * wTop),
				Round(cx1), Round(cy1), Round(cx1 + perpX[n + 1] * wBot), Round(cy1 + perpY[n + 1] * wBot),
				kTentSpriteW - srcHalfW, srcY, srcHalfW, srcRows, spr.tentacleTex, tint);
		}
	}

	// グリップポイント。spinで回る。colorで色が付く
	void GripPoint(float x, float y, float r, unsigned int color, float spin, float alpha) {
		const float size = r * 4.0f;                             // 画像の中の輪の半径が、全体の約0.31倍
		DrawSpr(spr.gp, x, y, size, size, spin, Alpha(color, alpha));
	}

	// 状態
	enum class Phase { Intro, Menu, Pick, Done, Option, Return };   // Option=設定画面 / Return=設定画面からタイトルへ画面が戻ってくる

	Phase phase = Phase::Intro;
	int frame = 0;                       // タイトルに入ってからの経過
	int introT = 0, menuT = 0, pickT = 0;   // 各場面の経過
	int fadeInT = 0;                     // 最初の暗転フェードの経過
	int selected = 0;                    // 今選んでいる板(0=START 1=OPENING 2=OPTION)
	int chosen = 0;                      // 決定した板
	float flash = 0.0f;                  // 白い閃光(0〜1。画面が外れる瞬間だけ光る)
	int optRow = 0;                      // オプション画面で選んでいる行
	int optT = 0;                        // オプション画面を開いてからの経過
	int returnT = 0;                     // 画面が戻ってくる演出の経過
	float optDisp[2] = { 10.0f, 10.0f }; // スライダーの見た目の値(目標へなめらかに追いかける)
	float optToggle[2] = { 1.0f, 0.0f }; // スイッチの見た目(0=OFF 1=ON)
	float swingTheta[kPlateCount] = {};        // 板の揺れの角度(ラジアン。0がまっすぐ)
	float swingOmega[kPlateCount] = {};        // 板の揺れの速さ
	float swingPivotX[kPlateCount] = {};       // 1フレーム前のGPのx
	float swingPivotVel[kPlateCount] = {};     // 1フレーム前のGPの速さ

	// 決定した板を引っぱる向き(触手がいる方向)。START=左から / OPENING=上から / OPTION=右から
	bool PickFromTop() { return chosen == kChoiceOpening; }
	Vector2 PickVec() {
		if (PickFromTop()) { return { 0.0f, -1.0f }; }
		return { (chosen == kChoiceOption) ? 1.0f : -1.0f, 0.0f };
	}

	void ResetSwing(int t);              // 下で定義(板の揺れを止まった状態に戻す)

	void StartMenu(bool skip) {
		phase = Phase::Menu;
		menuT = 0;
		if (skip) {                      // 演出を飛ばした時は、最初から選べる状態にする
			introT = kMenuStart;
			menuT = 100;
		}
		ResetSwing(menuT);
	}

	// 位置の計算
	// 外装iの定位置のx。文字と同じ位置
	float PieceHomeX(int i) { return kTitleX + (i - (kLogoCount - 1) * 0.5f) * kLogoAdvance; }

	// 外装iの今の位置。下ろされてきて、定位置で、時間が来たら剥がれて飛んでいく
	Pose PiecePose(int i) {
		Pose p = { PieceHomeX(i), kTitleY, 0.0f, 1.0f };
		const float drop = Clamp01(static_cast<float>(introT) / kDropLen);
		p.y -= 520.0f * (1.0f - EaseOutBack(drop));              // 上から下ろす(行き過ぎて戻る)
		p.ang = std::sin(introT * 0.15f + i) * 0.02f * (1.0f - drop);   // 下ろされる間の小さなゆれ
		const int rip = introT - (kRipStart + i * kRipGap);
		if (rip >= 0) {
			const float e = EaseIn(static_cast<float>(rip) / kRipLen);
			const float side = (i - (kLogoCount - 1) * 0.5f) / ((kLogoCount - 1) * 0.5f);   // 左端=-1 中央=0 右端=+1
			p.x += side * e * 260.0f;
			p.y -= e * 1100.0f;
			p.ang = (side == 0.0f ? 0.25f : side * 0.9f) * e;     // 左の文字は左へ、右の文字は右へ傾いて飛ぶ
		}
		return p;
	}

	// 引っこ抜かれた時の動き。さっと引っぱられて(0→1)、ゆっくり戻る(1→0)。ripは剥がれてからのフレーム
	float KickCurve(int rip) {
		if (rip < 0) { return 0.0f; }
		if (rip < kKickOut) { return EaseOutCubic(static_cast<float>(rip) / kKickOut); }
		const float u = Clamp01(static_cast<float>(rip - kKickOut) / kKickBack);
		return 1.0f - u * u * (3.0f - 2.0f * u);
	}

	// 文字iの今の位置。外装が引っこ抜かれた時に、その方向へ少し引っぱられて、初期位置に戻る
	Pose LogoPose(int i) {
		Pose p = { PieceHomeX(i), kTitleY, 0.0f, 1.0f };
		if (phase != Phase::Intro) { return p; }

		// 1. 外装と同じタイミングで上から降りてきて、定位置(kTitleY)にとどまる
		const float drop = Clamp01(static_cast<float>(introT) / kDropLen);
		p.y -= 520.0f * (1.0f - EaseOutBack(drop));
		p.ang = std::sin(introT * 0.15f + i) * 0.02f * (1.0f - drop);

		// 2. 外装が剥がれる時の反動
		const float k = KickCurve(introT - (kRipStart + i * kRipGap));
		const float side = (i - (kLogoCount - 1) * 0.5f) / ((kLogoCount - 1) * 0.5f);   // 左端=-1 中央=0 右端=+1
		p.x += side * kKickSideRatio * kKickDist * k;            // 外装が飛んでいく方向(上と、左右の文字は少し外側)
		p.y -= kKickDist * k;
		p.ang = side * kKickTilt * k;
		return p;
	}

	// 画面が外れた瞬間にバラバラに散る部品(文字と下線)。vx,vy=最初の勢い(px/フレーム) spin=回る速さ(ラジアン/フレーム)
	struct Scatter { float vx, vy, spin; };
	const Scatter kLogoScatter[kLogoCount] = {
		{ -15.0f, -16.0f, -0.22f },
		{  -8.0f, -20.0f,  0.30f },
		{   2.0f, -13.0f, -0.12f },
		{   9.0f, -19.0f,  0.26f },
		{  16.0f, -15.0f, -0.30f },
	};
	const Scatter kLineScatter[2] = {                            // 下線の左半分・右半分
		{ -11.0f, -14.0f, -0.18f },
		{  12.0f, -17.0f,  0.22f },
	};

	// 散る部品の今の位置。画面が外れた瞬間の位置(homeX,homeY)から、勢いよく飛び出して、重みで落ちる
	Pose ScatterPose(float homeX, float homeY, const Scatter& sc) {
		const Vector2 pull = PickVec();
		const float u = (phase == Phase::Done) ? 200.0f : static_cast<float>(pickT - kPickGrab);
		Pose p;
		p.x = homeX + pull.x * 14.0f + sc.vx * u;                // 14pxは、外れた瞬間の画面のずれ分
		p.y = homeY + pull.y * 14.0f + sc.vy * u + 0.5f * kFallGravity * u * u;
		p.ang = sc.spin * u;
		p.alpha = 1.0f;
		return p;
	}

	// 板iのGP(ぶら下がる点)のx。左右の板は横から、行き過ぎてから戻るイージングで入ってくる
	float PlatePivotX(int i, int t) {
		if (i == kChoiceOpening) { return kPlateX[i]; }          // 中央の板は下から上がるので、横には動かない
		const float dir = (i == kChoiceStart) ? -1.0f : 1.0f;    // 板のいる側(左=-1 右=+1)
		const float u = Clamp01((t - (i == kChoiceStart ? 0 : 14)) / 44.0f);
		return kPlateX[i] + dir * (1.0f - EaseOutBack(u)) * kPlateSlide;
	}

	// 中央の板が下から上がってくる分のずれ
	float PlateRiseY(int i, int t) {
		if (i != kChoiceOpening) { return 0.0f; }
		return (1.0f - EaseOutBack(Clamp01((t - 6) / 44.0f))) * kPlateRise;
	}

	// 揺れを止まった状態に戻す(tはその時のmenuT)
	void ResetSwing(int t) {
		for (int i = 0; i < kPlateCount; ++i) {
			swingTheta[i] = 0.0f;
			swingOmega[i] = 0.0f;
			swingPivotX[i] = PlatePivotX(i, t);
			swingPivotVel[i] = 0.0f;
		}
	}

	// GPの加速に引っぱられて板が振り子。(止まる時の勢いで揺れる)
	void UpdateSwing() {
		if (phase == Phase::Menu && menuT == 36) { swingOmega[kChoiceOpening] += 0.035f; }   // 中央の板は着いた勢いで軽く揺らす
		for (int i = 0; i < kPlateCount; ++i) {
			const float px = PlatePivotX(i, menuT);
			const float vel = px - swingPivotX[i];
			float acc = vel - swingPivotVel[i];
			if (acc > kSwingMaxAcc) { acc = kSwingMaxAcc; }
			if (acc < -kSwingMaxAcc) { acc = -kSwingMaxAcc; }
			if (std::fabs(px - kPlateX[i]) < 750.0f) {  // 画面に入ってから揺らす
				swingOmega[i] += -kSwingW0 * kSwingW0 * std::sin(swingTheta[i])
					+ kSwingGain * acc / kHangLen * std::cos(swingTheta[i])
					- kSwingDamp * swingOmega[i];
				swingTheta[i] += swingOmega[i];
				if (swingTheta[i] > 1.0f) { swingTheta[i] = 1.0f; }
				if (swingTheta[i] < -1.0f) { swingTheta[i] = -1.0f; }
			}
			else {
				swingTheta[i] = 0.0f;
				swingOmega[i] = 0.0f;
			}
			swingPivotX[i] = px;
			swingPivotVel[i] = vel;
		}
	}

	// 選択肢の板iの今の位置。GPからぶら下がって、揺れる
	Pose PlatePose(int i) {
		const Vector2 pull = PickVec();                          // 引っぱられる向き(選ばれた板だけが使う)
		const float theta = swingTheta[i];
		Pose p = { PlatePivotX(i, menuT) - kHangLen * std::sin(theta),
			kPlateY - kHangLen + kHangLen * std::cos(theta) + PlateRiseY(i, menuT), theta, 1.0f };
		if (phase == Phase::Pick || phase == Phase::Done) {
			if (i == chosen) {                                   // 掴まれた板は、触手のほうへ引っぱられて、最後に引き剥がされる
				const float strain = Clamp01(static_cast<float>(pickT - kPickReach) / (kPickGrab - kPickReach));
				p.x += pull.x * 10.0f * strain * strain;         // 引っぱられて、少し触手のほうへ寄る
				p.y += pull.y * 10.0f * strain * strain;
				const int rip = pickT - kPickGrab;
				if (rip > 0) {
					const float v = Clamp01(static_cast<float>(rip) / kPickPullLen);
					const float e = v * v;                           // 立ち上がりを速く(外れた瞬間にバッと飛ぶ)
					if (PickFromTop()) {                             // 上へ持っていかれる
						p.y -= e * 900.0f;
						p.ang += e * 0.5f;
					}
					else {
						p.x += pull.x * e * 1300.0f;
						p.y -= e * 220.0f;
						p.ang += pull.x * e * 1.1f;
					}
				}
			}
			else {                                             // 選ばれなかった板は消える
				const float v = Clamp01(pickT / 30.0f);
				p.alpha = 1.0f - v;
				p.y += EaseIn(v) * 40.0f;
			}
		}
		return p;
	}


	// オプション画面の操作
	// スライダーとスイッチの見た目を、設定の値へなめらかに近づける(snap=trueで即座に合わせる)
	void SyncOptionAnim(bool snap) {
		const float vol[2] = { static_cast<float>(GetBgmVolumeStep()), static_cast<float>(GetSeVolumeStep()) };
		const float tog[2] = { GetVibrationEnabled() ? 1.0f : 0.0f, GetFullscreen() ? 1.0f : 0.0f };
		for (int i = 0; i < 2; ++i) {
			optDisp[i] = snap ? vol[i] : optDisp[i] + (vol[i] - optDisp[i]) * 0.3f;
			optToggle[i] = snap ? tog[i] : optToggle[i] + (tog[i] - optToggle[i]) * 0.25f;
		}
	}

	// 画面が外れ終わったら、奥にあった設定画面で操作できるようにする
	void StartOption() {
		phase = Phase::Option;
		optT = 0;
		optRow = 0;
		SyncOptionAnim(true);
	}

	// 設定を保存して、引きはがした画面を戻す
	void CloseOption() {
		SaveSettings();
		PlaySe(SeType::Cancel);
		selected = kChoiceOption;
		phase = Phase::Return;
		returnT = 0;
		menuT = 100;                     // 板は出きった状態
		ResetSwing(menuT);
	}

	void UpdateOption() {
		++optT;
		if (optT < kOptOpenGuard) { return; }

		if (CheckInputAction(InputAction::SelectUp)) {
			optRow = (optRow + kOptRows - 1) % kOptRows;
			PlaySe(SeType::MoveCursor);
		}
		if (CheckInputAction(InputAction::SelectDown)) {
			optRow = (optRow + 1) % kOptRows;
			PlaySe(SeType::MoveCursor);
		}

		int dir = 0;                     // 左右の入力(-1 / +1)
		if (CheckInputAction(InputAction::SelectLeft)) { dir = -1; }
		else if (CheckInputAction(InputAction::SelectRight)) { dir = 1; }
		const bool decide = CheckInputAction(InputAction::Confirm);

		switch (optRow) {
		case 0: {                        // BGM音量
			const int now = GetBgmVolumeStep();
			if (dir != 0) {
				SetBgmVolumeStep(now + dir);
				if (GetBgmVolumeStep() != now) { PlaySe(SeType::MoveCursor); }
			}
			break;
		}
		case 1: {                        // SE音量(変えた音量で、確認用のSEが鳴る)
			const int now = GetSeVolumeStep();
			if (dir != 0) {
				SetSeVolumeStep(now + dir);
				if (GetSeVolumeStep() != now) { PlaySe(SeType::MoveCursor); }
			}
			break;
		}
		case 2: {                        // 振動
			if (dir != 0 || decide) {
				const bool on = (dir != 0) ? (dir > 0) : !GetVibrationEnabled();
				if (on != GetVibrationEnabled()) {
					SetVibrationEnabled(on);
					PlaySe(SeType::Confirm);
					if (on) { StartVibration(0.7f, kVibTestFrames); }   // ONにした瞬間、試しに震わせる
				}
			}
			break;
		}
		case 3: {                        // フルスクリーン
			if (dir != 0 || decide) {
				const bool on = (dir != 0) ? (dir > 0) : !GetFullscreen();
				if (on != GetFullscreen()) {
					SetFullscreen(on);
					PlaySe(SeType::Confirm);
				}
			}
			break;
		}
		case 4: {                        // BACK
			if (decide) { CloseOption(); return; }
			break;
		}
		}
		if (CheckInputAction(InputAction::Cancel)) { CloseOption(); }
	}

	// 更新
	void UpdateImpl() {
		++frame;
		++fadeInT;
		flash *= 0.84f;
		const bool canInput = (GetNowModeFade() == ModeFade::Standby);

		switch (phase) {
		case Phase::Intro: {
			if (fadeInT >= kFadeInIntroStart) { ++introT; }   // フェードが進んでから外装を降ろす
			// 演出中にもう一度ボタンを押したら、メニューまで飛ばす
			if (canInput && CheckInputAction(InputAction::Confirm)) { StartMenu(true); }
			else if (introT >= kMenuStart) { StartMenu(false); }
			break;
		}
		case Phase::Menu: {
			++menuT;
			if (menuT >= kMenuReady && canInput) {
				if (CheckInputAction(InputAction::SelectLeft)) {
					if (selected > 0) { --selected; }

					PlaySe(SeType::MoveCursor);

				}
				if (CheckInputAction(InputAction::SelectRight)) {
					if (selected < kPlateCount - 1) { ++selected; }

					PlaySe(SeType::MoveCursor);
				}
				if (CheckInputAction(InputAction::Confirm)) {
					chosen = selected;
					phase = Phase::Pick;
					pickT = 0;
					if (chosen == kChoiceStart) {
						PlaySe(SeType::GameStartJingle);
						ChangeModeBgmFade(ModeBgmFade::FadeOut, 0.012f);   // ゲームスタート: BGMをフェードアウト(約1.4秒)
					}
					else if (chosen == kChoiceOpening) {
						PlaySe(SeType::Confirm);
						ChangeModeBgmFade(ModeBgmFade::FadeOut, 0.012f);   // OPENING: OPの曲に替えるのでフェードアウト
					}
					else {
						PlaySe(SeType::Confirm);                           // OPTION: BGMは流したまま
						optRow = 0;
					}
				}
			}
			break;
		}
		case Phase::Pick: {
			++pickT;
			if (pickT == kPickGrab) { flash = 0.6f; }            // 板が引き剥がされて、画面ぜんぶが外れた瞬間
			if (pickT >= kPickEnd) {                             // 画面が落ちきったら、既存のフェードで次のシーンへ
				if (chosen == kChoiceOption) {
					if (pickT >= kPickOptionStart) { StartOption(); }   // 外れたものが画面外へ出きるまで、そのまま描き続ける
				}
				else {
					phase = Phase::Done;
					ChangeModeFade(ModeFade::FadeOut);
					Story::RequestOpening(chosen == kChoiceOpening);
					ChangeFadeTarget(FadeTarget::Story);   // START: チュートリアル → Play / OPENING: OP → タイトル
				}
			}
			break;
		}
		case Phase::Option:
			UpdateOption();
			break;
		case Phase::Return: {
			++returnT;
			++menuT;
			if (returnT >= kReturnLen) { phase = Phase::Menu; }
			break;
		}
		case Phase::Done:
			break;
		}
		if (phase != Phase::Intro) { UpdateSwing(); }          // 板のハンガー揺れ
		SyncOptionAnim(false);

		//ゲーム終了処理
		if (phase == Phase::Menu && GetNowModeFade() == ModeFade::Standby) {
			if (CheckInputAction(InputAction::Pause)) {
				ChangeFadeTarget(FadeTarget::Exit);
				ChangeModeFade(ModeFade::FadeOut);

				PlaySe(SeType::Cancel);
			}
		}

	}

	// 描画(パーツごと)
	// 画面シート(背景)の変形を決める(ふだんは動かない。板を引き剥がした瞬間、背景が外れて落ちる。文字は別にバラバラに散る)
	void ApplySheet() {
		sheet = Sheet();
		const Vector2 pull = PickVec();                          // 触手のいる方向
		if (phase == Phase::Done || (phase == Phase::Pick && pickT >= kPickGrab)) {
			// 外れたら触手のほうへ少し飛び出し、あとは重みで落ちる(回りながら加速して、画面の下へ消える)
			const float u = (phase == Phase::Done) ? 200.0f : static_cast<float>(pickT - kPickGrab);
			if (PickFromTop()) {                                 // 上から引かれた時は持ち上がってから落ちる
				sheet.off = { 0.0f, -14.0f - 9.0f * u + 0.5f * kFallGravity * u * u };
				sheet.ang = 0.0015f * u + 0.00008f * u * u;
			}
			else {
				sheet.off = { pull.x * (14.0f + 6.0f * u), -6.0f * u + 0.5f * kFallGravity * u * u };
				sheet.ang = -pull.x * (0.008f * u + 0.00025f * u * u);  // GPのあった側が浮いて、反対側が下がる(回りすぎない程度)
			}
		}
		else if (phase == Phase::Pick && pickT >= kPickReach) {
			// 触手が板のGPを掴んで引っぱる間:画面ぜんぶが触手の側へ引かれて、ガタガタ震える(外れそうな感じ)
			const float p = Clamp01(static_cast<float>(pickT - kPickReach) / (kPickGrab - kPickReach));
			sheet.off = { pull.x * 14.0f * p * p + std::sin(pickT * 2.6f) * 3.0f * p, pull.y * 14.0f * p * p + std::sin(pickT * 3.1f + 1.0f) * 2.0f * p };
		}
		else if (phase == Phase::Return) {
			// 設定画面から、引きはがした画面が上から戻ってくる(行き過ぎずにすっと落ち着く)
			const float u = Clamp01(static_cast<float>(returnT) / kReturnLen);
			sheet.off = { 0.0f, -760.0f * (1.0f - EaseOutCubic(u)) };
		}
	}

	// 外装が外れたあとに見える真っ黒な画面
	void DrawOptionScreen();                                     // 下で定義
	void DrawBackdrop() {
		if (chosen == kChoiceOption) { DrawOptionScreen(); return; }   // OPTIONを選んだ時は、外れた奥に設定画面がある
		GameViewport::FillRect(0, 0, 1280, 720, BLACK);
	}

	// 画面の背景
	void DrawSheetBackground() {
		DrawSpr(spr.bgTitle, 640.0f, 360.0f, kScreenW, kScreenH, 0.0f, kWhite);
		// ふちのやつ
		const unsigned int edge = Alpha(kWhite, 0.14f);
		Box(640.0f, 14.0f, 1252.0f, 2.0f, 0.0f, edge);
		Box(640.0f, 706.0f, 1252.0f, 2.0f, 0.0f, edge);
		Box(14.0f, 360.0f, 2.0f, 692.0f, 0.0f, edge);
		Box(1266.0f, 360.0f, 2.0f, 692.0f, 0.0f, edge);
	}

	const float kUnderlineY = kTitleY + kLogoSize * 0.5f + 14.0f;

	// 下線の長さ(剥がれきったあとにすっと伸びる)
	float UnderlineLen() {
		if (phase != Phase::Intro) { return 760.0f; }
		return 760.0f * EaseOutCubic((introT - (kRipStart + kRipGap * (kLogoCount - 1) + 10)) / 40.0f);
	}

	// 本タイトル。1文字ずつ(ハ→ガ→シ→タ→コ)。剥がされた文字は、引っこ抜かれた方向へ少し寄って、初期位置に戻る
	void DrawTitleLogo() {
		for (int i = 0; i < kLogoCount; ++i) {
			const Pose p = LogoPose(i);
			DrawSpr(spr.logo[i], p.x, p.y, kLogoSize, kLogoSize, p.ang, kWhite);
		}
		const float line = UnderlineLen();
		if (line > 1.0f) {
			Box(kTitleX - line * 0.25f, kUnderlineY, line * 0.5f, 4.0f, 0.0f, kPink);
			Box(kTitleX + line * 0.25f, kUnderlineY, line * 0.5f, 4.0f, 0.0f, kMint);
		}
	}

	// 画面が外れた後の本タイトル。文字と下線がバラバラに散って落ちる(背景とは別の動きなので、シートの外に描く)
	void DrawScatterTitle() {
		for (int i = 0; i < kLogoCount; ++i) {
			const Pose p = ScatterPose(PieceHomeX(i), kTitleY, kLogoScatter[i]);
			DrawSpr(spr.logo[i], p.x, p.y, kLogoSize, kLogoSize, p.ang, kWhite);
		}
		const float line = 760.0f;
		const Pose l = ScatterPose(kTitleX - line * 0.25f, kUnderlineY, kLineScatter[0]);
		const Pose r = ScatterPose(kTitleX + line * 0.25f, kUnderlineY, kLineScatter[1]);
		Box(l.x, l.y, line * 0.5f, 4.0f, l.ang, kPink);
		Box(r.x, r.y, line * 0.5f, 4.0f, r.ang, kMint);
	}

	// 外装1枚(上にGPがある)
	void DrawPiece(const Pose& p, unsigned int color) {
		DrawSpr(spr.armor, p.x, p.y, kPieceW, kPieceH, p.ang, kWhite);
		const Vector2 g = Local(p, 0.0f, -kPieceH * 0.5f - 6.0f);
		GripPoint(g.x, g.y, 15.0f, color, frame * 0.05f, 1.0f);
	}

	// 外装5枚と、それを掴む触手5本
	void DrawArmor() {
		if (phase != Phase::Intro) { return; }
		for (int i = 0; i < kLogoCount; ++i) { DrawPiece(PiecePose(i), (i % 2 == 0) ? kPink : kMint); }
		for (int i = 0; i < kLogoCount; ++i) {
			const unsigned int tint = (i % 2 == 0) ? kPink : kMint;
			const Pose p = PiecePose(i);
			const Vector2 gp = Local(p, 0.0f, -kPieceH * 0.5f - 6.0f);
			if (gp.y < -250.0f) { continue; }
			const bool pulling = (introT >= kRipStart + i * kRipGap - 10);
			const Vector2 root = { PieceHomeX(i) + std::sin(i * 2.1f) * 18.0f, -60.0f };
			Tentacle(root, gp, 1.0f, (i % 2 == 0) ? 1.0f : -1.0f, pulling ? 0.3f : 1.0f, tint, frame);   // 常に杭まで届いて巻きついている
		}
	}

	// 選択肢の板。位置pは呼ぶ側が決める
	void DrawPlate(int i, const Pose& p) {
		if (p.alpha <= 0.01f) { return; }
		const bool sel = ((phase == Phase::Menu || phase == Phase::Return) && i == selected) || ((phase == Phase::Pick || phase == Phase::Done) && i == chosen);
		const unsigned int col = kModeColor[i];
		const float pulse = sel ? 0.5f + 0.5f * std::sin(frame * 0.12f) : 0.0f;
		const float a = p.alpha;

		Box(p.x + 6.0f, p.y + 8.0f, kPlateW, kPlateH, p.ang, Alpha(0x00000066, a));            // 影
		if (sel) { Box(p.x, p.y, kPlateW + 18.0f + pulse * 8.0f, kPlateH + 18.0f + pulse * 8.0f, p.ang, Alpha(col, 0.28f * a)); }   // 光
		const float scale = 1.0f + 0.03f * pulse;                                              // 選択中は、ゆっくり膨らむ
		DrawSpr(spr.plate[i], p.x, p.y, kPlateW * scale, kPlateH * scale, p.ang, Alpha(sel ? kWhite : 0x8A93B0FF, a));

		const Vector2 g = Local(p, 0.0f, -kHangLen);                                            // GP
		GripPoint(g.x, g.y, 13.0f, col, frame * (sel ? 0.10f : 0.03f), a);
	}

	// 選んだ側の画面端(OPENINGは上)から伸びて、板のGPを掴んで引っぱり、引き剥がす触手。gpは板のGPの画面上の位置
	void DrawPickTentacle(const Vector2& gp) {
		if (phase != Phase::Pick) { return; }
		const bool fromLeft = PickVec().x < 0.0f;
		Vector2 root = { fromLeft ? -80.0f : kScreenW + 80.0f, kPlateY - kHangLen + 60.0f };
		if (PickFromTop()) { root = { kPlateX[kChoiceOpening] + 70.0f, -80.0f }; }   // 上から。まっすぐすぎないよう少し右にずらす
		const float reach = EaseOutCubic(static_cast<float>(pickT) / kPickReach);
		const float strain = Clamp01(static_cast<float>(pickT - kPickReach) / (kPickGrab - kPickReach));
		const float loose = pickT < kPickReach ? 1.0f : (pickT < kPickGrab ? 1.0f - 0.8f * strain : 0.5f);   // 引っぱるほど張る
		const unsigned int tint = (fromLeft || PickFromTop()) ? kPink : kMint;
		Tentacle(root, gp, reach, fromLeft ? 1.0f : -1.0f, loose, tint, frame);   // 右から来たら緑、左と上はピンク
	}

	// 衝撃の閃光と、最初の暗転(どの画面にも一番上にかぶせる)
	void DrawOverlays() {
		if (flash > 0.02f) {
			GameViewport::FillRect(0, 0, 1280, 720, Alpha(kWhite, flash * 0.6f));
		}
		if (fadeInT < kFadeInHold + kFadeInLen) {
			const float t = Clamp01(static_cast<float>(fadeInT - kFadeInHold) / kFadeInLen);
			const float a = 1.0f - t * t * (3.0f - 2.0f * t);   // なめらかに明るくなる
			GameViewport::FillRect(0, 0, 1280, 720, Alpha(0x000000FF, a));
		}
	}

	// 数字を右端そろえで描く(opt_digits.png)
	void DrawDigits(int value, float rightX, float cy, unsigned int color) {
		const std::string s = std::to_string(value < 0 ? 0 : value);
		const float left = rightX - static_cast<float>(s.size()) * kDigitW;
		for (size_t k = 0; k < s.size(); ++k) {
			DrawSprPart(spr.optDigits, left + static_cast<float>(k) * kDigitW, cy, (s[k] - '0') * kDigitW, kDigitW, color);
		}
	}

	// 設定画面。引きはがされた画面の奥に最初からあるもの(外れる前から描かれている)
	void DrawOptionScreen() {
		const bool active = (phase == Phase::Option);
		DrawSpr(spr.optBg, 640.0f, 360.0f, kScreenW, kScreenH, 0.0f, kWhite);
		DrawSpr(spr.optDeco, 1130.0f, 130.0f, 560.0f, 560.0f, frame * 0.004f, Alpha(kWhite, 0.55f));    // ゆっくり回る飾り
		DrawSpr(spr.optDeco, 130.0f, 640.0f, 440.0f, 440.0f, -frame * 0.006f, Alpha(kWhite, 0.40f));

		DrawSpr(spr.optTitle, 640.0f, 92.0f, 420.0f, 90.0f, 0.0f, kWhite);
		Box(640.0f - 95.0f, 146.0f, 190.0f, 4.0f, 0.0f, kPink);                                         // タイトルと同じピンク/ミントの下線
		Box(640.0f + 95.0f, 146.0f, 190.0f, 4.0f, 0.0f, kMint);
		DrawSpr(spr.optPanel, 640.0f, kOptPanelY, 960.0f, 480.0f, 0.0f, kWhite);

		for (int r = 0; r < kOptRows; ++r) {
			const bool sel = (r == optRow);
			const float y = kOptRowY[r];
			const unsigned int accent = kOptAccent[r];
			const float pulse = sel ? 0.5f + 0.5f * std::sin(frame * 0.12f) : 0.0f;

			DrawSpr(spr.optRow, 640.0f, y, kOptRowW, kOptRowH, 0.0f, Alpha(kWhite, sel ? 0.75f + 0.25f * pulse : 0.28f));
			if (sel) { Box(640.0f - kOptRowW * 0.5f + 3.0f, y, 6.0f, kOptRowH - 14.0f, 0.0f, accent); }   // 左のアクセント線

			const unsigned int labelCol = sel ? kWhite : 0x9AA0B8FF;
			if (r == 4) {                                                                                // BACKは中央
				DrawSpr(spr.optLabel[r], 640.0f, y, 300.0f, 56.0f, 0.0f, labelCol);
				if (sel) { GripPoint(640.0f - 130.0f, y, 13.0f, accent, frame * 0.10f, 1.0f); }
				continue;
			}
			DrawSpr(spr.optLabel[r], kOptLabelX, y, 300.0f, 56.0f, 0.0f, labelCol);
			if (sel) { GripPoint(kOptCursorX, y, 13.0f, accent, frame * 0.10f, 1.0f); }                  // カーソルは、ゲーム中のGP

			if (r < 2) {                                                                                 // スライダー(BGM / SE)
				const float v = Clamp01(optDisp[r] / kVolumeStepMax);
				const float left = kOptCtrlX - kSliderW * 0.5f;
				const int fillW = static_cast<int>(kSliderW * v + 0.5f);
				DrawSpr(spr.optTrack, kOptCtrlX, y, kSliderW, 24.0f, 0.0f, kWhite);
				DrawSprPart(spr.optFill, left, y, 0, fillW, sel ? accent : Alpha(accent, 0.55f));
				const float knob = kKnobSize * (1.0f + 0.15f * pulse);
				DrawSpr(spr.optKnob, left + kSliderW * v, y, knob, knob, 0.0f, kWhite);
				DrawDigits(Round(optDisp[r] * 10.0f), kOptDigitRight, y, sel ? kWhite : 0x9AA0B8FF);
			}
			else {                                                                                     // スイッチ(VIBRATION / FULLSCREEN)
				const float on = Clamp01(optToggle[r - 2]);
				DrawSpr(spr.optOff, kOptCtrlX, y, 140.0f, 56.0f, 0.0f, Alpha(kWhite, 1.0f - on));
				DrawSpr(spr.optOn, kOptCtrlX, y, 140.0f, 56.0f, 0.0f, Alpha(sel ? accent : kWhite, on));
			}
		}

		if (active && optT >= kOptOpenGuard) {                                                           // 操作のヒント
			DrawSpr(GetIsConnectGamePad() ? spr.optHintPad : spr.optHint, 640.0f, 682.0f, 640.0f, 36.0f, 0.0f, Alpha(kWhite, 0.6f + 0.4f * std::sin(frame * 0.08f)));
		}
	}

}  // namespace(衝突しないように)

//関数
void InitTitle(void) {
	LoadSprites();
	PlayBgmFade(BgmType::Title);
	phase = Phase::Intro;
	frame = 0;
	introT = menuT = pickT = 0;
	fadeInT = 0;
	selected = 0;
	chosen = 0;
	flash = 0.0f;
	optRow = 0;
	optT = 0;
	returnT = 0;
	SyncOptionAnim(true);
	ResetSwing(0);
	sheet = Sheet();
}

void UpdateTitle(void) {
	UpdateImpl();
}

void DrawTitle(void) {
	sheet = Sheet();
	if (phase == Phase::Option) {                      // 画面が外れたあと。奥にあった設定画面だけを描く
		DrawOptionScreen();
		DrawOverlays();
		return;
	}
	const Vector2 pull = PickVec();
	// 板が引き剥がされて、画面ぜんぶ(外装)が外れたあとか
	const bool released = (phase == Phase::Pick && pickT >= kPickGrab) || phase == Phase::Done;
	const bool lifted = released || phase == Phase::Return;   // 画面が浮いている(外れて落ちる / 戻ってくる)
	if (lifted || (phase == Phase::Pick && pickT >= kPickReach)) { DrawBackdrop(); }   // 外れた先の画面(STARTなら真っ黒 / OPTIONなら設定画面)

	ApplySheet();                                      // ここから先は、すべてシートの上に描く
	if (lifted) {                                     // 影(浮いている感じ)
		const Vector2 keep = sheet.off;
		sheet.off = { keep.x + 16.0f, keep.y + 18.0f };
		Box(640.0f, 360.0f, 1280.0f, 720.0f, 0.0f, 0x00000077);
		sheet.off = keep;
	}
	DrawSheetBackground();
	if (!released/* && (phase != Phase::Intro || introT >= kRipStart)*/) { DrawTitleLogo(); }
	DrawArmor();
	Vector2 gpOnScreen = { 0.0f, 0.0f };               // 引っぱられている板のGPの、画面上の位置
	if (phase == Phase::Menu || phase == Phase::Return || (phase == Phase::Pick && !released)) {
		for (int i = 0; i < kPlateCount; ++i) { DrawPlate(i, PlatePose(i)); }   // 外れるまでは、板もシートの上にある
		if (phase == Phase::Pick) {
			const Pose p = PlatePose(chosen);
			const Vector2 g = Local(p, 0.0f, -kHangLen);
			gpOnScreen = ToSheet(g.x, g.y);            // 紙と一緒に震えているGPの位置
		}
		if (phase == Phase::Menu && menuT >= kMenuReady) {          // 操作のヒント(ゆっくり点滅)
			DrawSpr(GetIsConnectGamePad() ? spr.hintPad : spr.hint, 640.0f, 660.0f, 460.0f, 36.0f, 0.0f, Alpha(kWhite, 0.5f + 0.5f * std::sin(frame * 0.08f)));
			DrawSpr(GetIsConnectGamePad() ? spr.exitInstGamepad : spr.exitInstKeyBoard, 120.0f, 40.0f, 256.0f, 36.0f, 0.0f, Alpha(kWhite, 0.5f + 0.5f * std::sin(frame * 0.08f)));
		}
	}

	sheet = Sheet();                                   // ここから先はシートの外(画面に直接)
	if (released) { DrawScatterTitle(); }               // 文字と下線は、背景とは別にバラバラに散る
	if (phase == Phase::Pick) {
		if (released) {                                // 板はシートから離れて、触手に持っていかれる
			Pose p = PlatePose(chosen);
			p.x += pull.x * 14.0f;                     // 外れた瞬間の、シートのずれ分を引き継ぐ
			p.y += pull.y * 14.0f;
			DrawPlate(chosen, p);
			gpOnScreen = Local(p, 0.0f, -kHangLen);
		}
		DrawPickTentacle(gpOnScreen);
	}
	DrawOverlays();
}

Difficulty GetDifficulty() {
	return Difficulty::Normal;
}
