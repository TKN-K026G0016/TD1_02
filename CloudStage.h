#pragma once
class PortalPlayer;
void InitCloudStage();
void UpdateCloudStage();
void DrawCloudStage();
bool IsCloudStageEnded();   // 撃破後のフェードアウトが終わったらtrue
int CloudBossHp();
float CloudBossHpRate();   // 巻いて削れた分も含めた残り割合(0〜1)。HPゲージ用
int CloudBossMaxHp();
PortalPlayer& GetCloudPlayer();
bool LoadCloudTuning();
bool SaveCloudTuning();
#ifdef USE_IMGUI
void DrawCloudAttackPanel();
void DrawCloudMovementPanel();
#endif
