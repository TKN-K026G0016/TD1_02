#include "ExactPlayerBattle.h"
#include "GameOver.h"
#include "Effect.h"
#include "Play_Ui.h"
#include "RenderCameraDraw.h"
#include "CameraBackgroundTuning.h"
#include "AssetEditor.h"
#include "BossCloud.h"
#include <cmath>
#include <algorithm>
#include <cstdio>

namespace CloudRuntime {
	void CloudBoss::Draw() {
		RenderCamera::Scope camera(RenderCamera::Background);

#pragma region 背景

		//// 背景

		const auto& background = CameraBackgroundTuning::Current();
		const bool editedBackground = AssetEditor::DrawScrollingImage(AssetEditor::Background3,
			background.parallax ? CameraBackgroundTuning::backgroundTime * background.autoSpeed[0] : 0.0f);
		for (int i = 0; !editedBackground && i < kBgLimit; i++) {
			DrawTextureAsUI(bgTexture[i], { 640.0f, 360.0f + bgScrollY[i] }, { 1280.0f, 720.0f }, 0.0f);
			// 2枚目（1枚目の真上に繋げる分：上から降りてくる）
			DrawTextureAsUI(bgTexture[i], { 640.0f, 360.0f + bgScrollY[i] + 720.0f }, { 1280.0f, 720.0f }, 0.0f);
		}

#pragma endregion

		// 引きはがし演出
		DrawEffectAsBG();
		DrawPlayUiAsBackground();

		// 杭は、ラウンド1・2と同じ共通プレイヤー(ExactPlayerBattle)が、プレイヤーと一緒に描く(下のプレイヤー描画を参照)
		camera.Set(RenderCamera::Grip);

		// ボスの後ろから出てくるもの(太陽・雷の子雲・カエル弾)。ボスより奥、プレイヤーより奥
		camera.Set(RenderCamera::Attack);
		// 太陽(雲の後ろから出てくる)
		if (attack == 5 && sunR > 0.0f) {
			float d = sunR * 2.56f; // 画像の円の半径が画像の約78%なので、その分大きく描く
			DrawSpriteC(sprSun, kSunX, kSunY, d, d, 255.0f);
			// 60〜220フレームで、回りながら外へ広がって、また太陽のそばへ戻ってくる
			const float orbRate = sunR / 80.0f;
			for (int k = 0; k < 8; k++) {
				const Vector2 orb = SunOrbPosition(k);
				DrawSpriteC(sprOrbYellow, orb.x, orb.y, 24.0f * orbRate, 24.0f * orbRate, 255.0f * orbRate);
			}
		}

		// 雷の子雲(ボスの後ろから出てくる)
		if (attack == 1) {
			float e = 1.0f; // 0=ボスの中、1=所定の位置
			if (timer < 30) {
				e = EaseOut(timer / 30.0f);
			}
			else if (timer >= 110) {
				e = 1.0f - EaseInOut((timer - 110) / 30.0f);
			}
			for (int i = 0; i < 3; i++) {
				float cx = Lerp(bossX, thunderX[i], e);
				float cy = Lerp(bossY + 10.0f, 260.0f, e);
				float s = Lerp(0.15f, 0.5f, e);
				DrawSpriteC(sprCloudDark, cx, cy, sprCloudDark.w * s, sprCloudDark.h * s, 255.0f);
			}
		}

		// 吐き出されて上へ飛んでいくカエル(ボスの後ろから出てくる)
		if (attack == 4) {
			for (int i = 0; i < kFrogNum; i++) {
				if (flying[i]) {
					// frog_shot.png:くるくる回るコマを順に出す(カエルごとに回り始めをずらす)
					int frogShotFrame = (timer / kFrogShotFrameSpeed + i) % kFrogShotFrameNum;
					float frogShotHalf = kFrogShotSize / 2.0f;
					int frogShotLeft = static_cast<int>(fx[i] - frogShotHalf);
					int frogShotTop = static_cast<int>(fy[i] - frogShotHalf);
					int frogShotRight = static_cast<int>(fx[i] + frogShotHalf);
					int frogShotBottom = static_cast<int>(fy[i] + frogShotHalf);
					RenderCameraDraw::Quad(frogShotLeft, frogShotTop, frogShotRight, frogShotTop, frogShotLeft, frogShotBottom, frogShotRight, frogShotBottom,
						frogShotFrame * kFrogShotSrcSize, 0, kFrogShotSrcSize, kFrogShotSrcSize, frogShotTex, 0xFFFFFFFF);
				}
			}
		}

		// ボス(雷と雨のときは暗い雲)。雲はかたまりごとに描く(剥がれたかたまりは描かない)。残りが0になると、目玉だけが残る
		camera.Set(RenderCamera::BossPart);
		if (isClear == false || clearT < kClearScatterAt) {
			const Sprite& bossSprite = (attack == 1 || attack == 3) ? sprCloudDark : sprCloud;
			float bossH = bossSprite.h * bossScale;
			// 伸びる向きの反対側の端を固定して伸ばす(下へ出すなら上の端、上へ出すなら下の端)
			float bossDrawY = bossY + stretchDir * bossH * (stretchSY - 1.0f) / 2.0f;
			float hitShake = 0.0f;
			if (bossHitT > 0) {
				if (bossHitT % 2 == 0) {
					hitShake = 8.0f;
				}
				else {
					hitShake = -8.0f;
				}
			}
			for (int i = 0; i < kCloudPartNum; i++) {
				if (parts[i].alive == false) {
					continue;
				}
				float bob = sinf(frame * 0.05f + i * 1.3f) * 3.0f * bossScale;   // かたまりごとに、すこしずつ上下にゆれる
				float relX = kPartDef[i][0] * bossScale * stretchSX;
				float relY = kPartDef[i][1] * bossScale * stretchSY + bob;
				float partScale = kPartDef[i][2] * bossScale;
				float partAlpha = bossAlpha;

				// 登場演出
				if (gatherT < kGatherFrames) {
					float gatherP = Clamp01(static_cast<float>(gatherT - i * kGatherStagger) / kGatherTravel);
					if (gatherP <= 0.0f) {
						continue;   // まだ来ていない
					}
					float gatherE = EaseOut(gatherP);
					float fromAngle = static_cast<float>(i) * 2.0f * kPi / kCloudPartNum + 0.7f;
					float away = (1.0f - gatherE) * kGatherDist * bossScale;
					float gx = relX + cosf(fromAngle) * away;
					float gy = relY + sinf(fromAngle) * away * 0.7f;
					float swirl = (1.0f - gatherE) * kGatherSwirl;
					relX = gx * cosf(swirl) - gy * sinf(swirl);
					relY = gx * sinf(swirl) + gy * cosf(swirl);
					partScale *= 0.4f + 0.6f * gatherE;
					partAlpha *= Clamp01(gatherP * 2.5f);
				}
				float partX = bossX + hitShake + relX;
				float partY = bossDrawY + relY;
				DrawSpriteC(bossSprite, partX, partY, bossSprite.w * partScale * stretchSX, bossSprite.h * partScale * stretchSY, partAlpha);
			}
			camera.Set(RenderCamera::Boss);
			// 雲の中央の目玉(雲と同じ位置・大きさ・濃さで描く)
			DrawEyeC(sprEye, bossX + hitShake, bossDrawY, kEyeSize * bossScale * stretchSX, bossAlpha);
		}

		camera.Set(RenderCamera::BossPart);
		// 剥がれて飛んでいく雲のかたまり
		for (int i = 0; i < kCloudPartNum; i++) {
			if (peels[i].on == true) {
				float peelFade = 1.0f - static_cast<float>(peels[i].t) / kPeelPieceFrames;
				DrawSpriteC(sprCloud, peels[i].x, peels[i].y, sprCloud.w * peels[i].s, sprCloud.h * peels[i].s, 255.0f * peelFade);
			}
		}

		camera.Set(RenderCamera::Boss);
		// 倒した後:四散する雲のかけらと、上へ逃げていく目玉
		if (isClear == true && clearT >= kClearScatterAt) {
			float eyeD = kEyeSize * eyeScale;
			if (eyeY > -eyeD) {
				DrawEyeC(sprEye, eyeX, eyeY, eyeD, 255.0f);
			}
		}

		// プレイヤー・触手・ゲート・杭・照準マーク・L/R表示・巻き取りの表示は、
		// ラウンド1・2と同じ共通プレイヤー(ExactPlayerBattle)が描く。
		if (playerOn == true) {
			PrepareGameOverStagePlayerDraw();
			DrawEffectAsObj();
			ExactPlayerBattle::Draw();
			playerCombat.DrawDamageHitboxGlow(!isClear && !GetGameOverEffect().playerHidden);
			playerCombat.DrawDamageHitboxes(!isClear);
			DrawEffectAsUI();
		}


		// ここから攻撃の描画(プレイヤーより手前)
		// 太陽の危険地帯(円が広がる範囲)。20〜60でふわっと出て(太陽のそばから広がる)、220〜250でふわっと消える
		camera.Set(RenderCamera::Attack);
		if (attack == 5 && timer >= 20 && timer < 250) {
			float dangerRate = 1.0f;
			if (timer < 60) {
				dangerRate = EaseInOut((timer - 20) / 40.0f);
			}
			else if (timer >= 220) {
				dangerRate = 1.0f - EaseInOut((timer - 220) / 30.0f);
			}
			if (sunBroken == true) {
				dangerRate *= sunR / 80.0f;   // 壊された太陽と一緒に、危険地帯も消える
			}
			int dangerR = int((80.0f + 25.0f + 350.0f) * (0.5f + 0.5f * dangerRate)); // 円が一番広がったときの半径(出る・消える時は小さめから)
			unsigned int dangerFillA = static_cast<unsigned int>(40.0f * dangerRate);
			unsigned int dangerLineA = static_cast<unsigned int>(230.0f * dangerRate);
			RenderCameraDraw::Ellipse(int(kSunX), int(kSunY), dangerR, dangerR, 0.0f, 0xFF000000 | dangerFillA, kFillModeSolid);
			RenderCameraDraw::Ellipse(int(kSunX), int(kSunY), dangerR, dangerR, 0.0f, 0xFF000000 | dangerLineA, kFillModeWireFrame);
		}

		// 突撃の危険マーク(出現はフェードイン、固定後は点滅)
		if (attack == 2 && timer >= 45 && timer < 155) {
			float fa = Clamp01((timer - 45) / 15.0f);
			float a = 200.0f * fa;
			if (timer >= 105 && (timer / 4) % 2 == 0) {
				a = 255.0f * fa;
			}
			DrawSpriteC(sprDangerBox, tx, ty, 140.0f, 140.0f, a);
		}

		// 雷の危険線・雷(プレイヤーより手前)
		if (attack == 1) {
			for (int i = 0; i < 3; i++) {
				// 危険線(最初は点滅、直前は点灯しっぱなし)
				if (timer >= 35 && timer < 95) {
					if ((timer / 6) % 2 == 0 || timer >= 80) {
						DrawSpriteC(sprDangerLine, thunderX[i], 290.0f + 430.0f / 2.0f, 8.0f, 430.0f, 230.0f);
					}
				}
				// 雷(bolt_anim.png のコマを、上下に並べて長くする。バチバチ切り替わる)
				if (timer >= 95 && timer < 110) {
					int boltFrame = (timer / kBoltFrameSpeed) % kBoltFrameNum;
					int boltTileH = kBoltSrcSize * kBoltScale;
					int boltTopY = 290;                                            // 雷の上の端
					int boltDestBottom = 720;                                      // 並べ始める下の端
					int boltDestLeft = static_cast<int>(thunderX[i]) - boltTileH / 2;
					while (boltDestBottom > boltTopY) {
						int boltDestTop = boltDestBottom - boltTileH;
						int boltSrcCrop = 0;                                       // 上の端を切り落とす絵のpx
						if (boltDestTop < boltTopY) {
							boltSrcCrop = (boltTopY - boltDestTop) / kBoltScale;
							boltDestTop = boltTopY;
						}
						RenderCameraDraw::Quad(boltDestLeft, boltDestTop, boltDestLeft + boltTileH, boltDestTop, boltDestLeft, boltDestBottom, boltDestLeft + boltTileH, boltDestBottom,
							boltFrame * kBoltSrcSize, boltSrcCrop, kBoltSrcSize, kBoltSrcSize - boltSrcCrop, boltTex, 0xFFFFFFFF);
						boltDestBottom -= boltTileH;
					}
				}
			}
		}

		// 雨
		for (int i = 0; i < 200; i++) {
			if (drops[i].on) {
				DrawSpriteC(sprDrop, drops[i].x, drops[i].y + 8.0f, 6.0f, 24.0f, 220.0f);
			}
		}
		// 水(感電中は黄色くバチバチ点滅)。水の本体の上に、波の絵(water_top_wave.png)を横に並べて、ゆっくり流す
		if (waterH > 0.0f) {
			const Sprite* water = &sprWater;
			if (shock) {
				water = ((timer / 3) % 2 == 0) ? &sprWaterShockA : &sprWaterShockB;
			}
			// 波の絵:水が低い間は、画面の下からせり上がってくる。絵の kWaterTopCrestRow 行目が水面の高さ
			int waterTileW = kWaterTopFrameW * kWaterTopScale;
			int waterTileH = kWaterTopSrcH * kWaterTopScale;
			float waterRise = waterH / kWaterTopRiseH;
			if (waterRise > 1.0f) {
				waterRise = 1.0f;
			}
			int waterTopY = static_cast<int>(720.0f - waterH - kWaterTopCrestRow * kWaterTopScale * waterRise + sinf(frame * 0.08f) * kWaterTopBob);
			// 水の本体は、波の絵の kWaterTopBodyRow 行目より下を埋める(波が上下にゆれても隙間が出ないよう、ゆれ幅ぶん上から始める)
			int waterBodyY = waterTopY + kWaterTopBodyRow * kWaterTopScale - static_cast<int>(kWaterTopBob);
			if (waterBodyY < 720) {
				DrawSpriteC(*water, 640.0f, (waterBodyY + 720) / 2.0f, 1280.0f, static_cast<float>(720 - waterBodyY), 255.0f);
			}
			// 波を横に流す(1枚ぶん流れると、並びが繰り返す)
			int waterScroll = static_cast<int>(frame * kWaterTopScroll) % waterTileW;
			int waterFrame = (frame / kWaterTopFrameSpeed) % kWaterTopFrameNum;   // 波のアニメの、いまのコマ
			int waterTileNum = 1280 / waterTileW + 2;                              // 画面を埋めて、流れる分も足りる枚数
			// 感電中は、黄色い波の絵に切り替える。水の本体のBの時は、少し濃い黄色にして合わせる
			int waterTex = waterTopTex;
			unsigned int waterCol = 0xFFFFFFFF;
			if (shock) {
				waterTex = waterTopShockTex;
				if ((timer / 3) % 2 != 0) {
					waterCol = 0xF6D670FF;
				}
			}
			for (int wt = 0; wt < waterTileNum; wt++) {
				int wx0 = wt * waterTileW - waterScroll;
				int wx1 = wx0 + waterTileW;
				if (wx1 <= 0 || wx0 >= 1280) {
					continue;
				}
				RenderCameraDraw::Quad(wx0, waterTopY, wx1, waterTopY, wx0, waterTopY + waterTileH, wx1, waterTopY + waterTileH,
					waterFrame * kWaterTopFrameW, 0, kWaterTopFrameW, kWaterTopSrcH, waterTex, waterCol);
			}
		}

		// 雨の攻撃の雷(1本)
		if (attack == 3) {
			float topY = bossY + 55.0f;
			float len = 720.0f - topY;
			if (timer >= 280 && timer < 330) {
				if ((timer / 6) % 2 == 0 || timer >= 315) {
					DrawSpriteC(sprDangerLine, lightX, topY + len / 2.0f, 8.0f, len, 230.0f);
				}
			}
			if (timer >= 330 && timer < 345) {
				int boltFrame = (timer / kBoltFrameSpeed) % kBoltFrameNum;
				int boltTileH = kBoltSrcSize * kBoltScale;
				int boltTopY = static_cast<int>(topY);                         // 雷の上の端(雲の下)
				int boltDestBottom = 720;                                      // 並べ始める下の端
				int boltDestLeft = static_cast<int>(lightX) - boltTileH / 2;
				while (boltDestBottom > boltTopY) {
					int boltDestTop = boltDestBottom - boltTileH;
					int boltSrcCrop = 0;                                       // 上の端を切り落とす絵のpx
					if (boltDestTop < boltTopY) {
						boltSrcCrop = (boltTopY - boltDestTop) / kBoltScale;
						boltDestTop = boltTopY;
					}
					RenderCameraDraw::Quad(boltDestLeft, boltDestTop, boltDestLeft + boltTileH, boltDestTop, boltDestLeft, boltDestBottom, boltDestLeft + boltTileH, boltDestBottom,
						boltFrame * kBoltSrcSize, boltSrcCrop, kBoltSrcSize, kBoltSrcSize - boltSrcCrop, boltTex, 0xFFFFFFFF);
					boltDestBottom -= boltTileH;
				}
			}
		}

		camera.Set(RenderCamera::Attack);
		// 火の玉
		for (int i = 0; i < 100; i++) {
			if (bullets[i].on) {
				DrawSpriteC(sprOrbRed, bullets[i].x, bullets[i].y, 20.0f, 20.0f, 255.0f);
			}
		}

		// 画面に張り付くカエル(画面の一番手前。攻撃が終わっても残る)
		if (frogsOn) {
			for (int i = 0; i < kFrogNum; i++) {
				int jumpStart = i * kFrogStagger; // 手前に跳んでくる開始(frogT基準)
				if (frogT < jumpStart) {
					continue;
				}
				// 奥(画面中央あたり・小さい)から手前(大きい)へ、弧を描いて跳ぶ
				float u = Clamp01((frogT - jumpStart) / 20.0f);
				float e = EaseIn(u);
				float cx = Lerp(640.0f + (frogs[i].x - 640.0f) * 0.2f, frogs[i].x, e);
				float cy = Lerp(220.0f, frogs[i].y, e) - sinf(u * kPi) * 90.0f;
				float s = Lerp(0.12f, 1.0f, e);
				float sx = 1.0f;
				float sy = 1.0f;
				float a = 230.0f;

				// 着地のぺちゃっ(横に広がって戻る)
				int land = frogT - (jumpStart + 20);
				if (land >= 0 && land < 8) {
					float k = 1.0f - land / 8.0f;
					sx = 1.0f + 0.2f * k;
					sy = 1.0f - 0.25f * k;
				}

				float rx = frogs[i].rx * s * sx;
				float ry = frogs[i].ry * s * sy;

				// ペロッと剥がれる:下の端を残して上からめくれ、そのまま落ちて消える
				int peelStart = kFrogStayFrames + i * kFrogStagger;
				if (frogT >= peelStart) {
					float p = (frogT - peelStart) / 20.0f;
					if (p >= 1.0f) {
						continue;
					}
					float flap = EaseInOut(p);
					float newRy = ry * (1.0f - 0.85f * flap);
					cy += ry - newRy;       // 下の端が動かないよう、中心を下げる
					cy += p * p * 140.0f;   // 剥がれきると落ちていく
					rx *= 1.0f + 0.15f * flap;
					ry = newRy;
					a = 230.0f * (1.0f - p * p);
				}
				DrawSpriteC(sprFrog, cx, cy, rx * 2.0f, ry * 2.0f, a);
			}
		}

		camera.Set(RenderCamera::Effect);
		// 突撃の着弾フラッシュ
		if (attack == 2 && timer >= 155 && timer < 162) {
			RenderCameraDraw::FillRect(0, 0, 1280, 720, 0xFFFFFF60);
		}

		// 風(下に落ちた時の、吹き上げる演出)
		if (windFade > 0.0f) {
			unsigned int windA = static_cast<unsigned int>(160.0f * windFade);
			for (int i = 0; i < 12; i++) {
				int windX = 80 + i * 100;
				int windY = 720 - (frame * 30 + i * 97) % 720;
				RenderCameraDraw::DrawStrip(windX, windY, windX, windY + 60, 0xFFFFFF00 | windA);
			}
		}

		camera.Set(RenderCamera::Text);

		camera.Set(RenderCamera::None);
		// フェードアウト(目玉が画面の外へ出たら、だんだん暗くなる)
		if (endT > 0) {
			float fadeRate = Clamp01(static_cast<float>(endT) / kEndFadeFrames);
			RenderCameraDraw::FillRect(0, 0, kWindowWidth, kWindowHeight, 0x00000000 | static_cast<unsigned int>(ClampAlpha(255.0f * fadeRate)));
			if (endT >= kEndFadeFrames) {
				//クリア処理
			}
		}

		///

		camera.Set(RenderCamera::Text);
		// ゲームオーバーの赤い幕は DrawPlay() の最後で描く(UIより手前に出すため)
	}
}
