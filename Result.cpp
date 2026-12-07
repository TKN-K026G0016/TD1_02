#include "GameViewport.h"

#include "Result.h"
#include "ScoreSystem.h"
#include "Input.h"
#include "Scene_Manager.h"
#include "Se.h"
#include "Stage4.h"
#include "Bgm.h"

#include <Novice.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace {
    const char kTexDir[] = "./resources/texture/result/";
    const char kScoreFile[] = "score_ranking.txt";
    constexpr int kRankCount = 4;
    constexpr int kMaxParticle = 100;

    int texBg = -1, texTitle = -1, texBand = -1, texLabels = -1, texFx = -1;
    int texPanel = -1, texNew = -1, texHint = -1, texMedal[4] = { -1,-1,-1,-1 };
    bool loaded = false;

    ScoreSystem::ResultData data;
    int rankScore[kRankCount] = {};
    int newRank = -1;

    // スコア確定の「デーン!」のSE。専用のSEを登録したら、ここを差し替える
    constexpr SeType kScoreDonSe = SeType::Sample;
    bool finalBgmStarted = false;   // スコア確定後のBGMを始めたか

    bool decided = false;
    bool toEnding = false;   // メダル後にリザルトを閉じて、第四ボス後の会話へ進む
    float openT = 0.0f;
    int phase = 0, timer = 0, frame = 0;
    int displayScore = 0, bonusIndex = 0;
    float scorePop = 0.0f;

    float spX[kMaxParticle], spY[kMaxParticle], spVX[kMaxParticle], spVY[kMaxParticle];
    int spLife[kMaxParticle], spKind[kMaxParticle], spColor[kMaxParticle];

    float EaseOutBack(float t) {
        const float c1 = 1.70158f, c3 = c1 + 1.0f;
        return 1.0f + c3 * (t - 1.0f) * (t - 1.0f) * (t - 1.0f) + c1 * (t - 1.0f) * (t - 1.0f);
    }
    int Tex(const char* name) { return Novice::LoadTexture((std::string(kTexDir) + name).c_str()); }

    void LoadRanking() {
        for (int& v : rankScore) v = 0;
        FILE* fp = nullptr;
        fopen_s(&fp, kScoreFile, "r");
        if (!fp) return;
        for (int i = 0; i < kRankCount; ++i) if (fscanf_s(fp, "%d", &rankScore[i]) != 1) break;
        fclose(fp);
    }
    void RegisterRanking() {
        newRank = -1;
        for (int i = kRankCount - 1; i >= 0; --i) if (data.finalScore > rankScore[i]) newRank = i;
        if (newRank < 0) return;
        for (int i = kRankCount - 1; i > newRank; --i) rankScore[i] = rankScore[i - 1];
        rankScore[newRank] = data.finalScore;
        FILE* fp = nullptr;
        fopen_s(&fp, kScoreFile, "w");
        if (!fp) return;
        for (int i = 0; i < kRankCount; ++i) fprintf_s(fp, "%d\n", rankScore[i]);
        fclose(fp);
    }
    void Burst(int count, int kind, float cx, float cy, float w, float h, int lifeBase, int lifeRand) {
        for (int n = 0; n < count; ++n) {
            for (int i = 0; i < kMaxParticle; ++i) {
                if (spLife[i] > 0) continue;
                spKind[i] = kind;
                spX[i] = cx + static_cast<float>(std::rand() % static_cast<int>(w)) - w * 0.5f;
                spY[i] = cy + static_cast<float>(std::rand() % static_cast<int>(h)) - h * 0.5f;
                spVX[i] = static_cast<float>(std::rand() % 100 - 50) / 125.0f;
                spVY[i] = -static_cast<float>(std::rand() % 50) / 125.0f;
                spLife[i] = lifeBase + std::rand() % lifeRand;
                break;
            }
        }
    }
    void Confetti() {
        for (int i = 0; i < kMaxParticle; ++i) {
            if (spLife[i] > 0) continue;
            spKind[i] = 1;
            spX[i] = static_cast<float>(std::rand() % 1280);
            spY[i] = -20.0f;
            spVX[i] = static_cast<float>(std::rand() % 100 - 50) / 50.0f;
            spVY[i] = 2.0f + static_cast<float>(std::rand() % 30) / 10.0f;
            spLife[i] = 500;
            spColor[i] = std::rand() % 6;
            break;
        }
    }
    // スコア確定: デーン!のSE → 確定後のBGM
    void StartFinalBgm() {
        if (finalBgmStarted) return;
        finalBgmStarted = true;
        PlaySe(kScoreDonSe);
        PlayBgmFade(BgmType::ResultFinal, 0.06f);   // デーンの余韻に重ねて素早く切り替え
    }
    int NextBonus(int from) {
        while (from < ScoreSystem::kBonusCount && data.bonusGet[from] == 0) ++from;
        return from;
    }
    // 窓の中の座標を、窓の大きさ(k)と原点(ox,oy)で画面へ変換して描く
    void Sprite(float ox, float oy, float k, float x, float y, int sx, int sy, int sw, int sh,
        int tex, int texW, int texH, float scaleX, float scaleY, unsigned int color) {
        (void)texW; (void)texH;
        GameViewport::DrawSpriteRect(static_cast<int>(ox + x * k), static_cast<int>(oy + y * k),
            sx, sy, sw, sh, tex, scaleX, scaleY, 0.0f, color);
    }
}

void InitResult(void) {
    if (!loaded) {
        loaded = true;
        texBg = Tex("bg.png");       texTitle = Tex("title.png");   texBand = Tex("band.png");
        texLabels = Tex("labels.png"); texFx = Tex("fx.png");       texPanel = Tex("panel.png");
        texNew = Tex("new.png");     texHint = Tex("hint.png");
        texMedal[0] = Tex("medal_bronze.png");  texMedal[1] = Tex("medal_silver.png");
        texMedal[2] = Tex("medal_gold.png");    texMedal[3] = Tex("medal_platinum.png");
        ScoreSystem::LoadTextures();
    }
    data = ScoreSystem::BuildResult();
    ScoreSystem::SetHudVisible(false);   // 後ろのステージ画面の右上スコアは隠す
    LoadRanking();
    newRank = -1;
    decided = false;
    toEnding = false;
    finalBgmStarted = false;
    openT = 0.0f; phase = 0; timer = 0; frame = 0;
    displayScore = 0; bonusIndex = 0; scorePop = 0.0f;
    for (int i = 0; i < kMaxParticle; ++i) spLife[i] = 0;
}

void UpdateResult(void) {
    ++frame;
    const bool canInput = !decided && !toEnding && GetNowModeFade() == ModeFade::Standby;

    // 決定: 途中なら結果までスキップ、結果まで行っていればタイトルへ
    if (canInput && openT >= 1.0f && CheckInputAction(InputAction::Confirm)) {
        if (phase == 5) {
            PlaySe(SeType::Sample);
            toEnding = true;
        }
        else if (phase >= 1) {
            if (phase < 4) RegisterRanking();   // 4以降は登録済み
            StartFinalBgm();                    // スキップでもスコア確定のSEとBGM
            displayScore = data.finalScore;
            phase = 5; timer = 0;
        }
    }

    // 窓の開け閉め
    openT += (decided || toEnding) ? -1.0f / 25.0f : 1.0f / 25.0f;
    if (openT > 1.0f) openT = 1.0f;
    if (openT < 0.0f) openT = 0.0f;
    if (toEnding && openT <= 0.0f) {   // 閉じ終わったら、止まっていたステージ4へ戻って会話
        toEnding = false;
        PlayBgmFade(BgmType::Epilogue);   // リザルトを閉じたら、会話のBGM
        Stage4::StartEndingTalk();
        ChangeSceneImmediate(Scene::Play);
        return;
    }

    if (openT >= 1.0f && !decided) {
        ++timer;
        if (phase == 0) {
            if (timer >= 50) { phase = 1; timer = 0; PlayBgmFade(BgmType::ResultDrum, 0.03f); }   // スコアカウント開始: ドラムロール
        }
        else if (phase == 1) {
            displayScore += 150 + data.baseScore / 200;   // 点数が大きくても数秒で終わる
            if (displayScore >= data.baseScore) {
                displayScore = data.baseScore;
                phase = 2; timer = 0;
                bonusIndex = NextBonus(0);
                if (bonusIndex >= ScoreSystem::kBonusCount) phase = 3;
            }
        }
        else if (phase == 2) {
            if (timer == 18) {
                displayScore += ScoreSystem::kBonusValue[bonusIndex];
                scorePop = 0.35f;
                Burst(16, 0, 512.0f, 300.0f, 336.0f, 96.0f, 35, 15);
            }
            if (timer >= 70) {
                timer = 0;
                bonusIndex = NextBonus(bonusIndex + 1);
                if (bonusIndex >= ScoreSystem::kBonusCount) phase = 3;
            }
        }
        else if (phase == 3) {
            if (timer >= 40) {
                phase = 4; timer = 0;
                displayScore = data.finalScore;
                RegisterRanking();
                StartFinalBgm();
            }
        }
        else if (phase == 4) {
            if (timer == 45) Burst(24, 0, 800.0f, 288.0f, 304.0f, 304.0f, 35, 15);
            if (timer >= 70) { phase = 5; timer = 0; }
        }
        else if (phase == 5) {
            if (timer % 20 == 0) Burst(3, 0, 800.0f, 288.0f, 304.0f, 304.0f, 35, 15);
            else if (timer % 3 == 0) Confetti();
        }
    }

    if (scorePop > 0.0f) scorePop -= 0.02f;
    for (int i = 0; i < kMaxParticle; ++i) {
        if (spLife[i] <= 0) continue;
        spX[i] += spVX[i]; spY[i] += spVY[i]; --spLife[i];
        if (spKind[i] == 1 && spY[i] > 740.0f) spLife[i] = 0;
    }
}

void DrawResult(void) {
    if (openT <= 0.0f) return;

    // 進行から配置を計算
    float e = 0.0f;
    if (phase == 4) { const float t = static_cast<float>(timer) / 70.0f; e = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); }
    if (phase == 5) e = 1.0f;
    const float bandY = 232.0f - 88.0f * e;
    const float scoreX = 512.0f - 272.0f * e;
    const float scoreY = bandY + 68.8f;
    float medalY = 288.0f;
    if (phase == 5) medalY += std::sin(static_cast<float>(frame) * 0.05f) * 4.8f;
    float open = 1.0f;
    if (phase == 0) open = (std::min)(1.0f, static_cast<float>(timer) / 30.0f);
    const unsigned int fadeE = 0xFFFFFF00u + static_cast<unsigned int>(255.0f * e);
    const unsigned int fadeOpen = 0xFFFFFF00u + static_cast<unsigned int>(255.0f * open);

    // 後ろを暗くする
    GameViewport::DrawBox(0, 0, 1280, 720, 0.0f, static_cast<unsigned int>(150.0f * openT), kFillModeSolid);

    // 窓(中央から広がる)
    const float k = EaseOutBack(openT);
    const float ox = 640.0f - 512.0f * k;
    const float oy = 360.0f - 288.0f * k;
    GameViewport::DrawBox(static_cast<int>(ox) - 8, static_cast<int>(oy) - 8,
        static_cast<int>(1024.0f * k) + 16, static_cast<int>(576.0f * k) + 16, 0.0f, 0xFFFFFFFF, kFillModeSolid);
    Sprite(ox, oy, k, 0, 0, 0, 0, 1024, 576, texBg, 1024, 576, k, k, 0xFFFFFFFF);

    // 帯(縦に開く)
    const int srcH = static_cast<int>(138.0f * open);
    const int srcY = (138 - srcH) / 2;
    if (srcH > 0)
        Sprite(ox, oy, k, 0, bandY + srcY, 0, srcY, 1024, srcH, texBand, 1024, 138, k, srcH * k / 138.0f, 0xFFFFFFFF);

    // タイトル
    Sprite(ox, oy, k, 0, 0, 0, 0, 672, 144, texTitle, 672, 144, k, k, fadeOpen);

    // ボーナスの文字
    if (phase == 2 && bonusIndex < ScoreSystem::kBonusCount) {
        int a = 255; float up = 0.0f;
        if (timer < 12) { a = timer * 255 / 12; up = (12 - timer) * 0.8f; }
        if (timer > 55) a = (70 - timer) * 255 / 15;
        a = (std::max)(0, (std::min)(255, a));
        Sprite(ox, oy, k, 288.0f, bandY - 38.4f + up, 0, bonusIndex * 35, 448, 35, texLabels, 448, 175,
            k, 35.0f * k / 175.0f, 0xFFFFFF00u + static_cast<unsigned int>(a));
    }

    // メダル・ヒント・ランキング
    if (e > 0.0f) {
        Sprite(ox, oy, k, 800.0f - 160.0f * e, medalY - 160.0f * e, 0, 0, 320, 320, texMedal[data.medal], 320, 320,
            e * k, e * k, fadeE);
        Sprite(ox, oy, k, 136.0f, 289.6f, 0, 0, 224, 35, texHint, 224, 35, k, k, fadeE);
        Sprite(ox, oy, k, 0.0f, 328.0f, 0, 0, 560, 179, texPanel, 560, 179, k, k, fadeE);
        for (int i = 0; i < kRankCount; ++i) {
            const float cx = ox + 320.0f * k, cy = oy + (350.4f + 44.8f * i) * k;
            ScoreSystem::DrawNumber(rankScore[i], cx, cy, 0.5f * k, ScoreSystem::MedalFor(rankScore[i]),
                static_cast<int>(255.0f * e));
        }
    }

    // スコア(中央から左へ移動して縮む)
    if (phase != 0) {
        const float scale = 1.5f - 0.3f * e + scorePop;
        ScoreSystem::DrawNumber(displayScore, ox + scoreX * k, oy + scoreY * k, scale * k, ScoreSystem::MedalFor(displayScore));
    }

    // NEW
    if (phase == 5 && newRank >= 0)
        Sprite(ox, oy, k, 400.0f, 340.8f + 44.8f * newRank + std::sin(static_cast<float>(frame) * 0.15f) * 2.4f,
            0, 0, 80, 32, texNew, 80, 32, 0.6f * k, 0.6f * k, 0xFFFFFFFF);

    // キラキラ(窓の中)
    for (int i = 0; i < kMaxParticle; ++i)
        if (spLife[i] > 0 && spKind[i] == 0)
            Sprite(ox, oy, k, spX[i] - 19.0f, spY[i] - 19.0f, (spLife[i] / 10) * 38, 0, 38, 38, texFx, 228, 76,
                38.0f * k / 228.0f, 38.0f * k / 76.0f, 0xFFFFFFFF);

    // 紙吹雪(画面全体)
    for (int i = 0; i < kMaxParticle; ++i)
        if (spLife[i] > 0 && spKind[i] == 1)
            GameViewport::DrawSpriteRect(static_cast<int>(spX[i]), static_cast<int>(spY[i]), spColor[i] * 38, 38, 38, 38, texFx,
                24.0f / 228.0f, 24.0f / 76.0f, static_cast<float>(spLife[i]) * 0.15f, 0xFFFFFFFF);
}
