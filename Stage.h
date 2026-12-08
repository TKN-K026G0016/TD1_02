#pragma once
#include "Vector2.h"

void InitStage(void);
void UpdateStage(void);
void DrawStage(void);

// 今いるボス部屋を最初からやり直す(ゲームオーバーの「コンティニュー」用)
void RetryStage(void);

Vector2 GetGravityScale(void);