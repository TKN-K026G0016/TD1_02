#pragma once
#include "Vector2.h"
#include <span>

#include <algorithm>
#include <vector>

void InitBossArms(void);
void UpdateBossArms(void);
void DrawBossArms(void);

void ShootBounceCutter(Vector2 pos, Vector2 velocity);
int TryHitBounceCutter(std::span<const Vector2> playerPositions, float playerRadius, Vector2* hitSource = nullptr);

void TriggerExplosionBulletSight(bool enable, Vector2 pos);
void ShootExplosionBullet(Vector2 shootPos);

void CreateNapalmFlame(Vector2 pos);
void ShootNapalmBullet(Vector2 shootPos, float shootTheta);

void ShootBounceCutterForm4(Vector2 pos, Vector2 velocity);

// フォーム4の武装。ネジの所属パーツ番号と同じ順番。
enum class Form4Weapon { Napalm, RapidCannon, Cutter, ExplosionArm };
void ClearForm4Projectiles(Form4Weapon weapon);
