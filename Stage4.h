#pragma once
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
#ifdef USE_IMGUI
    void DrawMovementPanel();
    void DrawAttackPanel();
    void DrawScrewPanel();
#endif
    bool IsEnding();
    void StartEndingTalk();
}
