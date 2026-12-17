#include "GameViewport.h"
#include "Effect.h"
#include "ScrewManagementEditor.h"
#include "RenderCameraDraw.h"
#include "CameraBackgroundTuning.h"
#include "AssetEditor.h"
#include "Stage4.h"
#include "Stage.h"
#include "PortalArena.h"
#include "PortalDraw.h"
#include "BossPartsEditor.h"
#include "GameHudEditor.h"
#include "PlayerTuning.h"
#include "Scene_Manager.h"
#include "GameOver.h"

#include <Novice.h>
#include <Windows.h>
#include <dinput.h>
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <array>
#include <bitset>

#include "GameOver.h"
#include "ScoreSystem.h"
#include "Se.h"
#include "Bgm.h"
#include "Play_Ui.h"
#include "Cutscene.h"
#include "TextureLoad.h"
#include "Texture.h"
#include "BossArms.h"

#include <string>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <utility>
#include <vector>

enum class BossForm4State {
	Battle,
	EyeFalling,
	EyeImpact,
	EyeStun,
	BeHittedFinishRush,
	BlowAwayAfterRush,
	//パーツの復活演出
	Return,
	//撃破後の処理
	Defeated,
};

struct DataForm4StunEffect {
	//爆発時の目玉が飛ぶ勢い
	float burstPow = 60.0f;

	int createExlosionLimit = 14;
	//爆発エフェクトの生成範囲
	int createExplosionRange = 100;

	Vector2 returnStartPos = { 1250, 1400 };
};
static DataForm4StunEffect dataForm4StunEffect;

struct DataForm4FinishRush {
	int totalDamage = 0;
	int totalDamageLimit = 100; // 1回のラッシュで与える上限ダメージ
	int damage = 4;             // 1ヒットあたりのダメージ
	float shakeCameraPow = 30.0f;
	int shakeCameraTime = 3;
};

struct DataForm4BlowAway {
	float moveSpeedX = 35.0f;
	float moveSpeedY = 12.0f;
	bool blowToRight = false;
	int remainTime = 35;
};

struct DataForm4Return {
	//Timer waitTimer{ 45 };
	// 吹き飛び後の待機時間
	int waitTime = 45;

	Vector2 startPos = {};
	float easingT = 0.0f;
	float easingSpeed = 0.025f;
	EasingMode easingMode = EasingMode::EaseInOut;
};

#pragma region データ: 攻撃
// 連射炸裂弾の弾数設定。
constexpr int kDefaultExplosionShotLimit = 40;
constexpr int kMaxExplosionShotLimit = 40;
struct DataAttackExplosionBullet {
	int nextShotAge = 0;
	int shootTimeMin = 10;
	int shootInterval = 60;
	int reduceShootTimeValue = 8;

	int shootBulletCount = 0;
	int shootBulletLimit = kDefaultExplosionShotLimit;
};

//ナパーム弾射出用のデータ
struct DataAttackNapalmBullet {
	int afterLastShot = 130;
};
static DataAttackNapalmBullet dataAttackNapalmBullet;

#pragma endregion

#pragma region データ: 攻撃予告

struct DataWarningEffect {
	int createChargeEffectTimeMax = 25;
	int createChargeEffectTimeMin = 6;
	int reduceShootTimeValue = 5;
	int createChargeEffectTime = createChargeEffectTimeMax;
	int nextChargeAge = 1;

	float sizeValueMax = 500.0f;
	float easingSpeed = 0.04f;
	
	unsigned int napalmColor = 0xb73232FF;
	unsigned int bulletColor = 0xb4a835FF;
	unsigned int cutterColor = 0xb73232FF;
};

#pragma endregion

void SetCameraZoomOverride(float zoom);   // Camera.cpp: 演出でカメラを寄せる(0で解除)
void SetLargeArenaCameraFree(bool enabled);   // Camera.cpp: trueでステージ外も映す(撃破後イベント)

int GetOwnerParts(int target);
void ChangeForm4State(BossForm4State next);

#pragma region データ: テクスチャ

static Texture boltTexture = {};
static Texture boltMeterTexture = {};
static Texture eyeTexture = {};

#pragma endregion

// 第4形態の攻撃AI。プレイヤー・ネジ・カメラは共通処理。ワールドは右・上が正。
namespace {
	constexpr float W = 2500.0f, H = 1080.0f, Floor = 64.0f;

	constexpr int NapalmBlast = 18, NapalmEnd = 80;
	constexpr float NapalmHalfWidth = 122.5f, FlameHeight = 80.0f;
	constexpr int kBossMaxHp = 200;
	constexpr Vector2 kInitialBody = { 700.0f, Floor + 438.0f };
	constexpr Vector2 kEyeOffset = { 204.0f, -104.0f };
	constexpr float kPatrolLeft = 800.0f, kPatrolRight = 1840.0f;
	constexpr int kPeelStaggerFrames = 24;
	constexpr int kRushHitDamage = 4, kCoreDamagePerScore = 10;
	constexpr std::array<Vector2, 4> defaultScrewOffsets = { {{227,251},{-344,-170},{535,-17},{-171,146}} };
	constexpr std::array<Vector2, 4> emitterOffsets = { {{100,221},{-424,-149},{535,-17},{-172,375}} };

	constexpr int kRapidCannonIndex = static_cast<int>(Form4Weapon::RapidCannon);
	constexpr int kRapidCannonScrewId = kRapidCannonIndex + 1;
	constexpr std::array<Form4Weapon, 6> attackWeapons = {
		Form4Weapon::Napalm, Form4Weapon::RapidCannon, Form4Weapon::Cutter,
		Form4Weapon::ExplosionArm, Form4Weapon::ExplosionArm, Form4Weapon::Napalm
	};

	constexpr int kMaxAttackRest = 300;
	constexpr int kDefaultAttackRest = -1;
	constexpr int kMaxNapalmStrikes = 5;
	constexpr int kMaxForm4CutterShots = 6;
	struct FiringPattern {
		int napalmStrikes = 5, napalmStrikeInterval = 22;
		int rapidShots = 6, rapidBursts = 3, rapidInterval = 6;
		int cutterShots = 0, cutterInterval = 35; // 0は残りパーツ数に応じて決定。
		int explosionInterval = 0; // 0は従来の加速連射。
		int napalmShots = 1, napalmInterval = 40;

		bool Valid() const {
			return napalmStrikes >= 1 && napalmStrikes <= kMaxNapalmStrikes &&
				napalmStrikeInterval >= 1 && napalmStrikeInterval <= 120 &&
				rapidShots >= 1 && rapidShots <= 10 && rapidBursts >= 1 && rapidBursts <= 6 &&
				rapidInterval >= 1 && rapidInterval <= 30 &&
				cutterShots >= 0 && cutterShots <= kMaxForm4CutterShots &&
				cutterInterval >= 1 && cutterInterval <= 120 &&
				explosionInterval >= 0 && explosionInterval <= 120 &&
				napalmShots >= 1 && napalmShots <= 4 && napalmInterval >= 1 && napalmInterval <= 120;
		}
	};

	struct Tuning {
		int restFrames = 65;
		int playerMaxHp = 100; // 旧ファイルとの互換用。戦闘HPは共通設定を使用。
		float patrolSpeed = 3.2f;
		float bulletSpeed = 19.0f;
		float cutterSpeed = 13.0f;
		int flameDamage = 5;
		int napalmBulletDamage = 5;
		int explosionBulletDamage = 10;
		int explosionShotLimit = kDefaultExplosionShotLimit;
		FiringPattern firing{};
		std::array<int, attackWeapons.size()> restAfter = { -1, -1, -1, -1, -1, -1 };

		// 0=連続ナパーム、1=連射、2=カッター、3=旧GP抜き、4=炸裂弾、5=ナパーム弾。
		std::array<bool, 6> enabled = { { false, true, true, true, true, true } };
		std::array<int, 6> warning = { { 75, 45, 45, 75, 60, 120 } };
		std::array<int, 3> damage = { { 15, 8, 10 } };

		bool Valid() const {
			return restFrames >= 0 && restFrames <= kMaxAttackRest && playerMaxHp >= 1 && playerMaxHp <= 1000 &&
				std::isfinite(patrolSpeed) && patrolSpeed >= 0.0f && patrolSpeed <= 15.0f &&
				std::isfinite(bulletSpeed) && bulletSpeed >= 1.0f && bulletSpeed <= 60.0f &&
				std::isfinite(cutterSpeed) && cutterSpeed >= 1.0f && cutterSpeed <= 50.0f &&
				flameDamage >= 0 && flameDamage <= 100 &&
				napalmBulletDamage >= 0 && napalmBulletDamage <= 100 &&
				explosionBulletDamage >= 0 && explosionBulletDamage <= 100 &&
				explosionShotLimit >= 1 && explosionShotLimit <= kMaxExplosionShotLimit && firing.Valid() &&
				std::all_of(restAfter.begin(), restAfter.end(), [](int value) {
				return value >= kDefaultAttackRest && value <= kMaxAttackRest;
					}) &&
				std::all_of(warning.begin(), warning.end(), [](int value) { return value >= 1 && value <= 180; }) &&
						std::all_of(damage.begin(), damage.end(), [](int value) { return value >= 0 && value <= 100; });
		}
	};
	Tuning tuning;


	Vector2 body = kInitialBody;
	Vector2 eye = { kInitialBody.x, kInitialBody.y + 5.0f };
	float patrolDirection = -1.0f;
	std::array<Vector2, 4> partPos{};
	// フィールドの背景GP。Yが小さいほど地面に近い。
	std::array<Vector2, PortalArena::kForm4AnchorCount> gpPos = { {
		{150,300}, {450,650}, {800,400}, {1050,880},
		{1450,880}, {1850,900}, {2300,860}, {2400,620},
		{650,220}, {1300,240}, {2000,230}, {350,180},
		{950,180}, {1650,190}, {2300,180}, {100000,100000}
	} };
	// 撃破後イベント
	constexpr float kOrbR = 55.0f;     // 黒丸の半径
	constexpr float kBarH = 56.0f;     // 黒帯の高さ
	constexpr float kOrbBlowSpin = 0.9f;                 // 黒丸の回転速度
	constexpr unsigned int kKoBackColor = 0xD9561AFF;    // K.O.背景色
	constexpr int kSpeedLineInFrames = 12;               // 集中線の表示時間
	constexpr float kSpeedLineFromScale = 2.6f;          // 集中線の開始倍率
	// 地面が画面上のscreenYに映るカメラ位置
	inline float GroundCamY(float z, float screenY) { return Floor + (screenY - 360.0f) / z; }
	constexpr unsigned int kRubbleColor[3] = { 0x59636EFF, 0x3B434CFF, 0x7A6A5AFF };
	const char* const kEdKey[6] = { "ed_01", "ed_02", "ed_03", "ed_04", "ed_05", "ed_06" };
	struct Debris { Vector2 p{}, v{}; float rot = 0.0f, vr = 0.0f, w = 0.0f, h = 0.0f; unsigned int color = 0; int shape = 0; bool on = false, landed = false; };
	struct Shot { Vector2 p{}, v{}; int life = 0; bool cutter = false; int owner = -1; };



	struct State {
		Vector2 p = { 420,128 }, locked = {};

		//パーツごとの残りネジを設定
		std::array<int, 4> parts = { {0,0,0,0} };
		//ID1~4ネジ単体の生存フラグ
		std::array<bool, 4> isBaseScrewAlive = { {false, false, false, false} };

		std::array<bool, 8> gp = { {true,true,true,true,true,true,true,true} };

		std::array<Shot, 96> shots{}; int bossHp = kBossMaxHp, frame = 0, attack = -1, age = 0, next = 0, removed = -1;
		int rest = 90, warning = 0, stagger = 0;
		FiringPattern firing{};

		DataAttackExplosionBullet explosionAttack{};
		DataWarningEffect dataWarningEffect{};

		int previousScrewGrip[2] = { -1, -1 };
		bool rushing = false;
		std::bitset<PeelEditor::kTargetCount> customScrews{};
		int maxParts = 0;
		bool cleared = false;
		int clearWait = 0;

#pragma region データ: 状態
		BossForm4State formState = BossForm4State::Battle;
		int formStateFrame = 0;

		// 目玉パーツの独立座標・物理挙動
		bool isEyeDetached = false; // trueの間はボス本体の「目」を非表示にし、独立描画する
		Vector2 detachedEyePos = {};
		float eyeFallVelocity = 0.0f;

		DataForm4FinishRush rushData{};
		DataForm4BlowAway blowData{};
		DataForm4Return returnData{};


#pragma endregion

		// 撃破後イベント
		// end: 0=戦闘 1=崩壊 2=リザルト 3=会話 4=K.O. 5=撃墜 6=白フェード 7=エンディング
		int end = 0, endT = 0, talk = 0, hitStop = 0, anim = 0, burstT = -1, orbHit = 0;
		// orbMode: 0=機内 1=上昇 2=落下 3=着地 4=被弾 5=非表示 6=撃墜
		int orbMode = 0;
		Vector2 orbP = {}, orbV = {};
		float orbRot = 0.0f, orbSide = 1.0f, orbLandX = 1000.0f, baseX = 1000.0f;
		Vector2 playerP = {};            // 演出中の主人公(足元・ワールド座標)
		float playerVy = 0.0f, playerPunch = 0.0f, dashFrom = 0.0f, dashTo = 0.0f;
		float crumble = 0.0f, bars = 0.0f, white = 0.0f, flash = 0.0f, burstX = 640.0f, burstY = 360.0f;
		int psx = 0, psy = 0, psw = 64, psh = 64;   // 主人公の絵の切り出し
		float pds = 1.0f;                           // 主人公の絵の倍率
		std::array<Debris, 64> debris{};
		int debrisNext = 0;
	};
	State s;

	bool rapidCannonAttached() {
		return s.isBaseScrewAlive[kRapidCannonIndex] && s.parts[kRapidCannonIndex] > 0;
	}

	// ネジIDをそのままビットの位置に使う。
	bool isCustomScrewAlive(int target) {
		return PeelEditor::CustomTarget(target) &&
			s.customScrews.test(static_cast<std::size_t>(target));
	}
	void setCustomScrewAlive(int target, bool alive) {
		if (PeelEditor::CustomTarget(target)) {
			s.customScrews.set(static_cast<std::size_t>(target), alive);
		}
	}

	PortalArena arena;
	std::vector<BossPartsEditor::Part> defaultArt;
	int orbTex = -1;
	int orbFallTex = -1;              // 落ちてくる/目を回して座る黒丸(別スプライト)
	int starTex = -1;                 // 目を回す時の頭上の星(スプライト)
	int starW = 64, starH = 64;
	// 撃破後イベントの演出スプライト(resources/texture/cutscene/fx/)
	int fxKoTex = -1, fxExpTex = -1, fxRaysTex = -1, fxSpeedTex = -1, fxRingTex = -1, fxFlareTex = -1, fxGlowTex = -1, fxDebrisTex = -1, fxRingBlackTex = -1;
	int koW = 900, koH = 380;
	// 演出用の使い捨てスプライト: 0=爆発(8コマ) 1=衝撃リング 2=閃光(十字の星)
	struct Fx { int kind = 0; Vector2 p{}; float scale = 1.0f; int t = 0, life = 1; bool on = false; };
	std::array<Fx, 40> fx{};
	int fxNext = 0;
	void SpawnFx(int kind, Vector2 p, float scale, int life) {
		Fx& f = fx[fxNext];
		fxNext = (fxNext + 1) % static_cast<int>(fx.size());
		f.kind = kind; f.p = p; f.scale = scale; f.t = 0; f.life = life; f.on = true;
	}
	int LoadFxTex(const char* name) {
		return TextureLoad::Optional((std::string("./resources/texture/cutscene/fx/") + name).c_str());
	}
	int edTex[6] = { -1, -1, -1, -1, -1, -1 };
	int edW[6] = {}, edH[6] = {};
	bool endSkipPrev = false;
	constexpr int GripArmLink = 10;

	constexpr int EyePartLink = 11;

	int CoreGripIndex() { return ExactPlayerBattle::BossAnchorStart() + BossBattleSettings::kArmorHooks + PortalArena::kExtraBossPoints - 1; }
	constexpr int partLink(int weapon) { return weapon == 3 ? GripArmLink : weapon + 1; }
	Vector2 onBoss(Vector2 offset) { return { body.x + offset.x, body.y + offset.y }; }
	Vector2 emitter(int weapon) { return onBoss(emitterOffsets[weapon]); }
	Vector2 eyePosition() { return onBoss(kEyeOffset); }

	void loadDefaultArt() {
		if (defaultArt.empty()) {
			struct Piece { const char* name; const char* file; float x, y; int link; float scale = 1.0f; };
			const Piece pieces[] = {
				{ "排気管", "form4/boss_box5.png", 169,122,-1 },
				{ "GP引き抜きアーム", "form4/part_beam.png", -180,152,partLink(3) },
				{ "ナパーム砲", "form4/part_napalm.png", 202,220,partLink(0) },
				{ "上部フレーム", "form4/boss_box4.png", 127,71,-1 },
				{ "連射砲・上部", "form4/boss_box3.png", -271,36,partLink(1) },
				{ "カッター支持アーム", "form4/boss_cutter_arm.png", 485,-10,partLink(2) },
				{ "本体", "form4/boss_body.png", 0,-290,-1 },
				{ "左側フレーム", "form4/boss_box2.png", -154,-99,-1 },
				{ "右側フレーム", "form4/boss_box1.png", 216,-116,-1 },
				{ "左履帯", "form4/boss_caterpiller.png", -352,-356,-1 },
				{ "右履帯", "form4/boss_caterpiller.png", 351,-356,-1 },
				{ "連射砲・下部", "form4/part_cannon.png", -338,-218,partLink(1) },
				{ "反射カッター", "form2/arms/cutter2.png", 535,-17,partLink(2),1.65f },
				{ "目", "form4/boss_eye.png", 261,-83, EyePartLink },
			};
			for (const Piece& piece : pieces) {
				BossPartsEditor::Part part;
				part.name = piece.name;
				part.x = piece.x;
				part.y = piece.y;
				part.layer = static_cast<int>(defaultArt.size());
				part.link = piece.link;
				part.scale = piece.scale;
				BossPartsEditor::SetImage(part, std::string("./resources/texture/boss/") + piece.file);
				defaultArt.push_back(std::move(part));
			}
		}

		auto& profile = BossPartsEditor::profiles[3];
		if (profile.parts.empty()) {
			profile.parts = defaultArt;
			profile.enabled = true;
		}
		else {
			// 既存プロファイルがロード済みの場合でも、「目」の link を EyePartLink に同期する
			for (auto& part : profile.parts) {
				if (part.name == "目") {
					part.link = EyePartLink;
				}
			}
		}
	}

	bool linkedPartVisible(int link) {



		if (link == EyePartLink) return !s.isEyeDetached; // 分離中は本体側の目を消す
		if (link >= 100) {
			const int id = link - 100;
			return isCustomScrewAlive(id);
		}
		//if (link == partLink(kRapidCannonIndex)) return rapidCannonAttached();
		if (link >= 1 && link <= 3) return s.parts[link - 1] > 0;
		if (link == GripArmLink) return s.parts[3] > 0;
		return true;
	}

	float clamp(float x, float lo, float hi) { return (std::max)(lo, (std::min)(hi, x)); }
	Vector2 sub(Vector2 a, Vector2 b) { return { a.x - b.x,a.y - b.y }; }
	float len(Vector2 a) { return std::sqrt(a.x * a.x + a.y * a.y); }
	Vector2 unit(Vector2 a) { float d = len(a);return d > 0.001f ? Vector2{ a.x / d,a.y / d } : Vector2{ 1,0 }; }
	int sx(float x) { return PortalDraw::ToScreen({ x,0.0f }).x; }
	int sy(float y) { return PortalDraw::ToScreen({ 0.0f,y }).y; }
	int sc(float x) { return PortalDraw::Scale(x); }
	void drawAttackStrip(Vector2 a, Vector2 b, unsigned int color) {
		if (!RenderCamera::Visible()) return;
		GameViewport::DrawStrip(sx(a.x), sy(a.y), sx(b.x), sy(b.y), color);
	}
	void circle(Vector2 p, float r, unsigned int c, bool fill = true) { if (!RenderCamera::Visible())return; GameViewport::DrawEllipse(sx(p.x), sy(p.y), sc(r), sc(r), 0, c, fill ? kFillModeSolid : kFillModeWireFrame); }
	void fillRect(Vector2 p, float w, float h, unsigned int color) {
		if (!RenderCamera::Visible()) return;
		GameViewport::FillRect(sx(p.x - w / 2), sy(p.y + h / 2), sc(w), sc(h), color);
	}
	void warningBox(Vector2 p, float w, float h, unsigned int color, bool fill = true) {
		if (!RenderCamera::Visible()) return;
		GameViewport::DrawWarningBox(sx(p.x - w / 2), sy(p.y + h / 2), sc(w), sc(h),
			color, fill ? kFillModeSolid : kFillModeWireFrame);
	}
	bool damage(int n, Vector2 source) {
		if (!GameHudEditor::UsesHp()) return false;
		return arena.GetPlayer().TakeDamage(n, source);
	}
	void spawn(Vector2 p, Vector2 v, bool cutter) {
		if (cutter) { p.x = clamp(p.x, 34, W - 34); p.y = clamp(p.y, Floor + 34, H - 34); }
		for (auto& b : s.shots)if (!b.life) { b = { p,v,cutter ? 480 : 180,cutter,cutter ? 2 : 1 };return; }
	}
	float napalmX(int i) {
		constexpr float spacing = 250.0f;
		const float halfSpan = spacing * (s.firing.napalmStrikes - 1) * 0.5f;
		return clamp(s.locked.x - halfSpan, 125.0f, W - 125.0f - 2.0f * halfSpan) + spacing * i;
	}
	int remaining() {
		int n = 0;
		for (int hp : s.parts) if (hp > 0) ++n;
		for (int target = PeelEditor::kCustomFirst; target < PeelEditor::kTargetCount; ++target) {
			if (isCustomScrewAlive(target) && GetOwnerParts(target) < 0) ++n;
		}
		return n;
	}
	bool canRemoveGrip() { return std::count(s.gp.begin(), s.gp.end(), true) > 3; }

	/// <summary>
	/// 攻撃が使えるかのチェック
	/// </summary>
	/// <param name="i">攻撃の番号</param>
	/// <returns></returns>
	bool usableAttack(int i) {

		if (i == 3) return false; // 旧GP引き抜きは攻撃候補に入れない。
		const Form4Weapon weapon = attackWeapons[i];
		return s.parts[static_cast<int>(weapon)] > 0;

		//if (i == 3) return false; // 旧GP引き抜きは攻撃候補に入れない。
		//const Form4Weapon weapon = attackWeapons[i];
		//if (weapon == Form4Weapon::RapidCannon) return rapidCannonAttached();
		//return s.parts[static_cast<int>(weapon)] > 0;
	}

	void endAttack() {
		const int rest = s.attack >= 0 ? tuning.restAfter[s.attack] : kDefaultAttackRest;
		s.rest = rest >= 0 ? rest : tuning.restFrames;
		s.attack = -1;
		s.age = 0; s.removed = -1;
		s.explosionAttack = {};
		s.dataWarningEffect = {};

		TriggerExplosionBulletSight(false, {});
	}
	void updatePatrol() {
		if (s.stagger > 0) { --s.stagger; return; }
		if (remaining() == 0 || tuning.patrolSpeed <= 0.0f) return;
		const float speed = tuning.patrolSpeed * (s.attack >= 0 ? 0.65f : 1.0f);
		const float next = body.x + speed * patrolDirection;
		const float previousX = body.x;
		body.x = clamp(next, kPatrolLeft, kPatrolRight);
		if (next <= kPatrolLeft || next >= kPatrolRight) patrolDirection = -patrolDirection;
		const float deltaX = body.x - previousX;
		eye.x += deltaX;
		for (Vector2& part : partPos) part.x += deltaX;
	}
	void stopPart(int partIndex) {
		const auto weapon = static_cast<Form4Weapon>(partIndex);
		if (s.attack >= 0 && attackWeapons[s.attack] == weapon) endAttack();

		// 壊れた武装が発射済みの弾・残り火も、このフレームで消す。
		for (auto& shot : s.shots) {
			if (shot.owner == partIndex) shot.life = 0;
		}
		ClearForm4Projectiles(weapon);
	}
	// 前フレームからの移動線分も調べ、高速弾がプレイヤーをすり抜けないようにする。
	bool hitSegment(Vector2 a, Vector2 b, float radius) {
		const Vector2 d = sub(b, a);
		for (Vector2 center : arena.GetPlayer().DamageCenters()) {
			const Vector2 toward = sub(center, a);
			const float t = clamp((toward.x * d.x + toward.y * d.y) / (d.x * d.x + d.y * d.y + 0.0001f), 0, 1);
			if (len(sub(center, { a.x + d.x * t, a.y + d.y * t })) <= radius + PortalPlayer::DamageRadius()) return true;
		}
		return false;
	}
	void updateShots() {
		for (auto& b : s.shots) {
			if (b.life <= 0) continue;
			--b.life;
			const Vector2 previous = b.p;
			b.p.x += b.v.x; b.p.y += b.v.y;
			if (b.cutter) {
				// 余った移動距離まで反射し、壁際で止まらないようにする。
				constexpr float r = 34;
				if (b.p.x < r) { b.p.x = 2 * r - b.p.x; b.v.x = -b.v.x; }
				else if (b.p.x > W - r) { b.p.x = 2 * (W - r) - b.p.x; b.v.x = -b.v.x; }
				if (b.p.y < Floor + r) { b.p.y = 2 * (Floor + r) - b.p.y; b.v.y = -b.v.y; }
				else if (b.p.y > H - r) { b.p.y = 2 * (H - r) - b.p.y; b.v.y = -b.v.y; }
			}
			if (b.life && GameHudEditor::UsesHp() && arena.GetPlayer().CanTakeDamage() &&
				hitSegment(previous, b.p, b.cutter ? 34.0f : 10.0f) &&
				damage(tuning.damage[b.cutter ? 2 : 1], b.p) && !b.cutter) b.life = 0;
			if (!b.cutter && (b.p.x < 0 || b.p.x > W || b.p.y < Floor || b.p.y > H)) b.life = 0;
		}
	}
	void hitCoreInRush() {
		if (s.bossHp <= 0 || s.formState != BossForm4State::BeHittedFinishRush) return;
		const Vector2 target = s.detachedEyePos; // ★落下した目玉の座標にする

		//ラッシュ中の累計ダメージを加算
		s.rushData.totalDamage += s.rushData.damage;

		const int damageBefore = kBossMaxHp - s.bossHp;
		s.bossHp = (std::max)(0, s.bossHp - s.rushData.damage);
		const int damageAfter = kBossMaxHp - s.bossHp;

		if (damageAfter / kCoreDamagePerScore > damageBefore / kCoreDamagePerScore)
			ScoreSystem::AddRush(ScoreSystem::kCoreHit, target.x, target.y + 90.0f);

		const Vector2 impact = { target.x + static_cast<float>(GetRand(-27, 27)),
			target.y + static_cast<float>(GetRand(-27, 27)) };
		CreateFinishRushHitEffect(impact, TypeDrawEffect::Obj);
		ScoreSystem::AddRush(ScoreSystem::kRushHit, target.x, target.y + 90.0f);
		PlaySe(SeType::HitFinishRush);
		ShakeCamera(s.bossHp > 0 ? 5.0f : 12.0f, s.bossHp > 0 ? 7 : 18);
	}
	void startCoreRush(Vector2 target) {
		s.rushing = true;
		ExactPlayerBattle::SetFinishRushTarget(target);
		ExactPlayerBattle::SetFinishRushHitCallback(hitCoreInRush);
		ExactPlayerBattle::SetIsFinishRush(true);
		SetBossMashCamera(true, target.x, target.y);
		TriggerFinishRushScreenEffect(true);
	}
	void stopCoreRush() {
		s.rushing = false;
		ExactPlayerBattle::SetIsFinishRush(false);
		ExactPlayerBattle::SetFinishRushHitCallback(nullptr);
		ExactPlayerBattle::RequestReleaseAllGrips();
		TriggerFinishRushScreenEffect(false);
		SetBossMashCamera(false, 640.0f, 360.0f);
	}

	void resetScrewsAndParts() {
		s.parts = { {0, 0, 0, 0} };

		// 1. 基本ネジの初期化＆集計
		for (int i = 0; i < 4; ++i) {
			const auto& screw = PeelEditor::runtime[3].screws[i];
			const bool alive = PeelEditor::Enabled(3, i + 1);
			s.isBaseScrewAlive[i] = alive;
			if (alive) {
				s.parts[i] += 1;
			}
			const Vector2 offset = screw.customPosition ? Vector2{ screw.x, screw.y } : defaultScrewOffsets[i];
			partPos[i] = onBoss(offset);
		}

		// 2. カスタムネジの初期化＆集計
		s.customScrews.reset();
		for (int id = 5; id <= PeelEditor::RuntimeCount(3); ++id) {
			if (!PeelEditor::Enabled(3, id)) continue;
			const int target = PeelEditor::TargetId(3, id);
			if (!PeelEditor::CustomTarget(target)) continue;
			setCustomScrewAlive(target, true);

			const int partIdx = GetOwnerParts(target);
			if (partIdx >= 0) {
				s.parts[partIdx] += 1;
			}
		}
	}

	/// <summary>
	/// ネジの描画処理
	/// </summary>
	/// <param name="targetId"></param>
	/// <param name="pos"></param>
	void DrawScrew(int targetId, Vector2 pos) {
		DrawTextureAsObj(boltTexture, pos, { 32, 32 }, 0.0f, false);

		float gaugeRate = arena.GetPartLoosen(targetId);
		DrawGaugeYAsObj(boltMeterTexture, pos, { 32, 32 }, gaugeRate);
	}

}
// 共通のネジID 1～4は武装、9は弱点の目。車体中央の接続枠0は無効。
static void SyncTargets() {
	Vector2 armor[BossBattleSettings::kArmorHooks] = {
		{},partPos[0],partPos[1],partPos[2]
	};

	bool enabled[BossBattleSettings::kArmorHooks] = {
		false, s.isBaseScrewAlive[0], s.isBaseScrewAlive[1], s.isBaseScrewAlive[2]
	};



	// extra の目玉座標と有効フラグを「EyeStun中かつ分離中」の座標にする
	Vector2 extra[PortalArena::kExtraBossPoints] = {
		partPos[3], {}, {}, {}, {},
		s.isEyeDetached ? s.detachedEyePos : eyePosition()
	};
	bool ex[PortalArena::kExtraBossPoints] = {
		s.isBaseScrewAlive[3], false, false, false, false,
		(s.formState == BossForm4State::EyeStun)
	};

	arena.SetBossArmorTargets(armor, enabled);
	arena.SetBossExtraTargets(extra, ex);
	for (int id = 5; id <= PeelEditor::RuntimeCount(3); ++id) {
		const int target = PeelEditor::TargetId(3, id);
		if (!PeelEditor::CustomTarget(target)) continue;
		const auto& screw = PeelEditor::runtime[3].screws[id - 1];
		arena.SetCustomScrew(target, onBoss({ screw.x,screw.y }), isCustomScrewAlive(target));
	}
}
static void PeelPart(int target, PortalPlayer& player) {
	const bool isBaseScrew = target >= 1 && target <= static_cast<int>(s.isBaseScrewAlive.size());
	if (isBaseScrew) {
		if (!s.isBaseScrewAlive.at(static_cast<std::size_t>(target - 1))) return;
	}
	else if (!isCustomScrewAlive(target)) return;

	const Vector2 point = arena.GetScrewWorldPosition(target);
	ScoreSystem::OnScrewPeeled(point.x, point.y);

	// 1. 剥がされたネジ単体を消す
	if (isBaseScrew) s.isBaseScrewAlive.at(static_cast<std::size_t>(target - 1)) = false;
	else setCustomScrewAlive(target, false);

	// 2. 連射砲は固定ネジ2を外した瞬間に停止。追加ネジは引き続き剥がしの対象にする。

	const int partIdx = GetOwnerParts(target);
	if (partIdx >= 0 && s.parts[partIdx] > 0) {
		--s.parts[partIdx];
		if (s.parts[partIdx] == 0) {
			stopPart(partIdx);
		}
	}
	//const int partIdx = GetOwnerParts(target);
	//if (partIdx >= 0 && s.parts[partIdx] > 0) {
	//	--s.parts[partIdx];
	//	if (target == kRapidCannonScrewId || s.parts[partIdx] == 0) {
	//		stopPart(partIdx);
	//	}
	//}

	s.stagger = kPeelStaggerFrames;
	arena.NotifyArmorPeeled(target);
	player.OnArmorPeeled();
	SyncTargets();
}
void Stage4::Init() {
	stopCoreRush();
	InitEffect();
	InitGameOver();

	s = State{};
	body = kInitialBody;
	eye = eyePosition();
	patrolDirection = -1.0f;
	PeelEditor::Apply(3);

	resetScrewsAndParts();
	s.maxParts = remaining();
	arena.Initialize();
	arena.ConfigureForm4(gpPos.data());
	SyncTargets();

#pragma region テクスチャ取得

	boltTexture = GetTexture(TextureType::Bolt);
	boltMeterTexture = GetTexture(TextureType::BoltMeter);
	eyeTexture = GetTexture(TextureType::BossForm4Eye);

#pragma endregion

	loadDefaultArt();
	BossPartsEditor::selectedBoss = 3; BossPartsEditor::ResetAnimation();GameHudEditor::SelectAndReset(4);
	SetLargeArenaCamera(true, s.p.x, s.p.y);
	SetCameraZoomOverride(0.0f);
	endSkipPrev = false;
	if (orbTex < 0) orbTex = TextureLoad::Optional("./resources/texture/cutscene/black_eye.png");
	if (orbFallTex < 0) orbFallTex = TextureLoad::Optional("./resources/texture/cutscene/black_eye_fall.png");
	if (starTex < 0) {
		starTex = TextureLoad::Optional("./resources/texture/cutscene/star.png");
		if (starTex >= 0) Cutscene::GetPngSize("./resources/texture/cutscene/star.png", starW, starH);
	}
	SetLargeArenaCameraFree(false);
	for (Fx& f : fx) f.on = false;
	if (fxRaysTex < 0) {
		fxKoTex = LoadFxTex("ko.png");
		if (fxKoTex >= 0) Cutscene::GetPngSize("./resources/texture/cutscene/fx/ko.png", koW, koH);
		fxRaysTex = LoadFxTex("rays.png");
		fxSpeedTex = LoadFxTex("speedlines.png");
		fxRingTex = LoadFxTex("ring.png");
		fxFlareTex = LoadFxTex("flare.png");
		fxGlowTex = LoadFxTex("glow.png");
		fxDebrisTex = LoadFxTex("debris.png");
		fxRingBlackTex = LoadFxTex("ring_black.png");
	}
	for (int i = 0; i < 6; ++i) {
		const Cutscene::LineMeta& meta = Cutscene::GetLineMeta(kEdKey[i]);
		edW[i] = meta.w; edH[i] = meta.h;   // 画像がない場合のフォールバック
		const std::string path = std::string("./resources/texture/cutscene/line/") + kEdKey[i] + ".png";
		if (edTex[i] < 0) {
			edTex[i] = TextureLoad::Optional(path.c_str());
		}
		if (edTex[i] >= 0) {
			Cutscene::GetPngSize(path.c_str(), edW[i], edH[i]);   // ロード済みでも毎回実寸を取得(tsvの値で上書きされるのを防ぐ)
		}
	}

	TriggerPeelOffGuide(0, false);
	TriggerPeelOffGuide(1, false);
	TriggerExplosionBulletSight(false, {});
}
// リザルトを閉じた後に呼ばれる(Result.cpp)。会話から再開する
bool Stage4::IsEnding() { return s.end >= 1; }
void Stage4::StartEndingTalk() {
	s.end = 3; s.endT = 0; s.talk = 0; s.bars = 0.0f; s.orbMode = 3;
	Cutscene::ResetInput();
	Cutscene::BubbleReset();
}

namespace {
	std::string TuningPath() { return AssetEditor::resourceRoot + "/stage4_battle_tuning.txt"; }
}

bool Stage4::SaveTuning() {
	if (!tuning.Valid()) return false;
	const std::string path = TuningPath();
	const std::string temporary = path + ".tmp";
	std::ofstream file(temporary, std::ios::trunc);
	if (!file) return false;
	file << "STAGE4_TUNING_V6\n" << std::setprecision(9)
		<< tuning.restFrames << ' ' << tuning.playerMaxHp << ' ' << tuning.patrolSpeed << ' '
		<< tuning.bulletSpeed << ' ' << tuning.cutterSpeed << ' ' << tuning.flameDamage << '\n';
	for (bool enabled : tuning.enabled) file << static_cast<int>(enabled) << ' ';
	file << '\n';
	for (int warning : tuning.warning) file << warning << ' ';
	file << '\n';
	for (int damage : tuning.damage) file << damage << ' ';
	file << '\n' << tuning.napalmBulletDamage << ' ' << tuning.explosionBulletDamage << '\n';
	file << tuning.explosionShotLimit << '\n';
	const auto& p = tuning.firing;
	file << p.napalmStrikes << ' ' << p.napalmStrikeInterval << ' '
		<< p.rapidShots << ' ' << p.rapidBursts << ' ' << p.rapidInterval << ' '
		<< p.cutterShots << ' ' << p.cutterInterval << ' ' << p.explosionInterval << ' '
		<< p.napalmShots << ' ' << p.napalmInterval << '\n';
	for (int rest : tuning.restAfter) file << rest << ' ';
	file << '\n';
	for (const auto& gp : gpPos) file << gp.x << ' ' << gp.y << '\n';
	file.close();
	if (!file || !MoveFileExA(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
		std::remove(temporary.c_str());
		return false;
	}
	return true;
}

bool Stage4::LoadTuning() {
	const std::string path = TuningPath();
	std::ifstream file(path);
	if (!file) return !std::filesystem::exists(path);
	std::string version;
	Tuning candidate;
	if (!(file >> version)) return false;
	if (version != "STAGE4_TUNING_V1" && version != "STAGE4_TUNING_V2" && version != "STAGE4_TUNING_V3" && version != "STAGE4_TUNING_V4" && version != "STAGE4_TUNING_V5" && version != "STAGE4_TUNING_V6") return false;
	if (!(file >> candidate.restFrames >> candidate.playerMaxHp >> candidate.patrolSpeed
		>> candidate.bulletSpeed >> candidate.cutterSpeed >> candidate.flameDamage)) return false;
	for (std::size_t i = 0; i < candidate.enabled.size(); ++i) {
		int value = 0;
		if (!(file >> value) || (value != 0 && value != 1)) return false;
		candidate.enabled[i] = value != 0;
	}
	for (int& warning : candidate.warning) if (!(file >> warning)) return false;
	for (int& damage : candidate.damage) if (!(file >> damage)) return false;
	if (version == "STAGE4_TUNING_V1") {
		// V1の連続ナパームは選択されず、実際の反射カッターは固定10ダメージだった。
		candidate.enabled[0] = false;
		candidate.damage[2] = 10;
	}
	else if (!(file >> candidate.napalmBulletDamage >> candidate.explosionBulletDamage)) return false;
	if ((version == "STAGE4_TUNING_V3" || version == "STAGE4_TUNING_V4" || version == "STAGE4_TUNING_V5" || version == "STAGE4_TUNING_V6") &&
		!(file >> candidate.explosionShotLimit)) return false;
	if (version == "STAGE4_TUNING_V4" || version == "STAGE4_TUNING_V5" || version == "STAGE4_TUNING_V6") {
		auto& p = candidate.firing;
		if (!(file >> p.napalmStrikes >> p.napalmStrikeInterval
			>> p.rapidShots >> p.rapidBursts >> p.rapidInterval
			>> p.cutterShots >> p.cutterInterval >> p.explosionInterval
			>> p.napalmShots >> p.napalmInterval)) return false;
		for (int& rest : candidate.restAfter) if (!(file >> rest)) return false;
	}
	if (!candidate.Valid()) return false;
	if (version == "STAGE4_TUNING_V5" || version == "STAGE4_TUNING_V6") {
		auto points = gpPos;
		const int count = version == "STAGE4_TUNING_V5" ? 12 : PortalArena::kForm4AnchorCount;
		for (int i = 0; i < count; ++i) {
			auto& gp = points[i];
			if (!(file >> gp.x >> gp.y)) return false;
			if (!((gp.x >= 30 && gp.x <= 2470 && gp.y >= 90 && gp.y <= 1050) || (gp.x == 100000 && gp.y == 100000))) return false;
		}
		gpPos = points;
	}
	tuning = candidate;
	return true;
}

PortalPlayer& Stage4::GetPlayer() { return arena.GetPlayer(); }
int Stage4::GetBossHp() { return s.bossHp; }
int Stage4::GetBossMaxHp() { return kBossMaxHp; }
float Stage4::CutterSpeed() { return tuning.cutterSpeed; }
int Stage4::NapalmFlameDamage() { return tuning.flameDamage; }
int Stage4::NapalmBulletDamage() { return tuning.napalmBulletDamage; }
int Stage4::ExplosionBulletDamage() { return tuning.explosionBulletDamage; }
int Stage4::CutterDamage() { return tuning.damage[2]; }

// 撃破演出中はポーズを禁止し、リザルト・終了後は解除する。
bool Stage4::BlocksPause() { return s.cleared && (s.end == 1 || (s.end >= 3 && s.end <= 6)); }

void Stage4::Update() {
	CameraBackgroundTuning::Tick();
	for (Fx& f : fx) if (f.on && ++f.t >= f.life) f.on = false;   // エフェクトを更新する
	// 撃破後イベント
	if (s.cleared) {
		if (s.end == 2 || s.end == 7) return;                    // リザルト中・エンディングへ移った後
		if (s.hitStop > 0) { --s.hitStop; return; }               // 殴った瞬間などの一瞬の停止
		char ek[256] = {};
		Novice::GetHitKeyStateAll(ek);
		const bool skipNow = ek[DIK_TAB] != 0 || Novice::IsPressButton(0, kPadButton4) != 0;
		const bool skipEdge = skipNow && !endSkipPrev;
		endSkipPrev = skipNow;
		++s.endT;
		++s.anim;
		s.flash *= 0.86f;
		float camX = s.baseX, camY = 330.0f, camZ = 0.0f;         // カメラの注視点と倍率(0=通常)
		int n = 0;

		// 残骸を落下させる
		for (Debris& db : s.debris) {
			if (!db.on || db.landed) continue;
			db.v.y -= 0.9f;
			db.p.x += db.v.x;
			db.p.y += db.v.y;
			db.rot += db.vr;
			if (db.p.x < 20.0f) { db.p.x = 20.0f; db.v.x = -db.v.x * 0.5f; }
			if (db.p.x > W - 20.0f) { db.p.x = W - 20.0f; db.v.x = -db.v.x * 0.5f; }
			if (db.p.y <= Floor + db.h * 0.5f) { db.p.y = Floor + db.h * 0.5f; db.landed = true; db.vr = 0.0f; }
		}
		// 主人公を床まで落下させる
		if (s.playerP.y > Floor) {
			s.playerVy -= 0.8f;
			s.playerP.y += s.playerVy;
			if (s.playerP.y <= Floor) { s.playerP.y = Floor; s.playerVy = 0.0f; }
		}
		// 主人公の描画フレームと倍率を更新する
		{
			const int pTex = AssetEditor::Handle(AssetEditor::PlayerIdle);
			const int pf = (s.anim / 5) % 6;
			s.psx = pf * 64; s.psy = 0; s.psw = 64; s.psh = 64; s.pds = 1.0f;
			if (pTex >= 0) {
				const AssetEditor::Slot slot = AssetEditor::PlayerSlotForHandle(pTex);
				const AssetEditor::FrameSource fs = AssetEditor::GetFrame(slot, pf);
				s.psx = fs.x; s.psy = fs.y; s.psw = fs.w; s.psh = fs.h;
				s.pds = AssetEditor::Scale(slot);
			}
		}
		// Tabまたはスタートで会話をスキップする
		if (skipEdge && s.end >= 3 && s.end < 6) {
			Cutscene::BubbleReset();
			s.end = 6; s.endT = 0; s.orbMode = 5; s.hitStop = 0; s.burstT = -1;
		}

		if (s.end >= 3) Cutscene::PollInput();   // 長押し早送りの判定用
		if (s.end == 1) {
			// 機体の崩壊と黒丸の落下
			{   // 主人公とボスを画面内に収める
				const float gap = std::fabs(body.x - s.playerP.x);
				camZ = (std::max)(0.5f, (std::min)(1.0f, 1280.0f / (gap + 900.0f)));
				camX = (body.x + s.playerP.x) * 0.5f;
				camY = GroundCamY(camZ, 600.0f);
			}
			if (s.endT >= 175) { camX = s.baseX; camZ = 1.0f; camY = GroundCamY(camZ, 600.0f); }
			if (s.endT < 170 && s.endT % 3 == 0) {
				const Vector2 ep = { body.x + static_cast<float>(GetRand(-560, 560)), body.y + static_cast<float>(GetRand(-330, 330)) };
				CreateExplosionEffect(ep, TypeDrawEffect::Obj);
				if (s.endT % 9 == 0) { ShakeCamera(10.0f, 10); PlaySe(SeType::Explosion); }
				for (n = 0; n < 2; ++n) {
					Debris& db = s.debris[s.debrisNext];
					s.debrisNext = (s.debrisNext + 1) % 64;
					db.p = ep;
					db.v = { static_cast<float>(GetRand(-70, 70)) / 10.0f, static_cast<float>(GetRand(30, 130)) / 10.0f };
					db.rot = static_cast<float>(GetRand(0, 628)) / 100.0f;
					db.vr = static_cast<float>(GetRand(-30, 30)) / 100.0f;
					db.w = static_cast<float>(GetRand(14, 48));
					db.h = static_cast<float>(GetRand(10, 36));
					db.color = kRubbleColor[GetRand(0, 2)];
					db.shape = GetRand(0, 3);
					db.on = true; db.landed = false;
				}
			}
			if (s.endT > 20) {
				s.crumble = static_cast<float>(s.endT - 20) / 170.0f;
				if (s.crumble > 1.0f) s.crumble = 1.0f;

				// 目玉もボス本体と同じように震えながら画面下へ沈み込む
				s.detachedEyePos.x += std::sin(static_cast<float>(s.anim) * 1.7f) * 14.0f * (1.0f - s.crumble);
				s.detachedEyePos.y -= s.crumble * 28.0f;

			}
			if (s.endT == 60) {   // 黒丸が上昇する
				s.orbMode = 1;
				s.orbP = eye;
				s.orbV = { 2.0f, 30.0f };
				CreateExplosionEffect(eye, TypeDrawEffect::Obj);
				ShakeCamera(26.0f, 30);
				PlaySe(SeType::Explosion);
				s.flash = 0.6f;
			}
			if (s.orbMode == 1) {
				s.orbP.x += s.orbV.x;
				s.orbP.y += s.orbV.y;
				s.orbV.y += 1.5f;
				s.orbRot += 0.3f;
				if (s.orbP.y > H + 300.0f) s.orbMode = 5;
			}
			if (s.endT == 185) {   // 上から落ちてくる
				s.orbMode = 2; s.orbHit = 0;
				PlaySe(SeType::FlyCutter);
				s.orbP = { s.orbLandX, H + 500.0f };
				s.orbV = { 0.0f, -12.0f };
			}
			if (s.orbMode == 2) {
				s.orbV.y -= 1.1f;
				s.orbP.y += s.orbV.y;
				s.orbRot += 0.35f;
				if (s.orbP.y <= Floor + kOrbR) {
					s.orbP.y = Floor + kOrbR;
					++s.orbHit;
					ShakeCamera(20.0f, 20);
					PlaySe(SeType::BossDown);
					s.orbMode = 3; s.orbV = { 0.0f, 0.0f }; s.orbRot = 0.0f;   // 着地後に目を回す
				}
			}
			if (s.endT >= 330) { s.end = 2; s.endT = 0; ChangeScene(Scene::Result); return; }
		}
		else if (s.end == 3) {
			// 会話
			camX = s.baseX; camZ = 1.4f; camY = GroundCamY(camZ, 570.0f);   // 会話中のカメラ位置
			const float zoomNow = GetCameraZoom();
			if (s.talk == 0) {
				s.bars += 1.0f / 30.0f;
				if (s.bars >= 1.0f) { s.bars = 1.0f; s.talk = 1; s.endT = 0; }
			}
			else if (s.talk >= 1 && s.talk <= 6) {   // 会話表示
				const int li = s.talk - 1;
				float bubbleZoom = zoomNow;
				if (s.talk >= 4) {   // 叫びの場面では主人公に寄る
					camZ = s.talk == 4 ? 1.9f : (s.talk == 5 ? 2.5f : 2.8f);
					camX = s.playerP.x;
					camY = s.playerP.y + static_cast<float>(s.psh) * s.pds * 0.5f;
					bubbleZoom = camZ;
				}
				if (s.endT == 1) {
					Cutscene::LineMeta m = Cutscene::GetLineMeta(kEdKey[li]);
					m.w = edW[li]; m.h = edH[li];
					if (li >= 3) {
						m.who = Cutscene::Speaker::Player;   // 主人公のセリフ
						// セリフ画像を画面内に収める
						float fit = 1.0f;
						const float maxW = 1280.0f - 16.0f - 28.0f, maxH = 260.0f;
						if (static_cast<float>(m.w) > maxW) fit = maxW / static_cast<float>(m.w);
						if (static_cast<float>(m.h) * fit > maxH) fit = maxH / static_cast<float>(m.h);
						m.scale = fit;
					}
					Vector2 anchor = { static_cast<float>(sx(s.orbP.x)), static_cast<float>(sy(s.orbP.y)) };
					if (s.talk == 2) anchor = { static_cast<float>(sx(s.playerP.x)), static_cast<float>(sy(s.playerP.y)) - static_cast<float>(s.psh) * s.pds * zoomNow };
					if (s.talk >= 4) {   // 主人公の上にセリフを表示
						anchor = { 640.0f, 360.0f - static_cast<float>(s.psh) * s.pds * bubbleZoom * 0.5f };
						ShakeCamera(18.0f, 14); s.flash = 0.35f;   // 打撃を強調
						PlaySe(s.talk == 4 ? SeType::ShoutPlayer1 : (s.talk == 5 ? SeType::ShoutPlayer2 : SeType::ShoutPlayer3));   // 叫びごとに別のSE
					}
					Cutscene::BubbleOpen(edTex[li], kEdKey[li], m, true, anchor);
				}
				if (s.talk >= 4) {   // 叫びは最後まで表示し切ってから、少し置いて自動的に次へ
					static int shoutHold = 0;
					if (s.endT <= 1) shoutHold = 0;
					if (Cutscene::BubbleFullyShown()) { if (++shoutHold >= 40) Cutscene::BubbleRequestClose(); }
					else shoutHold = 0;
				}
				if (Cutscene::BubbleUpdate()) { ++s.talk; s.endT = 0; }
			}
			else {   // 7: 黒丸へ駆け寄って殴る(主人公と黒丸の両方が映る引き)
				camX = s.baseX; camZ = 1.4f; camY = GroundCamY(camZ, 570.0f);
				if (s.endT == 8) {
					s.dashFrom = s.playerP.x;
					PlaySe(SeType::Jump);
					// 黒丸にちょうど触れる位置まで(絵の余白ぶん、半幅の8割で接触とみなす)
					const float halfW = static_cast<float>(s.psw) * s.pds * 0.5f;
					s.dashTo = s.orbP.x - s.orbSide * (kOrbR + halfW * 0.8f);
				}
				if (s.endT > 8 && s.endT <= 17) s.playerP.x = s.dashFrom + (s.dashTo - s.dashFrom) * static_cast<float>(s.endT - 8) / 9.0f;
				if (s.endT == 17) {   // 素手でぶん殴る
					s.end = 4; s.endT = 0;
					s.orbMode = 4;
					s.hitStop = 12;
					s.flash = 1.0f;
					ShakeCamera(32.0f, 30);
					CreateFinishRushHitEffect(s.orbP, TypeDrawEffect::Obj);
					SpawnFx(1, s.orbP, 0.7f, 20);
					PlaySe(SeType::HitFinishRush);
				}
			}
		}
		else if (s.end == 4) {
			if (s.endT == 1) {
				PlaySe(SeType::KnockOut);
			}

			// ===== K.O.(拡大したまま見せる) =====
			camZ = 2.0f; camX = (s.playerP.x + s.orbP.x) * 0.5f; camY = GroundCamY(camZ, 520.0f);   // 主人公と黒丸の中間
			if (s.endT >= 80 || (s.endT >= 30 && Cutscene::Fast())) {   // 撃墜: 黒丸が斜め上へ加速して飛んでいく
				s.end = 5; s.endT = 0;
				s.orbMode = 6;
				s.orbV = { s.orbSide * 22.0f, 15.0f };
				PlaySe(SeType::PassForm2);
				s.burstT = -1;
			}
		}
		else if (s.end == 5) {
			// ===== 撃墜(最初の30Fはスロー。画面外に出た所で大きく光る) =====
			camX = s.baseX; camZ = 1.3f; camY = GroundCamY(camZ, 570.0f);
			if (s.orbMode == 6) {
				if (s.endT >= 30 || s.endT % 2 == 0) {
					s.orbP.x += s.orbV.x;
					s.orbP.y += s.orbV.y;
					s.orbV.x *= 1.07f;
					s.orbV.y *= 1.07f;
					s.orbRot += kOrbBlowSpin;
				}
				const int scx = sx(s.orbP.x), scy = sy(s.orbP.y);
				if (scx < -80 || scx > 1360 || scy < -80 || scy > 800) {
					// 画面の外側で爆発する(画面内へ押し戻さない。遠くなりすぎないよう、すぐ外の帯に収める)
					s.burstX = static_cast<float>(scx);
					if (s.burstX < -100.0f) s.burstX = -100.0f;
					if (s.burstX > 1380.0f) s.burstX = 1380.0f;
					s.burstY = static_cast<float>(scy);
					if (s.burstY < -100.0f) s.burstY = -100.0f;
					if (s.burstY > 820.0f) s.burstY = 820.0f;
					s.orbMode = 5; s.burstT = 0;
					s.hitStop = 8; s.flash = 1.0f;
					ShakeCamera(40.0f, 40);
					PlaySe(SeType::Explosion);
				}
			}
			if (s.burstT >= 0) {
				++s.burstT;
				if (s.burstT >= 80) { s.end = 6; s.endT = 0; }
			}
		}
		else if (s.end == 6) {
			// ===== 白くフェードアウト → エンディングへ =====
			camX = s.baseX; camZ = 1.0f; camY = GroundCamY(camZ, 560.0f);
			if (s.endT == 1) PlaySe(SeType::SceneChange);   // 白く染まって次へ
			s.white += 1.0f / 60.0f;
			if (s.white > 1.0f) s.white = 1.0f;
			s.bars -= 1.0f / 30.0f;
			if (s.bars < 0.0f) s.bars = 0.0f;
			if (s.endT >= 120) {
				SetCameraZoomOverride(0.0f);
				s.end = 7;
				ChangeScene(Scene::Ending);   // エピローグを流しながらエンディングへ
				return;
			}
		}
		SetLargeArenaCamera(true, camX, camY);
		SetCameraZoomOverride(camZ);
		return;
	}
	SyncTargets();
	if (arena.Update()) { 
		RetryStage(); return; 
	}
	auto& player = arena.GetPlayer();s.p = player.GetPosition();
	updatePatrol();
	SyncTargets();

	//引き剝がしガイド用の処理
	{
		const auto snap = ExactPlayerBattle::GetSnapshot();
		const int kForm4FixedGrips = ExactPlayerBattle::BossAnchorStart();
		auto& prevScrewGrip4 = s.previousScrewGrip;

		for (int h = 0; h < 2; ++h) {
			int attachedGrip = -1;

			if (!s.cleared && !s.rushing && remaining() > 0) {
				const int gripIdx = snap.handGripIndex[h];
				if (snap.handAttached[h] && gripIdx >= kForm4FixedGrips && gripIdx != CoreGripIndex()) {
					const int partIdx = gripIdx - kForm4FixedGrips;
					if (arena.ScrewExists(partIdx)) {
						attachedGrip = gripIdx;
						SetPeelOffGuidePos(h, arena.GetScrewWorldPosition(partIdx));
						SetPeelOffGuideRadius(h, arena.GetScrewRequiredTension(partIdx));
					}
				}
			}

			if (attachedGrip >= 0) {
				if (prevScrewGrip4[h] != attachedGrip) {
					TriggerPeelOffGuide(h, true);
				}
			}
			else {
				if (prevScrewGrip4[h] >= 0) {
					TriggerPeelOffGuide(h, false);
				}
			}
			prevScrewGrip4[h] = attachedGrip;
		}
	}

	SetLargeArenaCamera(true, s.p.x, s.p.y);
	++s.frame;
	BossPartsEditor::TickAnimation();
	GameHudEditor::Tick(!player.IsDefeated());
	if (!GameHudEditor::UsesHp()) player.SetCurrentHpForEditor(player.GetMaxHp());
	if (player.IsDefeated() || GameHudEditor::IsTimeUp()) { ChangeScene(Scene::GameOver); return; }
	for (int peel = player.ConsumeArmorPeelRequest(); peel >= 0; peel = player.ConsumeArmorPeelRequest())
		PeelPart(peel, player);

	++s.formStateFrame;

	switch (s.formState) {

	case BossForm4State::Battle: {
		// すべてのネジ・パーツが剥がれたら目玉落下へ遷移
		if (remaining() == 0) {
			ChangeForm4State(BossForm4State::EyeFalling);
			break;
		}

#pragma region 攻撃の選択処理
		if (s.attack < 0 && s.stagger == 0 && remaining() > 0) {
			if (s.rest > 0) --s.rest;

			else for (int j = 0, attackCount = static_cast<int>(tuning.enabled.size()); j < attackCount; ++j) {
				const int i = (s.next + j) % attackCount;
				if (!tuning.enabled[i] || !usableAttack(i)) continue;
				s.attack = i; s.warning = tuning.warning[i]; s.next = (i + 1) % attackCount; s.age = 0; s.removed = -1;
				if (i == 0 || i == 1 || i == 3) s.locked = player.DamageTargetNearest(emitter(i));
				if (i == 3) {
					float best = 1e9f;
					for (int k = 0;k < 8;++k) if (arena.IsForm4GripAvailable(k)) {
						const float d = len(sub(gpPos[k], s.locked));
						if (d < best) { best = d; s.removed = k; }
					}
				}
				break;
			}
		}

#pragma endregion

#pragma region 攻撃処理
		if (s.attack >= 0 && !usableAttack(s.attack)) endAttack();
		if (s.attack >= 0) {
			++s.age;
			if (s.age == 1) s.firing = tuning.firing;

#pragma region 予告演出

			if (s.age < s.warning) {
				// 対象の攻撃（連射弾・カッター・ナパーム弾）のみ実行
				if (s.attack == 1 || s.attack == 2 || s.attack == 5) {
					if (s.age >= s.dataWarningEffect.nextChargeAge) {
						switch (s.attack) {
						case 1: // 連射弾
							CreateChargeEffect(emitter(1), s.dataWarningEffect.sizeValueMax, s.dataWarningEffect.easingSpeed, s.dataWarningEffect.bulletColor);

							// SE再生
							PlaySe(SeType::ShootBullet);

							break;
						case 2: // カッター
							CreateChargeEffect(emitter(2), s.dataWarningEffect.sizeValueMax, s.dataWarningEffect.easingSpeed, s.dataWarningEffect.cutterColor);

							// SE再生
							PlaySe(SeType::ReadyCutter);

							break;
						case 5: // ナパーム弾
							CreateChargeEffect(emitter(0), s.dataWarningEffect.sizeValueMax, s.dataWarningEffect.easingSpeed, s.dataWarningEffect.napalmColor);
							// SE再生
							PlaySe(SeType::NapalmFlame);

							break;
						}

						// 次回発生フレームを更新してから間隔を短縮
						s.dataWarningEffect.nextChargeAge = s.age + s.dataWarningEffect.createChargeEffectTime;

						if (s.dataWarningEffect.createChargeEffectTime > s.dataWarningEffect.createChargeEffectTimeMin) {
							s.dataWarningEffect.createChargeEffectTime = (std::max)(
								s.dataWarningEffect.createChargeEffectTimeMin,
								s.dataWarningEffect.createChargeEffectTime - s.dataWarningEffect.reduceShootTimeValue
							);
						}
					}
				}
			}

#pragma endregion

			const auto& p = s.firing;
			const int elapsed = s.age - s.warning;
			switch (s.attack) {
			case 0: // ナパーム：固定した落下地点を順番に攻撃し、床に炎が残る。
				for (int i = 0;i < s.firing.napalmStrikes;++i) {
					const int t = s.age - s.warning - i * s.firing.napalmStrikeInterval;
					const float x = napalmX(i);
					const float radius = PortalPlayer::DamageRadius();
					for (Vector2 center : player.DamageCenters()) {
						const float dx = std::fabs(center.x - x);
						if (t >= 0 && t < NapalmBlast && dx < NapalmHalfWidth + radius) {
							if (damage(tuning.damage[0], { x,center.y })) break;
						}
						else if (t >= NapalmBlast && t < NapalmEnd && dx < 115 + radius &&
							center.y - radius < Floor + FlameHeight) {
							if (damage(tuning.flameDamage, { x,Floor })) break;
						}
					}
				}
				if (s.age >= s.warning + (s.firing.napalmStrikes - 1) * s.firing.napalmStrikeInterval + NapalmEnd) endAttack();
				break;
			case 1: { // 連射グループごとに照準を合わせ直す。
				const int lastShot = (p.rapidShots - 1) * p.rapidInterval;
				const int burstFrames = lastShot + 25;
				const int total = burstFrames * p.rapidBursts;
				if (elapsed >= 0 && elapsed < total) {
					const int burst = elapsed % burstFrames;
					if (burst == 0) s.locked = player.DamageTargetNearest(emitter(1));
					if (burst <= lastShot && burst % p.rapidInterval == 0) {
						const Vector2 origin = emitter(1);
						const Vector2 u = unit(sub(s.locked, origin));
						spawn(origin, { u.x * tuning.bulletSpeed,u.y * tuning.bulletSpeed }, false);

						PlaySe(SeType::ShootBullet);

					}
				}
				if (elapsed >= total) endAttack();
				break;
			}
			case 2: { // 自動設定では残り2部位以下のときに3発目を追加する。
				const int shots = p.cutterShots > 0 ? p.cutterShots : (remaining() <= 2 ? 3 : 2);
				const int lastShot = (shots - 1) * p.cutterInterval;
				if (elapsed >= 0 && elapsed <= lastShot && elapsed % p.cutterInterval == 0) {
					const Vector2 origin = emitter(2);

					//斜め4方向に発射
					float dirX = (GetRand(0, 1) == 0) ? -1.0f : 1.0f;
					float dirY = (GetRand(0, 1) == 0) ? -1.0f : 1.0f;
					ShootBounceCutterForm4(origin, { dirX, dirY });
				}
				const int finalSlot = p.cutterShots > 0 ? lastShot : 2 * p.cutterInterval;
				if (elapsed > finalSlot + 10) endAttack();
				break;
			}
			case 3: // GP引き抜き：予兆中に別のGPへ逃げる。最低3点は残す。
				if (s.age == s.warning && s.removed >= 0 && arena.IsForm4GripAvailable(s.removed) && canRemoveGrip()) {
					s.gp[s.removed] = false;
					arena.RemoveForm4Grip(s.removed);
				}
				if (s.age >= s.warning + 20) endAttack();
				break;

				//連射弾
			case 4: {
				auto& burst = s.explosionAttack;
				//最初のみ
				if (s.age == 1) {
					burst.shootBulletLimit = tuning.explosionShotLimit;
					burst.nextShotAge = s.warning;
					TriggerExplosionBulletSight(true, emitter(3));
				}

				// 初弾は予兆の終了時。以降は直前の発射時点から次の間隔を数える。
				if (s.age >= burst.nextShotAge) {
					ShootExplosionBullet(emitter(3));
					if (p.explosionInterval == 0) {
						burst.shootInterval = (std::max)(burst.shootTimeMin, burst.shootInterval - burst.reduceShootTimeValue);
					}
					burst.nextShotAge = s.age + (p.explosionInterval > 0 ? p.explosionInterval : burst.shootInterval);
					if (++burst.shootBulletCount >= burst.shootBulletLimit) endAttack();

				}


				break;
			}
				  //ナパーム弾
			case 5: {
				const int sinceFirst = elapsed;
				const int lastShot = (p.napalmShots - 1) * p.napalmInterval;
				if (sinceFirst >= 0 && sinceFirst <= lastShot && sinceFirst % p.napalmInterval == 0) {
					const Vector2 originPos = emitter(0);
					const Vector2 targetPos = player.DamageTargetNearest(originPos);
					Vector2 diff = { targetPos.x - originPos.x, targetPos.y - originPos.y };
					float shootTheta = atan2f(diff.y, diff.x);
					ShootNapalmBullet(originPos, shootTheta);
				}

				if (sinceFirst >= lastShot + dataAttackNapalmBullet.afterLastShot) {
					endAttack();
				}

				break;
			}

			}
		}
		updateShots();
		UpdateBossArms();

#pragma endregion

		break;
	}

	case BossForm4State::EyeFalling: {
		// 重力落下して床に着地させる（目玉の半径を約55.0fと仮定）
		constexpr float kEyeRadius = 55.0f;
		s.eyeFallVelocity -= 1.2f;
		if (s.eyeFallVelocity < -24.0f) s.eyeFallVelocity = -24.0f;
		s.detachedEyePos.y += s.eyeFallVelocity;

		if (s.detachedEyePos.y <= Floor + kEyeRadius) {
			s.detachedEyePos.y = Floor + kEyeRadius;
			ChangeForm4State(BossForm4State::EyeImpact);
		}
		break;
	}

	case BossForm4State::EyeImpact: {
		if (s.formStateFrame >= 15) {
			ChangeForm4State(BossForm4State::EyeStun);
		}
		break;
	}

	case BossForm4State::EyeStun: {
		// 目玉に触手（グラップルまたは攻撃）が当たったらFinishRush開始
		const auto snapshot = ExactPlayerBattle::GetSnapshot();
		const bool grippedEye = (snapshot.handGripIndex[0] == CoreGripIndex() && snapshot.handAttached[0]) ||
			(snapshot.handGripIndex[1] == CoreGripIndex() && snapshot.handAttached[1]);
		if (grippedEye || player.HitTestEnemy(s.detachedEyePos, 65.0f) != PortalAttackKind::None) {
			ChangeForm4State(BossForm4State::BeHittedFinishRush);
		}

		UpdateAnimation(eyeTexture);

		break;
	}

	case BossForm4State::BeHittedFinishRush: {
		ExactPlayerBattle::SetFinishRushTarget(s.detachedEyePos);
		SetBossMashCamera(true, (s.p.x + s.detachedEyePos.x) * 0.5f, (s.p.y + s.detachedEyePos.y) * 0.5f);

		// 一定ダメージ到達、またはHP0でラッシュ終了
		if (s.bossHp <= 0) {
			ChangeForm4State(BossForm4State::Defeated);
		}
		else if (s.rushData.totalDamage >= s.rushData.totalDamageLimit) {
			ChangeForm4State(BossForm4State::BlowAwayAfterRush);
		}
		break;
	}

	case BossForm4State::BlowAwayAfterRush: {
		s.detachedEyePos.x += s.blowData.blowToRight ? s.blowData.moveSpeedX : -s.blowData.moveSpeedX;
		s.detachedEyePos.y += s.blowData.moveSpeedY;

		if (s.formStateFrame >= s.blowData.remainTime) {
			ChangeForm4State(BossForm4State::Return);
		}
		break;
	}

	case BossForm4State::Return: {
		if (s.formStateFrame < s.returnData.waitTime) break;

		s.returnData.easingT += s.returnData.easingSpeed;
		if (s.returnData.easingT >= 1.0f) {
			s.returnData.easingT = 1.0f;
			// ボス本体の目の位置へ戻りきったら、全パーツ・全ネジを復活させる
			resetScrewsAndParts();
			SyncTargets();

			PlaySe(SeType::FusionBossToObj);
			//フラッシュ演出
			TriggerFlashPanel();

			ShakeCamera(12.0f, 15);
			ChangeForm4State(BossForm4State::Battle);

			break;
		}

		// イージングで目玉をボス本体の目の位置（eyePosition()）へ戻す
		const Vector2 goal = eyePosition();
		float easedT = CreateEasedT(s.returnData.easingT, s.returnData.easingMode);
		s.detachedEyePos = UpdateValueByEasing(dataForm4StunEffect.returnStartPos, goal, easedT);

		break;
	}

	case BossForm4State::Defeated:
		break;
	}

	if (s.cleared) {
		endAttack();
		for (auto& b : s.shots) b.life = 0;
		// ---- 撃破後イベントの準備 ----
		s.end = 1; s.endT = 0; s.flash = 1.0f;
		ExactPlayerBattle::RequestReleaseAllGrips();
		s.playerP = { s.p.x, s.p.y - 34.0f };            // 主人公の初期位置
		if (s.playerP.y < Floor) s.playerP.y = Floor;
		s.playerVy = 0.0f;
		s.orbSide = 1.0f;                                  // 黒丸の落下位置
		if (s.p.x > W - 520.0f) s.orbSide = -1.0f;
		s.orbLandX = s.p.x + s.orbSide * 380.0f;
		if (s.orbLandX < 150.0f) s.orbLandX = 150.0f;
		if (s.orbLandX > W - 150.0f) s.orbLandX = W - 150.0f;
		s.baseX = (s.p.x + s.orbLandX) * 0.5f;
		s.orbP = eye; s.orbMode = 0;
		s.dashTo = s.orbLandX - s.orbSide * 150.0f;
		SetLargeArenaCameraFree(true);                     // 撃破後のカメラ範囲を広げる
		ShakeCamera(16.0f, 40);
		return;
	}

}
void Stage4::Draw() {
	RenderCamera::Scope camera(RenderCamera::Background);
	GameViewport::FillRect(0, 0, 1280, 720, 0x182333FF);
	// 撃破後はカメラがステージ外も映すので、背景と地面は左右・下へ広く伸ばしておく
	fillRect({ W / 2,(H - 1500.0f) * 0.5f }, W + 12000.0f, H + 4500.0f, 0x26384AFF);
	const auto& background = CameraBackgroundTuning::Current();
	AssetEditor::DrawScrollingImage(AssetEditor::Background4,
		background.parallax ? CameraBackgroundTuning::backgroundTime * background.autoSpeed[0] : 0.0f);
	camera.Set(RenderCamera::Floor); fillRect({ W / 2,(Floor - 3000.0f) * 0.5f }, W + 12000.0f, Floor + 3000.0f, 0x566879FF);
	const int floor = (std::max)(0, sy(Floor));
	if (floor < 720) AssetEditor::DrawImageRect(AssetEditor::Floor4, 0, floor, 1280, 720 - floor);

	camera.Set(RenderCamera::Grip);
	DrawPlayUiAsBackground();
	DrawEffectAsBG();
	camera.Set(RenderCamera::Boss);
	Vector2 drawBody = body;   // 撃破後は崩れて沈みながら震える
	if (s.end >= 1) {
		drawBody.x += std::sin(static_cast<float>(s.anim) * 1.7f) * 14.0f * (1.0f - s.crumble);
		drawBody.y -= s.crumble * s.crumble * 1700.0f;   // 画面の下の外まで落ち切る
	}
	if (!(s.end >= 1 && s.crumble >= 1.0f)) {
		BossPartsEditor::SetMode(remaining() == 0 || s.stagger > 0 ? 2 : (s.attack >= 0 ? 1 : 0));
		BossPartsEditor::DrawWorld(3, drawBody, false, linkedPartVisible, 0.0f, 0.0f, &defaultArt);
	}

	//arena.DrawCustomScrews();
	camera.Set(RenderCamera::Grip);

#pragma region ネジ
	if (!s.cleared) {

		// 1. 基本ネジ (ID 1～4)
		for (int i = 0; i < 4; ++i) {
			if (!s.isBaseScrewAlive[i]) continue;

			DrawScrew(i + 1, partPos[i]);
		}

		// 2. カスタムネジ (ID 5以降)
		for (int id = 5; id <= PeelEditor::RuntimeCount(3); ++id) {
			if (!PeelEditor::Enabled(3, id)) continue;

			const int target = PeelEditor::TargetId(3, id);
			if (!isCustomScrewAlive(target)) continue;

			const auto& screw = PeelEditor::runtime[3].screws[id - 1];
			const Vector2 worldPos = onBoss({ screw.x, screw.y });

			DrawScrew(target, worldPos);
		}

	}

#pragma endregion

	camera.Set(RenderCamera::Attack);
	// 常時照準は描画しない。攻撃固有の予兆だけを表示する。
	//if ((s.attack == 0 || s.attack == 5) && s.age < s.warning) circle(emitter(0), 24.0f + s.age * 0.4f, 0xFA986CFF, false);
	if (s.attack == 0)for (int i = 0;i < s.firing.napalmStrikes;++i) {
		const int t = s.age - s.warning - i * s.firing.napalmStrikeInterval; const float x = napalmX(i);
		if (t < 0) { warningBox({ x,Floor + 5.0f }, NapalmHalfWidth * 2.0f, 10.0f, 0xF4C85AFF);warningBox({ x,(H + Floor) / 2 }, NapalmHalfWidth * 2.0f, H - Floor, 0xF4C85A66, false); }
		else if (t < NapalmBlast) {
			fillRect({ x,(H + Floor) / 2 }, NapalmHalfWidth * 2.0f, H - Floor, 0xFF6335A0);fillRect({ x,(H + Floor) / 2 }, 95.0f, H - Floor, 0xFFE2A5C0);
			const float flashY = H - (H - Floor) * static_cast<float>(t) / NapalmBlast;
			circle({ x,flashY }, 42.0f, 0xFFF3C8FF);
		}
		else if (t < NapalmEnd) { for (int j = 0;j < 7;++j) { float h = 60.0f + 20.0f * std::fabs(std::sin(static_cast<float>(s.frame) * 0.18f + static_cast<float>(j)));fillRect({ x - 105.0f + 35.0f * static_cast<float>(j),Floor + h / 2 }, 30.0f, h, 0xFF8035A0); } }
	}
	if (s.attack == 1) { 
		const Vector2 p = emitter(1);
		/*if (s.age < s.warning)circle(p, 20.0f + static_cast<float>(s.age) * 0.7f, 0xFFCB65FF, false);else */
		if ((s.age - s.warning) % 55 % 6 < 2 && (s.age - s.warning) % 55 < 36) { circle(p, 38.0f, 0xFFB54AFF);circle(p, 18.0f, 0xFFF1B0FF); } //マズルフラッシュ
	}
	//if (s.attack == 2 && s.age < s.warning)circle(emitter(2), 25.0f + static_cast<float>(s.age), 0xD8E5F0FF, false);
	if (s.attack == 3 && s.removed >= 0 && s.age < s.warning + 20) {
		const Vector2 a = emitter(3), target = gpPos[s.removed];
		if (s.age < s.warning) {
			circle(target, 45.0f + 8.0f * std::sin(s.age * 0.2f), 0xFF6666FF, false);
			circle(target, 55.0f, 0xFFCC66FF, false);
		}
		const float extension = static_cast<float>((std::min)(45, s.warning));
		const float reach = s.age < s.warning ? clamp(static_cast<float>(s.age) / extension, 0.0f, 1.0f) : clamp(1.0f - static_cast<float>(s.age - s.warning) / 20.0f, 0.0f, 1.0f);
		const Vector2 tip = { a.x + (target.x - a.x) * reach,a.y + (target.y - a.y) * reach };
		for (int j = -2;j <= 2;++j) { const float offset = static_cast<float>(j) * 3.0f;drawAttackStrip({ a.x + offset,a.y }, { tip.x + offset,tip.y }, 0xDA8EFFFF); }
		circle(tip, 24.0f, 0xDA8EFFFF, false);if (s.age >= s.warning)circle(tip, 12.0f, 0xE5B65CFF);
	}
	for (const auto& b : s.shots)if (b.life) {
		for (int j = 1;j <= 4;++j) { const float f = static_cast<float>(j) * 1.4f;circle({ b.p.x - b.v.x * f,b.p.y - b.v.y * f }, b.cutter ? 18.0f : 5.0f, b.cutter ? 0xA6C8E040 : 0xFFB54A70); }
		circle(b.p, b.cutter ? 34.0f : 10.0f, b.cutter ? 0xD8E5F0FF : 0xFFCB65FF);
		if (b.cutter) { const float a = static_cast<float>(s.frame) * 0.25f;for (int i = 0;i < 8;++i) { const float q = a + static_cast<float>(i) * 0.78539816f;drawAttackStrip(b.p, { b.p.x + std::cos(q) * 48.0f,b.p.y + std::sin(q) * 48.0f }, 0xFFFFFFFF); } }
		else circle(b.p, 4.0f, 0xFFF4C8FF);
	}
	if (s.formState == BossForm4State::Battle && !s.cleared) DrawBossArms();
	camera.Set(RenderCamera::None);
	// 黒丸(撃破後)。K.O.中だけは背景1枚の手前に出すため、呼ぶ位置を変えられるようにしている
	auto drawOrb = [&]()
		{
			const float zr = GetCameraZoom();
			if (s.orbMode != 0 && s.orbMode != 5) {
				Vector2 oc = { static_cast<float>(sx(s.orbP.x)), static_cast<float>(sy(s.orbP.y)) };
				float ow = 110.0f * zr, oh = 110.0f * zr;
				if (s.orbMode == 6) {   // 撃墜の軌跡
					for (int k = 6; k >= 1; --k) {
						const int tx = sx(s.orbP.x - s.orbV.x * static_cast<float>(k) * 0.8f);
						const int ty = sy(s.orbP.y - s.orbV.y * static_cast<float>(k) * 0.8f);
						const int tr = sc(50.0f - static_cast<float>(k) * 4.0f);
						const float tsz = static_cast<float>(tr) * 2.6f;
						Cutscene::DrawTex(fxGlowTex, { static_cast<float>(tx), static_cast<float>(ty) }, tsz, tsz, 0.0f,
							0, 0, 128, 128, 0xFFFFFF00u | static_cast<unsigned int>(150 - k * 20), false, 0);
					}
				}
				Cutscene::DrawTex(((s.orbMode == 2 || s.orbMode == 3) && orbFallTex >= 0) ? orbFallTex : orbTex, oc, ow, oh, s.orbRot, 0, 0, 128, 128, 0xFFFFFFFF, false, 0x15101EFF);
				if (s.orbMode == 3) {
					// 目を回す: 頭の上をゆっくり回る星(スプライト・3つ・小さめ)
					for (int k = 0; k < 3; ++k) {
						const float a = static_cast<float>(s.anim) * 0.10f + static_cast<float>(k) * 2.0944f;
						const float stx = oc.x + std::cos(a) * 54.0f * zr;
						const float sty = oc.y - 60.0f * zr + std::sin(a) * 10.0f * zr;
						const float sz = 20.0f * zr;
						const unsigned int alpha = static_cast<unsigned int>(190.0f + 50.0f * std::sin(a));   // 奥側は少し薄く
						Cutscene::DrawTex(starTex, { stx, sty }, sz, sz, static_cast<float>(s.anim) * 0.05f + static_cast<float>(k),
							0, 0, starW, starH, 0xFFFFFF00u | alpha, false, 0xFFE45AFF);
					}
				}
			}
		};
	if (s.end >= 1) {
		// 残骸と黒丸を描画
		for (const Debris& db : s.debris) {
			if (!db.on) continue;
			const int dx = sx(db.p.x), dy = sy(db.p.y), dw = sc(db.w), dh = sc(db.h);
			if (fxDebrisTex >= 0) {
				const float dsz = static_cast<float>((std::max)(dw, dh)) * 1.4f;
				Cutscene::DrawTex(fxDebrisTex, { static_cast<float>(dx), static_cast<float>(dy) }, dsz, dsz, -db.rot,
					db.shape * 64, 0, 64, 64, db.color, false, 0);
			}
		}
		if (s.end != 4) drawOrb();   // K.O.では背景の前に描画
	}
	// 爆発・衝撃リング・閃光を描画する
	{
		const float zr = GetCameraZoom();
		for (const Fx& f : fx) {
			if (!f.on) continue;
			const float k = static_cast<float>(f.t) / static_cast<float>(f.life);
			const Vector2 fc = { static_cast<float>(sx(f.p.x)), static_cast<float>(sy(f.p.y)) };
			if (f.kind == 0) {
				if (fxExpTex < 0) continue;
				const int frame = (std::min)(11, static_cast<int>(k * 12.0f));
				const float fs = 260.0f * f.scale * zr;
				Cutscene::DrawTex(fxExpTex, fc, fs, fs, 0.0f, frame * 192, 0, 192, 192, 0xFFFFFFFF, false, 0);
			}
			else if (f.kind == 1) {
				if (fxRingTex < 0) continue;
				const float ease = 1.0f - (1.0f - k) * (1.0f - k);
				const float fs = (80.0f + 760.0f * ease) * f.scale * zr;
				Novice::SetBlendMode(kBlendModeAdd);
				Cutscene::DrawTex(fxRingTex, fc, fs, fs, 0.0f, 0, 0, 256, 256, 0xFFFFFF00u | static_cast<unsigned int>(255.0f * (1.0f - k)), false, 0);
				Novice::SetBlendMode(kBlendModeNormal);
			}
			else {
				if (fxFlareTex < 0) continue;
				const float fs = 260.0f * f.scale * zr * (1.0f - 0.4f * k);
				Novice::SetBlendMode(kBlendModeAdd);
				Cutscene::DrawTex(fxFlareTex, fc, fs, fs, 0.0f, 0, 0, 256, 256, 0xFFFFFF00u | static_cast<unsigned int>(255.0f * (1.0f - k * k)), false, 0);
				Novice::SetBlendMode(kBlendModeNormal);
			}
		}
	}

	//ダウン時の目玉描写
	{
		if (s.formState != BossForm4State::Battle && !(s.end >= 1 && (s.crumble >= 1.0f || s.orbMode != 0))) {
			DrawTextureAsObj(eyeTexture, s.detachedEyePos, { 512, 512 }, 0.0f, false);
		}
	}

	PrepareGameOverStagePlayerDraw();
	DrawEffectAsObj();
	PrepareGameOverStagePlayerDraw();
	if (s.end >= 1) ExactPlayerBattle::SetDrawHidden(true);   // 撃破後は演出用の絵に差し替え
	arena.DrawPlayer();
	arena.GetPlayer().DrawDamageHitboxGlow(s.end < 1 && !GetGameOverEffect().playerHidden);
	DrawEffectAsUI();
	//camera.Set(RenderCamera::Text);

	//// 攻撃予告を表示する。
	camera.Set(RenderCamera::None);
	if (s.end >= 1 && s.end <= 6) {
		// 撃破後の画面演出
		if (s.end == 4) {
			float dim = static_cast<float>(s.endT) / 8.0f;
			if (dim > 1.0f) dim = 1.0f;
			GameViewport::FillRect(0, 0, 1280, 720, (kKoBackColor & 0xFFFFFF00u) | static_cast<unsigned int>(255.0f * dim));
			if (fxRaysTex >= 0) {
				Novice::SetBlendMode(kBlendModeAdd);
				Cutscene::DrawTex(fxRaysTex, { 640.0f, 300.0f }, 1700.0f, 1700.0f, static_cast<float>(s.endT) * 0.006f, 0, 0, 1024, 1024,
					0xFFFFFF00u | static_cast<unsigned int>(150.0f * dim), false, 0);
				Novice::SetBlendMode(kBlendModeNormal);
			}
		}
		const float zoom = GetCameraZoom();
		const int pTex = AssetEditor::Handle(AssetEditor::PlayerIdle);
		const float pw = static_cast<float>(s.psw) * s.pds * zoom;
		const float ph = static_cast<float>(s.psh) * s.pds * zoom;
		Vector2 pc = { static_cast<float>(sx(s.playerP.x)), static_cast<float>(sy(s.playerP.y)) - ph * 0.5f };
		Cutscene::DrawTex(pTex, pc, pw, ph, 0.0f, s.psx, s.psy, s.psw, s.psh, 0xFFFFFFFF, s.orbSide < 0.0f, 0xFF78BCFF);
		if (s.end == 4) drawOrb();   // K.O.では背景の前に描画

		// 叫びの集中線を表示
		if (s.end == 3 && s.talk >= 4 && s.talk <= 6 && fxSpeedTex >= 0) {
			float lk = static_cast<float>(s.endT) / static_cast<float>(kSpeedLineInFrames);
			if (lk > 1.0f) lk = 1.0f;
			const float le = Cutscene::Apply(Cutscene::Ease::OutBack, lk);   // 少し行き過ぎてから戻る
			const float sp = kSpeedLineFromScale + (1.25f - kSpeedLineFromScale) * le;
			float la = static_cast<float>(s.endT) / 5.0f;
			if (la > 1.0f) la = 1.0f;
			// 集中線の中心を、画面中央ではなく叫んでいる主人公に合わせる。
			const float cover = (std::max)(1.0f + std::fabs(pc.x - 640.0f) / 640.0f,
				1.0f + std::fabs(pc.y - 360.0f) / 360.0f);
			const float scale = (std::max)(sp, cover);
			Cutscene::DrawTex(fxSpeedTex, pc, 1280.0f * scale, 720.0f * scale, 0.0f, 0, 0, 1280, 720,
				0xFFFFFF00u | static_cast<unsigned int>(200.0f * la), false, 0);
		}

		// K.O.: 暗転 → 放射状の光 → K.O.の絵が拡大から着地して震える(すべてスプライト)
		if (s.end == 4) {
			const int kt = s.endT;
			const float scl = 0.78f;   // 最終幅 約700px(拡大の演出はつけない)
			float shk = 0.0f;
			if (fxKoTex >= 0) {
				float ka = static_cast<float>(kt) / 4.0f;
				if (ka > 1.0f) ka = 1.0f;
				Cutscene::DrawTex(fxKoTex, { 640.0f + shk, 300.0f }, static_cast<float>(koW) * scl, static_cast<float>(koH) * scl, 0.0f,
					0, 0, koW, koH, 0xFFFFFF00u | static_cast<unsigned int>(255.0f * ka), false, 0);
			}
			else {
				GameViewport::ScreenPrintf(560, 300, "[fx/ko.png missing]");
			}
		}

		// 撃墜: 画面の端で大きく光る(放射状の光・黒いリング すべてスプライト)
		if (s.end == 5 && s.burstT >= 0) {
			const float bt = static_cast<float>(s.burstT);
			const float bx = s.burstX, by = s.burstY;
			const float fade = 1.0f - bt / 80.0f;
			Novice::SetBlendMode(kBlendModeAdd);
			if (fxRaysTex >= 0) {
				const float rs = 300.0f + bt * 40.0f;
				Cutscene::DrawTex(fxRaysTex, { bx, by }, rs, rs, bt * 0.02f, 0, 0, 1024, 1024, 0xFFF2A000u | static_cast<unsigned int>(230.0f * fade), false, 0);
			}
			Novice::SetBlendMode(kBlendModeNormal);
			for (int q = 0; q < 3; ++q) {   // 画面の外側から広がってくる黒いリング(黒スプライト。通常ブレンド)
				const float rs = (20.0f + bt * 16.0f - static_cast<float>(q) * 4.0f) * 2.0f + static_cast<float>(q) * 26.0f;
				const unsigned int ra = static_cast<unsigned int>(255.0f * fade);
				if (fxRingBlackTex >= 0) {
					Cutscene::DrawTex(fxRingBlackTex, { bx, by }, rs, rs, 0.0f, 0, 0, 256, 256, 0xFFFFFF00u | ra, false, 0);
				}
				else if (fxRingTex >= 0) {   // 代替リングを表示
					Novice::SetBlendMode(kBlendModeAdd);
					Cutscene::DrawTex(fxRingTex, { bx, by }, rs, rs, 0.0f, 0, 0, 256, 256, 0xFFFFFF00u | ra, false, 0);
					Novice::SetBlendMode(kBlendModeNormal);
				}
			}
		}

		// 上下の黒帯・会話・閃光・白フェード
		const int bh = static_cast<int>(kBarH * s.bars);
		if (bh > 0) {
			GameViewport::FillRect(0, 0, 1280, bh, 0x000000FF);
			GameViewport::FillRect(0, 720 - bh, 1280, bh, 0x000000FF);
		}
		if (s.end >= 3 && s.end <= 5) Cutscene::DrawEventHint();   // 長押し:早送り / Tab:スキップ(常時)
		Cutscene::BubbleDraw();
	}
}

void Stage4::DrawScreenFade() {
	if (s.end == 6 && s.white > 0.0f)
		Cutscene::DrawFade(0xFFFFFF, s.white);
}

#ifdef USE_IMGUI
void Stage4::DrawMovementPanel() {
	ImGui::TextWrapped("ボスの巡回移動は戦闘中に反映されます。左右端で自動的に折り返します。");
	ImGui::SliderFloat("巡回速度", &tuning.patrolSpeed, 0.0f, 15.0f, "%.1f");
	ImGui::Text("現在位置 X/Y: %.1f / %.1f", body.x, body.y);
	ImGui::Text("現在の移動方向: %s", patrolDirection < 0.0f ? "左" : "右");
}

void Stage4::DrawAttackPanel() {
	if (ImGui::CollapsingHeader("背景GP配置", ImGuiTreeNodeFlags_DefaultOpen)) {
		bool changed = false;
		ImGui::Text("背景GP: %d / %d", static_cast<int>(std::count_if(gpPos.begin(), gpPos.end(), [](const Vector2& p) { return p.x < 100000; })), PortalArena::kForm4AnchorCount);
		for (int i = 0; i < PortalArena::kForm4AnchorCount; ++i) {
			ImGui::PushID(4000 + i);
			bool enabled = gpPos[i].x < 100000;
			ImGui::Text("GP %d", i + 1);
			if (i >= 8 && ImGui::Checkbox("追加GP有効", &enabled)) {
				gpPos[i] = enabled ? Vector2{ 350.0f + 300.0f * (i - 8), 180.0f } : Vector2{ 100000,100000 };
				changed = true;
			}
			if (enabled) {
				changed |= ImGui::SliderFloat("X", &gpPos[i].x, 30, 2470, "%.0f", ImGuiSliderFlags_AlwaysClamp);
				changed |= ImGui::SliderFloat("Y", &gpPos[i].y, 90, 1050, "%.0f", ImGuiSliderFlags_AlwaysClamp);
			}
			ImGui::PopID();
		}
		if (changed) { ExactPlayerBattle::RequestReleaseAllGrips(); arena.ConfigureForm4(gpPos.data()); }
	}

	ImGui::TextWrapped("攻撃のON/OFFは、次にボスが攻撃を選ぶときに反映されます。");
	ImGui::SliderInt("攻撃後の共通待機(F)", &tuning.restFrames, 0, kMaxAttackRest);
	ImGui::TextUnformatted("弾数・間隔は次の攻撃から反映。個別待機の -1 は共通値。");
	ImGui::TextUnformatted("ダメージは次の命中から反映。0でHPダメージなし。");
	auto& p = tuning.firing;
	ImGui::Checkbox("連続ナパーム（予告地点を順番に爆撃）", &tuning.enabled[0]);
	ImGui::SliderInt("連続ナパームの予兆(F)", &tuning.warning[0], 1, 180);
	ImGui::SliderInt("連続ナパームの爆撃ダメージ", &tuning.damage[0], 0, 100);
	ImGui::SliderInt("連続ナパームの爆撃回数", &p.napalmStrikes, 1, kMaxNapalmStrikes);
	ImGui::SliderInt("連続ナパームの爆撃間隔(F)", &p.napalmStrikeInterval, 1, 120);
	ImGui::SliderInt("連続ナパーム後の待機(F)", &tuning.restAfter[0], kDefaultAttackRest, kMaxAttackRest);
	ImGui::Separator();
	ImGui::Checkbox("ナパーム弾", &tuning.enabled[5]);
	ImGui::SliderInt("ナパーム弾の予兆(F)", &tuning.warning[5], 1, 180);
	ImGui::SliderInt("ナパーム弾の直撃ダメージ", &tuning.napalmBulletDamage, 0, 100);
	ImGui::SliderInt("ナパーム弾の発射数", &p.napalmShots, 1, 4);
	ImGui::SliderInt("ナパーム弾の発射間隔(F)", &p.napalmInterval, 1, 120);
	ImGui::SliderInt("ナパーム弾の後の待機(F)", &tuning.restAfter[5], kDefaultAttackRest, kMaxAttackRest);
	ImGui::SliderInt("ナパームの残り火ダメージ（共通）", &tuning.flameDamage, 0, 100);
	ImGui::Separator();
	ImGui::Checkbox("連射弾", &tuning.enabled[1]);
	ImGui::SliderInt("連射弾の予兆(F)", &tuning.warning[1], 1, 180);
	ImGui::SliderInt("連射弾のダメージ", &tuning.damage[1], 0, 100);
	ImGui::SliderInt("連射弾の1セットあたりの弾数", &p.rapidShots, 1, 10);
	ImGui::SliderInt("連射弾のセット数", &p.rapidBursts, 1, 6);
	ImGui::SliderInt("連射弾の発射間隔(F)", &p.rapidInterval, 1, 30);
	ImGui::SliderInt("連射弾の後の待機(F)", &tuning.restAfter[1], kDefaultAttackRest, kMaxAttackRest);
	ImGui::SliderFloat("連射弾速度", &tuning.bulletSpeed, 1.0f, 60.0f, "%.1f");
	ImGui::Separator();
	ImGui::Checkbox("反射カッター", &tuning.enabled[2]);
	ImGui::SliderInt("反射カッターの予兆(F)", &tuning.warning[2], 1, 180);
	ImGui::SliderInt("反射カッターのダメージ", &tuning.damage[2], 0, 100);
	ImGui::SliderInt("反射カッターの発射数（0で自動）", &p.cutterShots, 0, kMaxForm4CutterShots);
	ImGui::SliderInt("反射カッターの発射間隔(F)", &p.cutterInterval, 1, 120);
	ImGui::SliderInt("反射カッターの後の待機(F)", &tuning.restAfter[2], kDefaultAttackRest, kMaxAttackRest);
	ImGui::SliderFloat("反射カッター速度", &tuning.cutterSpeed, 1.0f, 50.0f, "%.1f");
	ImGui::Separator();
	ImGui::Checkbox("連射炸裂弾", &tuning.enabled[4]);
	ImGui::SliderInt("連射炸裂弾のダメージ", &tuning.explosionBulletDamage, 0, 100);
	ImGui::SliderInt("連射炸裂弾の発射数（次の攻撃から）", &tuning.explosionShotLimit, 1, kMaxExplosionShotLimit);
	ImGui::SliderInt("連射炸裂弾の発射間隔(F、0で自動加速)", &p.explosionInterval, 0, 120);
	ImGui::SliderInt("連射炸裂弾の後の待機(F)", &tuning.restAfter[4], kDefaultAttackRest, kMaxAttackRest);
	ImGui::Text("ボスHP: %d / %d", s.bossHp, kBossMaxHp);
}

void Stage4::DrawScrewPanel() {
	Vector2 offsets[4]{};
	for (int i = 0; i < 4; ++i) offsets[i] = defaultScrewOffsets[i];
	float loose = 0.0f;
	arena.MostLooseScrew(&loose);
	ScrewManagementEditor::Draw(3, nullptr, offsets, loose);
}
#endif

/// <summary>
/// ネジのIDから所属パーツを返す
/// </summary>
/// <param name="target">ネジのID</param>
/// <returns>ショゾクパーツ</returns>
int GetOwnerParts(int target) {
	//既存のネジ
	if (target >= 1 && target <= 4) return target - 1;


	// カスタムネジの紐づけ (PeelEditor::kCustomFirst 以降)
	if (!PeelEditor::CustomTarget(target)) return -1;
	const int customIdx = target - PeelEditor::kCustomFirst;
	if (customIdx == 0 || customIdx == 1) return 0; // カスタム1・2本目 → ナパーム
	if (customIdx == 2 || customIdx == 3) return 1; // カスタム3・4本目 → 連射砲
	if (customIdx == 4 || customIdx == 5) return 2; // カスタム5・6本目 → カッター
	if (customIdx == 6 || customIdx == 7) return 3; // カスタム7・8本目 → アーム

	return -1;
}

void ChangeForm4State(BossForm4State next) {
	s.formState = next;
	s.formStateFrame = 0;

	eyeTexture.animNum = 0;

	switch (next) {
	case BossForm4State::Battle:
		s.isEyeDetached = false;
		s.rest = tuning.restFrames;
		break;

	case BossForm4State::EyeFalling:
		endAttack();
		for (auto& b : s.shots) b.life = 0; // 飛来中の弾を消す
		s.isEyeDetached = true;
		s.detachedEyePos = eyePosition();   // ボス本体の目の位置から分離開始
		s.eyeFallVelocity = dataForm4StunEffect.burstPow;

		for (int i = 0; i < dataForm4StunEffect.createExlosionLimit; i++) {
			Vector2 createPos = eyePosition();
			createPos.x += ToFloat(GetRand(-dataForm4StunEffect.createExplosionRange, dataForm4StunEffect.createExplosionRange));
			createPos.y += ToFloat(GetRand(-dataForm4StunEffect.createExplosionRange, dataForm4StunEffect.createExplosionRange));

			CreateExplosionEffect(createPos, TypeDrawEffect::Obj);
		}

		ShakeCamera(30.0f, 15);
		PunchCamera(0.11f, 10);
		SyncTargets();
		break;

	case BossForm4State::EyeImpact:
		PlaySe(SeType::BossDown);
		ShakeCamera(18.0f, 15);
		CreateExplosionEffect(s.detachedEyePos, TypeDrawEffect::Obj);
		break;

	case BossForm4State::EyeStun:
		TriggerFinishRushGuide(s.detachedEyePos); // ガイド表示
		SyncTargets();
		break;

	case BossForm4State::BeHittedFinishRush:
		s.rushing = true;
		s.rushData.totalDamage = 0;
		ExactPlayerBattle::RequestReleaseAllGrips();
		ExactPlayerBattle::SetFinishRushTarget(s.detachedEyePos);
		ExactPlayerBattle::SetFinishRushHitCallback(hitCoreInRush);
		ExactPlayerBattle::SetIsFinishRush(true);
		SetBossMashCamera(true, s.detachedEyePos.x, s.detachedEyePos.y);
		TriggerFinishRushScreenEffect(true);
		TriggerBossHpGaugeFocus(true);
		PunchCamera(0.2f, 20);
		BreakFinishRushGuide();
		break;

	case BossForm4State::BlowAwayAfterRush:
		s.rushing = false;
		ExactPlayerBattle::SetIsFinishRush(false);
		ExactPlayerBattle::SetFinishRushHitCallback(nullptr);
		SetBossMashCamera(false, 640.0f, 360.0f);
		TriggerFinishRushScreenEffect(false);
		TriggerBossHpGaugeFocus(false);

		// プレイヤーと逆方向へ吹き飛ばす
		s.blowData.blowToRight = (s.detachedEyePos.x >= s.p.x);
		ShakeCamera(15.0f, 20);
		PunchCamera(0.3f, 15);
		break;

	case BossForm4State::Return:
		s.returnData.easingT = 0.0f;
		s.returnData.startPos = s.detachedEyePos;

		for (int id = 1; id < PeelEditor::kTargetCount; ++id) {
			arena.TightenScrew(id, 1.0f);
		}

		break;

	case BossForm4State::Defeated:
		s.rushing = false;
		ExactPlayerBattle::SetIsFinishRush(false);
		ExactPlayerBattle::SetFinishRushHitCallback(nullptr);
		ExactPlayerBattle::RequestReleaseAllGrips();
		SetBossMashCamera(false, 640.0f, 360.0f);
		TriggerFinishRushScreenEffect(false);
		TriggerBossHpGaugeFocus(false);
		CreateExplosionEffect(s.detachedEyePos, TypeDrawEffect::Obj);
		s.cleared = true;
		ScoreSystem::OnFinalClear(arena.GetPlayer().GetHp(), arena.GetPlayer().GetMaxHp());


		// 既存の撃破後イベント初期化（s.end = 1 ...）をここで呼ぶ
		endAttack();
		for (auto& b : s.shots) b.life = 0;
		s.end = 1; s.endT = 0; s.flash = 1.0f;

		ChangeModeBgmFade(ModeBgmFade::FadeOut, 0.01f);

		s.playerP = { s.p.x, s.p.y - 34.0f };
		if (s.playerP.y < Floor) s.playerP.y = Floor;
		s.playerVy = 0.0f;
		s.orbSide = (s.p.x > W - 520.0f) ? -1.0f : 1.0f;
		s.orbLandX = clamp(s.p.x + s.orbSide * 380.0f, 150.0f, W - 150.0f);
		s.baseX = (s.p.x + s.orbLandX) * 0.5f;
		s.orbP = s.detachedEyePos; // 吹き飛んだ位置、または eye に合わせる
		s.orbMode = 0;
		s.dashTo = s.orbLandX - s.orbSide * 150.0f;
		SetLargeArenaCameraFree(true);
		ShakeCamera(16.0f, 40);


		break;
	}
}

/// <summary>
/// ステージ4の攻撃用に、発射元に近いプレイヤーの被弾判定の中心を取得する。
/// </summary>
Vector2 GetPlayerDamageTargetStage4(Vector2 origin) {
	return Stage4::GetPlayer().DamageTargetNearest(origin);
}

/// <summary>
/// Stage4の自機との当たり判定
/// </summary>
/// <param name="attackPos">攻撃の座標</param>
/// <param name="attackRadius">攻撃の当たり判定の大きさ</param>
/// <param name="damageAmount">ダメージ量</param>
/// <returns></returns>
bool TryDamagePlayerStage4(Vector2 attackPos, float attackRadius, int damageAmount) {
	if (s.cleared || damageAmount <= 0 || !GameHudEditor::UsesHp()) return false;

	auto& player = arena.GetPlayer();
	if (!player.CanTakeDamage()) return false;

	for (Vector2 center : player.DamageCenters()) {

		if (CheckCollisionCircleVsCircle(attackPos, attackRadius, center, PortalPlayer::DamageRadius())) {
			return player.TakeDamage(damageAmount, attackPos);
		}

	}

	return false;
}

Vector2 GetArenaSizeStage4(void) {
	return { W, H };
}