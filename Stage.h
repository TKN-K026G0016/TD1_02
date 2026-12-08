#pragma once
#include "Vector2.h"

void InitStage(void);
void UpdateStage(void);
void DrawStage(void);

// イベント(会話・撃破後演出)中はtrue。ポーズに入る処理はこれがtrueの間は無視する
bool BlocksPause(void);

// 今いるボス部屋を最初からやり直す(ゲームオーバーの「コンティニュー」用)
void RetryStage(void);

Vector2 GetGravityScale(void);