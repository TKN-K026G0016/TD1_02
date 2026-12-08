#pragma once

#include "Vector2.h"

void InitPlayUi(void);
void UpdatePlayUi(void);
void DrawPlayUi(void);
void DrawPlayUiAsBackground(void);

void TriggerBossHpGaugeFocus(bool enable);

void TriggerFinishRushGuide(Vector2 pos);
void BreakFinishRushGuide(void);


void TriggerPeelOffGuide(int index, bool enable);
void SetPeelOffGuidePos(int index, Vector2 pos);
void SetPeelOffGuideRadius(int index, float radius);