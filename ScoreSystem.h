#pragma once

namespace ScoreSystem {

    // 点数表(ここを書き換えるだけで調整できる)
    constexpr int kScrewLoosen = 500;    // ネジを「緩ませ100%」で外した
    constexpr int kScrewYank   = 1500;   // ネジを「引きはがし」で外した(こちらが高い)
    constexpr int kStakeYank   = 300;    // 背景のGP(杭)を引き抜いた
    constexpr int kCoreHit     = 300;    // コアへ1ヒット
    constexpr int kStageClear  = 2000;   // ステージ1〜3クリア
    constexpr int kFinalClear  = 3000;   // ボス4撃破
    constexpr int kRushHit     = 100;    // ラッシュの1ヒット
    constexpr int kRushChunk   = 500;    // ポップアップの表示間隔
    // ボス3専用
    constexpr int kSunBreak    = 1000;   // 太陽破壊
    constexpr int kReelPerFull = 1600;   // 巻き取り量に応じた加点
    constexpr int kReelChunk   = 100;    // ポップアップの表示間隔

    // リザルトのボーナス
    constexpr int kBonusCount = 5;
    constexpr int kBonusValue[kBonusCount] = { 9000, 5000, 5000, 5000, 5000 };
    // 0:ノーダメージ 1:スピードクリア 2:引きはがし名人 3:コンティニューなし 4:HPキープ
    constexpr int kSpeedClearFrames = 60 * 60 * 8;  // 合計8分以内
    constexpr int kYankMasterCount  = 8;            // 引きはがし8回以上
    constexpr int kHpKeepPercent    = 50;           // 残りHPが50%以上

    // メダルが変わる点数(銅 / 銀 / 金 / プラチナ)
    constexpr int kSilver   = 60000;
    constexpr int kGold     = 90000;
    constexpr int kPlatinum = 110000;

    struct ResultData {
        int baseScore = 0;                 // ボーナス前の合計
        int bonusGet[kBonusCount] = {};    // 1=獲得
        int finalScore = 0;
        int medal = 0;                     // 0銅 1銀 2金 3プラチナ
        int yankCount = 0;
        int loosenCount = 0;
        int battleFrames = 0;
    };

    // 進行
    void ResetRun();                 // タイトルから入り直す時(InitStage)
    void BeginStage(int stageId);    // ステージ開始時。コンティニューなら開始時点の点数へ戻す
    void Tick();                     // 毎フレーム(戦闘中)。演出タイマーと戦闘時間を進める

    //加算
    void NotePeelKind(bool yank);                 // PortalArena が剥がし方を記録する
    void OnScrewPeeled(float wx, float wy);       // ネジが実際に剥がれた時。記録した方法で加点
    void AddWorld(int points, float wx, float wy, bool big = false);
    void AddScreen(int points, float sx, float sy, bool big = false);
    void AddRush(int points, float wx, float wy);          // ラッシュ専用。点数は即加算、ポップアップはkRushChunkごとに1つだけ
    void AddReel(float loosenDelta, float wx, float wy);   // 雲・太陽を巻いている間、巻いた量に応じて連続加点(ラッシュ加点)
    void OnStageCleared(int stageId);             // ステージ1〜3クリア時に1回
    void OnFinalClear(int hp, int maxHp);         // ボス4撃破時に1回
    void OnPlayerDamaged();                       // 被弾時

    // 取得
    int Total();
    ResultData BuildResult();

    // 描画
    void LoadTextures();
    void SetHudVisible(bool visible);
    void SetHudEvent(bool onEvent);   // 演出中はtrue。左上の合計をフェードアウトする
    void DrawPopups();               // DrawStage の最後で呼ぶ
    void DrawHud();                  // 右上の合計
    int  MedalFor(int score);
    void DrawNumber(int value, float cx, float cy, float scale, int row, int alpha = 255);
    float NumberWidth(int value, float scale);
}
