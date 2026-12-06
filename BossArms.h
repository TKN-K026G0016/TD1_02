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
int TryHitExplosionBullet(std::span<const Vector2> playerPositions, float playerRadius, Vector2* hitSource);
