#include "GameViewport.h"
#include "Ending.h"
#include "Texture.h"
#include "TextureLoad.h"
#include "AssetEditor.h"
#include "Cutscene.h"
#include "Scene_Manager.h"
#include "Bgm.h"
#include <Novice.h>
#include <dinput.h>
#include <cmath>
#include <string>

namespace {
    constexpr int kBandH = 150;                  // 下の黒帯(スタッフロール)
    constexpr int kSceneH = 720 - kBandH;        // 景色を見せる高さ
    constexpr int kFloorH = 40;                  // 床の高さ
    constexpr float kScrollSpeed = 7.0f;         // 景色が右へ流れる速さ(px/フレーム)
    constexpr int kSceneLen = 480;               // 1ステージ分の長さ
    constexpr int kSceneFade = 45;               // ステージ切替のクロスフェード
    constexpr int kSceneCount = 4;
    constexpr int kRunOutLen = 80;               // 画面の左へ走り抜けるまで
    constexpr int kSkyLen = 60;
    constexpr int kSkyHold = 170;                // 空を見せてからフェードアウト
    constexpr int kCreditCount = 12;
    constexpr int kCreditLen = 160;               // 次のスタッフロールが出始めるまでの間隔(小さいほど詰まって、エンディング全体も短くなる)
    constexpr float kCreditSpeed = 5.5f;         // 左から右へ流れる速さ(px/フレーム)
    constexpr int kCreditStart = 60;
    constexpr float kPlayerX = 760.0f;
    // 最後のスタッフロールが右へ流れきるまでの目安(フレーム)。長い絵でも走り抜けの前に終わるように余裕を持たせる
    constexpr int kCreditTravel = 480;
    constexpr int kCreditsEnd = kCreditStart + (kCreditCount - 1) * kCreditLen + kCreditTravel;
    constexpr int kScenesEnd = kSceneLen * kSceneCount;
    constexpr int kRunEnd = kScenesEnd > kCreditsEnd ? kScenesEnd : kCreditsEnd;   // 走り抜け開始(スタッフロールが全部流れてから)
    constexpr int kSkyStart = kRunEnd + kRunOutLen;    // 空が見え始める

    const char* const kCreditKey[kCreditCount] = {
        "credit_01", "credit_02", "credit_03", "credit_04", "credit_05", "credit_06",
        "credit_07", "credit_08", "credit_09", "credit_10", "credit_11", "credit_12" };
    int creditTex[kCreditCount] = {};
    int creditW[kCreditCount] = {}, creditH[kCreditCount] = {};

    // 景色: ステージ1〜4。奥→手前の順に最大3層
    struct Layer { int handle = -1; int w = 1280, h = 720; float speed = 1.0f; };
    Layer layers[kSceneCount][3] = {};
    int layerCount[kSceneCount] = {};
    const unsigned int kSceneBase[kSceneCount] = { 0xAECBD7FF, 0x3A4668FF, 0x9CC8F0FF, 0x26384AFF };   // 画像が無い時の色

    int skyTex = -1;   // 空の1枚絵(1280x720)
    int t = 0;
    float scroll = 0.0f;
    float playerX = kPlayerX;
    bool fadeStarted = false;
    bool skipPrev = false;

    // ボタンを押したら左下(帯の上)に「SKIP: TAB / START」を出す(チュートリアル・ストーリーと同じ絵)
    constexpr int kHintFrames = 180;
    int skipKeyTex = -1, skipPadTex = -1;
    int hintT = 0;
    bool hintPad = false, hintPrevPad = false;
    char hintPrevKeys[256] = {};

    void UpdateSkipHint(const char* keys) {
        bool anyKey = false;
        for (int k = 0; k < 256; ++k) {
            // 早送りに使うボタン(Space / Enter / J / Z / パッドA)では案内を出さない
            const bool talkKey = k == DIK_SPACE || k == DIK_RETURN || k == DIK_NUMPADENTER || k == DIK_J || k == DIK_Z;
            if (!talkKey && keys[k] != 0 && hintPrevKeys[k] == 0) anyKey = true;
            hintPrevKeys[k] = keys[k];
        }
        bool padNow = false;
        for (int b = 0; b < 16; ++b) {
            if (b == kPadButton10) continue;
            if (Novice::IsPressButton(0, static_cast<PadButton>(b)) != 0) padNow = true;
        }
        if (padNow && !hintPrevPad) { hintT = kHintFrames; hintPad = true; }
        else if (anyKey) { hintT = kHintFrames; hintPad = false; }
        else if (hintT > 0) --hintT;
        hintPrevPad = padNow;
    }

    void DrawSkipHint() {
        if (hintT <= 0 || fadeStarted) return;
        const float blink = 0.5f + 0.5f * std::sin(static_cast<float>(t) * 0.2f);
        float alpha = 110.0f + 145.0f * blink;
        if (hintT < 30) alpha = alpha * static_cast<float>(hintT) / 30.0f;   // 消える前の30フレームでフェード
        const int tex = hintPad ? skipPadTex : skipKeyTex;
        const int cx = 185, cy = kSceneH - 45;   // 下の黒帯(スタッフロール)に重ならない位置
        if (tex < 0) {
            GameViewport::ScreenPrintf(30, cy - 10, hintPad ? "SKIP: START" : "SKIP: TAB");
            return;
        }
        GameViewport::DrawQuad(cx - 165, cy - 32, cx + 165, cy - 32, cx - 165, cy + 32, cx + 165, cy + 32,
            0, 0, 330, 64, tex, 0xFFFFFF00u | static_cast<unsigned int>(alpha));
    }
}

void InitEnding(void) {
    const TextureType kType[kSceneCount][3] = {
        { TextureType::BackgroundForm1, TextureType::BackgroundForm1, TextureType::BackgroundForm1 },
        { TextureType::Background3Form2, TextureType::Background2Form2, TextureType::Background1Form2 },
        { TextureType::Background3Form3, TextureType::Background2Form3, TextureType::Background1Form3 },
        { TextureType::BackgroundForm1, TextureType::BackgroundForm1, TextureType::BackgroundForm1 },
    };
    const float kSpeed[3] = { 0.2f, 0.5f, 1.0f };
    for (int i = 0; i < kSceneCount; ++i) {
        layerCount[i] = 3;
        if (i == 0 || i == 3) layerCount[i] = 1;
        for (int j = 0; j < layerCount[i]; ++j) {
            const Texture tx = GetTexture(kType[i][j]);
            layers[i][j].handle = tx.tHandle;
            if (tx.refSize.x > 0) layers[i][j].w = tx.refSize.x;
            if (tx.refSize.y > 0) layers[i][j].h = tx.refSize.y;
            layers[i][j].speed = kSpeed[j];
            if (layerCount[i] == 1) layers[i][j].speed = 1.0f;
        }
    }
    // ステージ4はお城の背景(本番の絵があれば使う)
    layers[3][0].handle = TextureLoad::Optional("./resources/texture/stage/form4/background.png");
    layers[3][0].w = 1280; layers[3][0].h = 720;
    for (int i = 0; i < kCreditCount; ++i) {
        const std::string path = std::string("./resources/texture/ending/") + kCreditKey[i] + ".png";
        creditTex[i] = TextureLoad::Optional(path.c_str());
        creditW[i] = 1280; creditH[i] = 110;
        if (creditTex[i] >= 0) Cutscene::GetPngSize(path.c_str(), creditW[i], creditH[i]);
    }
    skyTex = TextureLoad::Optional("./resources/texture/ending/sky.png");
    t = 0; scroll = 0.0f; playerX = kPlayerX; fadeStarted = false; skipPrev = false;
    skipKeyTex = TextureLoad::Optional("./resources/tutorial/ui/skip_key.png");
    skipPadTex = TextureLoad::Optional("./resources/tutorial/ui/skip_pad.png");
    hintT = 0; hintPad = false;
    {   // 入ってきた時点で押されているボタンでは案内を出さない
        char hk[256] = {};
        Novice::GetHitKeyStateAll(hk);
        for (int k = 0; k < 256; ++k) hintPrevKeys[k] = hk[k];
        hintPrevPad = false;
        for (int b = 0; b < 16; ++b) if (Novice::IsPressButton(0, static_cast<PadButton>(b)) != 0) hintPrevPad = true;
    }
    Cutscene::ResetInput();
    PlayBgmFade(BgmType::Ending);   // エンディングのBGM(エピローグのBGMから切り替え)
}

void UpdateEnding(void) {
    Cutscene::PollInput();
    char ek[256] = {};
    Novice::GetHitKeyStateAll(ek);
    UpdateSkipHint(ek);
    const bool skipNow = ek[DIK_TAB] != 0 || Novice::IsPressButton(0, kPadButton4) != 0;
    const bool skipEdge = skipNow && !skipPrev;
    skipPrev = skipNow;
    int steps = 1;
    if (Cutscene::Fast()) steps = 3;                                         // 長押しで早送り
    for (int k = 0; k < steps; ++k) {
        ++t;
        if (playerX > -200.0f) scroll += kScrollSpeed;                      // 主人公が画面の外へ出たら、背景は止まる
        if (t > kRunEnd) playerX -= 14.0f;                                   // 走り抜ける(画面の左へ)
    }
    if ((skipEdge || t >= kSkyStart + kSkyLen + kSkyHold) && !fadeStarted && GetNowModeFade() == ModeFade::Standby) {
        fadeStarted = true;
        ChangeModeBgmFade(ModeBgmFade::FadeOut);   // おしまい: BGMもフェードアウト
        ChangeModeFade(ModeFade::FadeOut);   // フェードアウトしておしまい(Tabスキップもここへ。終わったらタイトルへ)
        ChangeFadeTarget(FadeTarget::Title);
    }
}

void DrawEnding(void) {
    GameViewport::FillRect(0, 0, 1280, 720, 0x000000FF);

    // ===== 見上げる量: 主人公が走り抜けて背景が止まったあと、画面全体が下へずれて上の空が見えてくる =====
    float skRaw = static_cast<float>(t - kSkyStart) / static_cast<float>(kSkyLen);
    if (skRaw < 0.0f) skRaw = 0.0f;
    if (skRaw > 1.0f) skRaw = 1.0f;
    const float sk = skRaw * skRaw * (3.0f - 2.0f * skRaw);   // なめらかに始まり、なめらかに止まる
    const int panY = static_cast<int>(720.0f * sk);
    if (panY > 0) {   // 空の1枚絵: 景色の真上に置く
        if (skyTex >= 0) {
            GameViewport::DrawQuad(0, panY - 720, 1280, panY - 720, 0, panY, 1280, panY, 0, 0, 1280, 720, skyTex, 0xFFFFFFFF);
        }
        else {   // 画像が無い時は空色のグラデーション
            for (int y = 0; y < 720; y += 20) {
                const float g = static_cast<float>(y) / 720.0f;
                const unsigned int r = static_cast<unsigned int>(110.0f + 100.0f * g);
                const unsigned int gr = static_cast<unsigned int>(180.0f + 55.0f * g);
                GameViewport::FillRect(0, y + panY - 720, 1280, 21, (r << 24) | (gr << 16) | (0xF0u << 8) | 0xFFu);
            }
        }
    }

    // ===== 景色(最初のステージの背景のみ) =====
    // 背景は最初のステージのものだけを、切り替えずに流し続ける(床・道路は描かない)
    {
        const int sc = 0;
        const unsigned int a = 255u;
        GameViewport::FillRect(0, panY, 1280, kSceneH, (kSceneBase[sc] & 0xFFFFFF00u) | a);
        for (int j = 0; j < layerCount[sc]; ++j) {
            const Layer& ly = layers[sc][j];
            if (ly.handle < 0) continue;
            const int srcY = ly.h * kBandH / 720;      // 下側(床のある側)を残して上を見せる
            const int srcH = ly.h - srcY;
            const float off = std::fmod(scroll * ly.speed, 1280.0f);
            for (int rep = 0; rep < 2; ++rep) {
                const int dx = static_cast<int>(off) - rep * 1280;
                GameViewport::DrawQuad(dx, panY, dx + 1280, panY, dx, panY + kSceneH, dx + 1280, panY + kSceneH, 0, srcY, ly.w, srcH, ly.handle, 0xFFFFFF00u | a);
            }
        }
    }

    // ===== 主人公(右から左へ走る) =====
    if (playerX > -200.0f && t < kSkyStart) {
        AssetEditor::Slot slot = AssetEditor::PlayerWalk;
        if (AssetEditor::Handle(slot) < 0) slot = AssetEditor::PlayerIdle;
        const int pTex = AssetEditor::Handle(slot);
        const AssetEditor::FrameSource fs = AssetEditor::GetFrame(slot, t / 6);
        const float ds = AssetEditor::Scale(slot);
        const float pw = static_cast<float>(fs.w) * ds, ph = static_cast<float>(fs.h) * ds;
        const float cy = static_cast<float>(kSceneH - kFloorH + 6) - ph * 0.5f + std::fabs(std::sin(static_cast<float>(t) * 0.35f)) * -4.0f;
        Cutscene::DrawTex(pTex, { playerX, cy }, pw, ph, 0.0f, fs.x, fs.y, fs.w, fs.h, 0xFFFFFFFF, true, 0xFF78BCFF);
    }

    // ===== 下の黒帯とスタッフロール =====
    const int bandY = kSceneH + static_cast<int>(static_cast<float>(kBandH) * sk);
    GameViewport::FillRect(0, bandY, 1280, kBandH, 0x000000FF);
    // スタッフロールは左から右へ流れる(1枚ずつ、左の画面外から入って右の画面外へ出る)
    for (int ci = 0; ci < kCreditCount; ++ci) {
        const int cl = t - (kCreditStart + ci * kCreditLen);
        if (cl < 0 || sk > 0.0f) continue;
        const int cx0 = static_cast<int>(static_cast<float>(cl) * kCreditSpeed) - creditW[ci];
        if (cx0 > 1280) continue;
        const int cy0 = kSceneH + (kBandH - creditH[ci]) / 2;
        if (creditTex[ci] >= 0) {
            GameViewport::DrawQuad(cx0, cy0, cx0 + creditW[ci], cy0, cx0, cy0 + creditH[ci], cx0 + creditW[ci], cy0 + creditH[ci],
                0, 0, creditW[ci], creditH[ci], creditTex[ci], 0xFFFFFFFF);
        }
        else {
            GameViewport::ScreenPrintf(cx0 + 520, kSceneH + 60, "[%s.png missing]", kCreditKey[ci]);
        }
    }

    // ===== 最初は黒からフェードイン =====
    if (t < 40) GameViewport::FillRect(0, 0, 1280, 720, 0x00000000u | static_cast<unsigned int>(255.0f * (1.0f - static_cast<float>(t) / 40.0f)));
    DrawSkipHint();              // ボタンを押したら左下に「SKIP: TAB / START」
    Cutscene::DrawEventHint();   // 長押し:早送り / Tab:スキップ(常時)
}
