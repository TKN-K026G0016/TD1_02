#include "GameViewport.h"
#include "RoundIntro.h"
#include "Se.h"
#include "Bgm.h"
#include "Camera.h"
#include <Novice.h>
#include <cmath>

namespace {
    // 演出の位置と大きさ
    constexpr float kIntroX = 640.0f;
    constexpr float kIntroY = 300.0f;
    constexpr float kIntroScale = 1.0f;
    constexpr float kIntroTilt = -0.07f;

    constexpr int kRoundOut = 78;   // ROUNDがはける
    constexpr int kFightIn = 86;    // FIGHTが入る
    constexpr int kFightOut = 132;  // 全体がはける
    constexpr int kIntroEnd = 150;  // 終了

    //カラーコード（ここ差し替えたら色変わるよ）
    constexpr unsigned int kAccent[4] = { 0xD9EF52, 0x5CD3EC, 0xF06A9C, 0xF1B850 };

    enum SpriteId { kPlate, kPlateColor, kRound, kNum, kOf4, kFight, kPip, kSpriteCount };
    struct Sprite { const char* path; int w, h, cols, tex; };
    Sprite sprites[kSpriteCount] = {
        {"./resources/texture/roundintro/plate.png",       760, 104, 1, -1},
        {"./resources/texture/roundintro/plate_color.png", 760, 104, 1, -1},
        {"./resources/texture/roundintro/round.png",       350, 110, 5, -1},
        {"./resources/texture/roundintro/num.png",         440, 160, 4, -1},
        {"./resources/texture/roundintro/of4.png",         90,  100, 1, -1},
        {"./resources/texture/roundintro/fight.png",       600, 150, 6, -1},
        {"./resources/texture/roundintro/pip.png",         48,  24,  2, -1},
    };

    bool loaded = false;
    bool playing = false;
    int round_ = 0;
    int timer_ = 0;

    unsigned int Col(unsigned int rgb, float alpha) {
        if (alpha < 0.0f) alpha = 0.0f;
        if (alpha > 1.0f) alpha = 1.0f;
        return (rgb << 8) | static_cast<unsigned int>(alpha * 255.0f);
    }

    // 演出の中心を(0,0)とした座標で描く
    void DrawSpr(SpriteId id, int cell, float u, float v, float sx, float sy, unsigned int color) {
        if ((color & 0xFF) == 0 || sx <= 0.0f || sy <= 0.0f) return;
        const Sprite& s = sprites[id];
        if (s.tex < 0) return;
        const int cw = s.w / s.cols;
        const float hw = cw * sx * 0.5f;
        const float hh = s.h * sy * 0.5f;
        const float c = std::cos(kIntroTilt), sn = std::sin(kIntroTilt);
        const float lu[4] = { u - hw, u + hw, u - hw, u + hw };  // 左上 右上 左下 右下
        const float lv[4] = { v - hh, v - hh, v + hh, v + hh };
        int x[4], y[4];
        for (int i = 0; i < 4; i++) {
            x[i] = static_cast<int>(std::floor(kIntroX + (lu[i] * c - lv[i] * sn) * kIntroScale + 0.5f));
            y[i] = static_cast<int>(std::floor(kIntroY + (lu[i] * sn + lv[i] * c) * kIntroScale + 0.5f));
        }
        GameViewport::DrawQuad(x[0], y[0], x[1], y[1], x[2], y[2], x[3], y[3],
            cell * cw, 0, cw, s.h, s.tex, color);
    }

    // start フレームから length フレームかけて 0→1
    float Rate(int t, int start, int length) {
        float r = static_cast<float>(t - start) / static_cast<float>(length);
        return r < 0.0f ? 0.0f : (r > 1.0f ? 1.0f : r);
    }
    float EaseOut(float t) { return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); }
    float EaseOutBack(float t) {
        const float c1 = 1.70158f, c3 = c1 + 1.0f;
        return 1.0f + c3 * (t - 1.0f) * (t - 1.0f) * (t - 1.0f) + c1 * (t - 1.0f) * (t - 1.0f);
    }
}

namespace RoundIntro {

    void Load() {
        if (loaded) return;
        loaded = true;
        for (auto& s : sprites) s.tex = Novice::LoadTexture(s.path);
    }

    void Start(int round) {
        Load();
        if (round < 0) round = 0;
        if (round > 3) round = 3;
        round_ = round;
        timer_ = 0;
        playing = true;
        HoldCameraNeutral(true);   // 演出中のカメラは等倍・中央に固定

        PlaySe(SeType::Ready);
    }

    void Stop() { playing = false; HoldCameraNeutral(false); }

    void Update() {
        if (!playing) return;

        if (timer_ == kFightIn) {
            PlaySe(SeType::Go);
        }

        if (++timer_ >= kIntroEnd) {
            playing = false;
            HoldCameraNeutral(false);
            BlendCameraToGoal(45);   // 演出が終わったら、プレイ画面の倍率へなめらかに移る
            PlayBgmFade(BgmType::Stage);   // ラウンド開始演出が終わったらBGM(同じ曲が流れていれば何もしない)
        }
    }

    bool IsPlaying() { return playing; }

    void Draw() {
        if (!playing) return;
        const int t = timer_;
        const int round = round_;
        const unsigned int accent = kAccent[round];
        const unsigned int ink = 0x0E0F18;

        // 最後にすーっと消える(消えながら左へ流れる)
        const float fade = Rate(t, kFightOut, kIntroEnd - kFightOut);
        const float alpha = 1.0f - fade;
        const float exitU = -fade * 200.0f;

        //帯 右からカットイン
        const float slideColor = (1.0f - EaseOut(Rate(t, 0, 22))) * 1200.0f;
        const float slideWhite = (1.0f - EaseOut(Rate(t, 4, 22))) * 1200.0f;
        DrawSpr(kPlateColor, 0, slideColor - 16.0f + exitU, 12.0f, 1.0f, 1.0f, Col(accent, alpha));
        if (t >= 4) DrawSpr(kPlate, 0, slideWhite + exitU, 0.0f, 1.0f, 1.0f, Col(0xFFFFFF, alpha));

        // FIGHTのときは帯が差し色に切り替わる(右から塗り替える)
        const float wipe = EaseOut(Rate(t, kFightIn - 4, 16));
        if (wipe > 0.0f)
            DrawSpr(kPlateColor, 0, (1.0f - wipe) * 500.0f + exitU, 0.0f, 1.0f, 1.0f, Col(accent, alpha));

        if (t < kFightIn) {
            // 全部まとめて左へ流す量
            const float gone = Rate(t, kRoundOut, 8);
            const float goneU = -gone * 400.0f;
            const float goneA = 1.0f - gone;
            // ずっとゆっくり左へ流れ続ける量
            const float drift = (t - 40) * -0.15f;

            // ROUND を1文字ずつ
            for (int i = 0; i < 5; i++) {
                const int start = 8 + i * 2;
                if (t < start) continue;
                const float in = EaseOut(Rate(t, start, 18));
                const float u = -215.0f + i * 54.0f + (1.0f - in) * 500.0f + goneU + drift;
                const float a = Rate(t, start, 6) * goneA;
                DrawSpr(kRound, i, u, 0.0f, 1.0f, 1.0f, Col(0xFFFFFF, a));
            }
            // 数字
            if (t >= 22) {
                const float in = EaseOutBack(Rate(t, 22, 16));
                const float u = 108.0f + (1.0f - in) * 300.0f + goneU + drift;
                const float a = Rate(t, 22, 6) * goneA;
                DrawSpr(kNum, round, u + 6.0f, 0.0f, 1.0f, 1.0f, Col(accent, a));
                DrawSpr(kNum, round, u, -5.0f, 1.0f, 1.0f, Col(0xFFFFFF, a));
            }
            // /4
            if (t >= 28) {
                const float in = EaseOut(Rate(t, 28, 18));
                const float u = 188.0f + (1.0f - in) * 300.0f + goneU + drift;
                DrawSpr(kOf4, 0, u, 13.0f, 1.0f, 1.0f, Col(accent, Rate(t, 28, 6) * goneA));
            }
            // ラウンドの進み具合
            for (int i = 0; i < 4; i++) {
                const float s = EaseOutBack(Rate(t, 32 + i * 3, 10));
                const float u = 252.0f + i * 25.0f + goneU;
                DrawSpr(kPip, (i <= round) ? 1 : 0, u, -28.0f, s, s, Col((i == round) ? accent : 0xFFFFFF, goneA));
            }
        }

        //FIGHT!
        const float charU[6] = { -134.0f, -85.0f, -34.0f, 34.0f, 97.0f, 146.0f };
        const float spread = Rate(t, kFightIn + 12, 36);
        for (int i = 0; i < 6; i++) {
            const int start = kFightIn + i;
            if (t < start) continue;
            const float r = Rate(t, start, 12);
            const float u = charU[i] * (1.0f + spread * 0.07f) + (1.0f - EaseOutBack(r)) * 160.0f + exitU;
            const float s = 1.0f + (1.0f - EaseOut(r)) * 0.45f;
            const float a = Rate(t, start, 5) * alpha;
            DrawSpr(kFight, i, u + 5.0f, 1.0f, s, s, Col(0xFFFFFF, a));
            DrawSpr(kFight, i, u, -3.0f, s, s, Col(ink, a));
        }
    }

} // namespace RoundIntro
