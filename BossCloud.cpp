#include "RenderCameraDraw.h"
#include "CameraBackgroundTuning.h"
#include "BossCloud.h"
#include "Effect.h"
#include "RoundIntro.h"
#include "ExactPlayerBattle.h"
#include "ScoreSystem.h"
#include "PlayerTuning.h"
#include "Scene_Manager.h"
#include "Se.h"
#include <algorithm>
#include <map>
#include <string>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>

namespace CloudRuntime {

	// 開始カットインを流したかどうか(雲が上に着いた時に1回だけ流す)
	bool introShown = false;

	//雲を掴んで巻き続けていると振り落とされる
	int cloudReelT = 0;        // 雲を巻いて削っている累積フレーム(掴みを離している間は減る)
	int cloudShakeT = 0;       // 雲が揺れ始めてからのフレーム。0=揺れていない
	int cloudRegripLock = 0;   // 振り落とされた直後、雲を掴めない残りフレーム
	constexpr int kShakeOffReelFrames = 100;   // この長さ巻き続けると、雲が揺れ始める(約1.7秒)
	constexpr int kShakeOffHoldFrames = 90;    // 揺れ始めてから振り落とされるまで。この間は掴んだままでいられる(引きはがせば阻止できる)
	constexpr int kShakeOffRegripLock = 75;    // 振り落とされたあと、雲を掴み直せない時間
	constexpr float kShakeOffSpeed = 22.0f;    // 振り落とされる時の初速
	constexpr float kShakeOffShakePx = 70.0f;  // 予告中の雲の振り回す幅(最大)
	constexpr float kCloudGripPriorityRange = 320.0f; // 雲を優先して掴むのは、プレイヤーがこの距離(px)まで近づいてから
	constexpr float kGatherStartZone = 250.0f; // 雲が目標の高さ(kGoalY)からこの距離まで登ってきたら、かたまりが集まり始める(画面の上のほう)

	// 再入場しても同じ画像を繰り返し読み込まない。
	int CloudTexture(const char* path) {
		static std::map<std::string, int> handles;
		auto it = handles.find(path);
		if (it != handles.end()) return it->second;
		int handle = Novice::LoadTexture(path);
		if (handle >= 0) handles.emplace(path, handle);
		return handle;
	}


	// 触手1本


	// 1回のひっかけ(ゲート1つ + 触手1本)。0=L 1=R の2セットを使う


	// ひっかけ中の触手の通り道:ゲート →(まっすぐ)→ 杭の外側の接点 →(だんだん内側へ渦)→ 杭に巻き付いた先っぽ

	void BuildGripPath(const Vector2& gate, const Vector2& center, float spin, GripPath& gp) {
		GripPathMath::Build(gate, center, spin, gp, kGripRadius, kGripWireHalf, kGripTurns, kGripCoilGap, kPi);
	}
	Vector2 GripPathPoint(const GripPath& gp, float distance) {
		return GripPathMath::Point(gp, distance);
	}

	// 小さな道具

	float Lerp(float a, float b, float t) { return a + (b - a) * t; }

	float Clamp01(float t) {
		if (t < 0.0f) {
			return 0.0f;
		}
		if (t > 1.0f) {
			return 1.0f;
		}
		return t;
	}

	// イージング(0〜1を渡すと、動きになめらかな加速・減速がつく)
	float EaseIn(float t) {
		t = Clamp01(t);
		return t * t;
	}
	float EaseOut(float t) {
		t = Clamp01(t);
		return 1.0f - (1.0f - t) * (1.0f - t);
	}
	float EaseInOut(float t) {
		t = Clamp01(t);
		return t * t * (3.0f - 2.0f * t);
	}

	int ClampAlpha(float a) {
		if (a < 0.0f) {
			return 0;
		}
		if (a > 255.0f) {
			return 255;
		}
		return int(a);
	}

	// スプライト

	// 画像1枚分の情報(テクスチャハンドルと、元画像のピクセルサイズ)


	Sprite LoadSprite(const char* path, float w, float h) {
		Sprite s;
		s.handle = CloudTexture(path);
		s.w = w;
		s.h = h;
		return s;
	}

	// 画像を「中心(cx,cy)基準」で、画面上の大きさ w×h、不透明度 a(0〜255)で描く
	void DrawSpriteC(const Sprite& s, float cx, float cy, float w, float h, float a) {
		if (w < 1.0f || h < 1.0f) {
			return;
		}
		unsigned int color = 0xFFFFFF00 | (unsigned int)ClampAlpha(a);
		RenderCameraDraw::Sprite(int(cx - w / 2.0f), int(cy - h / 2.0f), s.handle, w / s.w, h / s.h, 0.0f, color);
	}

	// 目玉を、中心(cx,cy)・直径 d・不透明度 a で描く(絵が無い時は仮の丸)
	void DrawEyeC(const Sprite& s, float cx, float cy, float d, float a) {
		if (d < 1.0f) {
			return;
		}
		if (s.handle >= 0) {
			DrawSpriteC(s, cx, cy, d, d, a);
			return;
		}
		unsigned int alpha = static_cast<unsigned int>(ClampAlpha(a));
		RenderCameraDraw::Ellipse(static_cast<int>(cx), static_cast<int>(cy), static_cast<int>(d * 0.5f), static_cast<int>(d * 0.5f), 0.0f, 0xFFFFFF00 | alpha, kFillModeSolid);
		RenderCameraDraw::Ellipse(static_cast<int>(cx), static_cast<int>(cy), static_cast<int>(d * 0.2f), static_cast<int>(d * 0.2f), 0.0f, 0x00000000 | alpha, kFillModeSolid);
	}







	// 雲が四散した時のかけら


	// 雲のかたまり(雲は、これが何個か集まってできている)


	// 剥がれて飛んでいく雲のかたまり


	// 空いている弾を1つ使って発射
	void Fire(Bullet* b, int count, float x, float y, float angle, float speed) {
		for (int i = 0; i < count; i++) {
			if (!b[i].on) {
				b[i].on = true;
				b[i].x = x;
				b[i].y = y;
				b[i].vx = cosf(angle) * speed;
				b[i].vy = sinf(angle) * speed;
				return;
			}
		}
	}

	int CloudOptionalTexture(const char* path) {
		FILE* file = nullptr;
		if (fopen_s(&file, path, "rb") != 0 || !file) return -1;
		fclose(file);
		return CloudTexture(path);
	}

	CloudBoss::CloudBoss() {
		InitEffect();
		playerCombat.Initialize({ px,kWindowHeight - py });
		// ラウンド1・2と同じ共通プレイヤーを、床・天井のない空中ステージ用にする
		ExactPlayerBattle::Reset();
		ExactPlayerBattle::SetSkyMode(true);
		ExactPlayerBattle::SetScriptedInput(false, false);
		for (int i = 0; i < kCloudPartNum; i++) {
			parts[i].alive = true;
		}
		cloudReelT = 0;
		cloudShakeT = 0;
		cloudRegripLock = 0;

		bgTexture[0] = GetTexture(TextureType::Background1Form3);
		bgTexture[1] = GetTexture(TextureType::Background2Form3);
		bgTexture[2] = GetTexture(TextureType::Background3Form3);
	}

	Vector2 CloudBoss::SunOrbPosition(int index) const {
		const float spread = timer >= 60 && timer < 220
			? sinf(static_cast<float>(timer - 60) / 160.0f * kPi) * 350.0f : 0.0f;
		const float orbAngle = static_cast<float>(frame) * 0.03f + static_cast<float>(index) * kPi / 4.0f + spread * 0.01f;
		const float radius = sunR + 25.0f * (sunR / 80.0f) + spread;
		return { kSunX + cosf(orbAngle) * radius,kSunY + sinf(orbAngle) * radius };
	}

	void CloudBoss::CheckPlayerDamage() {
		if (!playerCombat.CanTakeDamage()) return;
		const float radius = PortalPlayer::DamageRadius();
		const auto hitCircle = [&](float x, float y, float r, int damage) {
			const float reach = radius + r;
			const ::Vector2 source = { x,kWindowHeight - y };
			for (const ::Vector2 center : playerCombat.DamageCenters()) {
				const float dx = center.x - source.x, dy = center.y - source.y;
				if (dx * dx + dy * dy <= reach * reach)
					return playerCombat.TakeDamage(damage, source);
			}
			return false;
			};
		const auto hitLightning = [&](float x, float top) {
			for (const ::Vector2 center : playerCombat.DamageCenters()) {
				const float y = kWindowHeight - center.y;
				const float dx = center.x - (std::clamp)(center.x, x - 24.0f, x + 24.0f);
				const float dy = y - (std::clamp)(y, top, static_cast<float>(kWindowHeight));
				if (dx * dx + dy * dy <= radius * radius)
					return playerCombat.TakeDamage(18, { x,center.y });
			}
			return false;
			};
		if (attack == 1 && timer >= 95 && timer < 110) {
			for (float x : thunderX) if (hitLightning(x, 290.0f)) return;
		}
		if (attack == 2 && timer >= 135 && timer < 170 && hitCircle(bossX, bossY, 32.0f * bossScale, 24)) return;
		if (attack == 3 && timer >= 330 && timer < 345 && bossY + 55.0f < kWindowHeight &&
			hitLightning(lightX, bossY + 55.0f)) return;
		if (shock && waterH > 0.0f) {
			for (const ::Vector2 center : playerCombat.DamageCenters())
				if (center.y - radius <= waterH && playerCombat.TakeDamage(12, { center.x,waterH })) return;
		}
		if (attack == 4) {
			for (int i = 0; i < kFrogNum; ++i)
				if (flying[i] && hitCircle(fx[i], fy[i], kFrogShotSize * 0.5f, 10)) return;
		}
		if (attack == 5 && !sunBroken && sunR > 0.0f) {
			for (int i = 0; i < 8; ++i) {
				const Vector2 orb = SunOrbPosition(i);
				if (hitCircle(orb.x, orb.y, 12.0f * sunR / 80.0f, 10)) return;
			}
		}
		for (const auto& bullet : bullets)
			if (bullet.on && hitCircle(bullet.x, bullet.y, 10.0f, 10)) return;
	}

	bool CloudBoss::QueueAttackTest(int number) {
		if (number < 1 || number > 5 || !playerOn || isClear || (number == 4 && (frogsOn || attack == 4))) return false;
		attackTest = number;
		return true;
	}

	void CloudBoss::Update() {

		// ヒットストップ中は戦闘を止める
		if (GetIsHitStop()) return;

#ifndef PORTAL_RELEASE
		memcpy(preKeys, keys, 256);
		Novice::GetHitKeyStateAll(keys);
#endif

		// 主人公の操作・触手・ジャンプは、ラウンド1・2と同じ共通プレイヤー(ExactPlayerBattle)が受け持つ。
		// ここでは入力を読まない。

		///
		/// ↓更新処理ここから
		///

		frame++;

#ifndef PORTAL_RELEASE
		// Fキーでボスの動きを最初からやり直す
		if (keys[DIK_F] != 0 && preKeys[DIK_F] == 0) {
			angle = kPi;
			waveAngle = 0.0f;
			centerY = kStartY;
			attack = 0;
			timer = 0;
			waterH = 0.0f;
			shock = false;
			frogsOn = false;
			stretchT = 999;
			sunR = 0.0f;
			// 主人公・杭・体力・攻撃のタイミングも最初から
			playerOn = false;
			introShown = false;
			RoundIntro::Stop();
			windOn = false;
			windFade = 0.0f;
			ExactPlayerBattle::Reset();
			ExactPlayerBattle::SetSkyMode(true);
			ExactPlayerBattle::SetScriptedInput(false, false);
			for (int i = 0; i < kStakeMax; i++) {
				stakeOn[i] = false;
				ExactPlayerBattle::RequestResetStake(i);
			}
			stakeTimer = 0;
			bossHp = kBossHpMax;
			bossHitT = 0;
			bossChip = 0.0f;
			sunBroken = false;
			stakeOn[kSunSlot] = false;
			for (int i = 0; i < kCloudPartNum; i++) {
				parts[i].alive = true;
				peels[i].on = false;
			}
			isClear = false;
			playerCombat.Initialize({ px,kWindowHeight - py });
			clearT = 0;
			eyeVy = 0.0f;
			eyeT = 0;
			eyeScale = 1.0f;
			endT = 0;
			eyeGoneT = 0;
			flyStake = -1;
			flyOutT = 0;
			flyEscaped = false;
			restTimer = kRestFrames;
			lastAttack = 0;
			attackTest = 0;
			attackRunning = false;
			cloudReelT = 0;
			cloudShakeT = 0;
			cloudRegripLock = 0;
			gatherT = 0;
		}
#endif

		// 目玉が逃げ始めたら、プレイヤーの真上(画面の上のほう)に杭が出て、プレイヤーは自動で触手を撃って杭に引っ張られ、そのまま画面の上へ飛んでいく(その間は操作できない)
		// 触手の動きそのものは共通プレイヤーが行う。ここでは杭を出して「左触手を押す/離す」だけを指示する。
		bool isFlyOut = (isClear == true && eyeGoneT > kFlyOutDelayFrames);
		if (isFlyOut == true && flyStake < 0) {
			// 専用の杭を画面上方から落とし、届く高さに来てからプレイヤーが掴めるようにする。
			int slot = 0;
			for (int i = 0; i < kStakeMax; i++) {
				if (stakeOn[i] == false) {
					slot = i;
					break;
				}
			}
			flyStake = slot;
			ExactPlayerBattle::RequestReleaseAllGrips();   // 他の杭を掴んだままだと引き上げが始まらないので、ここで一度離す
			stakeOn[slot] = true;
			stakeX[slot] = px;
			stakeY[slot] = -30.0f;
		}

		// 登る:ゴールに近づくほどゆっくりになる
		float speed = (centerY - kGoalY) * kSlowRate;
		if (speed > kClimbSpeed) {
			speed = kClimbSpeed;
		}
		if (speed < 0.2f) {
			speed = 0.2f;
		}
		// 倒したあとは、雲の動きを止める
		if (isClear == false) {
			centerY -= speed;
			if (centerY < kGoalY) {
				centerY = kGoalY;
			}

			// 回転と波は常に進めておく
			angle += 2.0f * kPi / kPeriod;
			waveAngle += 2.0f * kPi / kWavePeriod;
		}

		// ぐるぐる(奥行きあり)の位置と大きさ
		float depth = sinf(angle); // 手前=+1、奥=-1
		float orbitX = kCenterX + cosf(angle) * kRadiusX;
		float orbitY = centerY + depth * kRadiusY;
		float orbitSize = kBaseSize * (1.0f + depth * kScaleRange);

		// 横揺れ(波)の位置
		float waveX = kCenterX + sinf(waveAngle) * kWaveWidth;
		float waveY = kGoalY + sinf(waveAngle * kWaveCount) * kWaveHeight;

		// ゴールに近づくほど 0→1 になる混ぜ具合
		float w = 1.0f - (centerY - kGoalY) / kBlendZone;
		if (w < 0.0f) {
			w = 0.0f;
		}
		if (w > 1.0f) {
			w = 1.0f;
		}
		w = w * w * (3.0f - 2.0f * w);

		// ボスの通常の位置と大きさ(攻撃中は必要に応じて上書きする)
		float idleX = orbitX + (waveX - orbitX) * w;
		float idleY = orbitY + (waveY - orbitY) * w;
		float idleSize = orbitSize + (kBaseSize - orbitSize) * w;
		bossX = idleX;
		bossY = idleY;
		bossScale = idleSize / kBaseSize;
		bossAlpha = 255.0f;
		if (isClear == true) {
			bossX = clearX;
			bossY = clearY;
			bossScale = clearScale;
		}

		// 登場演出:雲が画面の上のほうまで登ってきたら、かたまりを集め始める(それまでは目玉だけが来る)。完成の瞬間に小さな演出
		if (isClear == false && gatherT < kGatherFrames && centerY <= kGoalY + kGatherStartZone) {
			gatherT++;
			if (gatherT == kGatherFrames) {
				const ::Vector2 gatherPos = { bossX, kWindowHeight - bossY };
				CreateCircleEffect(gatherPos, 260.0f, 0.05f, WHITE, TypeDrawEffect::Obj);
				ShakeCamera(5.0f, 10);
				PlaySe(SeType::WingScrew);
			}
		}

		// テスト待ちがあれば、通常攻撃が終わった次のフレームに始める。
		if (attack == 0 && playerOn && !isClear) {
			int pick = 0;
			if (attackTest != 0) {
				pick = attackTest;
				attackTest = 0;
			}
			else if (restTimer > 0) {
				--restTimer;
			}
			else {
				int choices[5]{};
				int count = 0;
				for (int number = 1; number <= 5; ++number) {
					if (!attackEnabled[number - 1] || (number == 4 && frogsOn)) continue;
					if (number != lastAttack) choices[count++] = number;
				}
				if (count > 0) pick = choices[rand() % count];
				else if (lastAttack >= 1 && attackEnabled[lastAttack - 1] && !(lastAttack == 4 && frogsOn))
					pick = lastAttack;
			}
			if (pick != 0) {
				attack = pick;
				timer = 0;
				lastAttack = pick;
				attackRunning = true;
			}
		}

		// ===== 1:雷(子雲が雲から出てくる→危険線→雷→雲に戻る) =====
		if (attack == 1) {
			if (timer == 0) {
				for (int i = 0; i < 3; i++) {
					thunderX[i] = 160.0f + i * 320.0f + float(rand() % 320);
				}
				stretchT = 0; // 子雲を出す
				stretchDir = 1.0f;
			}
			if (timer == 95) {
				PlaySe(SeType::Thunder);
			}
			if (timer >= 140) {
				attack = 0;
			}
		}

		// ===== 2:奥へ→危険マーク→手前に突撃→上へ消える→奥からフェードで戻る =====
		else if (attack == 2) {

#pragma region Se再生

			if (timer >= 45 && timer < 105) {
				if (!CheckIsPlayingSe(SeType::SearchAlarm)) {
					PlaySe(SeType::SearchAlarm);
				}
			}

#pragma endregion

			if (timer < 45) {
				// 奥へ(小さくなる)。位置は雲のふわふわのまま
				bossScale = Lerp(1.0f, 0.35f, EaseInOut(timer / 45.0f));
			}
			else if (timer < 135) {
				bossScale = 0.35f;
				// 狙い位置はプレイヤーをなめらかに追い、105フレーム目で固定
				if (timer < 105) {
					const ::Vector2 target = playerCombat.DamageTargetNearest({ bossX, kWindowHeight - bossY });
					const float targetY = kWindowHeight - target.y;
					if (timer == 45 || timer == 104) {
						tx = target.x;
						ty = targetY;
					}
					else {
						tx += (target.x - tx) * 0.15f;
						ty += (targetY - ty) * 0.15f;
					}
				}
			}
			else if (timer < 155) {
				// 手前へ突撃(今いる位置から、だんだん加速しながら大きく、薄くなる)
				if (timer == 135) {
					fromX = bossX;
					fromY = bossY;

					PlaySe(SeType::PassForm2);
				}
				float e = EaseIn((timer - 135) / 20.0f);
				bossScale = Lerp(0.35f, 2.2f, e);
				bossX = Lerp(fromX, tx, e);
				bossY = Lerp(fromY, ty, e);
				bossAlpha = Lerp(255.0f, 110.0f, (timer - 135) / 20.0f); // 位置はEaseInだが、透明度は直線で一定に薄くする
			}
			else if (timer < 205) {
				// ぶつかった瞬間も止めず、勢いのまま手前を突き抜けて上へ消える(止まらないように最初から速度を持たせる)
				float u = (timer - 155) / 50.0f;
				float q = u * 0.6f + u * u * 0.4f; // 初速あり+加速(EaseInだと初速0で止まって見える)
				bossScale = Lerp(2.2f, 4.0f, q);
				bossX = tx;
				bossY = Lerp(ty, -300.0f, q);
				bossAlpha = Lerp(110.0f, 0.0f, u); // そのまま消えるまで薄くする
			}
			else if (timer < 225) {
				// 見えない間
				bossAlpha = 0.0f;
			}
			else if (timer < 285) {
				// 奥から、小さく薄い状態でいつもの位置に現れ、フェードしながら手前に戻ってくる
				float u = EaseInOut((timer - 225) / 60.0f);
				bossScale = Lerp(0.3f, 1.0f, u);
				bossAlpha = 255.0f * u;
			}
			else {
				attack = 0;
			}
		}

		// ===== 3:雲から雨→水が溜まる→雷を1本→水が感電→水が引く(雲のふわふわは止めない) =====
		else if (attack == 3) {
			if (timer == 0) {
				stretchT = 0; // 雨を降らし始める
				stretchDir = 1.0f;
			}
			// 雷のときだけ、雲がプレイヤーの上へ横に寄る(高さは雲の動きのまま)
			float over = 0.0f;
			if (timer >= 240 && timer < 280) {
				over = EaseInOut((timer - 240) / 40.0f);
			}
			else if (timer >= 280 && timer < 345) {
				over = 1.0f;
			}
			else if (timer >= 345 && timer < 385) {
				over = 1.0f - EaseInOut((timer - 345) / 40.0f);
			}
			if (timer == 240) {
				lightX = playerCombat.DamageTargetNearest({ idleX, kWindowHeight - idleY }).x;
			}
			bossX = Lerp(idleX, lightX, over);

			if (timer < 240) {
				// 動いている雲から雨を降らし、水を溜める
				int spawn = 3;
				for (int i = 0; i < 200 && spawn > 0; i++) {
					if (!drops[i].on) {
						drops[i].on = true;
						drops[i].x = bossX - 80.0f + float(rand() % 160);
						drops[i].y = bossY + 50.0f;
						spawn--;
					}
				}
				waterH = kWaterMax * EaseInOut(timer / 240.0f);
			}
			else if (timer < 345) {
				// 危険線(280〜330)→雷(330〜345)。雷が落ちた瞬間に水が感電
				waterH = kWaterMax;
				if (timer == 330) {
					shock = true;
					stretchT = 0; // 雷を落とす
					stretchDir = 1.0f;

					PlaySe(SeType::Thunder);
				}
			}
			else if (timer < 350) {
				// 感電したまましばらくそのまま
			}
			else if (timer < 500) {
				// 水が引いていく
				waterH -= kWaterMax / 80.0f;
				if (waterH < 0.0f) {
					waterH = 0.0f;
				}
			}
			else {
				waterH = 0.0f;
				shock = false;
				attack = 0;
			}
		}

		// 4:雲が下へ→カエルを4連続で上に吐く→雲が戻る→カエルが手前に跳んできて張り付く
		else if (attack == 4) {
			if (timer == 0) {
				for (int i = 0; i < kFrogNum; i++) {
					flying[i] = false;
				}
			}
			// 雲が下へ行き(いつもの位置からの割合 down)、少し待ってから戻る。横の動きはそのまま
			const float kDownY = 560.0f;
			float down = 0.0f;
			if (timer < 40) {
				down = EaseInOut(timer / 40.0f);
			}
			else if (timer < 105) {
				down = 1.0f;
			}
			else if (timer < 150) {
				down = 1.0f - EaseInOut((timer - 105) / 45.0f);
			}
			// 下へ行っても、雲の上下の波(idleYの揺れ)はそのまま乗せる
			bossY = idleY + down * (kDownY - kGoalY);

			// 1回で2匹ずつ、左右に角度を分けて上へ吐き出す。それを4回(12フレームおき)。回を重ねるほど、角度が広がる
			for (int i = 0; i < kFrogNum; i++) {
				if (timer == 45 + (i / kFrogPerVolley) * kFrogVolleyInterval) {
					flying[i] = true;
					stretchT = 0; // 吐くたびに、上へにゅっと伸びる
					stretchDir = -1.0f;
					fx[i] = bossX;
					fy[i] = bossY - 30.0f;
					float spitVx = 3.0f + (i / kFrogPerVolley) * 1.5f;   // 何回目の射出かで、横への速さの最大を変える(1回目は小さく、最後は大きく)
					// 1回の射出の中での順番(0〜kFrogPerVolley-1)に応じて、一番左(-1.0)から一番右(+1.0)まで等間隔に横の向きを割り振
					float spread = 0.0f;
					if (kFrogPerVolley > 1) {
						spread = (i % kFrogPerVolley) * 2.0f / static_cast<float>(kFrogPerVolley > 1 ? kFrogPerVolley - 1 : 1) - 1.0f;   // 1匹の時でも、0で割る式にならないようにしてある
					}
					else {
						spread = ((i / kFrogPerVolley) % 2 == 0) ? -1.0f : 1.0f;   // 1匹ずつの時は、射出ごとに左・右・左…と交互に
					}
					fvx[i] = spitVx * spread;
				}
				if (flying[i]) {
					fx[i] += fvx[i];
					fy[i] -= kFrogShotRiseSpeed;
					if (fy[i] < -80.0f) {
						flying[i] = false; // 画面の上へ出ていった
					}
				}
			}

			// 雲が戻ったら、張り付くカエルの位置を決めて跳ばせ始める(以降は攻撃が終わっても続く)
			if (timer == 150) {
				// まばらに:画面を 列×行 のマスに分けて、1匹ずつ別のマスに置く(マスの中の位置はランダム)。誰がどのマスかは、毎回シャッフルする
				int cellOrder[kFrogCols * kFrogRows];
				for (int i = 0; i < kFrogCols * kFrogRows; i++) {
					cellOrder[i] = i;
				}
				for (int i = kFrogCols * kFrogRows - 1; i > 0; i--) {
					int j = rand() % (i + 1);
					int tmp = cellOrder[i];
					cellOrder[i] = cellOrder[j];
					cellOrder[j] = tmp;
				}
				int cellW = 980 / kFrogCols;   // 置ける範囲(横150〜1130・縦150〜570)を、マスに分けた大きさ
				int cellH = 420 / kFrogRows;
				for (int i = 0; i < kFrogNum; i++) {
					frogs[i].rx = kFrogStuckRadiusMin + float(rand() % static_cast<int>(kFrogStuckRadiusRand));   // 大きさ
					frogs[i].ry = frogs[i].rx * 0.85f;
					frogs[i].x = 150.0f + float((cellOrder[i] % kFrogCols) * cellW + rand() % cellW);
					frogs[i].y = 150.0f + float((cellOrder[i] / kFrogCols) * cellH + rand() % cellH);
				}
				frogsOn = true;
				frogT = 0;
			}
			// カエルが全員着地したら、この攻撃は終わり(カエルは張り付いたまま次の攻撃へ)
			if (timer >= 150 + (kFrogNum - 1) * kFrogStagger + 20) {
				attack = 0;
			}
		}

		// 5:太陽(育ってから、全方向に火の玉)
		else if (attack == 5) {
			if (timer == 0) {
				stretchT = 0; // 太陽を出す
				stretchDir = 1.0f;
				sunBroken = false;
			}
			if (sunBroken == true) {
				// 掴まれて壊された・引きはがされた:縮んで消える(攻撃はキャンセル)
				sunR -= kSunBreakShrink;
				if (sunR <= 0.0f) {
					sunR = 0.0f;
					attack = 0;
				}
			}
			else {
				if (timer < 60) {
					sunR = 80.0f * timer / 60.0f;
				}
				else if (timer < 220) {
					sunR = 80.0f;
				}
				else {
					sunR = 80.0f * (1.0f - (timer - 220) / 30.0f);
				}
				if (timer >= 250) {
					sunR = 0.0f;
					attack = 0;
				}
			}
			// 太陽は掴めない(杭として扱わない)
			stakeX[kSunSlot] = kSunX;
			stakeY[kSunSlot] = kSunY;
			stakeOn[kSunSlot] = false;
		}

		// 攻撃が終わったら休憩(4と5のあとは休憩なしで、すぐ次の攻撃)
		if (attack == 0 && attackRunning == true) {
			attackRunning = false;
			restTimer = 0;
			if ((lastAttack != 4 && lastAttack != 5) || sunBroken == true) {
				restTimer = kRestFrames;   // 太陽をキャンセルした時は、休憩が入る
			}
			sunBroken = false;
		}

		// 雲の伸びるアニメーション(にゅっと伸びて、少し縮んで、戻る)
		if (stretchT < 1000) {
			stretchT++;
		}
		stretchSX = 1.0f;
		stretchSY = 1.0f;
		if (stretchT < 20) {
			float p = stretchT / 20.0f;
			float amount = sinf(p * 2.0f * kPi) * (1.0f - p); // 伸び→縮み→0 へ減衰
			stretchSX = 1.0f - 0.3f * amount;                 // 縦に伸びると横は細くなる
			stretchSY = 1.0f + 0.5f * amount;
		}

		// 風の演出の濃さ:吹いている間はすぐ濃く、止んだらゆっくり薄れる
		if (windOn == true) {
			windFade += 0.15f;
			if (windFade > 1.0f) {
				windFade = 1.0f;
			}
		}
		else if (windFade > 0.0f) {
			windFade -= 0.03f;
			if (windFade < 0.0f) {
				windFade = 0.0f;
			}
		}

		// 張り付きカエルは攻撃が終わっても進める(最後のカエルが剥がれたら消える)
		if (frogsOn) {
			frogT++;

			// 各カエルが画面に到達（張り付いた）瞬間にSEを再生
			for (int i = 0; i < kFrogNum; i++) {
				if (frogT == i * kFrogStagger + 20) {
					PlaySe(SeType::Frog);
				}
			}

			if (frogT >= kFrogEndFrames) {
				frogsOn = false;
			}
		}

		// 雨と火の玉は攻撃が終わっても動かし続ける
		for (int i = 0; i < 200; i++) {
			if (drops[i].on) {
				drops[i].y += 20.0f;
				if (drops[i].y > 720.0f) {
					drops[i].on = false;
				}
			}
		}
		for (int i = 0; i < 100; i++) {
			if (bullets[i].on) {
				bullets[i].x += bullets[i].vx;
				bullets[i].y += bullets[i].vy;
				if (bullets[i].x < -50.0f || bullets[i].x > 1330.0f || bullets[i].y < -50.0f || bullets[i].y > 770.0f) {
					bullets[i].on = false;
				}
			}
		}

		// 剥がれた雲のかけらは、飛んでいって消える
		for (int i = 0; i < kCloudPartNum; i++) {
			if (peels[i].on == true) {
				peels[i].x += peels[i].vx;
				peels[i].y += peels[i].vy;
				peels[i].vx *= 0.97f;
				peels[i].vy += 0.6f;
				peels[i].t++;
				if (peels[i].t >= kPeelPieceFrames) {
					peels[i].on = false;
				}
			}
		}

		// ---------- 杭(上から落ちてきて、下へスクロール。雲が昇っている最中から出ている) ----------
		// 杭は共通プレイヤーが描くので、プレイヤーが登場してから出し始める(登場前に杭だけが見えて、急に増えることがないように)
		if (playerOn == true) {
			stakeTimer++;
		}
		if (stakeTimer >= kStakeInterval) {
			stakeTimer = 0;
			for (int i = 0; i < kStakeMax; i++) {
				if (stakeOn[i] == false) {
					stakeOn[i] = true;
					ExactPlayerBattle::RequestResetStake(i);   // 使い回しの杭は耐久を満タンに戻す
					stakeX[i] = 80.0f + float(rand() % 1121);
					stakeY[i] = -30.0f;
					break;
				}
			}
		}
		for (int i = 0; i < kStakeMax; i++) {
			if (stakeOn[i] == false) {
				continue;
			}
			if (i == flyStake) {
				// 引っ張り上げ用の杭: 画面の上から降ってくる。プレイヤーが掴んでいる間は止まり、離したらまた落ちていく。
				// プレイヤーの下を通り過ぎたら、プレイヤーの真上から新しく降らせる(空中に突然出さない)
				const ExactPlayerBattle::Snapshot snap = ExactPlayerBattle::GetSnapshot();
				const float playerScreenY = kWindowHeight - snap.position.y;
				const bool gripped = (snap.handGripIndex[0] == i);
				if (gripped == false) {
					stakeY[i] += kFlyStakeFallSpeed;
					if (stakeY[i] > playerScreenY + kFlyCatchMin || stakeY[i] > kWindowHeight + 30.0f) {
						stakeY[i] = -30.0f;
						stakeX[i] = snap.position.x;
					}
				}
				continue;
			}
			stakeY[i] += kStakeSpeed;
			if (stakeY[i] > kWindowHeight + 30.0f) {
				stakeOn[i] = false;
			}
		}

		//開始カットイン
		if (centerY > kGoalY + 50.0f) {
			introShown = false;   // まだ登っている最中(やり直した時もここで戻る)
		}
		if (introShown == false && playerOn == false && isClear == false && centerY <= kGoalY + 50.0f && gatherT >= kGatherFrames) {
			introShown = true;
			RoundIntro::Start(2);   // 雲ステージ = ROUND 3/4
		}

		// 主人公(カットインが終わったら下から出てくる)
		if (playerOn == false && isClear == false && centerY <= kGoalY + 50.0f && gatherT >= kGatherFrames && introShown == true && !RoundIntro::IsPlaying()) {
			playerOn = true;
			// ラウンド1・2と同じ共通プレイヤーを初期化して、画面の下から勢いよく飛び出させる
			ExactPlayerBattle::Reset();
			ExactPlayerBattle::SetSkyMode(true);
			ExactPlayerBattle::SetPlayerPose({ kCenterX, kWindowHeight - 790.0f }, { 0.0f, kSpawnVy }, true);
			restTimer = kRestFrames;
		}

		if (playerOn == true) {
			if (bossHitT > 0) {
				bossHitT--;
			}
			if (cloudRegripLock > 0) {
				cloudRegripLock--;
			}

			// 雲にひっかけられるのは、はっきり見えていて、ふつうの大きさの時だけ(突撃で奥へ行っている間などはだめ)
			// 振り落とされた直後も、しばらく掴めない
			bool cloudGrippable = (bossAlpha >= 200.0f && bossScale >= 0.9f && isClear == false && cloudRegripLock <= 0 && gatherT >= kGatherFrames);


			// 雲を1つ剥がす(プレイヤーのいる側にある、残っているかたまりを選ぶ)
			auto peelCloud = [&](bool yank) {
				float toPlayerX = px - bossX;
				float toPlayerY = py - bossY;
				float toPlayerLen = sqrtf(toPlayerX * toPlayerX + toPlayerY * toPlayerY);
				if (toPlayerLen < 1.0f) {
					toPlayerLen = 1.0f;
				}
				toPlayerX /= toPlayerLen;
				toPlayerY /= toPlayerLen;
				int best = -1;
				float bestDot = -1.0e9f;
				for (int i = 0; i < kCloudPartNum; i++) {
					if (parts[i].alive == false) {
						continue;
					}
					float dotValue = kPartDef[i][0] * toPlayerX + kPartDef[i][1] * toPlayerY;
					if (dotValue > bestDot) {
						bestDot = dotValue;
						best = i;
					}
				}
				if (best < 0 || bossHp <= 0) {
					return;   // 剥がすものがない(巻きで削れた分と引きはがしが同じフレームに重なっても、体力はマイナスにならない)
				}
				parts[best].alive = false;
				peels[best].on = true;
				peels[best].t = 0;
				peels[best].x = bossX + kPartDef[best][0] * bossScale;
				peels[best].y = bossY + kPartDef[best][1] * bossScale;
				peels[best].vx = toPlayerX * kPeelPieceSpeed;
				peels[best].vy = toPlayerY * kPeelPieceSpeed - 3.0f;
				peels[best].s = kPartDef[best][2] * bossScale;
				bossHp--;
				bossHitT = kBossHitFrames;

				// 剥がれた演出(ワールド座標は上向きが+Y)
				const ::Vector2 peelPos = { peels[best].x, kWindowHeight - peels[best].y };
				ScoreSystem::NotePeelKind(yank);                       // 引きはがし=高得点 / 巻き取り=通常
				ScoreSystem::OnScrewPeeled(peelPos.x, peelPos.y);
				if (yank == true) {
					// 引きはがし演出とヒットストップ
					CreatePeelOffEffect(peelPos, TypeDrawEffect::Obj);
					CreatePeelOffBackground();
					CreatePieceEffect(peelPos, WHITE, TypePieceEffect::M, TypeDrawEffect::Obj);
					for (int k = 0; k < 3; k++) {
						CreatePieceEffect(peelPos, WHITE, TypePieceEffect::S, TypeDrawEffect::Obj);
					}
					CreateCircleEffect(peelPos, 300.0f, 0.05f, RED, TypeDrawEffect::Obj);
					PlaySe(SeType::BreakPartsByPeelOff1);
					TriggerHitStopEffect(0);
				}
				else {
					// 巻き取りで外れた:小さめの破片+SE
					for (int k = 0; k < 2; k++) {
						CreatePieceEffect(peelPos, WHITE, TypePieceEffect::S, TypeDrawEffect::Obj);
					}
					PlaySe(SeType::BreakPartsByWing);
				}
				};

			// 雲が揺れている間は、大きく振り回す(触手のつながっている位置も一緒に動く)
			if (cloudShakeT > 0 && isClear == false) {
				const float shakeRate = Clamp01(static_cast<float>(cloudShakeT) / kShakeOffHoldFrames);
				const float shakeAmp = kShakeOffShakePx * (0.4f + 0.6f * shakeRate);
				const float shakeTime = static_cast<float>(cloudShakeT);
				// ゆっくり大きく左右に振り回す(「振り落とそうとしている」と分かるように)。細かい震えは少しだけ重ねる
				bossX += sinf(shakeTime * 0.4f) * shakeAmp + sinf(shakeTime * 2.7f) * shakeAmp * 0.1f;
				bossY += cosf(shakeTime * 0.55f) * shakeAmp * 0.35f;
			}
			bool cloudReeledNow = false;   // このフレームで雲を巻いて削ったか

			// ---------- 共通プレイヤー(ラウンド1・2と同じ ExactPlayerBattle)へ、ひっかけ先を渡す ----------
			// 座標は上向きが+Y(ワールド座標)。0〜kStakeMax-1=落ちてくる杭 / kStakeMax=太陽 / kStakeMax+1=雲。
			// 太陽と雲は「ボスのひっかけポイント」として扱う(巻き取りの進み具合・引きはがしの張力が通知される)。
			static ::Vector2 anchors[kStakeMax + 2];
			const ::Vector2 hidden = { 100000.0f, 100000.0f };   // 遠くへ追い出すと、狙えず、ひっかけ中でも外れる
			for (int i = 0; i < kStakeMax; i++) {
				bool visible = (stakeOn[i] == true && stakeY[i] >= 0.0f && stakeY[i] <= kWindowHeight);
				// 引き上げ中も、ほかの杭は消さずに落とし続ける(掴めなくするのは SetGripOnlyTarget 側)
				anchors[i] = visible ? ::Vector2{ stakeX[i], kWindowHeight - stakeY[i] } : hidden;
			}
			anchors[kSunSlot] = (stakeOn[kSunSlot] == true && isFlyOut == false) ? ::Vector2{ kSunX, kWindowHeight - kSunY } : hidden;
			anchors[kStakeMax + 1] = (cloudGrippable == true && isFlyOut == false) ? ::Vector2{ bossX, kWindowHeight - bossY } : hidden;
			ExactPlayerBattle::SetBossAnchorStart(kStakeMax);
			ExactPlayerBattle::SetGripOnlyTarget(isFlyOut ? flyStake : -1);
			ExactPlayerBattle::SetMovingAnchorCount(kStakeMax);

			const ExactPlayerBattle::Snapshot before = ExactPlayerBattle::GetSnapshot();
			const float beforeY = kWindowHeight - before.position.y;   // 画面座標(下向きが+)
			// 雲を優先して掴むのは、雲にある程度近づいた時だけ(遠い間は、通常の候補と同じ扱い)
			const float cloudDx = before.position.x - bossX;
			const float cloudDy = before.position.y - (kWindowHeight - bossY);
			if (isFlyOut == false && cloudDx * cloudDx + cloudDy * cloudDy <= kCloudGripPriorityRange * kCloudGripPriorityRange) {
				ExactPlayerBattle::SetGripPriorityTarget(kStakeMax + 1);
			}
			else {
				ExactPlayerBattle::SetGripPriorityTarget(-1);
			}

			if (isFlyOut == true) {
				// エンディング:届く高さに杭を出し、左触手で掴んで引き上げる。
				flyOutT++;
				ExactPlayerBattle::RequestResetStake(flyStake);   // この杭は壊れない
				const bool belowScreen = windOn || beforeY > kWindowHeight + kPlayerHalfH;
				if (belowScreen && flyOutT < kFlyOutTimeout && beforeY >= -kPlayerHalfH) {
					// 下へ落ちた場合は終了させず、風で画面中央まで吹き上げて演出を続ける。
					windOn = true;
					flyHoldPrev = false;
					ExactPlayerBattle::RequestReleaseAllGrips();
					ExactPlayerBattle::SetScriptedInput(false, false);
					const float windX = before.position.x + (kCenterX - before.position.x) * kWindDrift;
					if (beforeY <= kWindEndY) {
						windOn = false;
						ExactPlayerBattle::SetPlayerPose({ windX, before.position.y }, { before.velocity.x, kWindPower * 0.4f }, true);
					}
					else {
						ExactPlayerBattle::SetPlayerPose({ windX, before.position.y }, { before.velocity.x, kWindPower }, true);
					}
				}
				else {
					windOn = false;
					const bool isGripBusy = (before.handGripIndex[0] >= 0);
					const float stakeReach = beforeY - stakeY[flyStake];   // 杭がプレイヤーの何px上にいるか
					const bool stakeInReach = (stakeY[flyStake] >= 0.0f && stakeReach >= kFlyCatchMin && stakeReach <= kFlyOutReachY);
					const bool canShoot = (stakeInReach == true && beforeY > -kPlayerHalfH && before.velocity.y < kFlyOutShootVy);
					bool holdL = true;
					if (isGripBusy == false) {
						// 一度離してから押し直すと「撃った」扱いになる
						holdL = (canShoot == true) ? !flyHoldPrev : false;   // 降ってきた杭を、その位置のまま掴む
					}
					// 上端到達またはタイムアウトでフェードアウトへ進める。
					if (beforeY < -kPlayerHalfH || flyOutT >= kFlyOutTimeout) {
						flyEscaped = true;
					}
					if (flyEscaped == true) {
						holdL = false;
						ExactPlayerBattle::RequestReleaseAllGrips();
						ExactPlayerBattle::SetPlayerPose({ before.position.x, kWindowHeight - kFlyOutStopY }, { 0.0f, 0.0f });
					}
					flyHoldPrev = holdL;
					ExactPlayerBattle::SetScriptedInput(true, holdL);
				}
			}
			else {
				ExactPlayerBattle::SetScriptedInput(false, false);
				// 風:画面の下の外へ落ちたら吹き上げて、画面の真ん中あたりまで戻す(プレイヤーは引っ張っていない時だけ)
				if (windOn == false && before.pulling == false && beforeY > kWindowHeight + kPlayerHalfH + kWindDelay) {
					windOn = true;
					ExactPlayerBattle::RequestReleaseAllGrips();
				}
				if (windOn == true) {
					const float windX = before.position.x + (kCenterX - before.position.x) * kWindDrift;
					if (beforeY <= kWindEndY) {
						windOn = false;
						ExactPlayerBattle::SetPlayerPose({ windX, before.position.y }, { before.velocity.x, kWindPower * 0.4f }, true);
					}
					else {
						ExactPlayerBattle::SetPlayerPose({ windX, before.position.y }, { before.velocity.x, kWindPower }, true);
					}
				}
			}

			// ---------- プレイヤーの移動・ジャンプ・触手・巻き取り・杭の耐久は、すべて共通プレイヤーが処理する ----------
			// ステージ共通設定を適用。
			ExactPlayerBattle::Update(anchors, kStakeMax + 2);
			const ExactPlayerBattle::Snapshot snap = ExactPlayerBattle::GetSnapshot();

			// 雲(の攻撃)が、主人公の位置を狙うために使う(画面座標)
			px = snap.position.x;
			py = kWindowHeight - snap.position.y;
			playerCombat.SyncSamplePose(snap);

			// 太陽・雲(ボスのひっかけポイント)に触手がつながった瞬間のSEと演出
			static int prevHandGrip[2] = { -1, -1 };
			for (int h = 0; h < 2; h++) {
				const int gripNow = snap.handGripIndex[h];
				if (gripNow != prevHandGrip[h] && (gripNow == kSunSlot || gripNow == kStakeMax + 1)) {
					const ::Vector2 gripPos = anchors[gripNow];
					CreateWindScrewEffect(gripPos, TypeDrawEffect::Obj);
					CreatePieceEffect(gripPos, WHITE, TypePieceEffect::S, TypeDrawEffect::Obj);
					PlaySe(SeType::WingScrew);
				}
				prevHandGrip[h] = gripNow;
			}
			const bool sunBrokenBefore = sunBroken;

			// 抜けた杭は消す(次に使い回す時に、耐久などを元に戻す)
			for (int index : snap.peeledBackground) {
				if (index < 0 || index >= kStakeMax) continue;
				if (stakeOn[index] && index != flyStake) {
					ScoreSystem::AddWorld(ScoreSystem::kStakeYank, stakeX[index], kWindowHeight - stakeY[index]);
				}
				stakeOn[index] = false;
				ExactPlayerBattle::RequestResetStake(index);
			}

			// 太陽・雲に巻き付いて巻き取った分(共通プレイヤーが「巻いた量」を通知する)
			for (int h = 0; h < 2; h++) {
				const int target = snap.loosenTarget[h];
				const float delta = snap.loosenDelta[h];
				if (delta <= 0.0f) {
					continue;
				}
				if (target == kStakeMax + 1 && cloudGrippable == true && bossHp > 0) {
					// 雲:巻いた分だけ体力が削れて、kCloudShedAt を超えるたびに、かたまりが1つ外れる
					cloudReeledNow = true;
					bossChip += delta * (kCloudReelChip / kExactFullReelLoosen);
					bossHitT = kBossHitFrames;
					while (bossChip >= kCloudShedAt && bossHp > 0) {
						bossChip -= kCloudShedAt;
						peelCloud(false);
					}
					if (bossHp <= 0) {
						bossChip = 0.0f;
					}
				}
			}

			// 古い触手は共通の物理で外れているので、後から掛けた手の接続は保つ。
			if (snap.yankTarget >= kStakeMax && snap.yankGap >= kPeelNeedLen) {
				if (snap.yankTarget == kSunSlot && stakeOn[kSunSlot] == true) {
					sunBroken = true;
				}
				else if (snap.yankTarget == kStakeMax + 1 && cloudGrippable == true && bossHp > 0) {
					peelCloud(true);
					cloudReelT = 0;    // 引きはがしを使ったので、振り落としはリセット(予告中なら阻止できる)
					cloudShakeT = 0;
					if (bossHp <= 0) {
						bossChip = 0.0f;
					}
				}
			}

			// 雲を巻き続けると振り落とされる:巻き続ける → 雲が震える → 触手が外れて吹き飛ばされる
			{
				const bool cloudGripped = (snap.handGripIndex[0] == kStakeMax + 1 || snap.handGripIndex[1] == kStakeMax + 1);
				if (isClear == true || cloudGrippable == false) {
					cloudReelT = 0;
					cloudShakeT = 0;
				}
				else if (cloudShakeT > 0) {
					if (cloudGripped == false) {
						// 予告中に自分で離した:振り落としはなかったことになる
						cloudShakeT = 0;
						cloudReelT = 0;
					}
					else {
						cloudShakeT++;
						if (cloudShakeT >= kShakeOffHoldFrames) {
							// 振り落とし:雲の反対方向へ吹き飛ばして、触手を全部外す
							float awayX = px - bossX;
							float awayY = py - bossY;
							float awayLen = sqrtf(awayX * awayX + awayY * awayY);
							if (awayLen < 1.0f) {
								awayX = (px < kCenterX) ? -1.0f : 1.0f;
								awayY = 0.0f;
								awayLen = 1.0f;
							}
							awayX /= awayLen;
							awayY /= awayLen;
							ExactPlayerBattle::RequestReleaseAllGrips();
							ExactPlayerBattle::SetPlayerPose({ snap.position.x, snap.position.y }, { awayX * kShakeOffSpeed, -awayY * kShakeOffSpeed }, true);
							const ::Vector2 shakePos = { bossX, kWindowHeight - bossY };
							CreateCircleEffect(shakePos, 260.0f, 0.05f, WHITE, TypeDrawEffect::Obj);
							CreatePieceEffect(shakePos, WHITE, TypePieceEffect::M, TypeDrawEffect::Obj);
							ShakeCamera(14.0f, 20);
							for (int k = 0; k < 3; k++) {
								CreatePieceEffect(shakePos, WHITE, TypePieceEffect::S, TypeDrawEffect::Obj);
							}
							PlaySe(SeType::PassForm2);
							cloudShakeT = 0;
							cloudReelT = 0;
							cloudRegripLock = kShakeOffRegripLock;
						}
					}
				}
				else {
					if (cloudReeledNow == true) {
						cloudReelT++;
					}
					else if (cloudGripped == false) {
						cloudReelT = (cloudReelT > 3) ? cloudReelT - 3 : 0;   // 離している間は、だんだん落ち着く
					}
					if (cloudGripped == true && cloudReelT >= kShakeOffReelFrames) {
						cloudShakeT = 1;   // 雲が揺れ始める
					}
				}
			}

			// 太陽破壊時の演出
			if (sunBroken == true && sunBrokenBefore == false) {
				const ::Vector2 sunPos = { kSunX, kWindowHeight - kSunY };
				ScoreSystem::AddWorld(ScoreSystem::kSunBreak, sunPos.x, sunPos.y, true);
				CreatePeelOffEffect(sunPos, TypeDrawEffect::Obj);
				CreatePeelOffBackground();
				CreatePieceEffect(sunPos, WHITE, TypePieceEffect::M, TypeDrawEffect::Obj);
				for (int k = 0; k < 3; k++) {
					CreatePieceEffect(sunPos, WHITE, TypePieceEffect::S, TypeDrawEffect::Obj);
				}
				CreateCircleEffect(sunPos, 300.0f, 0.05f, RED, TypeDrawEffect::Obj);
				PlaySe(SeType::BreakPartsByPeelOff1);
				TriggerHitStopEffect(0);
			}
		}

		// 雲の体力が無くなったらクリア(攻撃は止める)
		if (bossHp <= 0 && isClear == false) {
			isClear = true;
			ScoreSystem::OnStageCleared(3);   // ボス3撃破の点数(ステージクリア)
			attack = 0;
			attackRunning = false;
			waterH = 0.0f;
			shock = false;
			sunR = 0.0f;
			stretchT = 999;
			// 倒した瞬間の位置で雲を止める
			clearT = 0;
			clearX = bossX;
			clearY = bossY;
			clearScale = bossScale;
		}

		// 撃破後、雲を中央へ移動して四散させ、目玉を退場させる
		if (isClear == true) {
			clearT++;

			// 雲を中央へ移動し、通常サイズに戻す
			if (clearT > kClearHold) {
				float moveE = EaseInOut(static_cast<float>(clearT - kClearHold) / kClearMoveFrames);
				bossX = Lerp(clearX, kClearCenterX, moveE);
				bossY = Lerp(clearY, kClearCenterY, moveE);
				bossScale = Lerp(clearScale, 1.0f, moveE);
			}

			// 中央で四散する。目玉はその場に残る
			if (clearT == kClearScatterAt) {
				// 四散時に爆発・揺れ・効果音を再生
				CreateExplosionEffect({ kClearCenterX, kWindowHeight - kClearCenterY }, TypeDrawEffect::Obj);
				ShakeCamera(12.0f, 20);
				PlaySe(SeType::BreakPartsByPeelOff1);
				for (int i = 0; i < kScatterNum; i++) {
					float ang = (i + (rand() % 100) / 100.0f) * 2.0f * kPi / kScatterNum;
					float spd = kScatterSpeedMin + (kScatterSpeedMax - kScatterSpeedMin) * ((rand() % 100) / 100.0f);
					float off = static_cast<float>(rand() % 60);
					pieces[i].x = kClearCenterX + cosf(ang) * off;
					pieces[i].y = kClearCenterY + sinf(ang) * off * 0.6f;
					pieces[i].vx = cosf(ang) * spd;
					pieces[i].vy = sinf(ang) * spd * 0.8f;
					pieces[i].s = 0.3f + 0.3f * ((rand() % 100) / 100.0f);
				}
				eyeX = kClearCenterX;
				eyeY = kClearCenterY;
				eyeBaseY = kClearCenterY;
				eyeAngle = kPi;
				eyeScale = 1.0f;
				eyeVy = kEyeStartVy;
				eyeT = 0;
			}
			if (clearT >= kClearScatterAt) {
				for (int i = 0; i < kScatterNum; i++) {
					pieces[i].x += pieces[i].vx;
					pieces[i].y += pieces[i].vy;
					pieces[i].vx *= kScatterFriction;
					pieces[i].vy *= kScatterFriction;
				}

				// 少し間をおいてから、目玉が登場時の雲と同じぐるぐるで登っていく
				// (中央から始めて、ぐるぐるの幅と奥行きが少しずつ広がる。だんだん速くなる)
				if (clearT >= kClearScatterAt + kEyeWaitFrames) {
					eyeT++;
					eyeVy += kEyeAccel;
					if (eyeVy > kEyeMaxVy) {
						eyeVy = kEyeMaxVy;
					}
					eyeBaseY -= eyeVy;
					eyeAngle += 2.0f * kPi / kPeriod;
					float ramp = EaseInOut(static_cast<float>(eyeT) / kEyeRampFrames);
					float eyeDepth = sinf(eyeAngle);   // 手前=+1、奥=-1
					eyeX = kCenterX + cosf(eyeAngle) * kRadiusX * ramp;
					eyeY = eyeBaseY + eyeDepth * kRadiusY * ramp;
					eyeScale = 1.0f + eyeDepth * kScaleRange * ramp;

					// 目玉が画面の上へ出ていったら数え始める(そのあと、プレイヤーが杭に引っ張られて上へ飛んでいく)
					if (eyeBaseY < -(kEyeSize * (1.0f + kScaleRange) + kRadiusY)) {
						eyeGoneT++;
					}
				}
			}

			// プレイヤーも画面の上へ出ていったら、画面がフェードアウトしていく
			if (flyEscaped == true) {
				endT++;
			}
		}

		CameraBackgroundTuning::SetTarget(px, 720.0f - py);

		// 経過フレームを進める
		if (attack != 0) {
			timer++;
		}
		else {
			timer = 0;
		}

		// 描画側と同じ攻撃フレームの判定を、プレイヤー移動後の座標で調べる。
		if (playerOn && !isClear) {
			CheckPlayerDamage();
			if (playerCombat.IsDefeated()) {
				ChangeScene(Scene::GameOver);
				return;
			}
		}

#pragma region 背景のスクロール

		for (int i = 0; i < kBgLimit; i++) {
			if (i == 0) CameraBackgroundTuning::Tick();
			bgScrollY[i] -= kBgScrollSpeed[i];
			if (bgScrollY[i] <= -720.0f) {
				bgScrollY[i] += 720.0f;
			}
			if (bgScrollY[i] >= 720.0f) {
				bgScrollY[i] -= 720.0f;
			}
		}

#pragma endregion

		///
	}
}
