#pragma once
#include "Vector2.h"
#include <functional>
#include <string>
#include <vector>

namespace Cutscene {

enum class Speaker { Player, Black, Voice };
enum class Ease { Linear, In, Out, InOut, OutBack };
float Apply(Ease e, float t);

// 入力
void ResetInput();      // シーン開始時に1回。押しっぱなしのキーを「押した」扱いにしない
void PollInput();       // 1フレームに1回
bool ConsumePress();    // このフレームの「押した」を1度だけ返す
bool Held();
bool Fast();            // 長押しで高速モード

//話者の位置(画面座標)。Story側が毎フレーム更新する
struct Anchors {
    Vector2 player = { 640.0f, 360.0f };  // 主人公の中心
    Vector2 black = { 900.0f, 300.0f };   // 黒丸の中心
    Vector2 voice = { 640.0f, 150.0f };   // 画面外の声: 窓の中心
};
extern Anchors anchors;

//セリフ表
struct LineMeta {
    int w = 400, h = 72;
    Speaker who = Speaker::Player;
    float scale = 1.0f;   // 表示倍率
};
void LoadLineTable(const char* path);
bool GetPngSize(const char* path, int& w, int& h);   // PNGの実寸(読めなければfalse)
void SetSkipping(bool on);   // trueの間、会話は即閉じる(イベントスキップ用)
bool IsSkipping();
const LineMeta& GetLineMeta(const std::string& key);

// 会話ウィンドウ
void BubbleReset();
void BubbleOpen(int tex, const std::string& key, const LineMeta& meta, bool useOverride, Vector2 overrideAnchor);
bool BubbleUpdate();    // 閉じ終わったらtrue
bool BubbleFullyShown();    // セリフが最後まで表示された状態ならtrue
void BubbleRequestClose();   // 時間経過で自動的に閉じる時に呼ぶ(開いていれば閉じ始める)
void BubbleDraw();
bool BubbleActive();

// 共通描画 
void LoadCommon();
void DrawTex(int tex, Vector2 center, float w, float h, float rot,
    int sx, int sy, int sw, int sh, unsigned int color, bool flipX, unsigned int fallback);
void DrawCurtain(float amount);                
void DrawBlinds(float amount);                 
void DrawFade(unsigned int rgb, float alpha);
void DrawEventHint();   // 早送り・スキップ案内
void DrawTentacle(Vector2 a, Vector2 b, unsigned int tint, float time, float widthRate = 1.0f, bool coil = false);

// シーケンス
struct Step {
    std::function<void(Step&)> begin;
    std::function<bool(Step&)> update;
    float f0 = 0.0f;
    int t = 0;
};

class Sequence {
public:
    Sequence() = default;
    Sequence(const Sequence&) = delete;
    Sequence& operator=(const Sequence&) = delete;

    Sequence& Do(std::function<void()> fn);
    Sequence& Wait(int frames);
    Sequence& WaitFor(std::function<bool()> cond);
    Sequence& Frames(int frames, std::function<void(float k)> fn, Ease e = Ease::Linear);
    Sequence& Tween(float* value, float to, int frames, Ease e = Ease::InOut);
    Sequence& Say(const char* key);                          // 話者と位置はlines.tsv/Anchorsから
    Sequence& SayAt(const char* key, Vector2 anchor);        // 位置を直接指定
    Sequence& OnFinish(std::function<void()> fn);

    void Clear();
    void LoadTextures();   // Say()で使うセリフ画像を、ここでまとめて読み込む
    void Start();
    void Tick();
    bool IsRunning() const { return running_; }
    bool IsFinished() const { return finished_; }

private:
    struct Line { std::string key; int tex = -1; int w = 0, h = 0; };
    Sequence& SayImpl(const char* key, bool over, Vector2 anchor);
    int LineIndex(const char* key);

    std::vector<Step> steps_;
    std::vector<Line> lines_;
    std::function<void()> onFinish_;
    size_t index_ = 0;
    bool started_ = false, running_ = false, finished_ = false;
};

} // namespace Cutscene
