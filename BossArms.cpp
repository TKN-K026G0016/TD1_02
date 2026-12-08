#include "BossArms.h"
#include "Stage4.h"

#include "Effect.h"
#include "Input.h"
#include "Se.h"
#include "Camera.h"
#include "RenderCamera.h"
#include "ExactPlayerBattle.h"

#include "Texture.h"
#include "Tool.h"
#include "Timer.h"

#define _USE_MATH_DEFINES
#include <math.h>
#include <algorithm>
#include <vector>

#pragma region データ: BounceCutter

struct DataBounceCutter {
	float hitRadius = 60;

	int damage = 10;

	float moveSpeed = 10.0f;
	float rotateSpeed = ToFloat(M_PI) / 30.0f;

	//バウンド関係
	Vector2 bouncePos[2] = { {0 + hitRadius, 0 + hitRadius}, {1280 - hitRadius, 720 - hitRadius} };
	int bounceMax = 6;

	//バウンド時の画面振動
	float shakeCameraPow = 10.0f;
	int shakeCameraTime = 10;
	float shakeGamepadPow = 0.3f;


	Texture texture = {};
};
static DataBounceCutter dataBounceCutter;

class BounceCutter {
public:
	BounceCutter(Vector2 pos, Vector2 moveVec);

	void Update(void);
	void Draw(void);

	void Move(void);
	void BreakItSelf(void);

	bool GetIsShoot(void) const;
	Vector2 GetPos(void) const { return pos_; }

private:
	bool isShoot_ = true;

	Vector2 pos_ = {};
	Vector2 size_ = { 128, 128 };

	//移動関係
	Vector2 moveVec_ = {};
	//回転関係
	float rotateTheta_ = 0.0f;

	int bounceCount_ = 0;

	Timer breakTimer_{ 20 };

	//テクスチャ
	Texture texture_ = {};
};
static std::vector<BounceCutter> bounceCutters;

#pragma endregion

#pragma region データ: ExplosionBulletSight

class ExplosionBulletSight {
private:
	bool isShoot_ = false;

	Vector2 pos_ = {};
	Vector2 size_ = { 256,256 };

	float moveSpeedMin_ = 2.0f;
	float moveSpeedMax_ = 25.0f;
	float speedFactor_ = 0.05f;

	Timer playSearchSeTimer_{ 20 };

	Texture texture_ = {};

public:
	void Init();
	void Update();
	void Draw();

	void Trigger(bool enable, Vector2 pos);
	bool GetIsShoot(void) const { return isShoot_; }
	Vector2 GetPos(void) const { return pos_; }

};
static ExplosionBulletSight explosionBulletSight;

#pragma endregion

#pragma region データ: ExplosionBullet

struct DataExplosionBullet {
	Vector2 size = { 128, 128 };
	//移動速度
	float moveSpeed = 25.0f;
	float hitRadius = 80.0f;

	float shakeCameraPow = 10.0f;
	float shakeGamepadPow = 0.3f;
	int shakeCameraTime = 10;

	Texture texture = {};
};
static DataExplosionBullet dataExplosionBullet;

class ExplosionBullet {
private:
	bool isShoot_ = true;

	Vector2 pos_ = {};
	Vector2 size_ = { 128, 128 };

	Vector2 targetPos_ = {};

	Texture texture_ = {};

public:
	ExplosionBullet(Vector2 pos, Vector2 target);

	void Update();
	void Draw(void);

	bool GetIsShoot(void) const { return isShoot_; }
	Vector2 GetPos(void) const { return pos_; }
};
static std::vector<ExplosionBullet> explosionBullets;

#pragma endregion

#pragma region NapalmBullet

struct DataNapalmBullet {
	Vector2 size = { 200, 200 };

	float moveSpeed = 7.0f;

	float breakMargin = 0.5f;

	float hitRadius = 90.0f;

	Texture texture = {};
};
static DataNapalmBullet dataNapalmBullet;

class NapalmBullet {
private:
	bool isShoot_ = true;

	Vector2 pos_ = {};
	float shootTheta_ = 0.0f;

	Timer createFlameTimer_{ 40 };

	Texture texture_ = {};

public:

	NapalmBullet(Vector2 pos, float shootTheta);

	void Move(void);
	void Draw(void);

	bool GetIsShoot(void) const { return isShoot_; }
	Vector2 GetPos(void) const { return pos_; }
};
static std::vector<NapalmBullet> napalmBullets;

#pragma endregion

#pragma region データ: NapalmFlame

struct DataNapalmFlame {
	Vector2 sizeMax = { 180, 180 };
	Vector2 sizeMin = { 0, 0 };

	float easingSpeed = 0.08f;
	EasingMode easingMode = EasingMode::EaseIn;

	float hitRadiusMax = 60.0f;
	float hitRadiusMin = 0.0f;
	Texture texture = {};
};
static DataNapalmFlame dataNapalmFlame;

class NapalmFlame {
private:
	bool isShoot_ = true;
	//拡大フラグ
	bool isExtend_ = true;

	Vector2 pos_ = {};
	Vector2 size_ = {};

	float hitRadius_ = 0.0f;

	Timer breakTimer_{ 180 };

	float easingT_ = 0.0f;

	Texture texture_ = {};

public:
	NapalmFlame(Vector2 pos);

	void Update(void);
	void Draw(void);

	bool GetIsShoot(void) const { return isShoot_; }
};
static std::vector<NapalmFlame> napalmFlames;

#pragma endregion

#pragma region データ: BounceCutterForm4

struct DataBounceCutterForm4 {
	float hitRadius = 60;

	Vector2 size = { 128, 128 };

	float rotateSpeed = ToFloat(M_PI) / 30.0f;

	//バウンド関係
	Vector2 bouncePos[2] = { {0 + hitRadius, 0 + hitRadius}, {} };
	int bounceMax = 6;

	//バウンド時の画面振動
	float shakeCameraPow = 10.0f;
	int shakeCameraTime = 10;
	float shakeGamepadPow = 0.3f;


	Texture texture = {};
};
static DataBounceCutterForm4 dataBounceCutterForm4;

class BounceCutterForm4 {
public:
	BounceCutterForm4(Vector2 pos, Vector2 moveVec);

	void Update(void);
	void Draw(void);

	void Move(void);
	void BreakItSelf(void);

	bool GetIsShoot(void) const;
	Vector2 GetPos(void) const { return pos_; }

private:
	bool isShoot_ = true;

	Vector2 pos_ = {};


	//移動関係
	Vector2 moveVec_ = {};
	//回転関係
	float rotateTheta_ = 0.0f;

	int bounceCount_ = 0;

	Timer breakTimer_{ 20 };

	//テクスチャ
	Texture texture_ = {};
};
static std::vector<BounceCutterForm4> bounceCutterForm4s;

#pragma endregion

#pragma region 宣言: 関数

static void InitBounceCutter(void);
static void UpdateBounceCutter(void);
static void DrawBounceCutter(void);

static void InitExplosionBullet(void);
static void UpdateExplosionBullet(void);
static void DrawExplosionBullet(void);

static void InitNapalmBullet(void);
static void UpdateNapalmBullet(void);
static void DrawNapalmBullet(void);

static void InitNapalmFlame(void);
static void UpdateNapalmFlame(void);
static void DrawNapalmFlame(void);

static void InitBounceCutterForm4(void);
static void UpdateBounceCutterForm4(void);
static void DrawBounceCutterForm4(void);

#pragma endregion

void InitBossArms(void) {
	InitBounceCutter();
	InitExplosionBullet();
	explosionBulletSight.Init();

	InitNapalmFlame();
	InitNapalmBullet();
	InitBounceCutterForm4();
}

void ClearForm4Projectiles(Form4Weapon weapon) {
	switch (weapon) {
	case Form4Weapon::Napalm:
		napalmBullets.clear();
		napalmFlames.clear();
		break;
	case Form4Weapon::RapidCannon:
		// 通常の連射弾は Stage4.cpp 側で管理する。
		break;
	case Form4Weapon::Cutter:
		bounceCutterForm4s.clear();
		break;
	case Form4Weapon::ExplosionArm:
		explosionBullets.clear();
		explosionBulletSight.Trigger(false, {});
		break;
	}
}

void UpdateBossArms(void) {
	UpdateBounceCutter();
	UpdateExplosionBullet();
	explosionBulletSight.Update();

	UpdateNapalmFlame();
	UpdateNapalmBullet();

	UpdateBounceCutterForm4();
}

void DrawBossArms(void) {
	RenderCamera::Scope camera(RenderCamera::Attack);
	if (!RenderCamera::Visible()) return;

	DrawNapalmFlame();
	DrawNapalmBullet();

	DrawBounceCutter();
	DrawBounceCutterForm4();

	DrawExplosionBullet();
	explosionBulletSight.Draw();
}

#pragma region 関数: BounceCutter

static void InitBounceCutter(void) {
	dataBounceCutter.texture = GetTexture(TextureType::BossForm2Cutter);

	bounceCutters.clear();
}

static void UpdateBounceCutter(void) {
	for (std::size_t i = 0; i < bounceCutters.size();) {
		bounceCutters[i].Update();

		if (!bounceCutters[i].GetIsShoot()) {
			bounceCutters.erase(bounceCutters.begin() + i);

			continue;
		}

		i++;
	}
}

static void DrawBounceCutter(void) {
	for (std::size_t i = 0; i < bounceCutters.size();) {
		bounceCutters[i].Draw();

		i++;
	}
}

/// <summary>
/// 反射カッターの射撃処理
/// </summary>
/// <param name="pos">射撃座標</param>
/// <param name="velocity">射撃方向</param>
void ShootBounceCutter(Vector2 pos, Vector2 velocity) {
	bounceCutters.push_back(BounceCutter(pos, velocity));
}

// 自機への当たり判定（ヒット時はダメージ量を返し、hitSourceにカッター座標を入れる）
int TryHitBounceCutter(std::span<const Vector2> playerPositions, float playerRadius, Vector2* hitSource) {
	const float totalRadius = dataBounceCutter.hitRadius + playerRadius;
	const float totalRadiusSq = totalRadius * totalRadius;

	for (const auto& cutter : bounceCutters) {
		if (!cutter.GetIsShoot()) continue;

		const Vector2 cPos = cutter.GetPos();
		for (const Vector2& pPos : playerPositions) {
			const float dx = pPos.x - cPos.x;
			const float dy = pPos.y - cPos.y;
			if (dx * dx + dy * dy <= totalRadiusSq) {
				if (hitSource) {
					*hitSource = cPos;
				}
				return dataBounceCutter.damage;
			}
		}
	}

	return 0;
}

BounceCutter::BounceCutter(Vector2 pos, Vector2 velocity) {
	pos_ = pos;
	moveVec_ = velocity;

	texture_ = dataBounceCutter.texture;
}

void BounceCutter::Update(void) {
	Move();
	BreakItSelf();
}

void BounceCutter::Move(void) {
	//移動処理

	Vector2 vec = moveVec_;
	float vecLength = sqrtf(vec.x * vec.x + vec.y * vec.y);
	if (vecLength != 0.0f) {
		vec.x /= vecLength;
		vec.y /= vecLength;
	}

	pos_.x += vec.x * dataBounceCutter.moveSpeed;
	pos_.y += vec.y * dataBounceCutter.moveSpeed;

	//反射処理
	if (bounceCount_ < dataBounceCutter.bounceMax) {

		bool bounced = false;

		if (pos_.x < dataBounceCutter.bouncePos[0].x) {
			pos_.x = dataBounceCutter.bouncePos[0].x;
			moveVec_.x *= -1;

			bounced = true;
		}
		if (pos_.x > dataBounceCutter.bouncePos[1].x) {
			pos_.x = dataBounceCutter.bouncePos[1].x;
			moveVec_.x *= -1;

			bounced = true;
		}
		if (pos_.y < dataBounceCutter.bouncePos[0].y) {
			pos_.y = dataBounceCutter.bouncePos[0].y;
			moveVec_.y *= -1;

			bounced = true;
		}
		if (pos_.y > dataBounceCutter.bouncePos[1].y) {
			pos_.y = dataBounceCutter.bouncePos[1].y;
			moveVec_.y *= -1;

			bounced = true;
		}

		if (bounced) {
			bounceCount_++;

			//衝突SE
			PlaySe(SeType::ReflectGyro);

			ShakeCamera(dataBounceCutter.shakeCameraPow, dataBounceCutter.shakeCameraTime);
			StartVibration(dataBounceCutter.shakeGamepadPow, dataBounceCutter.shakeCameraTime);
		}

	}


	//回転処理
	rotateTheta_ += dataBounceCutter.rotateSpeed;

	//SE
	if (!CheckIsPlayingSe(SeType::FlyCutter)) {
		PlaySe(SeType::FlyCutter);
	}

	//残像
	CreateEnemyAfterimage(pos_, texture_, size_, rotateTheta_, false);
}

void BounceCutter::BreakItSelf(void) {
	if (bounceCount_ < dataBounceCutter.bounceMax) return;

	//画面外に出ていたら
	if ((pos_.x < dataBounceCutter.bouncePos[0].x || pos_.x > dataBounceCutter.bouncePos[1].x)
		|| (pos_.y < dataBounceCutter.bouncePos[0].y || pos_.y > dataBounceCutter.bouncePos[1].y)) {

		breakTimer_.CountUp();
		if (breakTimer_.IsReady()) {
			isShoot_ = false;
		}
	}

}

void BounceCutter::Draw(void) {
	DrawTextureAsObj(texture_, pos_, size_, rotateTheta_, false);

}

bool BounceCutter::GetIsShoot(void) const {
	return isShoot_;
}


#pragma endregion

#pragma region 関数: ExplosionBulletSight

void ExplosionBulletSight::Init(void) {
	isShoot_ = false;
	pos_ = {};
	playSearchSeTimer_.Reset();

	texture_ = GetTexture(TextureType::BossForm4WarnSign);
}

void ExplosionBulletSight::Update(void) {
	if (!isShoot_) return;

	Vector2 targetPos = GetPlayerDamageTargetStage4(pos_);

	Vector2 diff = { targetPos.x - pos_.x, targetPos.y - pos_.y };
	float disTotal = sqrtf(diff.x * diff.x + diff.y * diff.y);

	if (disTotal <= moveSpeedMin_) {
		pos_ = targetPos;

	}
	else {
		float speed = disTotal * speedFactor_;
		speed = std::clamp(speed, moveSpeedMin_, moveSpeedMax_);


		pos_.x += (diff.x / disTotal) * speed;
		pos_.y += (diff.y / disTotal) * speed;
	}

#pragma region SE

	playSearchSeTimer_.CountUp();
	if (playSearchSeTimer_.IsReady()) {
		playSearchSeTimer_.Reset();
		PlaySe(SeType::SearchAlarm);
	}

#pragma endregion
}

void ExplosionBulletSight::Draw(void) {
	if (!isShoot_) return;

	DrawTextureAsObj(texture_, pos_, size_, 0.0f, false);
}

void ExplosionBulletSight::Trigger(bool enable, Vector2 pos) {
	isShoot_ = enable;
	pos_ = pos;
}

/// <summary>
/// ExplosionBulletSightの起動処理
/// </summary>
/// <param name="enable"></param>
/// <param name="pos"></param>
void TriggerExplosionBulletSight(bool enable, Vector2 pos) {
	explosionBulletSight.Trigger(enable, pos);
}

#pragma endregion

#pragma region 関数: ExplosionBullet

static void InitExplosionBullet(void) {
	explosionBullets.clear();
	dataExplosionBullet.texture = GetTexture(TextureType::BossForm4ExplosionBullet);
}

static void UpdateExplosionBullet(void) {
	for (std::size_t i = 0; i < explosionBullets.size();) {
		explosionBullets[i].Update();

		if (!explosionBullets[i].GetIsShoot()) {
			explosionBullets.erase(explosionBullets.begin() + i);

			continue;
		}

		i++;
	}
}

static void DrawExplosionBullet(void) {
	for (std::size_t i = 0; i < explosionBullets.size();) {
		explosionBullets[i].Draw();

		i++;
	}
}

/// <summary>
/// ExplosionBulletの射出処理
/// </summary>
/// <param name="shootPos">射撃座標</param>
void ShootExplosionBullet(Vector2 shootPos) {
	explosionBullets.emplace_back(shootPos, explosionBulletSight.GetPos());

	PlaySe(SeType::ShootObj);
}

ExplosionBullet::ExplosionBullet(Vector2 pos, Vector2 target) {
	isShoot_ = true;

	pos_ = pos;

	targetPos_ = target;
	texture_ = dataExplosionBullet.texture;
}

void ExplosionBullet::Update(void) {
	Vector2 diff = { targetPos_.x - pos_.x, targetPos_.y - pos_.y };
	float disTotal = sqrtf(diff.x * diff.x + diff.y * diff.y);

	//たどり着いたら爆発させる
	if (disTotal <= dataExplosionBullet.moveSpeed) {
		pos_ = targetPos_;

		CreateExplosionEffect(pos_, TypeDrawEffect::Obj);

		//ダメージ判定
		TryDamagePlayerStage4(pos_, dataExplosionBullet.hitRadius, Stage4::ExplosionBulletDamage());

		//振動
		ShakeCamera(dataExplosionBullet.shakeCameraPow, dataExplosionBullet.shakeCameraTime);
		StartVibration(dataExplosionBullet.shakeGamepadPow, dataExplosionBullet.shakeCameraTime);

		isShoot_ = false;
	}
	else {
		pos_.x += (diff.x / disTotal) * dataExplosionBullet.moveSpeed;
		pos_.y += (diff.y / disTotal) * dataExplosionBullet.moveSpeed;
	}

	UpdateAnimation(texture_);
}

void ExplosionBullet::Draw(void) {
	Vector2 diff = { targetPos_.x - pos_.x, targetPos_.y - pos_.y };
	float angle = atan2f(diff.y, diff.x);

	DrawTextureAsObj(texture_, pos_, dataExplosionBullet.size, angle, false);

	//爆発予告の表示
	DrawHitCircle(targetPos_, dataExplosionBullet.hitRadius, RED, true);
}

#pragma endregion

#pragma region 関数: NapalmBullet

static void InitNapalmBullet(void) {
	napalmBullets.clear();

	dataNapalmBullet.texture = GetTexture(TextureType::BossForm4NapalmBullet);
}

static void UpdateNapalmBullet(void) {
	for (std::size_t i = 0; i < napalmBullets.size();) {
		napalmBullets[i].Move();

		if (!napalmBullets[i].GetIsShoot()) {
			napalmBullets.erase(napalmBullets.begin() + i);
			continue;
		}

		i++;
	}
}

static void DrawNapalmBullet(void) {
	for (std::size_t i = 0; i < napalmBullets.size();) {
		napalmBullets[i].Draw();

		i++;
	}
}

/// <summary>
/// ナパーム弾の発射処理
/// </summary>
/// <param name="shootPos">生成座標</param>
/// <param name="shootTheta">射撃方向</param>
void ShootNapalmBullet(Vector2 shootPos, float shootTheta) {
	napalmBullets.push_back(NapalmBullet(shootPos, shootTheta));

	PlaySe(SeType::ShootObj);
}

NapalmBullet::NapalmBullet(Vector2 pos, float shootTheta) {
	pos_ = pos;
	shootTheta_ = shootTheta;

	texture_ = dataNapalmBullet.texture;
}

void NapalmBullet::Move(void) {
	pos_.x += cosf(shootTheta_) * dataNapalmBullet.moveSpeed;
	pos_.y += sinf(shootTheta_) * dataNapalmBullet.moveSpeed;

	//Playerとの当たり判定
	TryDamagePlayerStage4(pos_, dataNapalmBullet.hitRadius, Stage4::NapalmBulletDamage());

	//一定時間で炎を生成
	createFlameTimer_.CountUp();
	if (createFlameTimer_.IsReady()) {
		createFlameTimer_.Reset();

		//生成処理
		CreateNapalmFlame(pos_);
	}


	//画面外に出たら削除する
	const Vector2 arenaSize = GetArenaSizeStage4();
	float margin = dataNapalmBullet.size.x * dataNapalmBullet.breakMargin;

	if (pos_.x < -margin || pos_.x > arenaSize.x + margin
		|| pos_.y < -margin || pos_.y > arenaSize.y + margin) {
		isShoot_ = false;
	}

	CreateEnemyAfterimage(pos_, texture_, dataNapalmBullet.size, shootTheta_, false);
	UpdateAnimation(texture_);
}

void NapalmBullet::Draw(void) {
	DrawTextureAsObj(texture_, pos_, dataNapalmBullet.size, shootTheta_, false);

}

#pragma endregion

#pragma region 関数: NapalmFlame

static void InitNapalmFlame(void) {
	napalmFlames.clear();

	dataNapalmFlame.texture = GetTexture(TextureType::BossForm4NapalmFlame);
}

static void UpdateNapalmFlame(void) {
	for (std::size_t i = 0; i < napalmFlames.size();) {
		napalmFlames[i].Update();

		if (!napalmFlames[i].GetIsShoot()) {
			napalmFlames.erase(napalmFlames.begin() + i);
			continue;
		}

		i++;
	}
}

static void DrawNapalmFlame(void) {
	for (std::size_t i = 0; i < napalmFlames.size();) {
		napalmFlames[i].Draw();

		i++;
	}
}

/// <summary>
/// ナパームの炎生成処理
/// </summary>
/// <param name="pos">生成座標</param>
void CreateNapalmFlame(Vector2 pos) {
	napalmFlames.push_back(NapalmFlame(pos));
}

NapalmFlame::NapalmFlame(Vector2 pos) {
	pos_ = pos;
	texture_ = dataNapalmFlame.texture;
}

void NapalmFlame::Update(void) {

#pragma region 拡縮処理

	///一定時間たったら、縮小させて消去
	breakTimer_.CountUp();
	if (breakTimer_.IsReady()) {
		breakTimer_.Reset();

		isExtend_ = false;
	}

	//拡大
	if (isExtend_) {
		easingT_ += dataNapalmFlame.easingSpeed;
		if (easingT_ >= 1.0f) {
			easingT_ = 1.0f;
		}
	}
	//縮小
	else {
		easingT_ -= dataNapalmFlame.easingSpeed;
		if (easingT_ <= 0.0f) {
			easingT_ = 0.0f;
			isShoot_ = false;
		}
	}

	float easedT = CreateEasedT(easingT_, dataNapalmFlame.easingMode);
	size_ = UpdateValueByEasing(dataNapalmFlame.sizeMin, dataNapalmFlame.sizeMax, easedT);
	hitRadius_ = UpdateValueByEasing(dataNapalmFlame.hitRadiusMin, dataNapalmFlame.hitRadiusMax, easedT);

#pragma endregion

	//当たり判定
	TryDamagePlayerStage4(pos_, hitRadius_, Stage4::NapalmFlameDamage());

	CreateEnemyAfterimage(pos_, texture_, size_, 0.0f, false);
	UpdateAnimation(texture_);
}

void NapalmFlame::Draw(void) {
	DrawTextureAsObj(texture_, pos_, size_, 0.0f, false);

	DrawHitCircle(pos_, hitRadius_, RED, true);
}

#pragma endregion

#pragma region 関数: BounceCutter

static void InitBounceCutterForm4(void) {
	dataBounceCutterForm4.texture = GetTexture(TextureType::BossForm4Cutter);

	Vector2 arenaSize = GetArenaSizeStage4();
	dataBounceCutterForm4.bouncePos[1] = { arenaSize.x - dataBounceCutterForm4.size.x / 2, arenaSize.y - dataBounceCutterForm4.size.y / 2 };

	bounceCutterForm4s.clear();
}

static void UpdateBounceCutterForm4(void) {
	for (std::size_t i = 0; i < bounceCutterForm4s.size();) {
		bounceCutterForm4s[i].Update();

		if (!bounceCutterForm4s[i].GetIsShoot()) {
			bounceCutterForm4s.erase(bounceCutterForm4s.begin() + i);

			continue;
		}

		i++;
	}
}

static void DrawBounceCutterForm4(void) {
	for (std::size_t i = 0; i < bounceCutterForm4s.size();) {
		bounceCutterForm4s[i].Draw();

		i++;
	}
}

/// <summary>
/// 反射カッターの射撃処理
/// </summary>
/// <param name="pos">射撃座標</param>
/// <param name="velocity">射撃方向</param>
void ShootBounceCutterForm4(Vector2 pos, Vector2 velocity) {
	bounceCutterForm4s.push_back(BounceCutterForm4(pos, velocity));
}

BounceCutterForm4::BounceCutterForm4(Vector2 pos, Vector2 velocity) {
	pos_ = pos;
	moveVec_ = velocity;

	texture_ = dataBounceCutterForm4.texture;
}

void BounceCutterForm4::Update(void) {
	Move();
	BreakItSelf();
}

void BounceCutterForm4::Move(void) {
	//移動処理

	Vector2 vec = moveVec_;
	float vecLength = sqrtf(vec.x * vec.x + vec.y * vec.y);
	if (vecLength != 0.0f) {
		vec.x /= vecLength;
		vec.y /= vecLength;
	}

	const float moveSpeed = Stage4::CutterSpeed();
	pos_.x += vec.x * moveSpeed;
	pos_.y += vec.y * moveSpeed;

	//反射処理
	if (bounceCount_ < dataBounceCutterForm4.bounceMax) {

		bool bounced = false;

		if (pos_.x < dataBounceCutterForm4.bouncePos[0].x) {
			pos_.x = dataBounceCutterForm4.bouncePos[0].x;
			moveVec_.x *= -1;

			bounced = true;
		}
		if (pos_.x > dataBounceCutterForm4.bouncePos[1].x) {
			pos_.x = dataBounceCutterForm4.bouncePos[1].x;
			moveVec_.x *= -1;

			bounced = true;
		}
		if (pos_.y < dataBounceCutterForm4.bouncePos[0].y) {
			pos_.y = dataBounceCutterForm4.bouncePos[0].y;
			moveVec_.y *= -1;

			bounced = true;
		}
		if (pos_.y > dataBounceCutterForm4.bouncePos[1].y) {
			pos_.y = dataBounceCutterForm4.bouncePos[1].y;
			moveVec_.y *= -1;

			bounced = true;
		}

		if (bounced) {
			bounceCount_++;

			//衝突SE
			PlaySe(SeType::ReflectGyro);

			ShakeCamera(dataBounceCutterForm4.shakeCameraPow, dataBounceCutterForm4.shakeCameraTime);
			StartVibration(dataBounceCutterForm4.shakeGamepadPow, dataBounceCutterForm4.shakeCameraTime);
		}

	}


	//回転処理
	rotateTheta_ += dataBounceCutterForm4.rotateSpeed;

	//SE
	if (!CheckIsPlayingSe(SeType::FlyCutter)) {
		PlaySe(SeType::FlyCutter);
	}

	//残像
	CreateEnemyAfterimage(pos_, texture_, dataBounceCutterForm4.size, rotateTheta_, false);

#pragma region 当たり判定

	TryDamagePlayerStage4(pos_, dataBounceCutterForm4.hitRadius, Stage4::CutterDamage());

#pragma endregion

}

void BounceCutterForm4::BreakItSelf(void) {
	if (bounceCount_ < dataBounceCutterForm4.bounceMax) return;

	//画面外に出ていたら
	if ((pos_.x < dataBounceCutterForm4.bouncePos[0].x || pos_.x > dataBounceCutterForm4.bouncePos[1].x)
		|| (pos_.y < dataBounceCutterForm4.bouncePos[0].y || pos_.y > dataBounceCutterForm4.bouncePos[1].y)) {

		breakTimer_.CountUp();
		if (breakTimer_.IsReady()) {
			isShoot_ = false;
		}
	}

}

void BounceCutterForm4::Draw(void) {
	DrawTextureAsObj(texture_, pos_, dataBounceCutterForm4.size, rotateTheta_, false);

}

bool BounceCutterForm4::GetIsShoot(void) const {
	return isShoot_;
}


#pragma endregion