#pragma once
class PortalPlayer;
void InitCloudStage();
void UpdateCloudStage();
void DrawCloudStage();
bool IsCloudStageEnded();   // 撃破後のフェードアウトが終わったらtrue
int CloudBossHp();
int CloudBossMaxHp();
PortalPlayer& GetCloudPlayer();
bool LoadCloudTuning();
bool SaveCloudTuning();
#ifdef USE_IMGUI
void DrawCloudAttackPanel();
void DrawCloudMovementPanel();
#endif
