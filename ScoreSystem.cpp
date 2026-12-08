#include "GameViewport.h"
//スコア管理とスプライト点数ポップアップ

#include "ScoreSystem.h"
#include "PortalDraw.h"
#include <Novice.h>
#include <cmath>
#include <algorithm>
#include <string>

namespace {
    const char kTexDir[] = "./resources/texture/result/";
    constexpr int   kCellW = 52, kCellH = 64, kSheetW = 572, kSheetH = 320;
    constexpr float kDigitAdv = 36.8f, kCommaAdv = 19.2f;

    constexpr int kStageSlots = 8;     // StageId の値が何番から始まっても入る大きさ
    constexpr int kMaxPopups = 24;
    constexpr int kPopupLife = 72;

    struct Run {
        int score = 0;
        int yankPeels = 0;
        int loosenPeels = 0;
        int damages = 0;
        int continues = 0;
        int battleFrames = 0;
    };
    struct Popup {
        int points = 0;
        float x = 0, y = 0;
        bool screen = false;
        int row = 0;
        float scale = 1.0f;
        int t = -1;               // -1=未使用
    };

    Run run;
    Run runAtStart[kStageSlots];
    bool entered[kStageSlots] = {};
    Popup popups[kMaxPopups];
    int popupNext = 0;
    int digitsTex = -1;
    bool texLoaded = false;
    bool hudVisible = true;
    bool hudEvent = false;      // 演出中
    float hudAlpha = 1.0f;      // 左上の合計の濃さ(演出に入るとフェードアウト)
    float popupAlpha = 1.0f;    // ワールド上の加点表示の濃さ
    bool pendingYank = false;      // PortalArena が記録した直近の剥がし方
    int  pendingFrame = -1000;
    int  tickFrame = 0;
    float shownScore = 0.0f;       // HUDのカウントアップ表示
    float hudPop = 0.0f;
    int  lastHp = 0, lastMaxHp = 0;
    float reelPool = 0.0f;         // 巻き取りで貯まった、まだ表示していない点数
    int rushPool = 0;              // ラッシュで貯まった、まだ表示していない点数

    float EaseOutBack(float t) {
        const float c1 = 1.70158f, c3 = c1 + 1.0f;
        return 1.0f + c3 * (t - 1.0f) * (t - 1.0f) * (t - 1.0f) + c1 * (t - 1.0f) * (t - 1.0f);
    }
    int Slot(int stageId) { return (std::max)(0, (std::min)(kStageSlots - 1, stageId)); }

    void PushPopup(int points, float x, float y, bool screen, bool big, bool addScore = true) {
        Popup& p = popups[popupNext];
        popupNext = (popupNext + 1) % kMaxPopups;
        p.points = points;
        // 同時に出ても重なりにくいよう、横を少しずらす
        p.x = x + static_cast<float>((popupNext % 5) - 2) * 14.0f;
        p.y = y;
        p.screen = screen;
        p.t = 0;
        // 高得点ほど派手な色・大きさ
        p.row = points >= 3000 ? 3 : (points >= ScoreSystem::kScrewYank ? 2 : (points >= 500 ? 1 : 0));
        p.scale = big ? 0.95f : (points >= ScoreSystem::kScrewYank ? 0.75f : 0.55f);
        if (addScore) run.score += points;
        hudPop = 0.35f;
    }
}

namespace ScoreSystem {

    void LoadTextures() {
        if (texLoaded) return;
        texLoaded = true;
        digitsTex = Novice::LoadTexture((std::string(kTexDir) + "digits.png").c_str());
    }

    void ResetRun() {
        run = Run{};
        for (int i = 0; i < kStageSlots; ++i) { runAtStart[i] = Run{}; entered[i] = false; }
        for (auto& p : popups) p.t = -1;
        shownScore = 0.0f; hudPop = 0.0f; tickFrame = 0; pendingYank = false; hudVisible = true; reelPool = 0.0f; rushPool = 0;
        hudEvent = false; hudAlpha = 1.0f; popupAlpha = 1.0f;
        LoadTextures();
    }

    void BeginStage(int stageId) {
        const int s = Slot(stageId);
        if (entered[s]) {
            // コンティニュー：その面で稼いだ点だけ戻す。
            const int damages = run.damages;
            run = runAtStart[s];
            run.damages = damages;
            ++run.continues;
        }
        else {
            runAtStart[s] = run;
            entered[s] = true;
        }
        for (auto& p : popups) p.t = -1;
        shownScore = static_cast<float>(run.score);
        hudVisible = true;
        popupAlpha = 1.0f;
        pendingYank = false;
        reelPool = 0.0f;
        rushPool = 0;
        LoadTextures();
    }

    void Tick() {
        ++tickFrame;
        ++run.battleFrames;
        for (auto& p : popups) {
            if (p.t < 0) continue;
            if (++p.t >= kPopupLife) p.t = -1;
        }
        // HUDの数字をなめらかに追いつかせる
        const float diff = static_cast<float>(run.score) - shownScore;
        shownScore += diff * 0.15f;
        if (std::fabs(diff) < 1.0f) shownScore = static_cast<float>(run.score);
        if (hudPop > 0.0f) hudPop -= 0.02f;
    }

    void NotePeelKind(bool yank) { pendingYank = yank; pendingFrame = tickFrame; }

    void OnScrewPeeled(float wx, float wy) {
        // 記録が古ければ(=緩ませ100%で外れた)通常加点にする
        const bool yank = pendingYank && (tickFrame - pendingFrame) <= 6;
        pendingYank = false;
        if (yank) { ++run.yankPeels;   AddWorld(kScrewYank, wx, wy); }
        else { ++run.loosenPeels; AddWorld(kScrewLoosen, wx, wy); }
    }

    void AddWorld(int points, float wx, float wy, bool big) {
        if (points <= 0) return;
        PushPopup(points, wx, wy, false, big);
    }
    void AddScreen(int points, float sx, float sy, bool big) {
        if (points <= 0) return;
        PushPopup(points, sx, sy, true, big);
    }

    void AddRush(int points, float wx, float wy) {
        if (points <= 0) return;
        run.score += points;      // 点数は毎発すぐ入る
        hudPop = 0.35f;
        rushPool += points;
        if (rushPool >= kRushChunk) {   // 表示は数発に1回、たまった分を1つにまとめる
            PushPopup(rushPool, wx, wy, false, false, false);
            rushPool = 0;
        }
    }

    void AddReel(float loosenDelta, float wx, float wy) {
        if (loosenDelta <= 0.0f) return;
        reelPool += loosenDelta * static_cast<float>(kReelPerFull);
        while (reelPool >= static_cast<float>(kReelChunk)) {
            reelPool -= static_cast<float>(kReelChunk);
            AddWorld(kReelChunk, wx, wy);
        }
    }

    void OnStageCleared(int stageId) {
        (void)stageId;
        AddScreen(kStageClear, 640.0f, 300.0f, true);
    }
    void OnFinalClear(int hp, int maxHp) {
        lastHp = hp; lastMaxHp = maxHp;
        AddScreen(kFinalClear, 640.0f, 300.0f, true);
    }
    void OnPlayerDamaged() { ++run.damages; }

    int Total() { return run.score; }

    int MedalFor(int score) {
        if (score >= kPlatinum) return 3;
        if (score >= kGold) return 2;
        if (score >= kSilver) return 1;
        return 0;
    }

    ResultData BuildResult() {
        ResultData r;
        r.baseScore = run.score;
        r.yankCount = run.yankPeels;
        r.loosenCount = run.loosenPeels;
        r.battleFrames = run.battleFrames;
        r.bonusGet[0] = run.damages == 0;                                          // ノーダメージ
        r.bonusGet[1] = run.battleFrames <= kSpeedClearFrames;                     // スピードクリア
        r.bonusGet[2] = run.yankPeels >= kYankMasterCount;                         // 引きはがし名人
        r.bonusGet[3] = run.continues == 0;                                        // コンティニューなし
        r.bonusGet[4] = lastMaxHp > 0 && lastHp * 100 >= lastMaxHp * kHpKeepPercent; // HPキープ
        r.finalScore = r.baseScore;
        for (int i = 0; i < kBonusCount; ++i) if (r.bonusGet[i]) r.finalScore += kBonusValue[i];
        r.medal = MedalFor(r.finalScore);
        return r;
    }

    // ---- 描画 ----
    float NumberWidth(int value, float scale) {
        if (value < 0) value = 0;
        float w = 0.0f;
        int count = 0;
        do {
            w += kDigitAdv * scale;
            value /= 10; ++count;
            if (value != 0 && count % 3 == 0) w += kCommaAdv * scale;
        } while (value != 0);
        return w;
    }

    void DrawNumber(int value, float cx, float cy, float scale, int row, int alpha) {
        if (value < 0) value = 0;
        alpha = (std::max)(0, (std::min)(255, alpha));
        const unsigned int color = 0xFFFFFF00u | static_cast<unsigned int>(alpha);
        if (digitsTex < 0) { LoadTextures(); }
        // 右から1桁ずつ。10=カンマ
        int seq[16]; int len = 0, count = 0, v = value;
        do {
            seq[len++] = v % 10; v /= 10; ++count;
            if (v != 0 && count % 3 == 0) seq[len++] = 10;
        } while (v != 0 && len < 15);

        float x = cx - NumberWidth(value, scale) * 0.5f;
        for (int j = len - 1; j >= 0; --j) {
            const float w = (seq[j] == 10 ? kCommaAdv : kDigitAdv) * scale;
            GameViewport::DrawSpriteRect(
                static_cast<int>(x + w * 0.5f - kCellW * 0.5f * scale),
                static_cast<int>(cy - kCellH * 0.5f * scale),
                seq[j] * kCellW, row * kCellH, kCellW, kCellH, digitsTex,
                kCellW * scale / kSheetW, kCellH * scale / kSheetH, 0.0f, color);
            x += w;
        }
    }

    void SetHudVisible(bool visible) { hudVisible = visible; }
    void SetHudEvent(bool onEvent) { hudEvent = onEvent; }

    void DrawPopups() {
        const float popupGoal = hudEvent ? 0.0f : 1.0f;
        popupAlpha += (popupGoal - popupAlpha) * 0.08f;
        if (popupAlpha < 0.01f) popupAlpha = 0.0f;
        if (popupAlpha > 0.99f && popupGoal > 0.5f) popupAlpha = 1.0f;
        if (hudEvent && popupAlpha <= 0.0f) {
            for (auto& popup : popups) popup.t = -1;
        }
        if (popupAlpha <= 0.0f) return;

        for (const auto& p : popups) {
            if (p.t < 0) continue;
            float sx = p.x, sy = p.y;
            if (!p.screen) {
                const auto s = PortalDraw::ToScreen({ p.x, p.y });
                sx = static_cast<float>(s.x); sy = static_cast<float>(s.y);
            }
            const float inT = (std::min)(1.0f, static_cast<float>(p.t) / 12.0f);
            const float scale = p.scale * (0.4f + 0.6f * EaseOutBack(inT));
            const float rise = 46.0f * (1.0f - (1.0f - static_cast<float>(p.t) / kPopupLife) * (1.0f - static_cast<float>(p.t) / kPopupLife));
            int alpha = 255;
            if (p.t > kPopupLife - 20) alpha = (kPopupLife - p.t) * 255 / 20;
            alpha = static_cast<int>(static_cast<float>(alpha) * popupAlpha);
            // 影を先に描いて読みやすくする
            DrawNumber(p.points, sx + 3.0f, sy - rise + 3.0f, scale, 0, alpha / 3);
            DrawNumber(p.points, sx, sy - rise, scale, p.row, alpha);
        }
    }

    void DrawHud() {
        float hudGoal = 0.0f;
        if (hudVisible && !hudEvent) hudGoal = 1.0f;
        hudAlpha += (hudGoal - hudAlpha) * 0.08f;
        if (hudAlpha < 0.01f) hudAlpha = 0.0f;
        if (hudAlpha > 0.99f && hudGoal > 0.5f) hudAlpha = 1.0f;
        if (hudAlpha <= 0.0f) return;
        const float scale = 0.8f + hudPop * 0.5f;
        const int shown = static_cast<int>(shownScore);
        const float w = NumberWidth(shown, scale);
        // 表示位置(左上)。左端と中心のYはここで調整する。
        constexpr float kHudLeft = 18.0f, kHudY = 30.0f;
        const float cx = kHudLeft + w * 0.5f;   // 左揃え(数字が増えても左端は動かない)
        DrawNumber(shown, cx, kHudY, scale, MedalFor(shown) == 0 ? 0 : MedalFor(shown), static_cast<int>(255.0f * hudAlpha));
    }
}
