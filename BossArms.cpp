#include "BossArms.h"

#include "Effect.h"
#include "Input.h"
#include "Se.h"
#include "Camera.h"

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

#pragma region 宣言: 関数

static void InitBounceCutter(void);
static void UpdateBounceCutter(void);
static void DrawBounceCutter(void);

#pragma endregion

void InitBossArms(void) {
	InitBounceCutter();
}

void UpdateBossArms(void) {
	UpdateBounceCutter();
}

void DrawBossArms(void) {
	DrawBounceCutter();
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

	DrawHitCircle(pos_, dataBounceCutter.hitRadius, RED, true);
}

bool BounceCutter::GetIsShoot(void) const {
	return isShoot_;
}


#pragma endregion
