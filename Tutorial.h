#pragma once
// ============================================================================
// Tutorial.h - OPの最初に差し込まれるチュートリアル
// Story側は Init() → Update()を毎フレーム → IsFinished()がtrueで次へ、の順で呼ぶ。
// プレイヤー・触手・杭・ネジの挙動は本編(ExactPlayerBattle / ArmorTensionSystem)を使う。
// Draw() は Story の背景の上・カーテンの下に描かれる。
// ============================================================================
namespace Tutorial {
    void Init();
    void Update();
    void Draw();
    bool IsFinished();
}
