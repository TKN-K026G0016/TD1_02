#pragma once

#include "Vector2.h"

void InitPlayUi(void);
void UpdatePlayUi(void);
void DrawPlayUi(void);

void TriggerBossHpGaugeFocus(bool enable);

void TriggerFinishRushGuide(Vector2 pos);
void BreakFinishRushGuide(void);