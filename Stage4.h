#pragma once

#include "Vector2.h"

class PortalPlayer;
namespace Stage4 {
    void Init();
    void Update();
    void Draw();
    bool SaveTuning();
    bool LoadTuning();
    PortalPlayer& GetPlayer();
    int GetBossHp();
    int GetBossMaxHp();
    int& PlayerMaxHpSetting();
    float CutterSpeed();
    int NapalmFlameDamage();
    int NapalmBulletDamage();
    int ExplosionBulletDamage();
    int CutterDamage();
#ifdef USE_IMGUI
    void DrawMovementPanel();
    void DrawAttackPanel();
    void DrawScrewPanel();
#endif
    bool IsEnding();
    void StartEndingTalk();
}

Vector2 GetPlayerDamageTargetStage4(Vector2 origin);
Vector2 GetArenaSizeStage4(void);
bool TryDamagePlayerStage4(Vector2 attackPos, float attackRadius, int damageAmount);