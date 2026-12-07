#pragma once
#include "CloudStageSettings.h"
#include "GripPathMath.h"

#include "Texture.h"
#include "PortalPlayer.h"

// 雲ステージ専用の状態。更新と描画で同じメンバー変数を使う。
namespace CloudRuntime {
	using namespace CloudStageSettings;
	struct Vector2 {
		float x;
		float y;
	};

	struct Player {
		Vector2 pos;
		Vector2 Velocity;
		bool isFacingRight;
	};

	struct Tentacle {
		float len;            // いまの長さ
		float phase;          // ゆらゆらの位相
		float retractFrom;    // 戻り始めた時の長さ
	};

	struct TentacleSet {
		bool isActive;
		int state;            // kSetOut / kSetRetract
		int timer;
		Vector2 gatePos;
		Vector2 gateOffset;   // プレイヤーの中心から見た、ゲートのいたい場所
		Vector2 dir;          // ひっかけ先の向き(長さ1)
		float gateOpen;       // ゲートの開き具合(0〜1)
		int gripPhase;        // kGripReach / kGripHold / kGripPull / kGripUnwind
		int gripTimer;        // 引っ張りが始まってからのフレーム数
		Vector2 gripPos;      // ひっかけ先の中心
		int gripTarget;       // ひっかけ先(-1:雲 / 0以上:杭の番号 / -2:もう追いかけない)
		float gripSpin;       // 巻く向き(+1 / -1)
		float gripTense;      // 張り具合(0〜1)。張っている間は触手がゆれない
		Vector2 pullDir;      // 引っ張っている向き(離した時に、この向きへ飛ぶ)
		float ropeLen;        // ロープの長さ(これより遠くへは離れられない。引っ張ると縮む)
		float pullStartDist;  // 巻き始めた時の、ひっかけ先までの距離(巻いた割合の計算用)
		float pullProg;       // 巻いた割合(0〜1)。増えた分だけ杭の耐久度が減る
		Tentacle t;           // ゲートから出る触手
	};

	struct Sprite {
		int handle;
		float w, h;
	};

	struct Drop {
		float x, y;
		bool on;
	};

	struct Bullet {
		float x, y, vx, vy;
		bool on;
	};

	struct Frog {
		float x, y, rx, ry;
	};

	struct CloudPiece {
		float x, y, vx, vy, s;
	};

	struct CloudPart {
		bool alive;
	};

	struct PeelPiece {
		float x, y, vx, vy, s;
		int t;
		bool on;
	};
	using GripPath = GripPathMath::Path<Vector2>;
	int CloudTexture(const char* path);
	int CloudOptionalTexture(const char* path);
	void BuildGripPath(const Vector2& gate, const Vector2& center, float spin, GripPath& gp);
	Vector2 GripPathPoint(const GripPath& gp, float distance);
	float Lerp(float a, float b, float t);
	float Clamp01(float t);
	float EaseIn(float t);
	float EaseOut(float t);
	float EaseInOut(float t);
	int ClampAlpha(float a);
	Sprite LoadSprite(const char* path, float w, float h);
	void DrawSpriteC(const Sprite& s, float cx, float cy, float w, float h, float a);
	void DrawEyeC(const Sprite& s, float cx, float cy, float d, float a);
	void Fire(Bullet* b, int count, float x, float y, float angle, float speed);

	struct CloudBoss {
		CloudBoss();
		void Update();
		void Draw();
		int GetHp() const { return bossHp; }
		// HPゲージ用: 巻いて削れた分(bossChip)を含めた残り割合(0〜1)
		float GetHpRate() const {
			float rate = (static_cast<float>(bossHp) - bossChip) / static_cast<float>(kBossHpMax);
			if (rate < 0.0f) {
				rate = 0.0f;
			}
			if (rate > 1.0f) {
				rate = 1.0f;
			}
			return rate;
		}
		PortalPlayer& GetPlayer() { return playerCombat; }
		int CurrentAttack() const { return attack; }
		bool QueueAttackTest(int number);

		// ボス撃破後、画面が真っ暗になりきったらtrue(Stage.cppが第四ステージへ移る合図)
		bool IsEnded() const { return endT >= kEndFadeFrames; }
	private:
		Vector2 SunOrbPosition(int index) const;
		void CheckPlayerDamage();
		PortalPlayer playerCombat;

		// 画像の読み込み(Resourcesフォルダに入れる。サイズは画像のピクセル数)
		Sprite sprBg = LoadSprite("./resources/cloud/bg.png", 1280.0f, 720.0f);
		Sprite sprCloud = LoadSprite("./resources/cloud/cloud.png", 240.0f, 120.0f);
		Sprite sprCloudDark = LoadSprite("./resources/cloud/cloud_dark.png", 240.0f, 120.0f);
		Sprite sprFrog = LoadSprite("./resources/cloud/frog.png", 240.0f, 204.0f);
		Sprite sprSun = LoadSprite("./resources/cloud/sun.png", 256.0f, 256.0f);
		Sprite sprOrbRed = LoadSprite("./resources/cloud/orb_red.png", 32.0f, 32.0f);
		Sprite sprOrbYellow = LoadSprite("./resources/cloud/orb_yellow.png", 32.0f, 32.0f);
		Sprite sprDrop = LoadSprite("./resources/cloud/drop.png", 6.0f, 24.0f);
		Sprite sprWater = LoadSprite("./resources/cloud/water.png", 64.0f, 64.0f);
		Sprite sprWaterShockA = LoadSprite("./resources/cloud/water_shock_a.png", 64.0f, 64.0f);
		Sprite sprWaterShockB = LoadSprite("./resources/cloud/water_shock_b.png", 64.0f, 64.0f);
		Sprite sprDangerLine = LoadSprite("./resources/cloud/danger_line.png", 8.0f, 64.0f);
		Sprite sprDangerBox = LoadSprite("./resources/cloud/danger_box.png", 140.0f, 140.0f);

		// 新しい絵(コマが並んだ絵なので、Sprite ではなくハンドルだけ持って、描く時にコマを切り出す)
		int frogShotTex = CloudTexture(kFrogShotPath);    // 吐き出されて飛んでいくカエル
		int boltTex = CloudTexture(kBoltPath);            // 雷
		int waterTopTex = CloudTexture(kWaterTopPath);    // 水の上の波
		int waterTopShockTex = CloudTexture(kWaterTopShockPath);   // 感電中の水の上の波(黄色)

		// 雲の目玉(ファイルが無ければ -1 のまま。仮の丸で描く)
		Sprite sprEye = { CloudOptionalTexture(kEyePath), static_cast<float>(kEyeSrcSize), static_cast<float>(kEyeSrcSize) };

		// キー入力結果を受け取る箱
		char keys[256] = { 0 };
		char preKeys[256] = { 0 };

		int frame = 0;

		// ダミーのプレイヤー(矢印キーで動かせる。突撃の危険マークや雷がここを狙う)
		float px = 640.0f;
		float py = 580.0f;

		// ボス(雲)
		float bossX = kCenterX - kRadiusX;
		float bossY = kStartY;
		float bossScale = 1.0f;
		float bossAlpha = 255.0f;

		// ボスの動き用
		float angle = kPi;       // 回転の角度
		float waveAngle = 0.0f;  // 波の角度
		float centerY = kStartY; // 回る中心の高さ(これが上に登っていく)

		// いまの攻撃(0=なし、1〜5)と、その経過フレーム
		int attack = 0;
		int timer = 0;

		// 雲の「にゅっ」と伸びるアニメーション(ものを出すとき、一瞬伸びる)
		int stretchT = 999;      // 伸び始めてからのフレーム(大きい値=伸びていない)
		float stretchDir = 0.0f; // 伸びる向き(+1=下へ出す、-1=上へ出す)

		// 1:雷
		float thunderX[3] = {};
		// 2:突撃の狙い位置と、突撃を始めたときの雲の位置
		float tx = 640.0f;
		float ty = 580.0f;
		float fromX = 640.0f;
		float fromY = 100.0f;
		// 3:雨と水と雷
		Drop drops[200] = {};
		float waterH = 0.0f;
		float lightX = 640.0f; // 雷を落とすx
		bool shock = false;    // 水が感電中か
		// 4:カエル
		Frog frogs[kFrogNum] = {};    // 画面に張り付くカエル(攻撃が終わっても張り付いたまま残る)
		bool frogsOn = false;  // 張り付きカエルがいるか
		int frogT = 0;         // 張り付きカエルの経過フレーム(跳ぶ→張り付く→剥がれる)
		bool flying[kFrogNum] = {};   // 吐き出されて飛んでいるカエル
		float fx[kFrogNum] = {};
		float fy[kFrogNum] = {};
		float fvx[kFrogNum] = {};
		// 5:太陽
		Bullet bullets[100] = {};
		float sunR = 0.0f;
		bool flyHoldPrev = false; // エンディングで、前のフレームに左触手を押していたか
		bool sunBroken = false;   // 太陽が壊された(耐久が0・引きはがし)。縮んで消えて、攻撃が終わる
		const float kSunX = 640.0f;
		const float kSunY = 240.0f;

#pragma region データ: 背景

		static constexpr int kBgLimit = 3;
		static constexpr Vector2 kBgSize = { 1280, 720 };

		//背景の座標
		float bgScrollY[kBgLimit] = { 0.0f, 0.0f, 0.0f };
		//背景のテクスチャ
		Texture bgTexture[kBgLimit] = {};
		//背景のスクロール速度
		float kBgScrollSpeed[kBgLimit] = {
			0.0f, // 奥（background_3）: ゆっくり
			2.5f, // 中（background_2）: 中くらい
			4.5f  // 手前（background_1）: 速い（杭の速度 kStakeSpeed に近づける）
		};

#pragma endregion






		int playerHp = kPlayerMaxHp;          // プレイヤーのHP
		int hurtFrames = 0;                   // 被弾後の無敵の残りフレーム
		bool playerOn = false;                // 雲が上に着いたら、下から出てくる
		bool windOn = false;                  // 風で吹き上げられている最中か
		float windFade = 0.0f;                // 風の演出の濃さ(0〜1)。風が吹くとすぐ濃くなり、止むとゆっくり薄れる


		CloudPart parts[kCloudPartNum] = {};  // 雲のかたまり

		PeelPiece peels[kCloudPartNum] = {};  // 剥がれて飛んでいくかたまり





		// 杭(上から落ちてきて、下へスクロールする)
		// (最後の番号 kSunSlot は太陽。ループは kStakeMax までなので、太陽は杭の動き・描画には巻き込まれない)
		float stakeX[kStakeMax + 1] = {};
		float stakeY[kStakeMax + 1] = {};
		bool stakeOn[kStakeMax + 1] = {};
		int stakeTimer = 0;

		//雲の体力と、攻撃のタイミング
		int bossHp = kBossHpMax;
		int bossHitT = 0;                     // 雲がダメージで揺れている残りフレーム
		float bossChip = 0.0f;                // 巻いて削れた体力(かたまり何個分か)。体力バー = bossHp - bossChip。kCloudShedAt を超えるたび、かたまりが1つ自動で外れる(外れた分は引いて、体力バーは連続のまま)
		bool isClear = false;
		int clearT = 0;                       // 倒してからの経過フレーム
		float clearX = 0.0f;                  // 倒した時の雲の位置と大きさ(ここで止まる)
		float clearY = 0.0f;
		float clearScale = 1.0f;
		CloudPiece pieces[kScatterNum] = {};  // 四散する雲のかけら
		float eyeX = 0.0f;                    // 逃げていく目玉
		float eyeY = 0.0f;
		float eyeVy = 0.0f;                   // 目玉が登る速さ
		float eyeBaseY = 0.0f;                // 目玉のぐるぐるの中心の高さ(これが上へ登っていく)
		float eyeAngle = kPi;                 // 目玉のぐるぐるの角度
		float eyeScale = 1.0f;                // 目玉の奥行きによる大きさ(1.0倍が基準)
		int eyeT = 0;                         // 目玉が登り始めてからのフレーム
		int flyStake = -1;                    // プレイヤーを引っ張り上げる杭の番号(-1:まだ出していない)
		int flyOutT = 0;                      // 引っ張り上げが始まってからのフレーム(進まなくなった時の保険)
		bool flyEscaped = false;              // プレイヤーが一度でも画面の上へ出たらtrue(以後はフェードアウトを進める)
		int eyeGoneT = 0;                     // 目玉が画面の上へ出ていってからのフレーム
		int endT = 0;                         // 目玉が画面の外へ出てからのフレーム(フェードアウト)
		int restTimer = kRestFrames;          // 次の攻撃までの休憩
		int lastAttack = 0;                   // 直前の攻撃(同じ攻撃が続かないようにする)
		bool attackRunning = false;           // 攻撃が始まって、まだ終わっていないか


		float stretchSX = 1, stretchSY = 1;
		int attackTest = 0;

		// 登場演出
		int gatherT = 0;                                  // 雲が集まり始めてからのフレーム
		static constexpr int kGatherStagger = 6;          // かたまりごとに集まり始めるずれ
		static constexpr int kGatherTravel = 50;          // 1つのかたまりが集まりきるまで
		static constexpr int kGatherFrames = (kCloudPartNum - 1) * kGatherStagger + kGatherTravel;
		static constexpr float kGatherDist = 420.0f;      // 集まる前のかたまりの距離
		static constexpr float kGatherSwirl = 1.8f;       // 集まりながら回る量
	};
}
