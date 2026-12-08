#include "PeelEditorSettings.h"
#include "RenderCameraDraw.h"
#include "TextureLoad.h"
#include "Camera.h"
#include "Tool.h"
#include "GripPathMath.h"
#include "AssetEditor.h"
#include <Novice.h>
#include <algorithm>
#include <math.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ExactPlayerBattle.h"
#include "BossBase.h"
#include "PlayerTuning.h"
#include "Vector2.h"
#include "BossCombatEditorSettings.h"
#include "Texture.h"
#include "Input.h"

// ボスが画面外へ退場したフレームに、ボスGPとの接続だけを解除する。
// 通常の背景GPと、プレイヤーの移動・ジャンプ計算には触れない。
namespace ExactPlayerBattle {
	static bool largeArena = false;
	static bool worldDraw = true;
	static bool releaseBossGripsRequested = false;
	static bool releaseAllGripsRequested = false;

#pragma region データ: TentacleGuide

	//触手ガイド(左)
	Texture tentacleGuideLTexture[2] = {};
	//触手ガイド(右)
	Texture tentacleGuideRTexture[2] = {};

#pragma endregion

#pragma region タコ殴りラッシュ関連
	struct DataFinishRush {
		int hand = 0;
		Timer attackTimer{ 3 };
		bool isShoot = false;

		Boss* bossPtr = nullptr;
		void (*onHit)() = nullptr;
		//ボスの当たり判定
		float bossHitRadius = 40.0f;
		//触手の速度倍率
		float moveSpeedMug = 2.0f;

		Vector2 targetPos = {};
	};
	static DataFinishRush dataFinishRush;
	//ラッシュ演出フラグ
	static bool isFinishRush = false;


#pragma endregion

#pragma region 穴関係

	struct DataFallInPit {
		//穴が空いているフラグ
		bool centerPitEnabled = false;
		float centerPitPos = 640;
		float centerPitHalfWidth = 140.0f;

		//落下判定の座標
		float pitFallPosY = 720 + 30;
		//ジャンプの量
		float recoveryJumpPow = 30.0f;
		//ダメージ量
		int damage = 20;
	};
	static DataFallInPit dataFallInPit;

	/// <summary>
	/// 穴をセットする処理
	/// </summary>
	/// <param name="enabled">有効化フラグ</param>
	/// <param name="halfWidth">穴の肩幅</param>
	void SetCenterPit(bool enabled, float halfWidth) {
		dataFallInPit.centerPitEnabled = enabled;
		dataFallInPit.centerPitHalfWidth = halfWidth;
	}

	/// <summary>
	/// 穴の上にいるかの確認処理
	/// </summary>
	/// <param name="playerX">プレイヤーの座標</param>
	/// <returns></returns>
	static bool IsOverCenterPit(float playerX) {
		if (!dataFallInPit.centerPitEnabled) return false;
		return (playerX > dataFallInPit.centerPitPos - dataFallInPit.centerPitHalfWidth) && (playerX < dataFallInPit.centerPitPos + dataFallInPit.centerPitHalfWidth);
	}

#pragma endregion

	static int movingAnchorCount = 0;
	static int gripPriorityTarget = -1;
	static int gripOnlyTarget = -1;
	//雲ステージ(空中ステージ)用の追加機能。他のステージでは常に無効
	static bool skyMode = false;                 // true: 床と天井をなくす(画面外まで落ちる/飛び出せる)
	static bool posePending = false;             // 位置・速度の強制変更要求(次の更新で1回だけ反映)
	static float poseX = 0.0f, poseY = 0.0f, poseVX = 0.0f, poseVY = 0.0f; // ワールド座標(Y上向き)
	static bool poseRestoreJump = false;
	static bool scriptedInput = false;           // true: キー/パッド入力を無視して演出用の入力を使う
	static bool scriptedHoldL = false;
	static bool stakeResetRequest[PeelEditor::kGripCapacity] = {}; // 杭の耐久・外れ状態の初期化要求
	static float stakeWearRate[PeelEditor::kGripCapacity] = {};    // 杭の消耗(0=新品 1=耐久切れ)
	static constexpr float kPeelNeedMinRatio = 0.35f;              // 耐久が尽きる直前の必要距離(新品に対する割合)
	// 消耗に応じた引きはがしの必要距離の倍率
	static float PeelNeedRatio(float wear) {
		return 1.0f + (kPeelNeedMinRatio - 1.0f) * (std::clamp)(wear, 0.0f, 1.0f);
	}
	static unsigned int playerTint = 0xFFFFFFFF; // プレイヤー本体の描画色
	static float playerShakeX = 0.0f; // プレイヤー本体の絵だけずらす量(ゲームオーバーの揺れ)
	static float playerShakeY = 0.0f;
	// 被弾演出
	static const int kDamageFlashFrames = 24;       // 被弾演出の長さ(フレーム)
	static int damageFlashFrames = 0;               // 残りフレーム(0=演出なし)
	static bool damageRequested = false;            // 次の更新で演出を開始する
	static bool drawHidden = false;   // trueならプレイヤーと触手を描かない
	static int lastBodyTex = -1;      // 直前に描いたプレイヤー本体の絵(DrawPlayerBodyLast用)
	static int lastBodyQuad[8] = {};  // その4頂点(左上・右上・左下・右下のx,y)
	static int lastBodySrc[4] = {};   // その切り出し範囲(x,y,w,h)

	// 戦闘用の見た目: 本体を暗くし、白い外枠だけを光らせる
	// イベント等の見た目から戦闘の見た目へは、lookBlend(0〜1)でフェードして切り替える
	static bool battleLook = true;                 // falseで元の見た目に戻す
	static float lookBlend = 0.0f;                 // 0=通常の色 / 1=戦闘の見た目
	static const float kLookFadeFrames = 40.0f;    // 切り替えにかける時間(フレーム)
	static const unsigned int kBattleDim = 0x90;   // 本体の明るさ(255=そのまま / 144=約56%)。外枠以外を暗く・薄くする

	// 本体の描画色。ゲームオーバーの黒化(playerTint)にも掛け合わせて効く。
	// 透明にはしない(透けると下の白い外枠が全身に見えてしまうため)。薄く見せるのは明るさで行う
	static unsigned int BodyTint() {
		const float dim = 1.0f - lookBlend * (1.0f - static_cast<float>(kBattleDim) / 255.0f);
		const unsigned int r = static_cast<unsigned int>(static_cast<float>((playerTint >> 24) & 0xFF) * dim);
		const unsigned int g = static_cast<unsigned int>(static_cast<float>((playerTint >> 16) & 0xFF) * dim);
		const unsigned int b = static_cast<unsigned int>(static_cast<float>((playerTint >> 8) & 0xFF) * dim);
		unsigned int rr = r, gg = g, bb = b;
		if (damageFlashFrames > 0 && (damageFlashFrames / 3) % 2 == 0) {
			// 被弾中は3フレームごとに赤く点滅(時間とともに弱まる)
			const float k = static_cast<float>(damageFlashFrames) / kDamageFlashFrames;
			rr = r + static_cast<unsigned int>((255.0f - static_cast<float>(r)) * 0.8f * k);
			gg = static_cast<unsigned int>(static_cast<float>(g) * (1.0f - 0.85f * k));
			bb = static_cast<unsigned int>(static_cast<float>(b) * (1.0f - 0.85f * k));
		}
		return (rr << 24) | (gg << 16) | (bb << 8) | (playerTint & 0xFF);
	}

	// 白い外枠
	// プレイヤーの絵の種類。本体の絵と外枠の絵を、この番号で対応させる
	enum PlayerAnimState { kAnimIdle = 0, kAnimWalk, kAnimJump, kAnimFall, kAnimCount };

	// 外枠スプライトのパス(idle / walk / jump / fall の順)。
	// 1コマの大きさ・コマ数・並びは、本体の絵と同じにしておくこと(本体と同じコマ位置を切り出す)
	static const char* const kOutlinePath[kAnimCount] = {
		"./resources/texture/player/player_idle_outline.png",
		"./resources/texture/player/player_walk_outline.png",
		"./resources/texture/player/player_jump_outline.png",
		"./resources/texture/player/player_fall_outline.png",
	};

	// 外枠スプライトのハンドル(無ければ -1)。1フレームごとにLoadTextureするとテクスチャ管理が溢れるため、初回のみ読み込む
	static int OutlineTexture(PlayerAnimState anim) {
		static int handles[kAnimCount] = { -1, -1, -1, -1 };
		static bool loaded = false;
		if (!loaded) {
			for (int i = 0; i < kAnimCount; ++i) handles[i] = TextureLoad::Optional(kOutlinePath[i]);
			loaded = true;
		}
		return (anim >= 0 && anim < kAnimCount) ? handles[anim] : -1;
	}

	// 外枠を1枚描く。本体より先に呼ぶ(本体は後から上に重なる)。フェード中は lookBlend で外枠が徐々に濃くなる
	// drawQuad(外枠のハンドル, 色) の中で、本体と同じ位置・同じコマに外枠の絵を貼ること
	template<class DrawFn>
	static void DrawBodyOutline(PlayerAnimState anim, DrawFn drawQuad) {
		if (lookBlend <= 0.0f) return;
		const int tex = OutlineTexture(anim);
		if (tex < 0) return;   // 絵が無ければ外枠なし
		drawQuad(tex, 0xFFFFFF00u | static_cast<unsigned int>(255.0f * lookBlend));
	}

	// 被弾判定
	// 捕まっている間(handAttached)だけ、触手の先(handTip)を杭の中心へ寄せる。離すと触手の先へ戻る。
	static float gripHitBlend[2] = {};                       // 0=触手の先 / 1=杭の中心
	static float gripHitX[2] = {}, gripHitY[2] = {};         // 最後に捕まった杭の中心(ワールド座標・Y上向き)
	static const float kGripHitBlendFrames = 8.0f;           // 寄せるのにかけるフレーム数

	static void ApplyGripHitBlend(int hand, bool attached, bool update, float& tipX, float& tipY) {
		if (update) {
			gripHitBlend[hand] += ((attached && battleLook) ? 1.0f : -1.0f) / kGripHitBlendFrames;   // 通常の見た目(チュートリアル)では寄せない
			if (gripHitBlend[hand] < 0.0f) gripHitBlend[hand] = 0.0f;
			if (gripHitBlend[hand] > 1.0f) gripHitBlend[hand] = 1.0f;
		}
		const float k = gripHitBlend[hand];
		const float e = k * k * (3.0f - 2.0f * k);   // なめらかに始まり、なめらかに止まる
		tipX += (gripHitX[hand] - tipX) * e;
		tipY += (gripHitY[hand] - tipY) * e;
	}

	struct PlayerSprite {
		AssetEditor::FrameSource frame;
		float width;
		float height;
	};

	static PlayerSprite GetPlayerSprite(int texture, int animationFrame) {
		const auto slot = AssetEditor::PlayerSlotForHandle(texture);
		const auto frame = AssetEditor::GetFrame(slot, animationFrame);
		const float scale = AssetEditor::Scale(slot);
		return { frame, static_cast<float>(frame.w) * scale, static_cast<float>(frame.h) * scale };
	}

	// 絵の下端は物理上の足元。被弾円はそこから画像の半分だけ上へ置く。
	static Vector2 BodyDamageCenter(Vector2 position, int texture, int animationFrame, float halfHeight) {
		if (texture >= 0) position.y += GetPlayerSprite(texture, animationFrame).height * 0.5f - halfHeight;
		return position;
	}
}

namespace ExactPlayerMotion {
	int kWindowWidth = 1280;
	int kWindowHeight = 720;
	// サンプルの物理座標はY下向き。描画だけ共通カメラへ変換する。
	static Vector2i Screen(int x, int y) {
		return RenderCameraDraw::Point(x, y, ExactPlayerBattle::worldDraw ? kWindowHeight : 720,
			ExactPlayerBattle::largeArena && ExactPlayerBattle::worldDraw);
	}
	static void WorldQuad(int x0, int y0, int x1, int y1, int x2, int y2, int x3, int y3, int u, int v, int w, int h, int tex, unsigned int c) {
		if (!RenderCamera::Visible())return;
		auto a = Screen(x0, y0), b = Screen(x1, y1), d = Screen(x2, y2), e = Screen(x3, y3);
		Novice::DrawQuad(a.x, a.y, b.x, b.y, d.x, d.y, e.x, e.y, u, v, w, h, tex, c);
	}
	template<class F> static void WorldEllipse(int x, int y, int w, int h, float angle, unsigned int c, F fill) { if (!RenderCamera::Visible())return; auto p = Screen(x, y);Novice::DrawEllipse(p.x, p.y, RenderCameraDraw::Size(w, ExactPlayerBattle::largeArena && ExactPlayerBattle::worldDraw), RenderCameraDraw::Size(h, ExactPlayerBattle::largeArena && ExactPlayerBattle::worldDraw), angle, c, fill); }
	static void DrawWorldStrip(int x, int y, int x2, int y2, unsigned int color) {
		if (!RenderCamera::Visible()) return;
		const auto start = Screen(x, y), end = Screen(x2, y2);
		GameViewport::DrawStrip(start.x, start.y, end.x, end.y, color);
	}
	static void WorldFillRect(int x, int y, int w, int h, unsigned int color) {
		if (!RenderCamera::Visible()) return;
		const auto p = Screen(x, y);
		const bool legacyWorld = ExactPlayerBattle::largeArena && ExactPlayerBattle::worldDraw;
		GameViewport::FillRect(p.x, p.y, RenderCameraDraw::Size(w, legacyWorld),
			RenderCameraDraw::Size(h, legacyWorld), color);
	}

	const int kPixelScale = 2;                       // 絵の拡大率
	const int kTileSize = 32 * kPixelScale;          // 床・杭の絵1枚の大きさ(px)
	float kFloorY = 656.0f;                    // 床の上面のY。左右と上の端も壁
	const int kStakeNum = PeelEditor::kGripCapacity;                         // 杭の数(配置は kStakePos)

	const char kWindowTitle[] = "触手ウーマン(仮)";

	const float kPi = 3.14159265f;

	//プレイヤー
	const float kPlayerW = 64.0f;
	const float kPlayerH = 128.0f;
	const float kPlayerHalfW = kPlayerW / 2.0f;
	const float kPlayerHalfH = kPlayerH / 2.0f;
	const int kPlayerSpriteW = 32;
	const int kPlayerSpriteH = 64;
	const int kAnimationFrameCount = 4;
	const int kAnimationSpeed = 5;

	static void DrawPlayerBody(Vector2 position, bool facingRight, int texture, int animationFrame,
		ExactPlayerBattle::PlayerAnimState animation) {
		if (texture < 0) return;
		const auto sprite = ExactPlayerBattle::GetPlayerSprite(texture, animationFrame);
		const auto& frame = sprite.frame;
		const float sideX = (facingRight ? 1.0f : -1.0f) * sprite.width * 0.5f;
		float damageShake = 0.0f;   // 被弾中の横揺れ(だんだん小さく)
		if (ExactPlayerBattle::damageFlashFrames > 0) {
			const float k = static_cast<float>(ExactPlayerBattle::damageFlashFrames) / ExactPlayerBattle::kDamageFlashFrames;
			damageShake = ((ExactPlayerBattle::damageFlashFrames % 2) ? 1.0f : -1.0f) * 7.0f * k;
		}
		const float cx = position.x + ExactPlayerBattle::playerShakeX + damageShake;
		const float bottomY = position.y + kPlayerHalfH + ExactPlayerBattle::playerShakeY;
		const float topY = bottomY - sprite.height;
		const int x0 = static_cast<int>(cx - sideX), x1 = static_cast<int>(cx + sideX);
		const int y0 = static_cast<int>(topY), y1 = static_cast<int>(bottomY);
		ExactPlayerBattle::DrawBodyOutline(animation, [&](int outlineHandle, unsigned int color) {
			WorldQuad(x0, y0, x1, y0, x0, y1, x1, y1,
				frame.x, frame.y, frame.w, frame.h, outlineHandle, color);
			});
		WorldQuad(x0, y0, x1, y0, x0, y1, x1, y1,
			frame.x, frame.y, frame.w, frame.h, texture, ExactPlayerBattle::BodyTint());
		ExactPlayerBattle::lastBodyTex = RenderCamera::Visible() ? texture : -1;
		ExactPlayerBattle::lastBodyQuad[0] = x0; ExactPlayerBattle::lastBodyQuad[1] = y0;
		ExactPlayerBattle::lastBodyQuad[2] = x1; ExactPlayerBattle::lastBodyQuad[3] = y0;
		ExactPlayerBattle::lastBodyQuad[4] = x0; ExactPlayerBattle::lastBodyQuad[5] = y1;
		ExactPlayerBattle::lastBodyQuad[6] = x1; ExactPlayerBattle::lastBodyQuad[7] = y1;
		if (ExactPlayerBattle::largeArena || RenderCamera::IsOverride()) {
			for (int i = 0; i < 8; i += 2) {
				const auto point = Screen(ExactPlayerBattle::lastBodyQuad[i], ExactPlayerBattle::lastBodyQuad[i + 1]);
				ExactPlayerBattle::lastBodyQuad[i] = point.x;
				ExactPlayerBattle::lastBodyQuad[i + 1] = point.y;
			}
		}
		ExactPlayerBattle::lastBodySrc[0] = frame.x; ExactPlayerBattle::lastBodySrc[1] = frame.y;
		ExactPlayerBattle::lastBodySrc[2] = frame.w; ExactPlayerBattle::lastBodySrc[3] = frame.h;
	}

	// 操作
	const PadButton kPadTentL = kPadButton8;         // L2
	const PadButton kPadTentR = kPadButton9;         // R2
	const PadButton kPadTentL2 = kPadButton14;       // 触手L用の予備ボタン
	const PadButton kPadTentR2 = kPadButton15;       // 触手R用の予備ボタン
	const PadButton kPadJump = kPadButton10;         // A
	const PadButton kPadRelease = kPadButton12;      // X
	const float kStickYSign = 1.0f;                  // スティックを上に倒して狙いが下になるなら -1.0f
	const float kStickDead = 0.25f;                  // スティックのデッドゾーン(0〜1)

	// 触手の色
	const unsigned int kTentColor[2] = { 0xFF78BCFF, 0x62E07AFF };   // 0=L(ピンク) 1=R(緑)

	// 触手とゲート
	const int kTentacleSeg = 96;                     // 触手のパーツ数
	const int kTentacleSpriteW = 16 * kPixelScale;
	const int kTentacleSpriteH = 32 * kPixelScale;
	const float kTentacleBaseHalfSrc = 8.0f;         // 根元の太さ(ドット数・片側)
	const float kTentacleTipHalfSrc = 1.0f;          // 先端の太さ
	const int kTentacleStepRows = 4;                 // 絵を縦に何行ずつ貼るか
	const float kTentacleStep = static_cast<float>(kTentacleStepRows * kPixelScale);
	const int kTentacleMaxSample = 192;
	const int kRetractFrames = 8;
	const int kGateOpenFrames = 6;
	const int kGateCloseFrames = 6;
	const float kGateBackX = 96.0f;
	const float kGateBackY = 112.0f;
	const float kGateFollow = 0.25f;
	const float kGateSplit = 30.0f;                  // 左右のゲートのずらし量(px)
	const int kGateSpriteW = 32 * kPixelScale;
	const int kGateSpriteH = 96 * kPixelScale;
	const float kGateHalfW = kGateSpriteW / 2.0f;
	const float kGateHalfLen = kGateSpriteH / 2.0f;

	const float kKnockFriction = 0.92f;              // 横の反動の減衰率(毎フレーム)
	const int kKnockHoldFrames = 6;                  // 反動が減り始めるまでのフレーム数
	const float kKnockInputRate = 0.25f;             // 反動中の左右入力の効き(1.0で通常)

	// 杭
	const float kGripRadius = 18.0f;                 // 杭の半径
	const int kGripHalfSrc = 2;                      // 巻き付き部分の触手の太さ(目安)
	const float kGripWireHalf = static_cast<float>(kGripHalfSrc * kPixelScale);   // 巻き付き部分の太さ
	const float kGripCoilGap = 4.0f;                 // 1周ごとに増える半径(px)
	const float kGripTurns = 1.0f;                   // 杭に巻く周数
	const int kGripUnwindFrames = 14;                // 巻き解きにかかるフレーム数
	const float kScriptedLaunchSpeed = 26.0f;       // エンディング演出用の飛び出し速度
	const float kScriptedReelSpeed = 22.0f;         // エンディング演出用の引き上げ速度
	const float kSwingPullAccel = 0.9f;              // GPを通り抜けた後にGPへ引き戻す加速度。速さの上限は gripPullSpeed
	const float kSwingFaceSpeed = 2.0f;              // 通り抜け往復中、この横速度を超えたら進行方向を向く
	const float kTugArriveBlend = 24.0f;             // 2本で引く時、杭に近づくほど引く力を弱める範囲(px)
	const int kTugHoldFrames = 5;                    // 拮抗(プレイヤーが止まる)がこの間続いたら、先に掛けた触手が外れる
	const float kTugStallMove = 2.0f;                // 1フレームの移動量がこれ以下なら「止まった」とみなす(px)
	const int kWhipUnwindFrames = 3;                 // 離した時、巻き付きをほどくフレーム数
	const float kWhipStartRate = 0.08f;              // ほどいた後の戻り始めの速さ(直線部分の長さに対する割合)
	const float kWhipAccel = 1.5f;                   // 戻る速さが毎フレーム何倍になるか(鞭のように加速)
	const float kWhipAmp = 30.0f;                    // ほどいた直後のしなりの大きさ(px)
	const float kWhipDecay = 0.78f;                  // しなりが毎フレーム残る割合
	const float kGripLaunchFullDistance = 200.0f;   // 最高速度で飛び出すための実巻き取り距離(px)
	const float kSwingInputAcceleration = 0.85f;    // 左右入力で揺れに足す加速度(px/f²)
	const float kSwingDamping = 0.995f;              // ぶら下がっている間の空気抵抗
	const float kGripReleaseDist = 40.0f;            // 杭にこの距離まで近づいたら離す(px)
	const float kGripLockCos = 0.5f;                 // 自動照準の角度(cos。0.5で左右60度)
	const int kGripMarkSpriteSize = 32 * kPixelScale;
	const float kGripMarkSize = 72.0f;               // 狙い中のマークのサイズ
	const float kGripMarkSizeSub = 44.0f;            // 届く範囲にあるだけの杭のマークのサイズ
	const int kMaxGripCand = PeelEditor::kGripCapacity;                     // 自動照準の候補の最大数

	// 杭の耐久と引きはがし
	const float kStakeHpMax = 120.0f;                // 杭の耐久
	const float kPeelNeedLen = 400.0f;               // 引きはがしに必要な2つの杭の距離
	const float kPeelReadyPulse = 0.3f;               // 引きはがせる時の輪の脈動速度

	// 「もう1本を！」ヒント
	const int   kHintBigUntil    = 2;       // 引きはがし成功回数がこれ未満 → 文字は最大サイズ
	const int   kHintSmallFrom   = 6;       // これ以上 → 最小サイズ(慣れたら控えめに)
	const float kHintScaleMax    = 1.5f;
	const float kHintScaleMin    = 0.7f;
	const float kHintTextOffsetY = 34.0f;   // 杭マークの上へ離す距離
	const int   kHintTexW = 320, kHintTexH = 64;   // hint_another.png のサイズ
	static int  peelSuccessCount = 0;       // 引きはがし成功回数(リトライしても保持。リセットしない)
	const float kPullBright = 0.35f;                 // 引っ張り中の触手の明るさ(白に寄せる割合)
	const float kPullGlowSpeed = 0.3f;               // 引っ張り中の光の脈動速度
	const float kPullGlowAlphaMin = 60.0f;           // 光の濃さの最小
	const float kPullGlowAlphaMax = 140.0f;          // 光の濃さの最大
	const int kStakeRespawnFrames = 600;             // 外れた杭のリポップまでのフレーム数
	const int kStakePopFrames = 24;                  // リポップ演出のフレーム数
	const int kStakeShakeFrames = 6;                 // 耐久が減った時に震えるフレーム数
	const float kStakeShakePx = 3.0f;                // 震える幅
	const float kStakeDamagedTint = 0.25f;           // 耐久が0に近い杭の暗さ
	const int kPeelPieceFrames = 50;                 // 抜けた杭が飛んで消えるまでのフレーム数
	const int kStakePeelMax = 8;                     // 抜けた杭の同時表示数
	const int kGripSnapFrames = 8;                   // 張った触手が外れた瞬間の振動フレーム数

	// 入力方向の矢印
	const float kAimArrowRadius = 96.0f;             // プレイヤー中心から矢印までの距離
	const float kAimArrowSize = 40.0f;               // 矢印のサイズ
	const int kAimArrowSpriteSize = 16 * kPixelScale; // 1コマのサイズ
	const float kAimArrowFollow = 0.35f;             // 矢印が入力方向へ追従する割合(1フレームで残りのどれだけ進むか)

	// 左下・右下のL/R表示
	const float kLRUiOffsetX = 58.0f;                // プレイヤー中心からL/Rまでの横距離
	const float kLRUiOffsetY = 40.0f;                // プレイヤー中心からL/Rまでの縦距離(下)
	const float kLRUiSize = 64.0f;                   // L/Rのサイズ
	const float kLRMarkSize = 26.0f;
	// 数字スプライト
	const int kNumSpriteW = 7;                       // 1コマの幅
	const int kNumSpriteH = 9;                       // 1コマの高さ
	const int kNumScale = 2;                         // 拡大率
	const int kNumGap = 3;                           // 数字の間隔


	// ひっかけの段階
	const int kGripReach = 0;                        // 伸びてる
	const int kGripHold = 1;                         // 巻き付いてぶら下がり(ロープ)
	const int kGripPull = 2;                         // 引っ張り中(ボタン押しっぱなし)
	const int kGripUnwind = 3;                       // 巻き解いてしまってる

	// 触手セットの状態
	const int kSetOut = 1;                           // 出てる
	const int kSetRetract = 2;                       // 戻り中(ゲートが閉じる)

	// 構造体
	struct Player {
		Vector2 pos;
		Vector2 Velocity;
		bool isFacingRight;
	};

	// 触手1本
	struct Tentacle {
		float len{};            // 現在の長さ
		float phase{};          // ゆれの位相
		float retractFrom{};    // 戻り始めた時の長さ
	};

	// 1回のひっかけ(ゲート1つ+触手1本)。0=L 1=R
	struct TentacleSet {
		bool isActive{};
		int state{};            // kSetOut / kSetRetract
		int timer{};
		Vector2 gatePos{};
		Vector2 gateOffset{};   // ゲートの位置(プレイヤー中心から)
		Vector2 dir{};          // 杭の向き(長さ1)
		float gateOpen{};       // ゲートの開き(0〜1)
		int gripPhase{};        // kGripReach / kGripHold / kGripPull / kGripUnwind
		Vector2 gripPos{};      // 杭の中心
		int gripIdx{};          // 掴んでる杭の番号(stakesの添字)
		float gripSpin{};       // 巻く向き(±1)
		float gripTense{};      // 張り具合(0〜1)。張ってる間はゆれない
		Vector2 pullDir{};      // 引っ張る向き(離すとこの向きへ飛ぶ)
		unsigned int attachmentOrder{}; // 射出順ではなく、GPに到達した順番
		float ropeLen{};        // ロープの長さ(これ以上離れられない。引っ張ると縮む)
		float reeledDistance{}; // 巻き取りで実際にGPへ近づいた距離
		bool releasedByInput{}; // 手を放したら巻き付き部分をすぐにほどく
		float whip{};           // ほどいた直後の鞭のしなり(1→0)
		float unwindSpeed{};    // ほどいた後にゲートへ戻る速さ(だんだん加速)
		Tentacle t{};           // ゲートから出る触手

		bool isBossTarget = false;
		bool hitDone = false;
	};

	// 杭(ひっかけポイント)
	struct Stake {
		Vector2 pos;          // 杭の中心(画面座標)
		float hp;             // 耐久
		int shakeUntil;       // frameCount がこの値になるまで震える
		int goneFrames;       // 外れてからリポップまでの残りフレーム(0なら外れてない)
		int popFrames;        // リポップ演出の残りフレーム
	};

	// 杭の配置(1画面にまばらに。中心座標)。数を変えたら kStakeNum も変える
	const Vector2 kStakePos[kStakeNum] = {
		{ 170.0f, 420.0f },
		{ 420.0f, 230.0f },
		{ 640.0f, 440.0f },
		{ 660.0f, 120.0f },
		{ 900.0f, 260.0f },
		{ 1110.0f, 440.0f },
		{ 1190.0f, 150.0f },
	};

	// 抜けて飛ぶ杭
	struct PeelStake {
		bool on;
		float x;              // ワールド座標
		float y;
		float vx;
		float vy;
		int t;                // 飛び始めてからのフレーム数
	};

	// ひっかけ中の触手の経路
	struct GripPath {
		Vector2 gate;      // 根元
		Vector2 center;    // 杭の中心
		Vector2 tangent;   // 渦の始点(接点)
		float spin;        // 巻く向き
		float r0;          // 巻き終わりの半径(杭+触手の太さ)
		float rEntry;      // 巻き始めの半径
		float tauMax;      // 渦の角度の合計
		float thetaT;      // 接点の角度
		float legLen;      // 直線部分の長さ
		float spiralLen;   // 渦部分の長さ
		float total;       // 全長
	};

	// ゲートから杭までの経路を計算(渦の巻き始めの角度も)
	static void BuildGripPath(const Vector2& gate, const Vector2& center, float spin, GripPath& gp) {
		gp.gate = gate;
		gp.center = center;
		gp.spin = spin;
		gp.r0 = kGripRadius + kGripWireHalf;
		gp.tauMax = kGripTurns * 2.0f * kPi;
		// 外側ほど1周ごとに kGripCoilGap ずつ半径が増える
		gp.rEntry = gp.r0 + kGripTurns * kGripCoilGap;

		// ゲートから円の中心へのベクトル
		float ux = gate.x - center.x;
		float uy = gate.y - center.y;
		float d = sqrtf(ux * ux + uy * uy);
		if (d < 0.001f) {
			ux = 1.0f;
			uy = 0.0f;
			d = 0.001f;
		}
		else {
			ux /= d;
			uy /= d;
		}
		// ゲートから円へ引いた接線の接点の角度
		float phi = 0.0f;
		if (d > gp.rEntry) {
			phi = acosf(gp.rEntry / d);
		}
		// 接点の角度 = ゲートから見た円の中心の角度 + 接線の角度
		gp.thetaT = atan2f(uy, ux) + spin * phi;
		// 接点の座標
		gp.tangent.x = center.x + gp.rEntry * cosf(gp.thetaT);
		gp.tangent.y = center.y + gp.rEntry * sinf(gp.thetaT);
		// ゲートから接点までの距離
		float lx = gp.tangent.x - gate.x;
		float ly = gp.tangent.y - gate.y;
		// 直線部分の長さ
		gp.legLen = sqrtf(lx * lx + ly * ly);
		gp.spiralLen = gp.tauMax * (gp.rEntry + gp.r0) * 0.5f;
		gp.total = gp.legLen + gp.spiralLen;
	}

	// 根元から s(px) 進んだ位置
	static Vector2 GripPathPoint(const GripPath& gp, float s) {
		Vector2 p;
		if (s <= gp.legLen) {
			float t = (gp.legLen > 0.001f) ? s / gp.legLen : 1.0f;
			p.x = gp.gate.x + (gp.tangent.x - gp.gate.x) * t;
			p.y = gp.gate.y + (gp.tangent.y - gp.gate.y) * t;
			return p;
		}
		float sp = s - gp.legLen;
		if (sp > gp.spiralLen) {
			sp = gp.spiralLen;
		}
		// 渦の道のり sp から回転角 tau を求める(半径が角度に比例して縮む)
		float a = (gp.rEntry - gp.r0) / (2.0f * gp.tauMax);
		float tau = 0.0f;
		if (a < 0.00001f) {
			tau = sp / gp.rEntry;
		}
		else {
			float disc = gp.rEntry * gp.rEntry - 4.0f * a * sp;
			if (disc < 0.0f) {
				disc = 0.0f;
			}
			tau = (gp.rEntry - sqrtf(disc)) / (2.0f * a);
		}
		float r = gp.rEntry + (gp.r0 - gp.rEntry) * (tau / gp.tauMax);
		float th = gp.thetaT + gp.spin * tau;
		p.x = gp.center.x + r * cosf(th);
		p.y = gp.center.y + r * sinf(th);
		return p;
	}


	void Frame(bool update, bool draw, bool reset, const ::Vector2* anchors, int anchorCount, ExactPlayerBattle::Snapshot& snapshot) {
		static bool initialized = false;

		// Novice is initialized by the existing game.

		static char keys[256] = { 0 };
		static char preKeys[256] = { 0 };

		if (!initialized) srand(static_cast<unsigned int>(time(nullptr)));

		// スプライト読み込み
		int playerIdleTex = AssetEditor::Handle(AssetEditor::PlayerIdle);
		int playerWalkTex = AssetEditor::Handle(AssetEditor::PlayerWalk);
		int playerJumpTex = AssetEditor::Handle(AssetEditor::PlayerJump);
		int playerFallTex = AssetEditor::Handle(AssetEditor::PlayerFall);
		int tentacleTex = AssetEditor::Handle(AssetEditor::Tentacle);
		int gateTex = AssetEditor::Handle(AssetEditor::Gate);

		// 自動照準のマーク(無ければ -1 のまま。仮の丸で描く)
		// 1フレームごとにLoadTextureするとテクスチャ管理が溢れるため、初回のみ読み込む。
		static const int gripMarkTex = []() -> int
			{
				const char* path = "./resources/texture/player/video_sample/grip_mark.png";
				FILE* fp = nullptr;
				if (fopen_s(&fp, path, "rb") != 0 || !fp) return -1;
				fclose(fp);
				return Novice::LoadTexture(path);
			}();

		// 入力方向の矢印(無ければ -1。仮の丸で描く)
		// 1フレームごとにLoadTextureするとテクスチャ管理が溢れるため、初回のみ読み込む。
		static const int aimArrowTex = []() -> int
			{
				const char* path = "./resources/texture/player/video_sample/aim_arrow.png";
				FILE* fp = nullptr;
				if (fopen_s(&fp, path, "rb") != 0 || !fp) return -1;
				fclose(fp);
				return Novice::LoadTexture(path);
			}();

		// 数字スプライト(無ければ -1。ScreenPrintf で出す)
		static auto LoadOptionalTexture = [](const char* path) -> int
			{
				FILE* texFile = nullptr;
				fopen_s(&texFile, path, "rb");
				if (texFile != nullptr) {
					fclose(texFile);
					return Novice::LoadTexture(path);
				}
				return -1;
			};
		static int numTex = LoadOptionalTexture("./resources/texture/player/video_sample/ui_number.png");

		// 杭の絵(無ければ -1。仮の茶色い丸で描く)
		static int stakeTex = LoadOptionalTexture("./resources/texture/player/video_sample/chip_grip.png");

		// 杭の絵を左上(x, y)・サイズ size(px)で描く。絵が無ければ何もせず false を返す(呼ぶ側で仮の丸を描く)
		static auto DrawStakeSprite = [&](int x, int y, int size, unsigned int color) -> bool
			{
				if (stakeTex < 0) {
					return false;
				}
				WorldQuad(x, y, x + size, y, x, y + size, x + size, y + size,
					0, 0, kTileSize, kTileSize, stakeTex, color);
				return true;
			};



		// 杭(画面に固定)。引き伸ばすと耐久が減って、0で抜ける
		static Stake stakes[kStakeNum];
		static auto ResetStakes = [&]()
			{
				for (int i = 0; i < kStakeNum; i++) {
					stakes[i].pos = kStakePos[i];
					stakes[i].hp = kStakeHpMax;
					stakes[i].shakeUntil = 0;
					stakes[i].goneFrames = 0;
					stakes[i].popFrames = 0;
				}
			};
		if (!initialized) ResetStakes();

		// プレイヤー
		static Player player = { {200.0f, kFloorY - kPlayerHalfH}, {0.0f, 0.0f}, true };
		static bool jumpReady = true;                // ジャンプが使えるか(着地・杭にひっかける・杭から離れると回復)

		static int animationFrame = 0;
		static int animationTimer = 0;
		static int playerTex = playerIdleTex;
		static ExactPlayerBattle::PlayerAnimState playerAnim = ExactPlayerBattle::kAnimIdle;   // 外枠スプライトの選択用


		// 触手
		static unsigned int attachmentCount = 0;
		static TentacleSet sets[2];                  // 0=L 1=R
		if (!initialized) memset(sets, 0, sizeof(sets));
		static float knockX = 0.0f;                  // 離した時などの横の反動
		static int knockTimer = 0;                   // 反動が減り始めるまでの残りフレーム
		static Vector2 reelVel = { 0.0f, 0.0f };     // 巻き取り中の速度(GPを通り抜けて往復する分もここで持つ)
		static bool reelSwing = false;               // GPの近くまで来て、通り抜け往復に入ったか
		static unsigned int reelOwnerOrder = 0;      // いま巻いている触手(到達順)。変わったら往復をやり直す
		static int reelPullCount = 0;                // いま引いている触手の本数
		static int tugFrames = 0;                    // 拮抗(2本で引いてプレイヤーが止まっている)フレーム数
		static int tugStrainHand = -1;               // 引き負けそうで震えている触手
		static float tugStrain = 0.0f;               // 震えの強さ(0〜1)
		static float launchPower = 0.0f;             // 飛び立ちの勢い(0〜1)

		// 1フレーム前の入力
		static bool preTentHold[2] = { false, false };
		static bool preJumpHold = false;
		static bool preReleaseHold = false;

		// ひっかけポイント
		static int gripMarkSet = -1;                 // 狙いマークを出してる触手(0:L 1:R -1:なし)
		static int gripCand[kMaxGripCand];           // 自動照準の候補(届く範囲の杭)の番号
		static int gripCandCount = 0;
		static bool isGripLock = false;              // 狙ってる杭があるか
		static int gripLockIdx = 0;                  // 狙ってる杭の番号
		static bool  hintCand[kMaxGripCand] = {};    // gripCand[i] が「もう1本」で引きはがせる候補か
		static int   hintTextIdx = -1;               // 「もう1本を！」の文字を出す杭の番号
		static float hintAlpha = 0.0f;               // ヒントのフェード(0〜1)

		//ラッシュ関係
		static bool isDownBossLock = false;
		static Vector2 downBossScreenPos = {};


		// 入力方向の矢印
		static float aimArrowAng = 0.0f;             // 矢印の現在の角度(プレイヤー中心から)
		static float aimArrowAlpha = 0.0f;           // 矢印の濃さ(0〜1)。入力が無いと消える

		// 画面の左右の端にぶつかるまで横へ動く(ぶつかったら true)
		static auto MoveX = [&](float amount) -> bool
			{
				player.pos.x += amount;
				if (player.pos.x < kPlayerHalfW) {
					player.pos.x = kPlayerHalfW;
					return true;
				}
				if (player.pos.x > static_cast<float>(kWindowWidth) - kPlayerHalfW) {
					player.pos.x = static_cast<float>(kWindowWidth) - kPlayerHalfW;
					return true;
				}
				return false;
			};

		// 床か天井にぶつかるまで縦へ動く(ぶつかったら true)
		static auto MoveY = [&](float amount) -> bool
			{
				player.pos.y += amount;
				// 穴の上にいない場合のみ床判定を行う
				if (!ExactPlayerBattle::IsOverCenterPit(player.pos.x)) {
					if (player.pos.y + kPlayerHalfH > kFloorY) {
						player.pos.y = kFloorY - kPlayerHalfH;
						return true;
					}
				}
				if (!ExactPlayerBattle::skyMode && player.pos.y - kPlayerHalfH < 0.0f) {
					player.pos.y = kPlayerHalfH;
					return true;
				}
				return false;
			};

		// 触手の形(パーツの座標)。更新で計算して描画で使う
		static Vector2 pts[2][kTentacleSeg + 1];
		if (!initialized) memset(pts, 0, sizeof(pts));

		static PeelStake stakePeels[kStakePeelMax];   // 抜けて飛ぶ杭
		if (!initialized) memset(stakePeels, 0, sizeof(stakePeels));
		static int stakePeelNext = 0;                 // 次に使う番号


		// 抜けた杭を飛ばす
		static auto SpawnPeel = [&](float x, float y, float vx, float vy)
			{
				PeelStake& pk = stakePeels[stakePeelNext];
				pk.on = true;
				pk.t = 0;
				pk.x = x;
				pk.y = y;
				pk.vx = vx;
				pk.vy = vy;
				stakePeelNext = (stakePeelNext + 1) % kStakePeelMax;
			};

		// 杭を外してリポップのカウントを始める
		static auto RemoveStake = [&](int idx)
			{
				if (idx < 0 || idx >= kStakeNum) return;
				stakes[idx].goneFrames = kStakeRespawnFrames;
				stakes[idx].popFrames = 0;
				stakes[idx].hp = kStakeHpMax;
			};

		static int frameCount = 0;


		if (!initialized || reset) {
			player = { {ExactPlayerBattle::GetStartX(), kFloorY - kPlayerHalfH}, {0.0f,0.0f}, true };
			jumpReady = true;
			memset(sets, 0, sizeof(sets));
			attachmentCount = 0;
			memset(pts, 0, sizeof(pts));
			memset(stakePeels, 0, sizeof(stakePeels));
			preTentHold[0] = preTentHold[1] = false;
			preJumpHold = preReleaseHold = false;
			knockX = 0;knockTimer = 0;frameCount = 0;
			reelVel = { 0.0f, 0.0f };
			reelSwing = false;
			reelOwnerOrder = 0;
			reelPullCount = 0;
			tugFrames = 0;
			tugStrainHand = -1;
			tugStrain = 0.0f;
			launchPower = 0.0f;
			stakePeelNext = 0;
			aimArrowAng = aimArrowAlpha = 0.0f;
			gripMarkSet = -1;
			gripCandCount = 0;
			isGripLock = false;
			gripLockIdx = -1;
			isDownBossLock = false;
			downBossScreenPos = {};
			ResetStakes();
			initialized = true;
		}
		// 【雲ステージ用】位置・速度の強制変更と、杭の状態初期化。通常ステージでは何も起きない。
		if (update) {
			// 被弾演出:コントローラーを強く長めに振動させ、赤点滅+揺れを始める
			if (ExactPlayerBattle::damageRequested) {
				ExactPlayerBattle::damageRequested = false;
				ExactPlayerBattle::damageFlashFrames = ExactPlayerBattle::kDamageFlashFrames;
				StartVibration(0.9f, 20);
			}
			else if (ExactPlayerBattle::damageFlashFrames > 0) {
				--ExactPlayerBattle::damageFlashFrames;
			}
			if (ExactPlayerBattle::posePending) {
				player.pos = { ExactPlayerBattle::poseX, static_cast<float>(kWindowHeight) - ExactPlayerBattle::poseY };
				player.Velocity = { ExactPlayerBattle::poseVX, -ExactPlayerBattle::poseVY };
				knockX = 0.0f;
				knockTimer = 0;
				if (ExactPlayerBattle::poseRestoreJump) { jumpReady = true; }
				ExactPlayerBattle::posePending = false;
				ExactPlayerBattle::poseRestoreJump = false;
			}
			for (int i = 0; i < kStakeNum; ++i) {
				if (ExactPlayerBattle::stakeResetRequest[i]) {
					stakes[i].hp = kStakeHpMax;
					stakes[i].goneFrames = 0;
					stakes[i].popFrames = 0;
					stakes[i].shakeUntil = 0;
					ExactPlayerBattle::stakeResetRequest[i] = false;
				}
			}
		}
		// 画面外へ出たボスに接続中の触手だけ解除する。
		if (update && (ExactPlayerBattle::releaseBossGripsRequested || ExactPlayerBattle::releaseAllGripsRequested)) {
			for (int h = 0; h < 2; ++h) {
				if (ExactPlayerBattle::releaseAllGripsRequested || (sets[h].isActive && sets[h].state == kSetOut &&
					sets[h].gripIdx >= ExactPlayerBattle::BossAnchorStart())) {
					sets[h].isActive = false;
					sets[h].gripIdx = -1;
					sets[h].gripTense = 0.0f;
				}
			}
		}


		if (update) {
			snapshot.yankTarget = -1;
			snapshot.yankGap = 0.0f;
			for (int h = 0; h < 2; ++h) {
				snapshot.loosenTarget[h] = -1;
				snapshot.loosenDelta[h] = 0.0f;
				snapshot.releasedGrip[h] = -1;
				snapshot.peeledBackground[h] = -1;
			}
			snapshot.fellInPit = false;
		}
		if (anchors && anchorCount > 0 && (update || reset)) {
			for (int i = 0;i < kStakeNum;++i) {
				if (i < anchorCount) {
					// Boss uses a world Y-up coordinate system; sample uses screen Y-down.
					stakes[i].pos = { anchors[i].x, static_cast<float>(kWindowHeight) - anchors[i].y };
					if (ExactPlayerBattle::largeArena || i >= ExactPlayerBattle::BossAnchorStart()) {
						// Boss screws remain available until the armor system removes them.
						stakes[i].goneFrames = (anchors[i].x > 10000.0f) ? 999999 : 0;
					}
				}
				else {
					stakes[i].goneFrames = 999999;
				}
			}
			// 第2ステージの流れる背景GPは触手の接続位置も追従させる。
			// 画面端でGPが反対側へループした場合、触手だけ安全に解除する。
			for (int h = 0; h < 2; ++h) {
				const int idx = sets[h].gripIdx;
				if (!sets[h].isActive || idx < 0 || idx >= anchorCount ||
					sets[h].gripPhase == kGripUnwind) continue;
				if (ExactPlayerBattle::largeArena || idx < ExactPlayerBattle::movingAnchorCount) {
					const Vector2 newPos = stakes[idx].pos;
					const float dx = newPos.x - sets[h].gripPos.x;
					const float dy = newPos.y - sets[h].gripPos.y;
					// 一瞬で大きく座標が変わるのはGPのループか消滅。
					if (newPos.x > 10000.0f || dx * dx + dy * dy > 200.0f * 200.0f) {
						sets[h].isActive = false;
						sets[h].gripIdx = -1;
						sets[h].gripTense = 0.0f;
					}
					else {
						sets[h].gripPos = newPos;
					}
				}
				else if (idx >= ExactPlayerBattle::BossAnchorStart()) {
					if (stakes[idx].goneFrames >= 900000) { sets[h].isActive = false;sets[h].gripIdx = -1;continue; }
					// ボスGPは従来通り機体に追従。
					sets[h].gripPos = stakes[idx].pos;
				}
			}
		}
		{

			if (update) {
				memcpy(preKeys, keys, 256);
				Novice::GetHitKeyStateAll(keys);

				///
				/// ↓更新処理ここから
				///
				frameCount++;

#pragma region タコ殴りラッシュの更新

				if (GetIsFinishRush()) {

					ExactPlayerBattle::dataFinishRush.attackTimer.CountUp();

					if (ExactPlayerBattle::dataFinishRush.attackTimer.IsReady()) {

						ExactPlayerBattle::dataFinishRush.isShoot = true;

						ExactPlayerBattle::dataFinishRush.hand ^= 1;

						ExactPlayerBattle::dataFinishRush.attackTimer.Reset();
					}
				}

#pragma endregion

				// コントローラー(未接続ならスティック0・ボタン未押下)
				float padX = 0.0f;
				float padY = 0.0f;
				{
					int stickRawX = 0;
					int stickRawY = 0;
					Novice::GetAnalogInputLeft(0, &stickRawX, &stickRawY);
					padX = stickRawX / 32768.0f;
					padY = stickRawY / 32768.0f * kStickYSign;
					if (sqrtf(padX * padX + padY * padY) < kStickDead) {
						padX = 0.0f;
						padY = 0.0f;
					}
				}

				// 操作(キーボードとパッドをまとめる)
				bool tentHold[2];
				tentHold[0] = (keys[DIK_Q] != 0 || keys[DIK_J] != 0 || Novice::IsPressButton(0, kPadTentL) || Novice::IsPressButton(0, kPadTentL2));
				tentHold[1] = (keys[DIK_E] != 0 || keys[DIK_K] != 0 || Novice::IsPressButton(0, kPadTentR) || Novice::IsPressButton(0, kPadTentR2));
				bool jumpHold = (keys[DIK_SPACE] != 0 || Novice::IsPressButton(0, kPadJump));
				bool releaseHold = (keys[DIK_LSHIFT] != 0 || keys[DIK_RSHIFT] != 0 || Novice::IsPressButton(0, kPadRelease));
				float inX = padX;   // 移動と狙い
				float inY = padY;
				if (keys[DIK_D] != 0) { inX += 1.0f; }
				if (keys[DIK_A] != 0) { inX -= 1.0f; }
				if (keys[DIK_S] != 0) { inY += 1.0f; }
				if (keys[DIK_W] != 0) { inY -= 1.0f; }
				{
					float inLen = sqrtf(inX * inX + inY * inY);
					if (inLen > 1.0f) {
						inX /= inLen;
						inY /= inLen;
					}
				}
				// 【雲ステージ用】エンディング演出などで入力を固定する。通常は無効。
				if (ExactPlayerBattle::scriptedInput) {
					tentHold[0] = ExactPlayerBattle::scriptedHoldL;
					tentHold[1] = false;
					jumpHold = false;
					releaseHold = false;
					inX = 0.0f;
					inY = 0.0f;
				}
				// 押した瞬間
				bool tentPress[2];
				for (int h = 0; h < 2; h++) {
					tentPress[h] = (tentHold[h] == true && preTentHold[h] == false);
				}
				bool jumpPress = (jumpHold == true && preJumpHold == false);
				bool releasePress = (releaseHold == true && preReleaseHold == false);
				const bool swinging = !GetIsFinishRush() && std::any_of(std::begin(sets), std::end(sets),
					[](const TentacleSet& grip) {
						return grip.isActive && grip.state == kSetOut && grip.gripPhase == kGripHold;
					});

				// プレイヤーの移動(ラッシュ中は止まる)
				if (!GetIsFinishRush()) {
					if (swinging) {
						// 前フレームの横速度を保ち、左右入力で振り子を漕ぐ。
						player.Velocity.x *= kSwingDamping;
						const float inputStep = inX * kSwingInputAcceleration;
						const float speedLimit = PlayerTuning::values.moveSpeed;
						if (inputStep > 0.0f && player.Velocity.x < speedLimit) {
							player.Velocity.x = (std::min)(player.Velocity.x + inputStep, speedLimit);
						}
						else if (inputStep < 0.0f && player.Velocity.x > -speedLimit) {
							player.Velocity.x = (std::max)(player.Velocity.x + inputStep, -speedLimit);
						}
						knockX = 0.0f;
						knockTimer = 0;
					}
					else {
						player.Velocity.x = inX * PlayerTuning::values.moveSpeed;
					}
					if (inX > 0.1f) {
						player.isFacingRight = true;
					}
					else if (inX < -0.1f) {
						player.isFacingRight = false;
					}
				}
				else {
					player.Velocity.x = 0.0f;
				}

				// 横の反動(触手を離した時などの勢い。飛んでる間は逆向きの入力が弱まり、反動は徐々に減る)
				if (knockX != 0.0f) {
					float inputX = player.Velocity.x;
					if (inputX * knockX < 0.0f) {
						float strength = fabsf(knockX) / PlayerTuning::values.gripLaunchSpeed;   // 離した直後は1.0、反動が終わる頃は0.0
						if (strength > 1.0f) {
							strength = 1.0f;
						}
						inputX *= 1.0f - strength * (1.0f - kKnockInputRate);
					}
					player.Velocity.x = inputX + knockX;

					// 最初の kKnockHoldFrames フレームは保って、その後減らす
					if (knockTimer > 0) {
						knockTimer--;
					}
					else {
						knockX *= kKnockFriction;
						if (fabsf(knockX) < 0.5f) {
							knockX = 0.0f;
						}
					}
				}

				// 足元が床か
				bool isGround = (player.pos.y + kPlayerHalfH + 1.0f >= kFloorY);

				// 着地でジャンプ回復・反動も止める
				if (isGround == true) {
					jumpReady = true;
					if (knockTimer <= 0) {
						knockX = 0.0f;
					}
				}

				// ジャンプ
				if (jumpPress == true && jumpReady == true) {
					player.Velocity.y = -PlayerTuning::values.jumpPower;
					jumpReady = false;

					PlaySe(SeType::Jump);
				}
				if (jumpHold == false && preJumpHold == true) {
					if (player.Velocity.y < -PlayerTuning::values.jumpCut) {
						player.Velocity.y = -PlayerTuning::values.jumpCut;
					}
				}

				// 狙う向き。何も倒してなければ向いてる方向
				float aimLen = sqrtf(inX * inX + inY * inY);
				bool hasAimDir = (aimLen > 0.01f);
				float aimDx = 0.0f;
				float aimDy = 0.0f;
				if (hasAimDir == true) {
					aimDx = inX / aimLen;
					aimDy = inY / aimLen;
				}

				// 狙う杭の探し方:届く範囲の杭のうち、狙う向きの左右60度以内で、近くて向きが合うもの。
				// hasExclude が true なら exIdx の杭は除外(もう片方が掴んでる杭)。candIdx には届く範囲のものを全部入れる
				auto FindLock = [&](bool hasExclude, int exIdx, int* candIdx, int& candCount, int& lockIdx) -> bool
					{
						//ボスがダウン中は最優先項目にする
						if ((GetIsFinishRush() || (isDownBossLock && !(hasExclude && exIdx == -2)))) {
							candIdx[0] = -2;
							candCount = 1;
							lockIdx = -2;
							return true;
						}

						candCount = 0;
						lockIdx = 0;
						bool isLock = false;
						float adx = aimDx;
						float ady = aimDy;
						float lockCos = kGripLockCos;

						if (hasAimDir == false) {
							// 何も倒してない時:向いてる方向を基準に、どの向きの杭でも狙える(近くて向きが合うものを優先)
							adx = player.isFacingRight ? 1.0f : -1.0f;
							ady = 0.0f;
							lockCos = -1.1f;
							// もう片方が掴んでたら、その反対側を基準にする
							if (hasExclude && exIdx >= 0 && exIdx < kStakeNum) {
								float awayX = player.pos.x - stakes[exIdx].pos.x;
								float awayY = player.pos.y - stakes[exIdx].pos.y;
								float awayLen = sqrtf(awayX * awayX + awayY * awayY);
								if (awayLen > 1.0f) {
									adx = awayX / awayLen;
									ady = awayY / awayLen;
								}
							}
						}

						// 近くて向きが合う杭を探す。1.0e9f はスコアの初期値(大きいほど悪い)
						float bestScore = 1.0e9f;
						for (int i = 0; i < kStakeNum; i++) {
							if (stakes[i].goneFrames > 0) {
								continue;   // 外れた杭は狙えない
							}
							if (ExactPlayerBattle::GripOnlyTarget() >= 0 && i != ExactPlayerBattle::GripOnlyTarget()) {
								continue;   // 杭を1本だけに絞っている間、他の杭は狙えない(見た目は残す)
							}
							if (hasExclude == true && i == exIdx) {
								continue;
							}
							float vx = stakes[i].pos.x - player.pos.x;
							float vy = stakes[i].pos.y - player.pos.y;
							float dist = sqrtf(vx * vx + vy * vy);
							// 背景GPは従来の照準判定を維持し、ボスGPだけアシストする。
							const bool bossGp = (i >= ExactPlayerBattle::BossAnchorStart());
							const float baseRange = PlayerTuning::values.lockRange;
							const float lockRange = baseRange * (bossGp ? BossCombatEditor::values.bossGripRangeMultiplier : 1.0f);
							if (dist > lockRange || dist < 40.0f) {
								continue;
							}
							if (candCount < kMaxGripCand) {
								candIdx[candCount] = i;
								candCount++;
							}
							float cosA = (vx * adx + vy * ady) / dist;
							const float targetCos = bossGp && hasAimDir ? BossCombatEditor::values.bossGripAimCos : lockCos;
							if (cosA >= targetCos) {
								// 近いほど、向きが合うほど優先。指定ターゲットは通常候補より常に優先する。
								float score = dist + (1.0f - cosA) * 400.0f;
								if (bossGp) score -= BossCombatEditor::values.bossGripPriorityBonus;
								if (i == ExactPlayerBattle::GripPriorityTarget()) score -= 1000000.0f;
								if (score < bestScore) {
									bestScore = score;
									isLock = true;
									lockIdx = i;
								}
							}
						}
						return isLock;
					};

				// 触手が出てるか(伸び・ロープ・引っ張り中。しまい中は含まない)
				bool isOut[2];
				for (int h = 0; h < 2; h++) {
					isOut[h] = (sets[h].isActive == true && sets[h].state == kSetOut && sets[h].gripPhase != kGripUnwind);
				}

#pragma region ラッシュ関係

				isDownBossLock = false;
				downBossScreenPos = {};
				if (GetIsFinishRush() && ExactPlayerBattle::dataFinishRush.onHit) {
					const ::Vector2 target = ExactPlayerBattle::GetFinishRushTarget();
					downBossScreenPos = { target.x, static_cast<float>(kWindowHeight) - target.y };
				}
				else if (ExactPlayerBattle::dataFinishRush.bossPtr != nullptr &&
					(ExactPlayerBattle::dataFinishRush.bossPtr->GetIsStunned() || GetIsFinishRush())) {
					::Vector2 bPos = ExactPlayerBattle::dataFinishRush.bossPtr->GetPosition();
					// ワールド座標(Y上向き) → サンプル座標(Y下向き)へ変換
					downBossScreenPos = { bPos.x, static_cast<float>(kWindowHeight) - bPos.y };

					float dx = downBossScreenPos.x - player.pos.x;
					float dy = downBossScreenPos.y - player.pos.y;
					float dist = sqrtf(dx * dx + dy * dy);
					float bossRange = PlayerTuning::values.lockRange * BossCombatEditor::values.bossGripRangeMultiplier;

					if (dist <= bossRange && dist >= 40.0f) {
						// 入力方向がある場合は向きの一致（cos）もチェック
						bool aimOk = true;
						if (hasAimDir) {
							float cosA = (dx * aimDx + dy * aimDy) / dist;
							if (cosA < BossCombatEditor::values.bossGripAimCos) {
								aimOk = false;
							}
						}
						if (aimOk) {
							isDownBossLock = true;
						}
					}
				}

#pragma endregion

				// 狙いマーク:まだ出してない触手が狙う杭を出す(もう片方が掴んでる杭は除く)
				gripCandCount = 0;
				isGripLock = false;
				{
					int markSet = -1;
					for (int h = 0; h < 2; h++) {
						if (isOut[h] == false) {
							markSet = h;
							break;
						}
					}
					gripMarkSet = markSet;
					if (markSet >= 0) {
						int markOther = 1 - markSet;
						bool markHasEx = isOut[markOther];
						int markExIdx = sets[markOther].gripIdx;
						isGripLock = FindLock(markHasEx, markExIdx, gripCand, gripCandCount, gripLockIdx);
					}
				}

				// 入力方向の矢印:入力方向へプレイヤーの周りを回り込む(近いほうまわり)
				if (hasAimDir == true) {
					float targetAng = atan2f(inY, inX);
					if (aimArrowAlpha <= 0.01f) {
						aimArrowAng = targetAng;   // 出始めはその向きにいきなり出す
					}
					float diffAng = targetAng - aimArrowAng;
					while (diffAng > kPi) { diffAng -= 2.0f * kPi; }
					while (diffAng < -kPi) { diffAng += 2.0f * kPi; }
					aimArrowAng += diffAng * kAimArrowFollow;
					aimArrowAlpha += 0.3f;
					if (aimArrowAlpha > 1.0f) { aimArrowAlpha = 1.0f; }
				}
				else {
					aimArrowAlpha -= 0.2f;
					if (aimArrowAlpha < 0.0f) { aimArrowAlpha = 0.0f; }
				}

				bool launchedFromReel = false;
				// 押している間だけ保持。巻き取り中に離した場合はGPの方向へ飛び出す。
				if (!GetIsFinishRush()) {
					int launchHand = -1;
					bool scriptedLaunch = false;
					bool releasedSwing = false;
					for (int h = 0; h < 2; ++h) {
						if (!isOut[h]) continue;
						TentacleSet& ts = sets[h];
						const bool released = !tentHold[h];
						if (ts.gripPhase == kGripHold && !releasePress && !released) {
							// 到達後の最初の移動フレームから、一定速度で巻き始める。
							ts.gripPhase = kGripPull;
							StartVibration(0.22f, 7);
							continue;
						}
						const bool pulling = ts.gripPhase == kGripPull;
						const bool holding = ts.gripPhase == kGripHold;
						// エンディング演出では杭の手前まで引き寄せたら自動で発射する。
						const bool scriptReady = pulling && ExactPlayerBattle::scriptedInput &&
							ts.ropeLen <= kGripReleaseDist + 0.01f;
						if (!released && !releasePress && !scriptReady) continue;
						releasedSwing |= holding;
						if (pulling && (launchHand < 0 || ts.reeledDistance > sets[launchHand].reeledDistance)) {
							launchHand = h;
							scriptedLaunch = scriptReady;
						}
						const int idx = ts.gripIdx;
						if (released && (holding || pulling) && idx >= 0 && idx < kStakeNum) {
							snapshot.releasedGrip[h] = idx;
							if (idx < ExactPlayerBattle::BossAnchorStart() && stakes[idx].goneFrames == 0 &&
								stakes[idx].hp <= 0.001f) {
								// 緩みはずし(耐久0):引き剥がしの演出(背景の剥がれ等)は出さず、
								// 杭がポロっと小さく跳ねて、そのまま下へ落ちる。
								const float dropVx = (rand() % 5 - 2) * 0.3f;   // -0.6 ~ +0.6 のわずかな横ずれ
								SpawnPeel(ts.gripPos.x, ts.gripPos.y, dropVx, -2.0f);
								RemoveStake(idx);
							}
						}
						ts.gripPhase = kGripUnwind;
						ts.releasedByInput = true;
						ts.whip = pulling ? 1.0f : 0.4f;      // 勢いよくほどける
						ts.unwindSpeed = 0.0f;
						ExactPlayerBattle::gripHitBlend[h] = 0.0f; // 被弾判定も外れた先端へ戻す
						isOut[h] = false;
					}
					// もう片方の触手がまだ掛かっている時は、そちらに引き戻されるだけで飛び立たない
					const bool otherStillHooked = launchHand >= 0 && sets[1 - launchHand].isActive &&
						sets[1 - launchHand].state == kSetOut &&
						(sets[1 - launchHand].gripPhase == kGripHold || sets[1 - launchHand].gripPhase == kGripPull);
					if (launchHand >= 0 && !otherStillHooked && (scriptedLaunch || sets[launchHand].reeledDistance > 0.001f)) {
						launchedFromReel = true;
						const TentacleSet& grip = sets[launchHand];
						const float rate = scriptedLaunch ? 1.0f : (std::min)(grip.reeledDistance / kGripLaunchFullDistance, 1.0f);
						const float launchSpeed = scriptedLaunch ? kScriptedLaunchSpeed : PlayerTuning::values.gripLaunchSpeed;
						const float speed = rate * launchSpeed;
						player.Velocity = { grip.pullDir.x * speed, grip.pullDir.y * speed };
						knockX = player.Velocity.x;
						knockTimer = kKnockHoldFrames;
						jumpReady = true;
						// 飛び立ちの演出:振動(勢いは巻き取った距離で変わる)
						launchPower = (std::max)(rate, 0.35f);
						StartVibration(0.2f + 0.35f * launchPower, 8);
						PlaySe(SeType::ShootTenacle);
					}
					else if (releasedSwing) {
						// 振り子だけを解除した場合は、揺れていた方向へそのまま飛ぶ。
						knockX = player.Velocity.x;
						knockTimer = kKnockHoldFrames;
					}
				}

				// 空いている手だけ射出する。
				for (int h = 0; h < 2; h++) {
					bool doShoot = false;
					//ラッシュ中
					if (GetIsFinishRush()) {

						doShoot =
							ExactPlayerBattle::dataFinishRush.isShoot &&
							ExactPlayerBattle::dataFinishRush.hand == h;
						// 遠い目を狙う場合も、飛行中の触手は連射で上書きしない。
						if (/*ExactPlayerBattle::dataFinishRush.onHit &&*/
							sets[h].isActive && sets[h].gripPhase == kGripReach) {
							doShoot = false;
						}
					}
					else {

						doShoot = tentPress[h] && !releasePress;
					}

					if (doShoot == false) {
						continue;
					}

					if (GetIsFinishRush()) {
						ExactPlayerBattle::dataFinishRush.isShoot = false; //フラグを消費
					}

					//ラッシュ中はすでに触手が伸びてても再射出させる
					if (isOut[h] && !GetIsFinishRush()) continue;

					// もう片方が掴んでる杭は狙わない。左右で別々の杭に掛けられる
					int other = 1 - h;
					bool hasEx = isOut[other];
					int exIdx = sets[other].gripIdx;
					int shotCand[kMaxGripCand];
					int shotCandCount = 0;
					int shotIdx = 0;
					bool isShotLock = FindLock(hasEx, exIdx, shotCand, shotCandCount, shotIdx);
					if (isShotLock == false) {
						continue;
					}

					// ゲートは杭の反対側。触手1本が杭へ伸びて巻き付く
					TentacleSet& ts = sets[h];
					memset(&ts, 0, sizeof(ts));
					ts.isActive = true;
					ts.state = kSetOut;
					ts.timer = 0;
					ts.gripPhase = kGripReach;
					ts.gripIdx = shotIdx;
					ts.isBossTarget = (shotIdx == -2 || GetIsFinishRush());

					//[-2]の場合はボスを、それ以外はこれまでどおり
					if (shotIdx == -2) {
						ts.gripPos = downBossScreenPos;
					}
					else {
						ts.gripPos = stakes[shotIdx].pos;
					}

					float toX = ts.gripPos.x - player.pos.x;
					float toY = ts.gripPos.y - player.pos.y;
					float toLen = sqrtf(toX * toX + toY * toY);
					if (toLen < 1.0f) {
						toLen = 1.0f;
					}
					ts.dir.x = toX / toLen;
					ts.dir.y = toY / toLen;
					ts.pullDir = ts.dir;
					ts.ropeLen = toLen;
					ts.gripSpin = (ts.dir.x >= 0.0f) ? 1.0f : -1.0f;
					float sideSign = (h == 0) ? -1.0f : 1.0f;   // 左の触手は左側、右の触手は右側のゲートから出る
					ts.gateOffset.x = -ts.dir.x * kGateBackX - ts.dir.y * sideSign * kGateSplit;
					ts.gateOffset.y = -ts.dir.y * kGateBackY + ts.dir.x * sideSign * kGateSplit;
					ts.gatePos.x = player.pos.x + ts.gateOffset.x;
					ts.gatePos.y = player.pos.y + ts.gateOffset.y;
					ts.t.phase = static_cast<float>(rand() % 628) / 100.0f;
					// ゲートはプレイヤーの後ろにあるので、最初から先端がプレイヤーの位置まで出た状態で始める。
					// 伸びる速さは変えずに、掴むまでのラグだけ減らす。
					if (!ts.isBossTarget) {
						ts.t.len = hypotf(ts.gateOffset.x, ts.gateOffset.y);
					}
					isOut[h] = true;

					PlaySe(SeType::ShootTenacle);
				}

				const Vector2 positionBeforeMove = player.pos;
				int pullHand = -1;
				int pullCount = 0;
				float distanceBeforeReel = 0.0f;

				//重力・移動処理
				if (GetIsFinishRush()) {
					player.Velocity = { 0.0f, 0.0f };
				}
				else {
					// プレイヤー(重力)

					if (!launchedFromReel) player.Velocity.y += PlayerTuning::values.gravity;
					if (player.Velocity.y > PlayerTuning::values.maxFallSpeed) {
						player.Velocity.y = PlayerTuning::values.maxFallSpeed;
					}

					// 両方を掛けているときは、最後にGPへ到達した手を優先して巻く(引いている本数も数える)。
					for (int h = 0; h < 2; ++h) {
						if (!sets[h].isActive || sets[h].gripPhase != kGripPull) continue;
						++pullCount;
						if (pullHand < 0 || sets[h].attachmentOrder > sets[pullHand].attachmentOrder) pullHand = h;
					}
					if (pullHand >= 0) {
						TentacleSet& grip = sets[pullHand];
						const float reelSpeed = ExactPlayerBattle::scriptedInput
							? kScriptedReelSpeed : PlayerTuning::values.gripPullSpeed;
						// 巻く触手や引く本数が変わったら、通り抜け往復をやり直す
						if (reelOwnerOrder != grip.attachmentOrder || reelPullCount != pullCount) {
							reelOwnerOrder = grip.attachmentOrder;
							reelPullCount = pullCount;
							reelSwing = false;
						}
						// 引いている各触手のGPへの向き。2本で引く時は互いに引っ張り合う(速さは1本の時を超えない)
						Vector2 dirSum = { 0.0f, 0.0f };
						for (int h = 0; h < 2; ++h) {
							if (!sets[h].isActive || sets[h].gripPhase != kGripPull) continue;
							const float hx = sets[h].gripPos.x - player.pos.x;
							const float hy = sets[h].gripPos.y - player.pos.y;
							const float hd = sqrtf(hx * hx + hy * hy);
							if (hd > 0.001f) {
								sets[h].pullDir = { hx / hd, hy / hd };
							}
							if (h == pullHand) distanceBeforeReel = hd;
							// 2本の時は、杭に近づくほどその触手の引く力を弱める(杭の手前でガクガクウサギしないように)
							const float weight = (pullCount >= 2)
								? (std::clamp)((hd - kGripReleaseDist) / kTugArriveBlend, 0.0f, 1.0f) : 1.0f;
							dirSum.x += sets[h].pullDir.x * weight;
							dirSum.y += sets[h].pullDir.y * weight;
						}
						const float toGripX = grip.gripPos.x - player.pos.x;
						if (ExactPlayerBattle::scriptedInput) {
							const float travel = (std::min)(reelSpeed, (std::max)(0.0f, distanceBeforeReel - kGripReleaseDist));
							reelVel = { grip.pullDir.x * travel, grip.pullDir.y * travel };
							if (fabsf(toGripX) > 0.1f) player.isFacingRight = toGripX > 0.0f;
						}
						else if (pullCount >= 2) {
							reelSwing = false;
							reelVel = { dirSum.x / pullCount * reelSpeed, dirSum.y / pullCount * reelSpeed };
							if (fabsf(reelVel.x) > kSwingFaceSpeed) player.isFacingRight = reelVel.x > 0.0f;
						}
						else {
							if (!reelSwing && distanceBeforeReel <= kGripReleaseDist) {
								reelSwing = true;
							}
							if (!reelSwing) {
								// GPが遠い間はと同じ一定速度で近づく
								reelVel = { grip.pullDir.x * reelSpeed, grip.pullDir.y * reelSpeed };
								if (fabsf(toGripX) > 0.1f) player.isFacingRight = toGripX > 0.0f;
							}
							else {
								// GPの近くは止まらずに通り抜け、反対側でGPへ引き戻されて、また通り抜ける（ぐわんぐわｎ）
								reelVel.x += grip.pullDir.x * kSwingPullAccel;
								reelVel.y += grip.pullDir.y * kSwingPullAccel;
								const float swingSpeed = hypotf(reelVel.x, reelVel.y);
								if (swingSpeed > reelSpeed) {
									reelVel.x *= reelSpeed / swingSpeed;
									reelVel.y *= reelSpeed / swingSpeed;
								}
								if (fabsf(reelVel.x) > kSwingFaceSpeed) player.isFacingRight = reelVel.x > 0.0f;
							}
							// ボタンを離した時は「いま向かっている向き」へ飛ぶ
							const float heading = hypotf(reelVel.x, reelVel.y);
							if (heading > 0.5f) {
								grip.pullDir = { reelVel.x / heading, reelVel.y / heading };
							}
						}
						player.Velocity = reelVel;
						knockX = 0.0f;
						knockTimer = 0;
					}

					// 移動(壁で止まる)
					if (MoveX(player.Velocity.x)) {
						player.Velocity.x = 0.0f;
						reelVel.x = 0.0f;
						knockX = 0.0f;
						knockTimer = 0;
					}
					if (MoveY(player.Velocity.y) == true) {
						player.Velocity.y = 0.0f;
						reelVel.y = 0.0f;
					}
				}

				// 引っ張り中の触手は、近づいた分だけロープが短くなる。Holdのままの触手だけ、ロープ長より遠くへは行けない。
				for (int h = 0; h < 2; ++h) {
					TentacleSet& grip = sets[h];
					if (!grip.isActive || grip.state != kSetOut ||
						(grip.gripPhase != kGripHold && grip.gripPhase != kGripPull)) continue;

					const float dx = player.pos.x - grip.gripPos.x;
					const float dy = player.pos.y - grip.gripPos.y;
					const float distance = hypotf(dx, dy);
					if (grip.gripPhase == kGripPull) {
						grip.ropeLen = (std::min)(grip.ropeLen, distance);
						continue;
					}

					if (distance <= grip.ropeLen || distance < 1.0f) continue;
					const float nx = dx / distance;
					const float ny = dy / distance;
					MoveX(grip.gripPos.x + nx * grip.ropeLen - player.pos.x);
					MoveY(grip.gripPos.y + ny * grip.ropeLen - player.pos.y);
					const float outSpeed = player.Velocity.x * nx + player.Velocity.y * ny;
					if (outSpeed > 0.0f) {
						player.Velocity.x -= nx * outSpeed;
						player.Velocity.y -= ny * outSpeed;
						if (knockX * nx > 0.0f) knockX = 0.0f;
					}
				}

				//2本の触手で引き合って、プレイヤーの動きが止まったら、後から掛けた触手が勝つ。
				//先に掛けていた触手は外れる(2つの杭が十分離れていれば引きはがし成功、足りなければ失敗)。
				tugStrainHand = -1;
				tugStrain = 0.0f;
				if (pullCount >= 2 && pullHand >= 0 && !GetIsFinishRush()) {
					const int olderHand = 1 - pullHand;
					const float moved = hypotf(player.pos.x - positionBeforeMove.x, player.pos.y - positionBeforeMove.y);
					if (moved <= kTugStallMove) {
						++tugFrames;
					}
					else {
						tugFrames = (std::max)(0, tugFrames - 2);
					}
					if (tugFrames > 0) {
						tugStrainHand = olderHand;
						tugStrain = static_cast<float>((std::min)(tugFrames, kTugHoldFrames)) / kTugHoldFrames;
						if (tugFrames == 1) StartVibration(0.18f, 3);
						const int strainIdx = sets[olderHand].gripIdx;
						if (strainIdx >= 0 && strainIdx < kStakeNum && strainIdx < ExactPlayerBattle::BossAnchorStart()) {
							stakes[strainIdx].shakeUntil = frameCount + 2;
						}
					}
					if (tugFrames >= kTugHoldFrames) {
						tugFrames = 0;
						tugStrainHand = -1;
						tugStrain = 0.0f;
						TentacleSet& grip = sets[olderHand];
						const TentacleSet& leadingGrip = sets[pullHand];
						grip.gripPhase = kGripUnwind;
						grip.releasedByInput = true;
						grip.whip = 1.0f;
						grip.unwindSpeed = 0.0f;
						ExactPlayerBattle::gripHitBlend[olderHand] = 0.0f;

						const int index = grip.gripIdx;
						const float gap = hypotf(grip.gripPos.x - leadingGrip.gripPos.x, grip.gripPos.y - leadingGrip.gripPos.y);
						bool peeled = false;
						if (index >= 0 && index < kStakeNum) {
							if (index >= ExactPlayerBattle::BossAnchorStart()) {
								snapshot.yankTarget = index;
								snapshot.yankGap = gap;
								peeled = (gap >= kPeelNeedLen * 0.75f);   // ボスの引きはがしも、杭と同じ強い振動
							}
							else if (gap >= kPeelNeedLen * ExactPlayerBattle::PeelNeedRatio(1.0f - stakes[index].hp / kStakeHpMax) &&
								stakes[index].goneFrames == 0) {
								peeled = true;
								SpawnPeel(grip.gripPos.x, grip.gripPos.y, player.Velocity.x, player.Velocity.y - 4.0f);
								RemoveStake(index);
								snapshot.peeledBackground[olderHand] = index;
							}
						}
						PlaySe(SeType::ReflectGyro);
						StartVibration(peeled ? 0.5f : 0.35f, kGripSnapFrames);
						if (peeled) ++peelSuccessCount;   // ヒントの大きさ調整用
					}
				}
				else {
					tugFrames = 0;
				}

#pragma region 落下処理

				if (!GetIsFinishRush() && ExactPlayerBattle::IsOverCenterPit(player.pos.x)) {
					// 画面下端（または床から一定距離下）まで落ちたら発動
					if (player.pos.y >= ExactPlayerBattle::dataFallInPit.pitFallPosY) {
						// 1. 掴んでいる触手があれば解除（ロープで引っかかって戻れない現象を防ぐ）
						for (int h = 0; h < 2; h++) {
							if (sets[h].isActive && sets[h].state == kSetOut && sets[h].gripPhase != kGripUnwind) {
								sets[h].isActive = false;
								sets[h].gripIdx = -1;
								sets[h].gripTense = 0.0f;
							}
						}

						// 2. 連続判定を防ぐため位置を少し戻し、大ジャンプの初速を与える
						player.pos.y = ExactPlayerBattle::dataFallInPit.pitFallPosY - 1.0f;
						player.Velocity.y = -ExactPlayerBattle::dataFallInPit.recoveryJumpPow; // ステージ上空まで戻る強さ（要調整）
						jumpReady = true;                                          // 復帰後に空中ジャンプ可能にする

						// 3. ステージ側へダメージ発生を通知
						snapshot.fellInPit = true;
					}
				}

#pragma endregion

				if (pullHand >= 0 && sets[pullHand].isActive) {
					TentacleSet& grip = sets[pullHand];
					const float dx = grip.gripPos.x - player.pos.x;
					const float dy = grip.gripPos.y - player.pos.y;
					const float distanceAfterReel = sqrtf(dx * dx + dy * dy);
					// GP自体の移動や壁で止まった分は飛び出し速度に加えない。
					grip.reeledDistance += (std::clamp)(distanceBeforeReel - distanceAfterReel, 0.0f,
						PlayerTuning::values.gripPullSpeed);
				}

				// プレイヤーのアニメーション
				if (isGround == false && player.Velocity.y < 0.0f) {
					playerTex = playerJumpTex;
					playerAnim = ExactPlayerBattle::kAnimJump;
				}
				else if (isGround == false) {
					playerTex = playerFallTex;
					playerAnim = ExactPlayerBattle::kAnimFall;
				}
				else if (player.Velocity.x != 0.0f) {
					playerTex = playerWalkTex;
					playerAnim = ExactPlayerBattle::kAnimWalk;
				}
				else {
					playerTex = playerIdleTex;
					playerAnim = ExactPlayerBattle::kAnimIdle;
				}

				animationTimer++;
				if (animationTimer >= kAnimationSpeed) {
					animationTimer = 0;
					animationFrame++;
					if (animationFrame >= kAnimationFrameCount) {
						animationFrame = 0;
					}
				}


				// 触手とゲートの更新
				for (int s = 0; s < 2; s++) {
					TentacleSet& ts = sets[s];
					if (ts.isActive == false) {
						continue;
					}

					ts.timer++;
					ts.whip *= kWhipDecay;
					if (ts.whip < 0.02f) {
						ts.whip = 0.0f;
					}

					// ゲートはプレイヤーに少し遅れてついてくる
					{
						float followX = player.pos.x + ts.gateOffset.x;
						float followY = player.pos.y + ts.gateOffset.y;
						// 画面外に出ないよう制限
						if (followX < 16.0f) { followX = 16.0f; }
						if (followX > static_cast<float>(kWindowWidth) - 16.0f) { followX = static_cast<float>(kWindowWidth) - 16.0f; }
						if (followY < 16.0f) { followY = 16.0f; }
						if (followY > static_cast<float>(kWindowHeight) - 16.0f) { followY = static_cast<float>(kWindowHeight) - 16.0f; }
						ts.gatePos.x += (followX - ts.gatePos.x) * kGateFollow;
						ts.gatePos.y += (followY - ts.gatePos.y) * kGateFollow;
					}

					if (ts.state == kSetOut) {
						// ゲートの開き
						ts.gateOpen = static_cast<float>(ts.timer) / kGateOpenFrames;
						if (ts.gateOpen > 1.0f) {
							ts.gateOpen = 1.0f;
						}

						// ゲートの口は常に杭のほうを向く(2つは左右にずらす)
						float gx = ts.gripPos.x - ts.gatePos.x;
						float gy = ts.gripPos.y - ts.gatePos.y;
						float gl = sqrtf(gx * gx + gy * gy);
						if (gl > 1.0f) {
							ts.dir.x = gx / gl;
							ts.dir.y = gy / gl;
						}
						float sideSign = (s == 0) ? -1.0f : 1.0f;
						ts.gateOffset.x = -ts.dir.x * kGateBackX - ts.dir.y * sideSign * kGateSplit;
						ts.gateOffset.y = -ts.dir.y * kGateBackY + ts.dir.x * sideSign * kGateSplit;

						GripPath gp;
						BuildGripPath(ts.gatePos, ts.gripPos, ts.gripSpin, gp);

						Tentacle& gt = ts.t;   // 杭に巻き付く触手
						if (ts.gripPhase == kGripReach) {

							float reachSpeed = PlayerTuning::values.gripReachSpeed;
							if (ts.isBossTarget) {
								reachSpeed *= ExactPlayerBattle::dataFinishRush.moveSpeedMug;
								if (ExactPlayerBattle::dataFinishRush.onHit) reachSpeed = (std::max)(reachSpeed, 72.0f);
							}

							gt.len += reachSpeed;

							// 先端位置取得
							Vector2 tipPos = GripPathPoint(gp, gt.len);

							// ボス4は触手が目まで届いた時点で実際の連打を確定する。
							const auto onHit = ExactPlayerBattle::dataFinishRush.onHit;
							if (onHit && GetIsFinishRush() && ts.isBossTarget && !ts.hitDone && gt.len >= gp.legLen) {
								ts.hitDone = true;
								onHit();
							}
							// 既存ボスのラッシュ用ヒット判定
							else if (!onHit && ts.isBossTarget && !ts.hitDone) {
								const float dx = tipPos.x - ts.gripPos.x;
								const float dy = tipPos.y - ts.gripPos.y;

								if (dx * dx + dy * dy <= ExactPlayerBattle::dataFinishRush.bossHitRadius * ExactPlayerBattle::dataFinishRush.bossHitRadius) {
									ts.hitDone = true;

									// ボスへ通知
									if (ExactPlayerBattle::dataFinishRush.bossPtr) {
										if (!GetIsFinishRush()) {
											// ダウン中ボスへの初撃ヒット → タコ殴りラッシュ開始
											ExactPlayerBattle::dataFinishRush.bossPtr->StartFinishRush();
										}
										else {
											// ラッシュ中の連撃ヒット → ダメージを与える
											ExactPlayerBattle::dataFinishRush.bossPtr->DamageByFinishRash();
										}
									}
								}
							}
							if (gt.len >= gp.legLen) {
								gt.len = gp.legLen;
								// 接続を記録し、次の移動フレームでボタン入力に応じて巻く。
								float reachDx = ts.gripPos.x - player.pos.x;
								float reachDy = ts.gripPos.y - player.pos.y;
								float reachDist = sqrtf(reachDx * reachDx + reachDy * reachDy);
								if (reachDist > 1.0f) {
									ts.pullDir.x = reachDx / reachDist;
									ts.pullDir.y = reachDy / reachDist;
								}
								ts.ropeLen = reachDist;
								ts.attachmentOrder = ++attachmentCount;
								jumpReady = true;

								//--------------------------------
								// ラッシュは刺さったら即消す
								//--------------------------------
								if (ts.isBossTarget) {
									ts.gripPhase = kGripUnwind;
								}
								else if (tentHold[s]) {
									// ボタンを押したままなら、掴んだ瞬間から巻き始める
									ts.gripPhase = kGripPull;
									if (!ExactPlayerBattle::scriptedInput) {
										StartVibration(0.22f, 7);
									}
								}
								else {
									ts.gripPhase = kGripHold;
								}
							}

						}
						else if (ts.gripPhase == kGripHold) {
							// 巻き付いたまま。伸びきってる間はピンと張る
							gt.len = gp.total;
							float holdDx = player.pos.x - ts.gripPos.x;
							float holdDy = player.pos.y - ts.gripPos.y;
							float holdDist = sqrtf(holdDx * holdDx + holdDy * holdDy);
							float tenseTarget = (holdDist >= ts.ropeLen - 3.0f) ? 1.0f : 0.0f;
							ts.gripTense += (tenseTarget - ts.gripTense) * 0.3f;
						}
						else if (ts.gripPhase == kGripPull) {
							const int idx = ts.gripIdx;
							if (s == pullHand && idx >= 0 && idx < kStakeNum) {
								if (idx >= ExactPlayerBattle::BossAnchorStart()) {
									snapshot.loosenTarget[s] = idx;
									snapshot.loosenDelta[s] = PlayerTuning::LoosenPerFrame();
								}
								else if (stakes[idx].goneFrames == 0) {
									float& hp = stakes[idx].hp;
									hp = (std::max)(0.0f, hp - kStakeHpMax * PlayerTuning::LoosenPerFrame());
								}
							}
							// 到着して止まった後も、触手はGPに巻き付いたまま。
							gt.len = (std::min)(gp.total, gt.len + PlayerTuning::values.gripReachSpeed);
						}
						else if (ts.gripPhase == kGripUnwind) {
							// 巻きを解きながらゲートへしまう
							if (ts.releasedByInput) {
								//巻き付きを一気にほどき、そのまま鞭のように加速してゲートへ戻る
								if (gt.len > gp.legLen + 0.5f) {
									gt.len = (std::max)(gp.legLen, gt.len - (std::max)(gp.spiralLen, 1.0f) / kWhipUnwindFrames);
								}
								else {
									gt.len = (std::min)(gt.len, gp.legLen);
									if (ts.unwindSpeed < 1.0f) {
										ts.unwindSpeed = (std::max)(gp.legLen * kWhipStartRate, 6.0f);
									}
									gt.len -= ts.unwindSpeed;
									ts.unwindSpeed *= kWhipAccel;
								}
							}
							else {
								gt.len -= gp.total / kGripUnwindFrames;
							}
							if (gt.len <= 0.0f) {
								gt.len = 0.0f;
								ts.state = kSetRetract;
								ts.timer = 0;
								ts.t.retractFrom = ts.t.len;
								continue;
							}
						}

						// 引っ張り中:長さは変えない。ゲートが杭に近づいて直線部分が短くなった分、先端が杭に巻き付く。ピンと張ってゆれない
						if (ts.gripPhase == kGripPull) {
							if (gt.len > gp.total) {
								gt.len = gp.total;
							}
							if (gt.len < gp.legLen) {
								gt.len = gp.legLen;
							}
							// 見た目の張りを滑らかに変える。巻き取り速度は一定。
							ts.gripTense += (1.0f - ts.gripTense) * 0.25f;
						}
						else if (ts.gripPhase == kGripUnwind) {
							ts.gripTense -= 0.15f;
							if (ts.gripTense < 0.0f) { ts.gripTense = 0.0f; }
						}

					}
					else if (ts.state == kSetRetract) {
						// 触手をゲートへ戻す
						if (ts.timer <= kRetractFrames) {
							float p = static_cast<float>(ts.timer) / kRetractFrames;
							// 触手の長さを戻す
							ts.t.len = ts.t.retractFrom * (1.0f - p * p);
						}
						else {
							// 触手を完全にしまう
							ts.t.len = 0.0f;
							// ゲートを閉じる
							ts.gateOpen = 1.0f - static_cast<float>(ts.timer - kRetractFrames) / kGateCloseFrames;
							if (ts.gateOpen <= 0.0f) {
								ts.gateOpen = 0.0f;
								ts.isActive = false;
							}
						}
					}
				}

				// 触手の形を計算
				// s:触手セットの番号(1セット1本)
				for (int s = 0; s < 2; s++) {
					TentacleSet& ts = sets[s];
					if (ts.isActive == false) {
						continue;
					}
					// ゲート → 杭の接点 → 渦、の経路に沿って点を並べる
					Tentacle& tn = ts.t;
					GripPath gp;
					BuildGripPath(ts.gatePos, ts.gripPos, ts.gripSpin, gp);
					float visLen = tn.len;
					if (visLen > gp.total) {
						visLen = gp.total;
					}
					for (int i = 0; i <= kTentacleSeg; i++) {
						float sArc = visLen * static_cast<float>(i) / kTentacleSeg;
						Vector2 p = GripPathPoint(gp, sArc);
						// 直線部分だけゆらす(両端は動かさない。引っ張り中・ピンと張ってる間はゆれない)
						if (sArc < gp.legLen && gp.legLen > 1.0f) {
							float u = sArc / gp.legLen;
							float amp = 12.0f * sinf(kPi * u) * (1.0f - ts.gripTense);
							float side = sinf(frameCount * 0.15f + tn.phase + u * 6.0f) * amp;
							// ほどいた直後は鞭のようにしなる
							side += sinf(frameCount * 1.1f - u * 12.0f) * kWhipAmp * ts.whip * sinf(kPi * u);
							// 拮抗中に引き負けそうな触手は、ピンと張ったまま細かく震える
							if (s == tugStrainHand) {
								side += sinf(frameCount * 2.4f) * 5.0f * tugStrain * sinf(kPi * u);
							}
							float lx = (gp.tangent.x - gp.gate.x) / gp.legLen;
							float ly = (gp.tangent.y - gp.gate.y) / gp.legLen;
							p.x += -ly * side;
							p.y += lx * side;
						}
						pts[s][i] = p;
					}
				}

				// 杭を初期状態に戻す(デバッグ用)
				if (keys[DIK_R] != 0 && preKeys[DIK_R] == 0) {
					ResetStakes();
				}

				// 外れた杭のリポップ
				for (int i = 0; i < kStakeNum; i++) {
					Stake& stk = stakes[i];
					if (stk.goneFrames > 0) {
						stk.goneFrames--;
						if (stk.goneFrames == 0) {
							stk.hp = kStakeHpMax;
							stk.shakeUntil = 0;
							stk.popFrames = kStakePopFrames;
						}
					}
					if (stk.popFrames > 0) {
						stk.popFrames--;
					}
				}

				// 抜けて飛ぶ杭
				for (int i = 0; i < kStakePeelMax; i++) {
					if (stakePeels[i].on == true) {
						stakePeels[i].x += stakePeels[i].vx;
						stakePeels[i].y += stakePeels[i].vy;
						stakePeels[i].vx *= 0.97f;
						stakePeels[i].vy += 0.6f;
						stakePeels[i].t++;
						if (stakePeels[i].t >= kPeelPieceFrames) {
							stakePeels[i].on = false;
						}
					}
				}

				// 1フレーム前の入力を保存
				preTentHold[0] = tentHold[0];
				preTentHold[1] = tentHold[1];
				preJumpHold = jumpHold;
				preReleaseHold = releaseHold;

				///
				/// ↑更新処理ここまで
				///

				///
			}
			if (draw) {
				RenderCamera::Scope camera(RenderCamera::Grip);
				/// ↓描画処理ここから
				///

				// 背景
				// stage draws background, preserve sample character and tentacle rendering.

				auto RoundPx = [](float v) -> int
					{
						return static_cast<int>(floorf(v + 0.5f));
					};

				// 絵をcx, cy・size・ang で描く
				auto DrawRotSprite = [&](int tex, float cx, float cy, float size, float ang, int srcX, int srcY, int srcW, int srcH, unsigned int col)
					{
						float half = size * 0.5f;
						float c = cosf(ang);
						float sn = sinf(ang);
						WorldQuad(
							RoundPx(cx + (-half) * c - (-half) * sn), RoundPx(cy + (-half) * sn + (-half) * c),
							RoundPx(cx + half * c - (-half) * sn), RoundPx(cy + half * sn + (-half) * c),
							RoundPx(cx + (-half) * c - half * sn), RoundPx(cy + (-half) * sn + half * c),
							RoundPx(cx + half * c - half * sn), RoundPx(cy + half * sn + half * c),
							srcX, srcY, srcW, srcH, tex, col);
					};

				// L/R表示をcx, cyに描く(setIdx 0=L 1=R)。
				// 触手の色で色分け。
				auto DrawLRBadge = [&](int setIdx, float cx, float cy, float size, unsigned int col)
					{
						//左
						if (setIdx == 0) {
							if (CheckInputAction(InputAction::TentaclePressL)) {
								ExactPlayerBattle::tentacleGuideLTexture[0].animNum = 1;
								ExactPlayerBattle::tentacleGuideLTexture[1].animNum = 1;
							}
							else {
								ExactPlayerBattle::tentacleGuideLTexture[0].animNum = 0;
								ExactPlayerBattle::tentacleGuideLTexture[1].animNum = 0;
							}

							int index = (GetIsConnectGamePad()) ? 0 : 1;
							Texture badge = ExactPlayerBattle::tentacleGuideLTexture[index];
							badge.color = col;
							DrawRotSprite(badge.tHandle, cx, cy, size, 0.0f,
								badge.refSize.x * badge.animNum, 0, badge.refSize.x, badge.refSize.y, badge.color);
						}
						//右
						else {
							if (CheckInputAction(InputAction::TentaclePressR)) {
								ExactPlayerBattle::tentacleGuideRTexture[0].animNum = 1;
								ExactPlayerBattle::tentacleGuideRTexture[1].animNum = 1;
							}
							else {
								ExactPlayerBattle::tentacleGuideRTexture[0].animNum = 0;
								ExactPlayerBattle::tentacleGuideRTexture[1].animNum = 0;
							}

							int index = (GetIsConnectGamePad()) ? 0 : 1;
							Texture badge = ExactPlayerBattle::tentacleGuideRTexture[index];
							badge.color = col;
							DrawRotSprite(badge.tHandle, cx, cy, size, 0.0f,
								badge.refSize.x * badge.animNum, 0, badge.refSize.x, badge.refSize.y, badge.color);
						}
					};

				// 点線の輪(外れた杭の跡)
				auto DrawDashRing = [&](float cx, float cy, float r, float rot, unsigned int col)
					{
						const int dashN = 16;
						for (int i = 0; i < dashN; i++) {
							float a0 = rot + i * (2.0f * kPi / dashN);
							float a1 = a0 + (2.0f * kPi / dashN) * 0.55f;
							for (int th = 0; th < 2; th++) {
								float rr = r + th;
								DrawWorldStrip(RoundPx(cx + cosf(a0) * rr), RoundPx(cy + sinf(a0) * rr),
									RoundPx(cx + cosf(a1) * rr), RoundPx(cy + sinf(a1) * rr), col);
							}
						}
					};

				// Floor supplied by stage scene.

				// 杭(ひっかけポイント)
				for (int si = 0; si < kStakeNum; si++) {
					Stake& stk = stakes[si];
					if (si >= ExactPlayerBattle::BossAnchorStart()) continue;
					if (ExactPlayerBattle::largeArena && stk.goneFrames >= 900000) continue;
					if (ExactPlayerBattle::skyMode && stk.goneFrames > 0) continue;
					int px = RoundPx(stk.pos.x) - kTileSize / 2;
					int py = RoundPx(stk.pos.y) - kTileSize / 2;
					// 外れた杭の跡:薄い杭の影 + 点線の輪 + リポップまでの残り秒数を杭の位置に重ねて出す
					if (stk.goneFrames > 0) {
						int goneLeft = stk.goneFrames;
						float goneProg = 1.0f - static_cast<float>(goneLeft) / kStakeRespawnFrames;
						float mcx = static_cast<float>(px + kTileSize / 2);
						float mcy = static_cast<float>(py + kTileSize / 2);
						bool isSoon = (goneLeft <= 120);   // 残り2秒を切ったら点滅
						DrawStakeSprite(px, py, kTileSize, 0xC8C8C800 | static_cast<unsigned int>(50 + static_cast<int>(90.0f * goneProg)));
						unsigned int ringA = (isSoon == true && (frameCount / 6) % 2 == 0) ? 255 : 150;
						DrawDashRing(mcx, mcy, kGripRadius + 6.0f, frameCount * 0.02f, 0xFFFFFF00 | ringA);
						int goneSec = (goneLeft + 59) / 60;
						if (goneSec > 99) { goneSec = 99; }
						if (numTex >= 0) {
							int goneDigits = 1;
							if (goneSec >= 10) { goneDigits = 2; }
							int goneW = kNumSpriteW * kNumScale;
							int goneH = kNumSpriteH * kNumScale;
							int goneX0 = RoundPx(mcx) - (goneDigits * goneW + (goneDigits - 1) * kNumGap) / 2;
							int goneY0 = RoundPx(mcy) - goneH / 2;
							unsigned int goneCol = 0xFFFFFFFF;
							if (isSoon == true) {
								goneCol = 0xFFD746FF;
							}
							for (int pass = 0; pass < 2; pass++) {   // 0:黒い影 1:本体
								int off = 0;
								unsigned int c = goneCol;
								if (pass == 0) {
									off = 2;
									c = 0x000000D0u;
								}
								for (int d = 0; d < goneDigits; d++) {
									int digit = goneSec;
									if (goneDigits == 2) {
										if (d == 0) { digit = goneSec / 10; }
										else { digit = goneSec % 10; }
									}
									int dx = goneX0 + d * (goneW + kNumGap) + off;
									int dy = goneY0 + off;
									WorldQuad(dx, dy, dx + goneW, dy, dx, dy + goneH, dx + goneW, dy + goneH,
										digit * kNumSpriteW, 0, kNumSpriteW, kNumSpriteH, numTex, c);
								}
							}
						}
						else {
							const auto point = Screen(RoundPx(mcx) - 8, RoundPx(mcy) - 8);
							if (RenderCamera::Visible()) GameViewport::ScreenPrintf(point.x, point.y, "%d", goneSec);
						}
						continue;
					}

					// 杭:絵があれば絵、無ければ仮の茶色い丸
					// 耐久が減るほど赤黒く濃くなってひびが入る。0に近いと点滅。引き伸ばされた直後は震える
					float hpRate = stk.hp / kStakeHpMax;
					if (hpRate < 0.0f) { hpRate = 0.0f; }
					if (hpRate > 1.0f) { hpRate = 1.0f; }
					float dmgRate = 1.0f - hpRate;
					float stakeBright = kStakeDamagedTint + (1.0f - kStakeDamagedTint) * hpRate;
					unsigned int stakeTint = (static_cast<unsigned int>(255.0f * (0.45f + 0.55f * stakeBright)) << 24) | (static_cast<unsigned int>(255.0f * stakeBright) << 16) | (static_cast<unsigned int>(255.0f * stakeBright * 0.9f) << 8) | 0xFF;
					unsigned int fallbackTint = (static_cast<unsigned int>(139.0f * (0.45f + 0.55f * stakeBright)) << 24) | (static_cast<unsigned int>(90.0f * stakeBright) << 16) | (static_cast<unsigned int>(43.0f * stakeBright) << 8) | 0xFF;
					int shakeX = 0;
					if (frameCount < stk.shakeUntil) {
						shakeX = (frameCount % 2 == 0) ? static_cast<int>(kStakeShakePx) : -static_cast<int>(kStakeShakePx);
					}
					float mcx = static_cast<float>(px + kTileSize / 2 + shakeX);
					float mcy = static_cast<float>(py + kTileSize / 2);

					// リポップ直後:大きくなって、少し行き過ぎてから落ち着く
					float popScale = 1.0f;
					if (stk.popFrames > 0) {
						float pt = 1.0f - static_cast<float>(stk.popFrames) / kStakePopFrames;
						popScale = (pt < 0.7f) ? 1.15f * (pt / 0.7f) : 1.15f - 0.15f * ((pt - 0.7f) / 0.3f);
						if (popScale < 0.05f) { popScale = 0.05f; }
						float burstR = kGripRadius + 24.0f * pt;
						WorldEllipse(RoundPx(mcx), RoundPx(mcy), static_cast<int>(burstR), static_cast<int>(burstR), 0.0f, 0xFFFFFF00 | static_cast<unsigned int>(200.0f * (1.0f - pt)), kFillModeWireFrame);
					}
					int drawSize = static_cast<int>(kTileSize * popScale);
					int drawX = px + (kTileSize - drawSize) / 2 + shakeX;
					int drawY = py + (kTileSize - drawSize) / 2;
					if (DrawStakeSprite(drawX, drawY, drawSize, stakeTint) == false) {
						int fr = static_cast<int>(kGripRadius * popScale);
						WorldEllipse(RoundPx(mcx), RoundPx(mcy), fr, fr, 0.0f, fallbackTint, kFillModeSolid);
					}

					if (hpRate < 1.0f) {
						int gr = static_cast<int>(kGripRadius);
						// 傷んだ分だけ赤黒い色を重ねる
						WorldEllipse(RoundPx(mcx), RoundPx(mcy), gr, gr, 0.0f, 0x3C000000 | static_cast<unsigned int>(140.0f * dmgRate), kFillModeSolid);
						// 耐久が3割を切ったら赤く点滅(もうすぐ外れる)
						if (hpRate < 0.3f && (frameCount / 4) % 2 == 0) {
							WorldEllipse(RoundPx(mcx), RoundPx(mcy), gr, gr, 0.0f, 0xFF281450, kFillModeSolid);
						}
						// ひび割れ:傷むほど本数が増える(最大4本)
						static const float kCrack[4][6] = {
							{ -2.0f, -17.0f,  3.0f,  -8.0f, -4.0f,  -1.0f },
							{ 10.0f,  -6.0f,  4.0f,   0.0f,  9.0f,   9.0f },
							{ -12.0f,  4.0f, -5.0f,   6.0f, -8.0f,  15.0f },
							{ 3.0f,    8.0f, -1.0f,  12.0f,  6.0f,  17.0f },
						};
						int crackN = static_cast<int>(dmgRate * 4.99f);
						for (int c = 0; c < crackN; c++) {
							int cx0 = RoundPx(mcx + kCrack[c][0]);
							int cy0 = RoundPx(mcy + kCrack[c][1]);
							int cx1 = RoundPx(mcx + kCrack[c][2]);
							int cy1 = RoundPx(mcy + kCrack[c][3]);
							int cx2 = RoundPx(mcx + kCrack[c][4]);
							int cy2 = RoundPx(mcy + kCrack[c][5]);
							for (int th = 0; th < 2; th++) {
								DrawWorldStrip(cx0 + th, cy0, cx1 + th, cy1, 0x200800FFu);
								DrawWorldStrip(cx1 + th, cy1, cx2 + th, cy2, 0x200800FFu);
							}
						}

					}
				}

				// 引っ張ってる触手だけ明るくする(引っ張ってない触手は普通の色のまま)
				bool isPulling[2];
				bool isPeelReady[2];   // この触手を引っ張ればもう片方の杭を引きはがせる
				unsigned int drawCol[2];
				unsigned int glowCol[2];
				for (int h = 0; h < 2; h++) {
					isPulling[h] = (sets[h].isActive == true && sets[h].state == kSetOut && sets[h].gripPhase == kGripPull);
					isPeelReady[h] = false;
				}

				for (int h = 0; h < 2; h++) {
					int holdH = 1 - h;   // 引きはがされる側の触手
					if (sets[holdH].isActive == false || sets[holdH].state != kSetOut || (sets[holdH].gripPhase != kGripHold && sets[holdH].gripPhase != kGripPull)) {
						continue;
					}
					if (sets[h].isActive == true && sets[h].state == kSetOut && sets[h].gripPhase != kGripUnwind &&
						sets[h].attachmentOrder > sets[holdH].attachmentOrder) {
						float gapX = sets[holdH].gripPos.x - sets[h].gripPos.x;
						float gapY = sets[holdH].gripPos.y - sets[h].gripPos.y;
						float gapLen = sqrtf(gapX * gapX + gapY * gapY);
						//2つの杭が必要距離(耐久が減るほど短い)以上離れてて、掛かってるロープの長さより遠い(引くとロープが限界まで伸びる)
						const int holdIdx = sets[holdH].gripIdx;
						float needLen = kPeelNeedLen;
						if (holdIdx >= 0 && holdIdx < kStakeNum && holdIdx < ExactPlayerBattle::BossAnchorStart()) {
							needLen *= ExactPlayerBattle::PeelNeedRatio(1.0f - stakes[holdIdx].hp / kStakeHpMax);
						}
						if (gapLen >= needLen && gapLen > sets[holdH].ropeLen) {
							isPeelReady[h] = true;
						}
					}
				}
				float peelWave = 0.5f + 0.5f * sinf(frameCount * kPeelReadyPulse);

				// ---- 「もう1本を！」判定 ----
				// 条件1: いずれかの手が杭を掴んで巻いている / 条件2: もう片方の手が空いている(gripMarkSet>=0)
				// 条件3: 狙える候補の杭が、引きはがし成立の距離にある
				{
					for (int i = 0; i < kMaxGripCand; i++) hintCand[i] = false;
					hintTextIdx = -1;
					bool anyHint = false;
					if (gripMarkSet >= 0 && !GetIsFinishRush()) {
						const TentacleSet& hs = sets[1 - gripMarkSet];
						const int holdIdx = hs.gripIdx;
						const bool pulling = hs.isActive && hs.state == kSetOut && hs.gripPhase == kGripPull;
						if (pulling && holdIdx >= 0 && holdIdx < kStakeNum) {
							float needLen = kPeelNeedLen;
							if (holdIdx >= ExactPlayerBattle::BossAnchorStart()) needLen *= 0.75f;
							else needLen *= ExactPlayerBattle::PeelNeedRatio(1.0f - stakes[holdIdx].hp / kStakeHpMax);
							for (int i = 0; i < gripCandCount; i++) {
								const int idx = gripCand[i];
								if (idx < 0 || idx >= kStakeNum || idx == holdIdx) continue;
								if (stakes[idx].goneFrames != 0) continue;
								const float gx = stakes[idx].pos.x - hs.gripPos.x;
								const float gy = stakes[idx].pos.y - hs.gripPos.y;
								if (sqrtf(gx * gx + gy * gy) >= needLen) {
									hintCand[i] = true;
									anyHint = true;
									if (isGripLock && idx == gripLockIdx) hintTextIdx = idx;   // エイム先が成立する時だけ文字
								}
							}
						}
					}
					hintAlpha += anyHint ? 0.2f : -0.15f;
					hintAlpha = (std::clamp)(hintAlpha, 0.0f, 1.0f);
				}
				for (int h = 0; h < 2; h++) {
					float cr = static_cast<float>((kTentColor[h] >> 24) & 0xFF);
					float cg = static_cast<float>((kTentColor[h] >> 16) & 0xFF);
					float cb = static_cast<float>((kTentColor[h] >> 8) & 0xFF);
					unsigned int ca = 0xFF;
					if (isPulling[h] == true) {
						cr += (255.0f - cr) * kPullBright;
						cg += (255.0f - cg) * kPullBright;
						cb += (255.0f - cb) * kPullBright;
					}
					drawCol[h] = (static_cast<unsigned int>(cr) << 24) | (static_cast<unsigned int>(cg) << 16) | (static_cast<unsigned int>(cb) << 8) | ca;
					glowCol[h] = (drawCol[h] & 0xFFFFFF00u);
				}
				float glowWave = 0.5f + 0.5f * sinf(frameCount * kPullGlowSpeed);
				unsigned int glowAlpha = static_cast<unsigned int>(kPullGlowAlphaMin + (kPullGlowAlphaMax - kPullGlowAlphaMin) * glowWave);

				camera.Set(RenderCamera::Tentacle);
				// ゲート(触手の色で出す)
				for (int s = 0; s < 2; s++) {
					TentacleSet& ts = sets[s];
					if (ts.isActive == false || ts.gateOpen <= 0.0f) {
						continue;
					}
					float cx = ts.gatePos.x;
					float cy = ts.gatePos.y;

					// 杭に口を向ける細長いゲート
					float nx = ts.dir.x;
					float ny = ts.dir.y;
					float bx = -ny;
					float by = nx;
					float hw = kGateHalfW * (0.3f + 0.7f * ts.gateOpen);
					float hh = kGateHalfLen * ts.gateOpen;
					WorldQuad(
						static_cast<int>(cx - nx * hw - bx * hh), static_cast<int>(cy - ny * hw - by * hh),
						static_cast<int>(cx + nx * hw - bx * hh), static_cast<int>(cy + ny * hw - by * hh),
						static_cast<int>(cx - nx * hw + bx * hh), static_cast<int>(cy - ny * hw + by * hh),
						static_cast<int>(cx + nx * hw + bx * hh), static_cast<int>(cy + ny * hw + by * hh),
						0, 0, kGateSpriteW, kGateSpriteH, gateTex, drawCol[s]);
				}

				// 曲線を kTentacleStep px ごとに区切って、区切りごとに絵を貼る(太さは絵の真ん中を削って変える)
				// 区切りの点ごとに向き(法線)と太さを1回だけ計算。隣り合う区切りで点と幅を共有するので境目に隙間ができない
				for (int s = 0; s < 2; s++) {
					TentacleSet& ts = sets[s];
					if (ts.isActive == false) {
						continue;
					}
					// 0回目:普通に描く 1回目:引っ張ってる触手だけ加算で重ねて光らせる
					int passCount = (isPulling[s] == true || isPeelReady[s] == true) ? 2 : 1;
					for (int pass = 0; pass < passCount; pass++) {
						unsigned int tentCol = drawCol[s];
						if (pass == 1) {
							Novice::SetBlendMode(kBlendModeAdd);
							tentCol = glowCol[s] | glowAlpha;
						}
						Tentacle& tn = ts.t;
						if (tn.len >= 2.0f) {
							// 短い間は細くする
							float widthRate = tn.len / 80.0f;
							if (widthRate > 1.0f) {
								widthRate = 1.0f;
							}

							// 曲線を根元から先端へ kTentacleStep px ごとに区切る
							float sampleX[kTentacleMaxSample];
							float sampleY[kTentacleMaxSample];
							int sampleCount = 1;
							sampleX[0] = pts[s][0].x;
							sampleY[0] = pts[s][0].y;
							float pathLen = 0.0f;
							float need = kTentacleStep;
							for (int i = 0; i < kTentacleSeg; i++) {
								float ax = pts[s][i].x;
								float ay = pts[s][i].y;
								float bx = pts[s][i + 1].x;
								float by = pts[s][i + 1].y;
								float segLen = sqrtf((bx - ax) * (bx - ax) + (by - ay) * (by - ay));
								pathLen += segLen;
								float used = 0.0f;
								while (segLen - used >= need && sampleCount < kTentacleMaxSample - 2) {
									used += need;
									sampleX[sampleCount] = ax + (bx - ax) * (used / segLen);
									sampleY[sampleCount] = ay + (by - ay) * (used / segLen);
									sampleCount++;
									need = kTentacleStep;
								}
								need -= segLen - used;
							}

							// テクスチャの端数が1行未満でも、描画の終点を被弾判定の先端に合わせる。
							const Vector2 tip = pts[s][kTentacleSeg];
							int lastRows = 0;
							if (sampleX[sampleCount - 1] != tip.x || sampleY[sampleCount - 1] != tip.y) {
								lastRows = (std::clamp)(static_cast<int>((kTentacleStep - need) / kPixelScale + 0.5f), 1, kTentacleStepRows);
								sampleX[sampleCount] = tip.x;
								sampleY[sampleCount] = tip.y;
								++sampleCount;
							}
							const int stepCount = sampleCount - 1;

							// 区切りの点ごとの法線(曲線に直角)と太さ
							float perpX[kTentacleMaxSample];
							float perpY[kTentacleMaxSample];
							float halfSrcF[kTentacleMaxSample];   // 太さ(ドット数・片側)
							for (int n = 0; n < sampleCount; n++) {
								int prev = (n > 0) ? n - 1 : 0;
								int next = (n + 1 < sampleCount) ? n + 1 : sampleCount - 1;
								float vx = sampleX[next] - sampleX[prev];
								float vy = sampleY[next] - sampleY[prev];
								float vl = sqrtf(vx * vx + vy * vy);
								if (vl < 0.001f) {
									vx = 1.0f;
									vy = 0.0f;
									vl = 1.0f;
								}
								perpX[n] = -vy / vl;
								perpY[n] = vx / vl;

								// 今の長さに対して根元から先端へ細くなる(伸びてる途中も先端は鋭い)
								float t = (pathLen > 1.0f) ? (n * kTentacleStep) / pathLen : 1.0f;
								if (t > 1.0f) {
									t = 1.0f;
								}
								float h = kTentacleBaseHalfSrc * (1.0f - t) + kTentacleTipHalfSrc * t;
								h *= widthRate;
								if (h < 1.0f) {
									h = 1.0f;
								}
								halfSrcF[n] = h;
							}

							// 区切りごとに絵を左右2枚の四角形で貼る(上端は点n、下端は点n+1の値)
							for (int n = 0; n < stepCount; n++) {
								float wTop = halfSrcF[n] * kPixelScale;
								float wBot = halfSrcF[n + 1] * kPixelScale;
								int halfSrc = static_cast<int>((halfSrcF[n] + halfSrcF[n + 1]) * 0.5f + 0.5f);
								if (halfSrc < 1) {
									halfSrc = 1;
								}
								int srcHalfW = halfSrc * kPixelScale;

								int srcY = (n * kTentacleStepRows * kPixelScale) % kTentacleSpriteH;
								int rows = kTentacleStepRows;
								if (n == stepCount - 1 && lastRows >= 1) {
									rows = lastRows;
								}
								int srcRows = rows * kPixelScale;

								float cx0 = sampleX[n];
								float cy0 = sampleY[n];
								float cx1 = sampleX[n + 1];
								float cy1 = sampleY[n + 1];

								// 左半分
								WorldQuad(
									RoundPx(cx0 - perpX[n] * wTop), RoundPx(cy0 - perpY[n] * wTop),
									RoundPx(cx0), RoundPx(cy0),
									RoundPx(cx1 - perpX[n + 1] * wBot), RoundPx(cy1 - perpY[n + 1] * wBot),
									RoundPx(cx1), RoundPx(cy1),
									0, srcY, srcHalfW, srcRows, tentacleTex, tentCol);

								// 右半分
								WorldQuad(
									RoundPx(cx0), RoundPx(cy0),
									RoundPx(cx0 + perpX[n] * wTop), RoundPx(cy0 + perpY[n] * wTop),
									RoundPx(cx1), RoundPx(cy1),
									RoundPx(cx1 + perpX[n + 1] * wBot), RoundPx(cy1 + perpY[n + 1] * wBot),
									kTentacleSpriteW - srcHalfW, srcY, srcHalfW, srcRows, tentacleTex, tentCol);
							}
						}
						if (pass == 1) {
							Novice::SetBlendMode(kBlendModeNormal);
						}
					}
				}

				camera.Set(RenderCamera::Grip);
				for (int si = 0; si < kStakeNum; ++si) {
					Stake& stk = stakes[si];
					if (si >= ExactPlayerBattle::BossAnchorStart()) continue;
					if (ExactPlayerBattle::largeArena && stk.goneFrames >= 900000) continue;
					if (ExactPlayerBattle::skyMode && stk.goneFrames > 0) continue;
					if (stk.goneFrames > 0) continue;
					const float hpRate = (std::clamp)(stk.hp / kStakeHpMax, 0.0f, 1.0f);
					if (hpRate >= 1.0f) continue;
					const int px = RoundPx(stk.pos.x) - kTileSize / 2;
					const int py = RoundPx(stk.pos.y) - kTileSize / 2;
					const int barW = kTileSize - 8;
					const unsigned int barCol = (hpRate > 0.6f) ? 0x60E060FFu : ((hpRate > 0.3f) ? 0xF0C030FFu : 0xE04040FFu);
					WorldFillRect(px + 3, py + 1, barW + 2, 7, 0x000000C0u);
					WorldFillRect(px + 4, py + 2, static_cast<int>(barW * hpRate), 5, barCol);
				}

#pragma region 穴


#pragma endregion

				camera.Set(RenderCamera::Player);
				// プレイヤー画像は本編・チュートリアルで同じ描画処理を使う。
				ExactPlayerMotion::DrawPlayerBody(player.pos, player.isFacingRight, playerTex, animationFrame, playerAnim);

#pragma region 触手ガイド
				camera.Set(RenderCamera::Aim);
				// L/R表示:プレイヤーの左下にL、右下にR(触手の色で色分け)。
				// 杭に着いてる間はそのL/Rの周りを半円矢印2本が回る
				for (int s = 0; s < 2; s++) {
					float sideSign = (s == 0) ? -1.0f : 1.0f;
					float lrX = player.pos.x + sideSign * kLRUiOffsetX;
					float lrY = player.pos.y + kLRUiOffsetY;

					DrawLRBadge(s, lrX, lrY, kLRUiSize, drawCol[s]);
				}

#pragma endregion

				// 入力方向の矢印:プレイヤーの周りに入力方向を指して出る(狙ってる杭があれば黄色)
				if (aimArrowAlpha > 0.0f) {
					float ax = player.pos.x + cosf(aimArrowAng) * kAimArrowRadius;
					float ay = player.pos.y + sinf(aimArrowAng) * kAimArrowRadius;
					float half = kAimArrowSize * 0.5f;
					float c = cosf(aimArrowAng);
					float sn = sinf(aimArrowAng);
					unsigned int arrowAlpha = static_cast<unsigned int>(255.0f * aimArrowAlpha);
					unsigned int arrowColor = ((isGripLock == true) ? 0xFFE040FFu : 0xFFFFFFFFu) & 0xFFFFFF00u;
					arrowColor |= arrowAlpha;
					if (aimArrowTex >= 0) {
						WorldQuad(
							RoundPx(ax + (-half) * c - (-half) * sn), RoundPx(ay + (-half) * sn + (-half) * c),
							RoundPx(ax + half * c - (-half) * sn), RoundPx(ay + half * sn + (-half) * c),
							RoundPx(ax + (-half) * c - half * sn), RoundPx(ay + (-half) * sn + half * c),
							RoundPx(ax + half * c - half * sn), RoundPx(ay + half * sn + half * c),
							0, 0, kAimArrowSpriteSize, kAimArrowSpriteSize, aimArrowTex, arrowColor);
					}
					else {
						WorldEllipse(RoundPx(ax), RoundPx(ay), static_cast<int>(half * 0.5f), static_cast<int>(half * 0.5f), 0.0f, arrowColor, kFillModeSolid);
					}
				}

				// 触手が掴んでる杭に、その触手の色の輪とL/Rを出す。引っ張り中は輪が脈打つ
				for (int s = 0; s < 2; s++) {
					TentacleSet& ts = sets[s];
					if (ts.isActive == false || ts.state != kSetOut || ts.gripPhase == kGripUnwind) {
						continue;
					}
					float ringR = kGripRadius + 10.0f;
					if (ts.gripPhase == kGripPull) {
						ringR += 4.0f * sinf(frameCount * 0.5f);
					}
					bool isReadyRing = (isPeelReady[s] == true);
					if (isReadyRing == true) {
						ringR += 3.0f + 5.0f * peelWave;   // 巻き取れる:輪が膨らんで脈打つ
					}
					int ringX = RoundPx(ts.gripPos.x);
					int ringY = RoundPx(ts.gripPos.y);
					WorldEllipse(ringX, ringY, static_cast<int>(ringR), static_cast<int>(ringR), 0.0f, drawCol[s], kFillModeWireFrame);
					WorldEllipse(ringX, ringY, static_cast<int>(ringR) + 1, static_cast<int>(ringR) + 1, 0.0f, drawCol[s], kFillModeWireFrame);
					if (ts.gripPhase == kGripPull) {
						// 引っ張ってる杭は輪を太く(外側にもう2本)
						WorldEllipse(ringX, ringY, static_cast<int>(ringR) + 2, static_cast<int>(ringR) + 2, 0.0f, drawCol[s], kFillModeWireFrame);
						WorldEllipse(ringX, ringY, static_cast<int>(ringR) + 3, static_cast<int>(ringR) + 3, 0.0f, drawCol[s], kFillModeWireFrame);
					}
					if (isReadyRing == true) {
						// 輪を太く(外側にもう2本)
						WorldEllipse(ringX, ringY, static_cast<int>(ringR) + 2, static_cast<int>(ringR) + 2, 0.0f, drawCol[s], kFillModeWireFrame);
						WorldEllipse(ringX, ringY, static_cast<int>(ringR) + 3, static_cast<int>(ringR) + 3, 0.0f, drawCol[s], kFillModeWireFrame);
					}
					DrawLRBadge(s, static_cast<float>(ringX), ringY - ringR - kLRMarkSize * 0.5f - 2.0f, kLRMarkSize, drawCol[s]);

				}

				// 自動照準マーク:届く範囲の杭に薄いマーク、狙ってる杭には回る大きいマーク(次に撃つ触手の色。狙ってる杭にはL/R)
				for (int i = 0; i < gripCandCount; i++) {
					bool isTarget = (isGripLock == true && gripCand[i] == gripLockIdx);

					// -2(ダウン中のボス)ならボスの座標、それ以外なら杭の座標を使う
					float mx = (gripCand[i] == -2) ? downBossScreenPos.x : stakes[gripCand[i]].pos.x;
					float my = (gripCand[i] == -2) ? downBossScreenPos.y : stakes[gripCand[i]].pos.y;
					float half = (isTarget ? kGripMarkSize : kGripMarkSizeSub) * 0.5f;
					if (hintCand[i] && hintAlpha > 0.01f) {   // 「もう1本」候補は少し大きく、薄く光らせる
						const float hPulse = 0.5f + 0.5f * sinf(frameCount * 0.2f);
						half *= 1.0f + (0.15f + 0.15f * hPulse) * hintAlpha * (peelSuccessCount < kHintSmallFrom ? 1.0f : 0.6f);
						Novice::SetBlendMode(kBlendModeAdd);
						const int glowR = static_cast<int>(half * (1.2f + 0.3f * hPulse));
						WorldEllipse(RoundPx(mx), RoundPx(my), glowR, glowR, 0.0f,
							0xFFE04000u | static_cast<unsigned int>(70.0f * hintAlpha), kFillModeSolid);
						Novice::SetBlendMode(kBlendModeNormal);
					}

					float ang = 0.0f;
					unsigned int markBase = 0xFFFFFFFFu;
					if (gripMarkSet >= 0) {
						markBase = kTentColor[gripMarkSet];
					}
					unsigned int markColor = (markBase & 0xFFFFFF00u) | 0x70u;
					if (isTarget == true) {
						half *= 1.0f + 0.08f * sinf(frameCount * 0.25f);   // 脈打つ
						ang = frameCount * 0.04f;                           // ゆっくり回る
						markColor = markBase;
						unsigned int badgeColor = (gripMarkSet >= 0) ? kTentColor[gripMarkSet] : 0xFFFFFFFFu;
						if (gripMarkSet >= 0) {
							DrawLRBadge(gripMarkSet, mx, my + half + kLRMarkSize * 0.5f + 2.0f, kLRMarkSize, badgeColor);
						}
					}
					if (gripMarkTex >= 0) {
						float c = cosf(ang);
						float sn = sinf(ang);
						WorldQuad(
							RoundPx(mx + (-half) * c - (-half) * sn), RoundPx(my + (-half) * sn + (-half) * c),
							RoundPx(mx + half * c - (-half) * sn), RoundPx(my + half * sn + (-half) * c),
							RoundPx(mx + (-half) * c - half * sn), RoundPx(my + (-half) * sn + half * c),
							RoundPx(mx + half * c - half * sn), RoundPx(my + half * sn + half * c),
							0, 0, kGripMarkSpriteSize, kGripMarkSpriteSize, gripMarkTex, markColor);
					}
					else {
						// 絵が無い時の仮のマーク(丸枠)
						WorldEllipse(RoundPx(mx), RoundPx(my), static_cast<int>(half), static_cast<int>(half), 0.0f, markColor, kFillModeWireFrame);
					}
				}

				// ---- 「もう1本を！」 ----
				if (hintTextIdx >= 0 && hintAlpha > 0.01f) {
					static const int hintTex = TextureLoad::Optional("./resources/texture/player/hint_another.png");
					const float k = (std::clamp)((peelSuccessCount - kHintBigUntil) /
						static_cast<float>(kHintSmallFrom - kHintBigUntil), 0.0f, 1.0f);   // 0=初心者 1=慣れた
					const float tx = stakes[hintTextIdx].pos.x;
					const float ty0 = stakes[hintTextIdx].pos.y;

					// 触手の残像: 空いてる手の色の光の粒が、プレイヤーから杭へ流れる(慣れたら出さない)
					if (peelSuccessCount < kHintSmallFrom) {
						const unsigned int base = kTentColor[gripMarkSet] & 0xFFFFFF00u;
						Novice::SetBlendMode(kBlendModeAdd);
						for (int d = 0; d < 8; d++) {
							const float t = fmodf(d / 8.0f + frameCount * 0.02f, 1.0f);
							const float x = player.pos.x + (tx - player.pos.x) * t;
							const float y = player.pos.y + (ty0 - player.pos.y) * t;
							const float fade = sinf(t * 3.14159f);
							WorldEllipse(RoundPx(x), RoundPx(y), 5, 5, 0.0f,
								base | static_cast<unsigned int>(90.0f * fade * hintAlpha), kFillModeSolid);
						}
						Novice::SetBlendMode(kBlendModeNormal);
					}

					float scale = kHintScaleMax + (kHintScaleMin - kHintScaleMax) * k;
					scale *= 0.8f + 0.2f * hintAlpha;                       // ぽんと出る
					const float bob = sinf(frameCount * 0.15f) * 3.0f;
					const float ty = ty0 - kGripMarkSize * 0.5f - kHintTextOffsetY * scale - bob;
					const float hw = kHintTexW * scale * 0.5f, hh = kHintTexH * scale * 0.5f;
					const unsigned int a = static_cast<unsigned int>((190.0f + 65.0f * (1.0f - k)) * hintAlpha);
					if (hintTex >= 0) {
						WorldQuad(RoundPx(tx - hw), RoundPx(ty - hh), RoundPx(tx + hw), RoundPx(ty - hh),
							RoundPx(tx - hw), RoundPx(ty + hh), RoundPx(tx + hw), RoundPx(ty + hh),
							0, 0, kHintTexW, kHintTexH, hintTex, 0xFFFFFF00u | a);
					}
					else if (RenderCamera::Visible()) {   // 画像が無い間の仮表示
						const auto p = Screen(RoundPx(tx) - 50, RoundPx(ty) - 8);
						GameViewport::ScreenPrintf(p.x, p.y, "ANOTHER ONE!");
					}
				}

				camera.Set(RenderCamera::Grip);
				// 抜けて飛ぶ杭(だんだん薄く)
				for (int i = 0; i < kStakePeelMax; i++) {
					if (stakePeels[i].on == false) {
						continue;
					}
					float stakeFade = 1.0f - static_cast<float>(stakePeels[i].t) / kPeelPieceFrames;
					unsigned int stakeColor = 0xFFFFFF00u | static_cast<unsigned int>(255.0f * stakeFade);
					int spx = RoundPx(stakePeels[i].x);
					int spy = RoundPx(stakePeels[i].y);
					if (DrawStakeSprite(spx - kTileSize / 2, spy - kTileSize / 2, kTileSize, stakeColor) == false) {
						unsigned int fallbackColor = 0x8B5A2B00u | static_cast<unsigned int>(255.0f * stakeFade);
						WorldEllipse(spx, spy, static_cast<int>(kGripRadius), static_cast<int>(kGripRadius), 0.0f, fallbackColor, kFillModeSolid);
					}
				}

				camera.Set(RenderCamera::Hud);


				///
				/// ↑描画処理ここまで
			}
			///



		}

		snapshot.position = { player.pos.x,static_cast<float>(kWindowHeight) - player.pos.y };
		snapshot.bodyDamageCenter = ExactPlayerBattle::BodyDamageCenter(snapshot.position, playerTex, animationFrame, kPlayerHalfH);
		snapshot.velocity = { player.Velocity.x,-player.Velocity.y };
		snapshot.gripping = false;
		snapshot.pulling = false;
		snapshot.gripIndex = -1;
		for (int h = 0; h < 2; ++h) {
			// 描画される触手の終点を、そのままワールド座標の被弾判定に使う。
			snapshot.handTipActive[h] = sets[h].isActive && sets[h].t.len >= 2.0f;
			const Vector2 tip = pts[h][kTentacleSeg];
			snapshot.handTip[h] = { tip.x, static_cast<float>(kWindowHeight) - tip.y };
			snapshot.handGripIndex[h] =
				(sets[h].isActive && sets[h].state == kSetOut &&
					sets[h].gripPhase != kGripUnwind) ? sets[h].gripIdx : -1;
			snapshot.handAttached[h] = snapshot.handGripIndex[h] >= 0 &&
				(sets[h].gripPhase == kGripHold || sets[h].gripPhase == kGripPull);
			{   // 捕まっている間、被弾判定を杭の中心へ寄せる
				const int gi = snapshot.handGripIndex[h];
				if (snapshot.handAttached[h] && gi >= 0 && gi < kStakeNum) {
					ExactPlayerBattle::gripHitX[h] = stakes[gi].pos.x;
					ExactPlayerBattle::gripHitY[h] = static_cast<float>(kWindowHeight) - stakes[gi].pos.y;
				}
				float tx = snapshot.handTip[h].x, ty = snapshot.handTip[h].y;
				ExactPlayerBattle::ApplyGripHitBlend(h, snapshot.handAttached[h], update, tx, ty);
				snapshot.handTip[h] = { tx, ty };
			}
			using HandState = ExactPlayerBattle::HandState;
			snapshot.handState[h] = !sets[h].isActive ? HandState::Stored :
				snapshot.handAttached[h] ? HandState::Attached :
				sets[h].state == kSetRetract || sets[h].gripPhase == kGripUnwind ? HandState::Retracting : HandState::Reaching;
			snapshot.handPulling[h] = snapshot.handGripIndex[h] >= 0 &&
				sets[h].gripPhase == kGripPull;
		}
		for (int s = 0;s < 2;++s) {
			if (sets[s].isActive && sets[s].state == kSetOut &&
				sets[s].gripPhase != kGripUnwind) {
				snapshot.gripping = true;
				snapshot.gripIndex = sets[s].gripIdx;
				if (sets[s].gripPhase == kGripPull) snapshot.pulling = true;
			}
		}
		// 表示側(GetPeelNeedLen)用に、いまの杭の消耗を控える
		for (int i = 0; i < kStakeNum && i < PeelEditor::kGripCapacity; ++i) {
			ExactPlayerBattle::stakeWearRate[i] = 1.0f - stakes[i].hp / kStakeHpMax;
		}
	}


}


namespace ExactPlayerBattle {
	static bool pendingReset = true;
	static float startX = 420.0f;
	static Snapshot current = {};
	static int bossAnchorStart = 24;
	void RequestReleaseBossGrips() { releaseBossGripsRequested = true; }
	// ラッシュ中は通常移動を止め、全GPを解除する。
	void RequestReleaseAllGrips() { releaseAllGripsRequested = true; }

	/// <summary>
	/// 生成されたボスを取得
	/// </summary>
	/// <param name="boss"></param>
	void SetBoss(Boss* boss) { dataFinishRush.bossPtr = boss; }

	/// <summary>
	/// ラッシュのターゲット座標をセット
	/// </summary>
	void SetFinishRushTarget(Vector2 targetPos) {
		dataFinishRush.targetPos = targetPos;
	}

	void SetFinishRushHitCallback(void (*onHit)()) {
		dataFinishRush.onHit = onHit;
	}
	/// <summary>
	/// ラッシュのターゲット座標取得
	/// </summary>
	/// <returns></returns>
	Vector2 GetFinishRushTarget() {
		return dataFinishRush.targetPos;
	}
	/// <summary>
	/// タコ殴り演出開始処理
	/// </summary>
	/// <param name="enabled"></param>
	void SetIsFinishRush(bool enabled) {
		// すでにラッシュ中なら再初期化しない
		if (isFinishRush == enabled) return;

		isFinishRush = enabled;
		::SetIsFinishRush(enabled);
		SetBattleLook(!enabled);

		if (enabled) {
			dataFinishRush.attackTimer.Reset();
			dataFinishRush.hand = 0;
			dataFinishRush.isShoot = true;

			// ラッシュ開始時に両腕の触手をリセットしてすぐ撃てる状態にする
			RequestReleaseAllGrips();
		}
	}
	void SetBossAnchorStart(int index) {
		if (index == bossAnchorStart) return;
		// 背景GPの追加・削除で番号がずれたら、古い番号の接続を解除する。
		bossAnchorStart = index;
		RequestReleaseAllGrips();
	}
	void SetGripPriorityTarget(int index) { gripPriorityTarget = index; }
	int GripPriorityTarget() { return gripPriorityTarget; }
	void SetGripOnlyTarget(int index) { gripOnlyTarget = index; }
	int GripOnlyTarget() { return gripOnlyTarget; }
	void SetMovingAnchorCount(int count) { movingAnchorCount = count > 0 ? count : 0; }
	int BossAnchorStart() { return bossAnchorStart; }
	void SetStartX(float x) { startX = x; }
	float GetStartX() { return startX; }
	void SetLargeArena(bool enabled) {
		largeArena = enabled;
		ExactPlayerMotion::kWindowWidth = enabled ? 2500 : 1280;
		ExactPlayerMotion::kWindowHeight = enabled ? 1080 : 720;
		ExactPlayerMotion::kFloorY = enabled ? 1016.0f : 656.0f;
		skyMode = false; // ステージを切り替えるたびに空中モードは解除される
		gripPriorityTarget = -1;
		gripOnlyTarget = -1;
		scriptedInput = false;
	}
	// 床と天井をなくす(雲ステージ用)。SetLargeArenaの後に呼ぶこと。
	void SetSkyMode(bool enabled) {
		skyMode = enabled;
		ExactPlayerMotion::kFloorY = enabled ? 100000.0f : (largeArena ? 1016.0f : 656.0f);
	}
	// プレイヤーの位置・速度を次の更新で強制変更(ワールド座標・Y上向き)。
	void SetPlayerPose(Vector2 worldPos, Vector2 worldVelocity, bool restoreJump) {
		posePending = true; poseX = worldPos.x; poseY = worldPos.y;
		poseVX = worldVelocity.x; poseVY = worldVelocity.y; poseRestoreJump = restoreJump;
	}
	// trueの間、実入力を無視して「左触手を押している/いない」だけを外部から指定する。
	void SetScriptedInput(bool locked, bool holdLeftTentacle) {
		scriptedInput = locked; scriptedHoldL = holdLeftTentacle;
	}
	// 指定の杭の耐久・外れ状態を初期化する(落ちてきた杭を使い回す時に使う)。
	void RequestResetStake(int index) {
		if (index >= 0 && index < PeelEditor::kGripCapacity) stakeResetRequest[index] = true;
	}
	// 指定の杭を引きはがすのに必要な距離(判定と同じ値。円などの表示用)
	float GetPeelNeedLen(int index) {
		const float wear = (index >= 0 && index < PeelEditor::kGripCapacity) ? stakeWearRate[index] : 0.0f;
		return ExactPlayerMotion::kPeelNeedLen * PeelNeedRatio(wear);
	}
	void Reset() {
		pendingReset = true;
		lastBodyTex = -1;
		current = {};
		std::fill(std::begin(stakeResetRequest), std::end(stakeResetRequest), false);
		std::fill(std::begin(stakeWearRate), std::end(stakeWearRate), 0.0f);
		posePending = false;
		poseX = poseY = poseVX = poseVY = 0.0f;
		poseRestoreJump = false;
		skyMode = false;
		movingAnchorCount = 0;
		gripPriorityTarget = -1;
		gripOnlyTarget = -1;
		scriptedInput = false;
		scriptedHoldL = false;
		drawHidden = false;
		lookBlend = 0.0f;
		gripHitBlend[0] = gripHitBlend[1] = 0.0f;
		damageFlashFrames = 0;
		damageRequested = false;
		SetIsFinishRush(false);
		dataFinishRush = {};
		dataFallInPit.centerPitEnabled = false;
		releaseAllGripsRequested = false;
		releaseBossGripsRequested = false;

#pragma region テクスチャ取得

		tentacleGuideLTexture[0] = GetTexture(TextureType::TentacleGuideL);
		tentacleGuideLTexture[1] = GetTexture(TextureType::TentacleGuideJ);
		tentacleGuideRTexture[0] = GetTexture(TextureType::TentacleGuideR);
		tentacleGuideRTexture[1] = GetTexture(TextureType::TentacleGuideK);

#pragma endregion

	}



	void InitializeGrips(const ::Vector2* anchors, int count) {
		count = (std::clamp)(count, 0, PeelEditor::kGripCapacity);
		ExactPlayerMotion::Frame(false, false, true, anchors, count, current);
		pendingReset = false;
	}

	void Update(const ::Vector2* anchors, int count) {
		count = (std::clamp)(count, 0, PeelEditor::kGripCapacity);
		ExactPlayerMotion::Frame(true, false, pendingReset, anchors, count, current);
		releaseBossGripsRequested = false;
		releaseAllGripsRequested = false;
		//// 既存ボスのダメージ処理へ接続（5Fごとの暫定ラッシュ）。
		pendingReset = false;
	}
	void Draw() {
		lastBodyTex = -1;
		if (drawHidden) { lookBlend = 0.0f; return; }   // イベント中などは通常の見た目。戻ってきたら0からフェードで戦闘の見た目へ
		lookBlend += (battleLook ? 1.0f : -1.0f) / kLookFadeFrames;
		if (lookBlend < 0.0f) lookBlend = 0.0f;
		if (lookBlend > 1.0f) lookBlend = 1.0f;
		// ROUND演出中に先に描画されても、前の戦闘の座標や触手を表示しない。
		ExactPlayerMotion::Frame(false, true, pendingReset, nullptr, 0, current);
		pendingReset = false;

	}
	Snapshot GetSnapshot() { return current; }
	void SetPlayerTint(unsigned int color) { playerTint = color; }
	// コントローラー振動+赤点滅+揺れで、被弾を分かりやすくする。
	void NotifyPlayerDamaged() { damageRequested = true; }
	void SetPlayerShake(float x, float y) { playerShakeX = x; playerShakeY = y; }
	void SetDrawHidden(bool hidden) { drawHidden = hidden; }
	// 戦闘の見た目(暗い本体+白い外枠+判定の寄せ)の切り替え。falseにした瞬間に通常の見た目へ戻る(チュートリアル用)
	void SetBattleLook(bool on) {
		battleLook = on;
		if (!on) { lookBlend = 0.0f; gripHitBlend[0] = gripHitBlend[1] = 0.0f; }
	}
	float GetLookBlend() { return lookBlend; }   // 戦闘の見た目への切り替え具合(0〜1)
	void DrawPlayerHitbox(Vector2 center, float radius, unsigned int color, bool tentacle) {
		if (drawHidden) return;
		RenderCamera::Scope camera(tentacle ? RenderCamera::Tentacle : RenderCamera::Player);
		const int height = ExactPlayerMotion::kWindowHeight;
		const bool legacyWorld = largeArena && worldDraw;
		const auto screen = RenderCameraDraw::Point(static_cast<int>(std::lround(center.x)),
			static_cast<int>(std::lround(static_cast<float>(height) - center.y)), height, legacyWorld);
		const int px = (std::max)(1, RenderCameraDraw::Size(static_cast<int>(std::lround(radius)), legacyWorld));
		if (RenderCamera::Visible()) Novice::DrawEllipse(screen.x, screen.y, px, px, 0.0f, color, kFillModeWireFrame);
	}
	void DrawBattlePlayerAt(Vector2 screenPosition, bool faceRight, int texture, int animationFrame) {
		const float previousBlend = lookBlend;
		lookBlend = 1.0f;
		RenderCamera::Scope camera(RenderCamera::Player);
		ExactPlayerMotion::DrawPlayerBody(screenPosition, faceRight, texture, animationFrame, kAnimIdle);
		lookBlend = previousBlend;
	}

	void DrawPlayerBodyLast() {
		if (drawHidden || lastBodyTex < 0) { return; }
		Novice::DrawQuad(lastBodyQuad[0], lastBodyQuad[1], lastBodyQuad[2], lastBodyQuad[3],
			lastBodyQuad[4], lastBodyQuad[5], lastBodyQuad[6], lastBodyQuad[7],
			lastBodySrc[0], lastBodySrc[1], lastBodySrc[2], lastBodySrc[3], lastBodyTex, BodyTint());
	}

	/// <summary>
	/// ステージの大きさ取得
	/// </summary>
	/// <returns></returns>
	Vector2 GetArenaSize() {
		return {
			static_cast<float>(ExactPlayerMotion::kWindowWidth),
			static_cast<float>(ExactPlayerMotion::kWindowHeight)
		};
	}
}
