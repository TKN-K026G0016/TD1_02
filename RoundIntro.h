#pragma once
// ステージ開始前の「ROUND n/4 → FIGHT!」演出。
namespace RoundIntro {
    void Load();             // 画像読み込み(最初の1回だけ実行される)
    void Start(int round);   // round は 0～3(ステージ1～4)
    void Stop();             // 演出を途中で止める(やり直し時など)
    void Update();           // 演出中のみ進む(ポーズ中は呼ばれないので止まる)
    void Draw();             // 一番手前に描く
    bool IsPlaying();
}
