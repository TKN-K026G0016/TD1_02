#include "ExactPlayerBattle.h"
#include "RenderCameraDraw.h"
#include "CameraBackgroundTuning.h"
#include "AssetEditor.h"
#include "BossCloud.h"
#include <cmath>
#include <cstdio>
#ifdef USE_IMGUI
#include <imgui.h>
#endif

namespace CloudRuntime {
	void CloudBoss::Draw() {
		RenderCamera::Scope camera(RenderCamera::Background);

#pragma region 背景

		//// 背景
		//DrawSpriteC(sprBg, 640.0f, 360.0f, 1280.0f, 720.0f, 255.0f);

		for (int i = 0; i < kBgLimit; i++) {
			DrawTextureAsUI(bgTexture[i], { 640.0f, 360.0f + bgScrollY[i] }, { 1280.0f, 720.0f }, 0.0f);
			// 2枚目（1枚目の真上に繋げる分：上から降りてくる）
			DrawTextureAsUI(bgTexture[i], { 640.0f, 360.0f + bgScrollY[i] + 720.0f }, { 1280.0f, 720.0f }, 0.0f);
		}

#pragma endregion

		// 杭は、ラウンド1・2と同じ共通プレイヤー(ExactPlayerBattle)が、プレイヤーと一緒に描く(下のプレイヤー描画を参照)
		camera.Set(RenderCamera::Grip);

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

		// 太陽(雲の後ろから出てくる)
		if (attack == 5 && sunR > 0.0f) {
			float d = sunR * 2.56f; // 画像の円の半径が画像の約78%なので、その分大きく描く
			float sunShakeX = 0.0f;
			if (sunLoosen > 0.0f && sunBroken == false && frame % 2 == 0) {
				sunShakeX = (frame % 4 == 0) ? kStakeShakePx * 0.5f : -kStakeShakePx * 0.5f;   // 巻かれている間は少し震える
			}
			DrawSpriteC(sprSun, kSunX + sunShakeX, kSunY, d, d, 255.0f);
			// 耐久バー(巻かれて減った時だけ)
			float sunHpRate = 1.0f - sunLoosen / kSunLoosenToBreak;
			if (sunHpRate < 0.0f) { sunHpRate = 0.0f; }
			if (sunHpRate < 1.0f && sunBroken == false) {
				int sunBarW = 120;
				int sunBarX = static_cast<int>(kSunX) - sunBarW / 2;
				int sunBarY = static_cast<int>(kSunY - sunR) - 18;
				unsigned int sunBarCol = 0xE04040FFu;
				if (sunHpRate > 0.6f) {
					sunBarCol = 0x60E060FFu;
				}
				else if (sunHpRate > 0.3f) {
					sunBarCol = 0xF0C030FFu;
				}
				RenderCameraDraw::Box(sunBarX, sunBarY, sunBarW, 6, 0.0f, 0x000000B0u, kFillModeSolid);
				RenderCameraDraw::Box(sunBarX, sunBarY, static_cast<int>(sunBarW * sunHpRate), 6, 0.0f, sunBarCol, kFillModeSolid);
			}
			// 60〜220フレームで、回りながら外へ広がって、また太陽のそばへ戻ってくる
			float spread = 0.0f;
			if (timer >= 60 && timer < 220) {
				spread = sinf((timer - 60) / 160.0f * kPi) * 350.0f;
			}
			float orbRate = sunR / 80.0f; // 太陽が育つ・縮む間は、火の玉も小さい(急に大きい玉が出ない)
			for (int k = 0; k < 8; k++) {
				float a = frame * 0.03f + k * kPi / 4.0f + spread * 0.01f; // 広がるほど余計に回る
				float r = sunR + 25.0f * orbRate + spread;
				DrawSpriteC(sprOrbYellow, kSunX + cosf(a) * r, kSunY + sinf(a) * r, 24.0f * orbRate, 24.0f * orbRate, 255.0f * orbRate);
			}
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

		// 雷の子雲(ボスの後ろから出てくる)・危険線・雷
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
			// 波を横に流す(1枚ぶん流れると、元の並びに戻る)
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
				float partX = bossX + hitShake + kPartDef[i][0] * bossScale * stretchSX;
				float partY = bossDrawY + kPartDef[i][1] * bossScale * stretchSY + bob;
				float partScale = kPartDef[i][2] * bossScale;
				DrawSpriteC(bossSprite, partX, partY, bossSprite.w * partScale * stretchSX, bossSprite.h * partScale * stretchSY, bossAlpha);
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
			// 他のステージのゲームオーバー演出の色・非表示が残らないようにしてから描く
			ExactPlayerBattle::SetPlayerTint(0xFFFFFFFF);
			ExactPlayerBattle::SetPlayerShake(0.0f, 0.0f);
			ExactPlayerBattle::SetDrawHidden(false);
			ExactPlayerBattle::Draw();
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
			RenderCameraDraw::Box(0, 0, 1280, 720, 0.0f, 0xFFFFFF60, kFillModeSolid);
		}

		// 風(下に落ちた時の、吹き上げる演出)
		if (windFade > 0.0f) {
			unsigned int windA = static_cast<unsigned int>(160.0f * windFade);
			for (int i = 0; i < 12; i++) {
				int windX = 80 + i * 100;
				int windY = 720 - (frame * 30 + i * 97) % 720;
				RenderCameraDraw::Line(windX, windY, windX, windY + 60, 0xFFFFFF00 | windA);
			}
		}

		camera.Set(RenderCamera::Hud);
		// 雲の体力
		if (playerOn == true) {
			RenderCameraDraw::Box(340, 12, 600, 14, 0.0f, 0x00000080, kFillModeSolid);
			if (bossHp > 0) {
				float bossBarRate = (bossHp - bossChip) / kBossHpMax;
				if (bossBarRate < 0.0f) {
					bossBarRate = 0.0f;
				}
				RenderCameraDraw::Box(340, 12, static_cast<int>(600.0f * bossBarRate), 14, 0.0f, 0xFF4040FF, kFillModeSolid);
			}
		}

		camera.Set(RenderCamera::Text);
		// 説明
		RenderCameraDraw::Print(8, 40, "A/D:MOVE  W/S:AIM  SPACE:JUMP  Q/J:TENTACLE L  E/K:TENTACLE R(HOLD:PULL)");
		RenderCameraDraw::Print(8, 60, "LSHIFT:RELEASE  F:RESET  F7:STAGE 1");

		camera.Set(RenderCamera::None);
		// フェードアウト(目玉が画面の外へ出たら、だんだん暗くなる)
		if (endT > 0) {
			float fadeRate = Clamp01(static_cast<float>(endT) / kEndFadeFrames);
			RenderCameraDraw::Box(0, 0, kWindowWidth, kWindowHeight, 0.0f, 0x00000000 | static_cast<unsigned int>(ClampAlpha(255.0f * fadeRate)), kFillModeSolid);
			if (endT >= kEndFadeFrames) {
				//クリア処理
			}
		}

		///

		camera.Set(RenderCamera::Text);
		if (endT >= kEndFadeFrames) RenderCameraDraw::Print(510, 340, "STAGE 3 CLEAR!  F7: STAGE 1");
#ifdef USE_IMGUI
		camera.Set(RenderCamera::None);
		if (showCloudEditor) {
			ImGui::SetNextWindowSize(ImVec2(640, 680), ImGuiCond_FirstUseEver);
			if (ImGui::Begin("ゲーム調整エディター / ステージ3###CloudEditor", &showCloudEditor)) {
				ImGui::Text("HP: %d / %d  攻撃番号: %d", bossHp, kBossHpMax, attack);
				ImGui::TextUnformatted("F5: 開閉 / F: リトライ / F7: ステージ切替");
				if (ImGui::Button("カメラ設定をまとめて保存")) {
					RenderCamera::Save();
					CameraBackgroundTuning::Save((AssetEditor::resourceRoot + "/camera_background_settings.txt").c_str());
				}
				ImGui::SameLine();if (ImGui::Button("カメラ設定を再読込")) {
					RenderCamera::Load();
					CameraBackgroundTuning::Load((AssetEditor::resourceRoot + "/camera_background_settings.txt").c_str());
				}
				if (ImGui::BeginTabBar("CloudEditTabs", ImGuiTabBarFlags_FittingPolicyScroll)) {
					if (ImGui::BeginTabItem("攻撃・GP")) {
						ImGui::SliderFloat("剥がす距離", &kPeelNeedLen, 100.0f, 800.0f);
						ImGui::SliderFloat("巻き取りダメージ", &kCloudReelChip, 0.05f, 1.0f);
						ImGui::SliderInt("攻撃間隔（フレーム）", &kRestFrames, 30, 360);
						ImGui::EndTabItem();
					}
					if (ImGui::BeginTabItem("カメラ・背景")) { CameraBackgroundTuning::DrawPanel();ImGui::EndTabItem(); }
					if (ImGui::BeginTabItem("カメラ影響")) { RenderCamera::DrawPanel();ImGui::EndTabItem(); }
					ImGui::EndTabBar();
				}
			}
			ImGui::End();
		}
#endif
	}
}
