// 【このファイルの役割】BossBase.h — ステージ1・2共通のボス状態と対外API
// ボスのHP、位置、行動状態、外装、飛び道具などを宣言する。
// ============================================================================

#pragma once
#include "Vector2.h"
#include <span>
#include "BossVisualEffect.h"
#include "BossStage1Tuning.h"
#include "BossBattleSettings.h"
#include "PeelEditorSettings.h"
#include "PortalArena.h"

#include "Tool.h"

// 第1ステージの行動AI。本体・プロペラ・ジェット・パイプ・目を分割画像で描画する。
// StageがBossの実体を所有し、Player座標への読み取り専用ポインタを渡す。
enum class BossState {

	//状態(共通)
	Idle,
	Warning,
	Recovery,
	Dizzy,
	Defeated,

	ArmorCurl,
	//ダウン時の墜落
	ArmorFalling,
	//ダウン時の着地
	ArmorImpact,
	//ダウン中
	ArmorStun,
	//タコ殴りラッシュ中の処理
	BeHittedFinsihRush,
	//ラッシュ後の吹き飛び処理
	BlowAwayAfterRush,
	//復帰処理
	Return,

	WakeBlast,

	//攻撃(共通)
	Rush,
	Press,
	Shot,
	ScrewRepair,

	//攻撃(Form1)
	Toy,

	//行動(Form2)
	FrameInForm2,
	FrameOutForm2,
	BreakStageForm2,
	BounceCutter,


	//攻撃(Form2)
	Stage2Special,
	TackleHorizonForm2,
	TackleVerticalForm2,
	BreakCoaster,

};

//ボスの攻撃種類
enum class BossAttack {
	Press,
	Shot,
	Rush,
	Top,
	YoYo,

	TackleHorizonForm2,
	TackleVerticalForm2,
	BreakCoaster,
	BounceCutter,

	None
};


#pragma region Form2

enum class HoveringSide {
	Right,
	Left,

	Count
};

//Tackle(Form2)の突進方向
enum class TackleForm2Side {
	Up = 0,
	Down = 1,
	Left = 2,
	Right = 3,
	Center = 4,

	Count
};

#pragma endregion


class Boss {
public:
	void ApplyPeelProfile();
	// ゲーム起動時/F8リロード時にエディターで調整した5技とフック位置を反映。
// エディターで保存した戦闘設定を、このオブジェクトへ反映する。
	void SetBattleSettings(const BossBattleSettings& config) {
		if (config.Valid()) {
			battleSettings_ = config;
			if (hp_ > GetMaxHp()) hp_ = GetMaxHp();
		}
	}
	void SetTarget(const Vector2* playerPosition);
	// 【AI入力】速度・地上/空中・ワイヤーの使用状況を受け取る。
	// PlayerをBossに所有させない（既存のクラス分担を維持）。
	void SetTargetMotion(Vector2 velocity, bool grounded, bool usingWire);
	bool TriggerAttackForEditor(BossAttack attack); // 5技とも予兆から強制テスト
	bool TriggerFlybyForEditor(int style); // ステージ2：0水平/1高高度/2急上昇/3 S字
	bool BeginScrewRepair(int screwIndex);
	bool IsRepairingScrew() const { return state_ == BossState::ScrewRepair; }
	int RepairScrewIndex() const { return repairingScrew_; }

	// グラップルの綱も外装剥がしに使う。第2引数はその判定。
	// 戻り値: このフレームにダメージ/外装ヒットが成立したらtrue。
	// 攻撃種の違い：通常=連続ヒット、スピン=カウンター、グラップル=外装剥がし。
	// 射出直後は攻撃の威力も少し上がる。互換性のため既存の引数も維持。
	bool TakeDamage(int amount, bool isGrappleHit = false,
		bool isSpinHit = false, bool fromWireLaunch = false);
	int TryHitPlayer(std::span<const Vector2> playerPositions, float playerRadius, Vector2* hitSource);
	void SetCurrentHpForEditor(int value) {
		if (IsDefeated()) return; // 撃破済み状態を数値変更だけで復活させない
		hp_ = value < 1 ? 1 : (value > GetMaxHp() ? GetMaxHp() : value);
	}
	int GetArmorPlates() const { int n = armorPlates_ + CustomRemaining();for (bool a : accessoryAttached_)if (a)++n;return n; }
	int GetMaxArmorPlates() const { return initialScrewCount_; }

	//bool IsCoreExposed() const { /*return armorPlates_ == 0 && AllAccessoriesRemoved();*/ return false; }

	bool IsEnraged() const { return hp_ * 100 <= GetMaxHp() * battleSettings_.phase2HpPercent; }

	//bool IsWeakPointOpen() const; // プレス硬直・ワイヤー回避後の失速中は弱点ダメージUP

	// スタン復帰時の吹き飛ばしをStage側に一度だけ渡す。
	bool ConsumeWakeBlast();
	// 【連打イベント】右スティックを弾き直した瞬間だけ呼ぶ。通常の攻撃判定と独立。
	// 戻り値は今回の連打が有効だったか。
	bool RegisterMashHit();
	int GetMashCount() const { return mashCount_; }
	int GetMashTimeLeft() const {
		return state_ == BossState::ArmorStun ?
			BossStage1::kMashTimeFrames - stateFrame_ : 0;
	}
	bool IsMashActive() const { return /*state_ == BossState::ArmorStun*/false; }
	bool IsArmorFalling() const { return state_ == BossState::ArmorFalling || state_ == BossState::ArmorImpact; }

	void NoteWireMotion(bool usingWire); // プレイヤーのワイヤー使用をAIへ報告
	//Vector2 GetCoreHitPoint() const { return { position_.x + battleSettings_.coreOffset.x,position_.y + battleSettings_.coreOffset.y }; }
	//float GetCoreHitRadius() const { return battleSettings_.coreRadius; }


	// 外装用のボス本体グリップポイント。プレイヤーが直接ワイヤーで剥がせる。
	// 【外装の取っ掛かり】3枚にそれぞれ照準ポイントを持たせる。
	// 到着時に外装を剥がし、プレイヤーもワイヤーで引き寄せる。
	// 本体1点は移動用（破壊不可）。プロペラ3点だけを剥がせる。
	bool IsArmorAttached(int plate) const;
	Vector2 GetArmorGripPoint(int plate) const;
	// ジェット4・パイプ1・目1。目は最後まで外れず弱点として残る。
	static constexpr int kAccessoryGripCount = 6;
	Vector2 GetAccessoryGripPoint(int index) const;
	bool IsAccessoryGripEnabled(int index) const;
	bool TryPeelAccessory(int index); // ジェット4個・パイプを引き剥がす。目は破壊不可
	bool AllAccessoriesRemoved() const;
	bool CustomScrewAlive(int target) const { return PeelEditor::CustomTarget(target) && customScrews_[target - PeelEditor::kCustomFirst] && !IsDefeated(); }
	bool TryPeelCustom(int target);
	int CustomRemaining() const { int n = 0;for (bool a : customScrews_)if (a)++n;return n; }
	void SyncCustomScrews(PortalArena& arena, bool offscreen) const;
	// プレイヤーがJでフックを引いている最中、板をたわませる
	void SetArmorStrain(int plate, float progress);
	bool TryPeelArmor(int plate); // ポイントを狙って触手で引いた時だけ外装を剥がす
	Vector2 GetArmorGripPoint() const { return GetArmorGripPoint(1); } // 旧API互換
	BossAttack GetSelectedAttack() const { return nextAttack_; }
	int GetAttackCount() const { return attackCount_; }
	int GetNormalCombo() const { return normalComboHits_; }

#pragma region 変数: 共通

	static constexpr int kMaxHp = BossStage1::kMaxHp;
	static constexpr float kHitRadius = BossStage1::kBossHitRadius; // 大きくした本体に合わせた円判定

#pragma endregion

#pragma region 関数: 外部参照

	Vector2 GetPosition() const { return position_; }
	BossState GetState() const { return state_; }

	bool IsDizzy() const { return state_ == BossState::Dizzy || state_ == BossState::ArmorStun; }
	bool IsArmorStun() const { return state_ == BossState::ArmorStun; }
	bool IsArmorCurling() const { return state_ == BossState::ArmorCurl; }
	bool IsWaking() const { return state_ == BossState::WakeBlast; }
	bool IsDefeated() const { return state_ == BossState::Defeated; }

	int GetHp() const { return hp_; }
	int GetMaxHp() const { return battleSettings_.bossMaxHp; }

	//ラッシュ開始処理
	void StartFinishRush();
	//スタン状態取得
	bool GetIsStunned(void) const {
		return state_ == BossState::ArmorStun;
	};
	//ラッシュでのダメージ処理
	void DamageByFinishRash(void);

#pragma endregion


#pragma region 関数: 共通の処理

	//初期化処理
	void Initialize(Vector2 spawnPos);
	void Update();

	//テクスチャの取得
	void LoadTexture(void) const;
	//描画処理
	void Draw(const PortalArena& arena) const;
	void DrawBolts(const PortalArena& arena) const;
	void DrawBoltGauges(const PortalArena& arena) const;

#pragma endregion

#pragma region 関数: 共通の動き

#pragma endregion

#pragma region 関数: Form1

#pragma endregion

#pragma region 関数: Form2

	bool IsCoasterStage() const { return coasterStage_; }
	bool GetIsForm2Flipped() const {
		return coasterStage_ && state_ != BossState::TackleHorizonForm2 &&
			state_ != BossState::TackleVerticalForm2 && state_ != BossState::BreakCoaster &&
			GetNowHoveringSide() == HoveringSide::Right;
	}
	void StartCoasterStage();
	bool GetIsCoasterBroken(void) const;

	// ステージ2専用: 1=大型ミサイル、2=8の字カッター。予兆→攻撃→離脱を共有。
	int GetStage2SpecialMode() const { return state_ == BossState::Stage2Special ? stage2SpecialMode_ : 0; }
	int GetStage2SpecialFrame() const { return stateFrame_; }

	HoveringSide GetNowHoveringSide(void) const;
	TackleForm2Side GetTackleForm2Side(void) const;
	Vector2* GetTackleForm2StartPos(void) const;

	bool GetIsForm2Flipped(void) const {
		return coasterStage_ && state_ != BossState::TackleHorizonForm2 && GetNowHoveringSide() == HoveringSide::Right;
	};

#pragma endregion

private:
	void DrawCopterArt(float bodyLean) const;
	void DrawCoasterArt(float bodyLean) const;
	enum class PressPhase { Align, Charge, Dive, Impact, Stun, Return };
	struct Bullet {
		Vector2 position = {}, velocity = {};
		int life = 0;
		bool active = false;
		bool debris = false; // プレスで落ちた部品だけ重力をかける
	};
	static constexpr int kMaxBullets = 12;

	BossBattleSettings battleSettings_ = {};
	Vector2 position_ = {}, flightDestination_ = {}, rushStart_ = {};
	Vector2 flightVelocity_ = {}; // 通常時のふわっとした空中移動の慣性
	int flightTimer_ = 0;       // 次の待機地点を選び直す間隔
	int flightDirection_ = 1;   // 位置変更時の予備方向
	const Vector2* targetPosition_ = nullptr;
	BossState state_ = BossState::Idle;
	BossAttack nextAttack_ = BossAttack::Shot;
	BossAttack lastAttack_ = BossAttack::Shot;
	PressPhase pressPhase_ = PressPhase::Align;
	BossVisualEffect visual_ = {};
	Bullet bullets_[kMaxBullets] = {};

	int repairingScrew_ = -1;
	int flybyStyle_ = 0;
	int stage2SpecialMode_ = 0;
	int forcedFlybyStyle_ = -1;
	float flybyStartY_ = 0.0f;
	float flybyProgress_ = 0.0f;
	int flybySequence_ = 0;
	int stage2LastSlot_ = -1; // ステージ2の直前攻撃を記録
	bool stage2FacingLeft_ = true; // 移動が遅くなっても機首方向を維持
	int hp_ = kMaxHp;
	// 第2段階は一度きり。再生中の連打でHP半分以下になったら強制復活する。
	bool coasterStage_ = false;
	bool armorRebuilt_ = false;
	bool rebuildOnWake_ = false;
	int mashCount_ = 0;
	float armorFallVelocity_ = 0.0f;

	bool wakeBlastPending_ = false; // 1フレームのみtrue
	bool customScrews_[PeelEditor::kTargetCount - PeelEditor::kCustomFirst]{};
	int initialScrewCount_ = 0;
	int armorPlates_ = BossStage1::kArmorPlates - 1;
	int armorStrainPlate_ = -1; // 張力がかかっている板
	float armorStrain_ = 0.0f;   // 0～1。既存BOXの角度だけ変える
	int armorDamage_ = 0;  // 通常攻撃による揺れ/ダメージ演出用（外装は剥がれない）
	bool armorAttached_[BossStage1::kArmorPlates] = { true, true, true, true };
	Vector2 peeledPosition_[BossStage1::kArmorPlates] = {};
	bool accessoryAttached_[kAccessoryGripCount - 1] = { true,true,true,true,true };
	Vector2 detachedAccessoryPosition_[kAccessoryGripCount - 1] = {};
	int detachedAccessoryFrames_[kAccessoryGripCount - 1] = {};
	int peeledFrames_[BossStage1::kArmorPlates] = {}; // 外装破壊時だけBOX一枚が飛ぶ
	int hitCooldown_ = 0;
	int hitstop_ = 0; // ボスだけ停止。
	int stateFrame_ = 0;
	int pressFrame_ = 0;
	int attackCount_ = 0;
	int defeatFrame_ = 0;
	int nextBulletIndex_ = 0;
	// 【AI選択】5つの既存攻撃だけで変化を作るための記憶。
	Vector2 targetVelocity_ = {};
	bool targetGrounded_ = true;
	bool targetUsingWire_ = false;
	int targetStillFrames_ = 0;
	BossAttack previousAttack_ = BossAttack::Press;
	unsigned int aiRandomState_ = 0x9E3779B9u;
	int attackStaleness_[5] = {}; // 長く使っていない攻撃を少し優先する
	// 【プレイヤー攻撃への反応】追加の描画は使わない。
	int normalComboHits_ = 0;
	int normalComboTimer_ = 0;
	int spinCounterCooldown_ = 0;
	bool wireUsedDuringRush_ = false;  // 突進中/予兆中にワイヤーで回避行動を取ったか
	bool rushHitPlayer_ = false;       // 突進がプレイヤーに当たったか
	bool rushDodgeStunPending_ = false;// 回避成功したら帰還後に失速する
	int rushDirection_ = -1;
	float rushVelocity_ = 0.0f;
	float rushTargetY_ = BossStage1::kRushGroundY; // 地上突進専用：高さ固定
	float rushTargetX_ = 0.0f; // 【突進の狙い】予兆終了時に固定。追尾し続けない
	float pressTargetX_ = 0.0f, pressFallSpeed_ = 0.0f;
	Vector2 pressReturnStart_ = {}, pressReturnDestination_ = {};


#pragma region 変数: アーム
	bool armIsAlive_ = false;
	bool armOpen_ = false;
	Vector2 armPosition_ = {};
	Vector2 armTargetOffset_ = {};
	float armEasingT_ = 0.0f;

#pragma endregion

#pragma region 変数: コマ・ヨーヨー
	// コマ・ヨーヨーを共通の物理オブジェクト一個で表現する。
	Vector2 toyPosition_ = {}, toyVelocity_ = {};
	//コマ・ヨーヨーの待機座標
	Vector2 toyReadyOffset_ = { 70, 0 };
	Vector2 toyLaunchOffset_ = {};
	int toyDirection_ = -1;
	float toyAimY_ = 150.0f; // ヨーヨーが狙う高さ（攻撃開始時に固定）
	bool toyHasHitPlayer_ = false;
	bool topLanded_ = false;
	int topWallHits_ = 0;
	int topElapsed_ = 0;

#pragma endregion


	void BeginArmorRebuild();
	void ChangeState(BossState next);

#pragma region 関数: 共通
	void UpdateFlight();
	void ChooseAttack();

	void UpdateArm(void);

	void UpdatePress();
	void ChangePressPhase(PressPhase next);

	void Shoot(int spreadIndex = 0);
	void UpdateBullets();

#pragma endregion

#pragma endregion

#pragma region 関数: Form1
	void UpdateFlightStage1();
	void ChooseAttackStage1();

	void UpdatePressStage1();
	void UpdateRushStage1();
	void UpdateToy();

#pragma endregion

#pragma region 関数: Form2
	void UpdateFlightStage2(); // 予兆・攻撃以外の空中移動

	void DecideHoveringSide();//画面内に降りる際の居座る位置決定
	void MoveFrameInHovering(); //画面外から降りてくる処理
	bool MoveFrameOutHovering(); //画面外に飛んでいく処理(飛んでいき終わったかを返す)
	void ResetHoveringEasingT();

	void ChooseAttackStage2();

	void UpdatePressStage2();
	void UpdateRushStage2();
	void DecideTackleSide();
	void WarpToTackleStartPos();
	void TackleHorzonForm2();
	void TackleVerticalForm2();
	void BreakCoaster();
	void UpdateStage2Special();
	void UpdateBounceCutter();

#pragma endregion

};

bool GetIsCoasterBroken(void);
