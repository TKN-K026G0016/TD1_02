#pragma once
#include "PortalPlayer.h"
#include "PeelEditorSettings.h"
#include "BossBattleSettings.h"
#include "Stage2Gimmicks.h"
#include "ArmorTensionSystem.h"
#include "Texture.h"

// 第1ステージ：画面固定の回避アリーナ。
// ワイヤーで「高い出口に登る」のではなく「突進の攻撃ラインから脱出」する。
// 杭を増やしたい場合はエディターのボス戦タブから変更。
class PortalArena {
public:
    void Initialize();
    static constexpr int kForm4AnchorCount = 16;
    void ConfigureForm4(const Vector2* anchors);
    void RemoveForm4Grip(int index);
    bool IsForm4GripAvailable(int index) const { return form4_ && MovingGpAvailable(index); }
    // エディターが配置した杭をゲームに反映する。リロード時も使用。
    void SetBattleSettings(const BossBattleSettings& settings);
    void SetCoasterStage(bool active);
    void SetBossOutsideScreen(bool outside) { bossOutsideScreen_ = outside; }
    void UpdateStage2(Vector2 bossPosition, int bossHp, int bossMaxHp, int specialMode, int specialFrame);
    int Stage2HitPlayer(Vector2 player, Vector2* source);
    bool Stage2CounterReady() const { return stage2_.CanCounter() && stage2_.Loosen() >= 100.0f; }
    bool ConsumeStage2Counter() { return stage2_.ConsumeLoosen(); }
    float GetScrewLoose(int index) const { return armorTension_.Loosen(index); }
    float GetPartLoosen(int index) const { return armorTension_.Loosen(index); }
    void NotifyArmorPeeled(int index) { armorTension_.OnPartPeeled(index); }
    bool Update(); // Rでリスタートするとtrue
    void Draw() const; // 従来の描画（他の画面で使用する場合の互換用）
    void DrawWorld() const; // 背景・床・グリップポイントだけ
    void DrawPlayer() const; // プレイヤーと触手だけ
    void DrawHUD() const;
    const Vector2& GetPlayerPosition() const { return player_.GetPosition(); }
    void TestStage2Missile() { stage2_.TestMissile(); }
    void TestStage2Cutter() { stage2_.TestCutter(); }
    int MostLooseScrew(float* loosenValue = nullptr) const;
    void TightenScrew(int index, float perFrame);
    Vector2 GetScrewWorldPosition(int index) const;
    bool ScrewExists(int index) const;
    PortalPlayer& GetPlayer() { return player_; }
    // 【連打】右スティックの弾き直し/キーボードJの押し直しをそのまま流用。
    bool ConsumeMashPulse() { const bool b = mashPulse_; mashPulse_ = false; return b; }

    const PortalPlayer& GetPlayer() const { return player_; }
    // 【外装の取っ掛かり】ボスに付けた3点。通常の杭とは別のターゲット。
    // enabled=falseの板は入力候補に入れず、描画もしない。
    void SetBossArmorTargets(const Vector2 points[BossBattleSettings::kArmorHooks], const bool enabled[BossBattleSettings::kArmorHooks]);
    // ジェット4・パイプ・目。ボスが動くたび位置を更新する。
    static constexpr int kExtraBossPoints = 6;
    void SetCustomScrew(int target, Vector2 p, bool enabled) { if (PeelEditor::CustomTarget(target)) { customPoints_[target - PeelEditor::kCustomFirst] = p;customEnabled_[target - PeelEditor::kCustomFirst] = enabled; } }
    void DrawCustomScrews() const;
    void SetBossExtraTargets(const Vector2 points[kExtraBossPoints], const bool enabled[kExtraBossPoints]);

    float GetScrewRequiredTension(int partIndex) const {
        return armorTension_.RequiredTension(partIndex);
    }

private:
    int ActiveAnchorCount() const;
    Vector2 AnchorPosition(int index) const;
    int CollectSceneGrips(Vector2* grips, int capacity) const;
    int BuildGripTargets(Vector2* points, int anchorCount) const;

#pragma region テクスチャ
    Texture bgForm1Texture;
    Texture bg1Form2Texture;
    Texture bg2Form2Texture;
    Texture bg3Form2Texture;

#pragma endregion

    // 【混雑解消】4個→3個。両端＋中央上で、それぞれ離れた回避ルートを作る。
    static constexpr int kMaxAnchors = BossBattleSettings::kMaxAnchors;
    int anchorCount_ = 6;
    PortalInput input_;
    PortalPlayer player_;
    // 【回避用杭】上方向に登るのではなく、突進から逃げる複数の選択肢。
    // 地上から届きやすい左寄りと、連続グラップルしやすい右寄りに配置。
    Vector2 anchors_[kMaxAnchors] = { {155,320},{450,530},{780,360},{1090,530},{270,590},{1180,300} };
    bool form4_ = false;
    bool removedForm4_[kMaxAnchors] = {};
    bool coasterStage_ = false;
    bool bossOutsideScreen_ = false;
    bool connected_ = false;
    bool mashPulse_ = false;
    bool armorPointEnabled_[BossBattleSettings::kArmorHooks] = {};
    Vector2 armorPoints_[BossBattleSettings::kArmorHooks] = {};
    bool extraPointEnabled_[kExtraBossPoints] = {};
    Vector2 extraPoints_[kExtraBossPoints] = {};
    Vector2 customPoints_[PeelEditor::kTargetCount - PeelEditor::kCustomFirst]{};
    bool customEnabled_[PeelEditor::kTargetCount - PeelEditor::kCustomFirst]{};
    int frame_ = 0;
    // 第2ステージの流れる背景GP：引き抜かれたものは600F後に再出現。
    // ボスのネジGPはこの配列で管理しない。
    int movingGpRespawnAt_[kMaxAnchors] = {};
    bool MovingGpAvailable(int index) const {
        if (form4_) return index >= 0 && index < anchorCount_ && anchors_[index].x < 100000.0f && !removedForm4_[index] && frame_ >= movingGpRespawnAt_[index];
        return !coasterStage_ || index < 0 || index >= kMaxAnchors ||
            frame_ >= movingGpRespawnAt_[index];
    }
    Stage2Gimmicks stage2_;
    ArmorTensionSystem armorTension_;
};
