#include "GameViewport.h"
#include "Cutscene.h"
#include "TextureLoad.h"
#include <Novice.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>

#include "Se.h"

namespace Cutscene {

    Anchors anchors;

    namespace {
        const char kLineDir[] = "./resources/texture/cutscene/line/";
        const char kLineTable[] = "./resources/cutscene/lines.tsv";
        const char kDir[] = "./resources/texture/cutscene/";
        const char kPlayerDir[] = "./resources/texture/player/video_sample/";

        float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
        float ClampF(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

        // 入力
        bool prevDown = false, needRelease = false, pressed = false, held = false;
        bool skipping = false;
        int heldFrames = 0;
        constexpr int kFastHold = 18;   // この長さ押し続けると高速モード

        // 最後に触ったのがキーボードかパッドか(右上の案内の表記を切り替える)
        bool usingPad = false;
        char devPrevKeys[256] = {};
        bool devPrevPad = false;
        void UpdateDevice() {
            char k[256] = {};
            Novice::GetHitKeyStateAll(k);
            bool keyEdge = false;
            for (int i = 0; i < 256; ++i) {
                if (k[i] != 0 && devPrevKeys[i] == 0) keyEdge = true;
                devPrevKeys[i] = k[i];
            }
            bool padNow = false;
            for (int b = 0; b < 16; ++b) {
                if (Novice::IsPressButton(0, static_cast<PadButton>(b)) != 0) padNow = true;
            }
            if (padNow && !devPrevPad) usingPad = true;
            else if (keyEdge) usingPad = false;
            devPrevPad = padNow;
        }

        bool ReadDown() {
            char keys[256] = {};
            Novice::GetHitKeyStateAll(keys);
            return keys[DIK_SPACE] || keys[DIK_RETURN] || keys[DIK_J] || keys[DIK_Z] ||
                Novice::IsPressButton(0, kPadButton10);
        }

        // セリフ表
        std::map<std::string, LineMeta> table;
        bool tableLoaded = false;

        // 共通テクスチャ
        int texCurtainL = -1, texCurtainR = -1, texTentacle = -1;

        // 会話ウィンドウ
        enum class BState { Off, Opening, Showing, Closing };
        struct Bubble {
            BState st = BState::Off;
            int tex = -1;
            std::string key;
            LineMeta meta;
            bool over = false;
            Vector2 ov = {};
            int t = 0, age = 0, doneWait = 0;
            float reveal = 0.0f;
        } b;
        constexpr int kOpenT = 8, kCloseT = 5;
        // 「次へ」ボタンのスプライト(元画像は正方形 kNextButtonSrc px、表示サイズは kNextButtonDraw px)
        const char kNextButtonPath[] = "./resources/texture/cutscene/button_a.png";
        constexpr int kNextButtonSrc = 64;
        constexpr int kNextButtonDraw = 28;

        struct BoxStyle { unsigned int border, fill; };
        BoxStyle StyleOf(Speaker s) {
            switch (s) {
            case Speaker::Player: return { 0xFF78BCu, 0x2A0F22u };
            case Speaker::Black:  return { 0xB8B0D8u, 0x000000u };
            default:              return { 0xA8A8A8u, 0x181818u };
            }
        }
        unsigned int Col(unsigned int rgb, unsigned int a) { return (rgb << 8) | a; }

        Vector2 AnchorNow() {
            if (b.over) return b.ov;
            switch (b.meta.who) {
            case Speaker::Player: return anchors.player;
            case Speaker::Black:  return anchors.black;
            default:              return anchors.voice;
            }
        }
    } // namespace

    float Apply(Ease e, float t) {
        t = Clamp01(t);
        switch (e) {
        case Ease::In: return t * t * t;
        case Ease::Out: { const float u = 1.0f - t; return 1.0f - u * u * u; }
        case Ease::InOut: return t < 0.5f ? 4.0f * t * t * t : 1.0f - std::pow(-2.0f * t + 2.0f, 3.0f) * 0.5f;
        case Ease::OutBack: { const float c1 = 1.70158f, c3 = c1 + 1.0f; const float u = t - 1.0f; return 1.0f + c3 * u * u * u + c1 * u * u; }
        default: return t;
        }
    }

    // 入力
    void ResetInput() {
        pressed = held = false;
        heldFrames = 0;
        prevDown = true;
        needRelease = ReadDown();
    }
    void PollInput() {
        UpdateDevice();
        bool down = ReadDown();
        if (needRelease) {
            if (!down) needRelease = false;
            down = false;
        }
        pressed = down && !prevDown;
        held = down;
        heldFrames = down ? heldFrames + 1 : 0;
        prevDown = down;
    }
    bool ConsumePress() { const bool p = pressed; pressed = false; return p; }
    bool Held() { return held; }
    bool Fast() { return held && heldFrames >= kFastHold; }

    // 演出中ずっと右上に出す小さな案内(邪魔にならないよう少し透かす)
    void DrawEventHint() {
        static int hintTex = -2, hintPadTex = -2;
        if (hintTex == -2) hintTex = TextureLoad::Optional("./resources/texture/cutscene/event_hint.png");
        if (usingPad) {   // パッド操作中は「START: SKIP」表記(専用の絵が無ければ文字で出す)
            if (hintPadTex == -2) hintPadTex = TextureLoad::Optional("./resources/texture/cutscene/event_hint_pad.png");
            if (hintPadTex >= 0) {
                GameViewport::DrawQuad(970, 10, 1270, 10, 970, 38, 1270, 38, 0, 0, 300, 28, hintPadTex, 0xFFFFFFC0);
            }
            else {
                GameViewport::ScreenPrintf(980, 12, "HOLD: FAST / START: SKIP");
            }
            return;
        }
        if (hintTex >= 0) {
            GameViewport::DrawQuad(970, 10, 1270, 10, 970, 38, 1270, 38, 0, 0, 300, 28, hintTex, 0xFFFFFFC0);
        }
        else {
            GameViewport::ScreenPrintf(980, 12, "HOLD: FAST / TAB: SKIP");
        }
    }

    void SetSkipping(bool on) { skipping = on; }
    bool IsSkipping() { return skipping; }

    bool GetPngSize(const char* path, int& w, int& h) {
        FILE* f = nullptr;
        if (fopen_s(&f, path, "rb") != 0 || !f) return false;
        unsigned char hd[24] = {};
        const size_t n = fread(hd, 1, sizeof(hd), f);
        fclose(f);
        static const unsigned char sig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
        if (n < 24 || std::memcmp(hd, sig, 8) != 0) return false;
        w = (hd[16] << 24) | (hd[17] << 16) | (hd[18] << 8) | hd[19];
        h = (hd[20] << 24) | (hd[21] << 16) | (hd[22] << 8) | hd[23];
        return w > 0 && h > 0;
    }

    // セリフ表
    void LoadLineTable(const char* path) {
        table.clear();
        tableLoaded = true;
        std::ifstream f(path);
        std::string line;
        bool first = true;
        while (std::getline(f, line)) {
            if (first) {
                first = false;
                if (line.size() >= 3 && (unsigned char)line[0] == 0xEF && (unsigned char)line[1] == 0xBB && (unsigned char)line[2] == 0xBF)
                    line = line.substr(3);
            }
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#') continue;
            std::string col[4];
            size_t pos = 0;
            int n = 0;
            while (n < 4) {
                const size_t tab = line.find('\t', pos);
                if (tab == std::string::npos) { col[n++] = line.substr(pos); break; }
                col[n++] = line.substr(pos, tab - pos);
                pos = tab + 1;
            }
            if (n < 4) continue;   // key speaker w h まで必要
            LineMeta m;
            m.who = col[1] == "black" ? Speaker::Black : (col[1] == "voice" ? Speaker::Voice : Speaker::Player);
            m.w = (std::max)(16, std::atoi(col[2].c_str()));
            m.h = (std::max)(16, std::atoi(col[3].c_str()));
            table[col[0]] = m;
        }
    }
    const LineMeta& GetLineMeta(const std::string& key) {
        static const LineMeta fallback;
        if (!tableLoaded) LoadLineTable(kLineTable);
        const auto it = table.find(key);
        return it == table.end() ? fallback : it->second;
    }

    // 会話ウィンドウ
    void BubbleReset() { b = Bubble{}; }
    bool BubbleActive() { return b.st != BState::Off; }

    void BubbleOpen(int tex, const std::string& key, const LineMeta& meta, bool useOverride, Vector2 overrideAnchor) {
        b = Bubble{};
        b.st = BState::Opening;
        b.tex = tex;
        b.key = key;
        b.meta = meta;
        b.over = useOverride;
        b.ov = overrideAnchor;
    }

    bool BubbleFullyShown() { return b.st == BState::Showing && b.reveal >= (float)b.meta.w; }

    void BubbleRequestClose() {
        if (b.st == BState::Off || b.st == BState::Closing) return;
        b.st = BState::Closing; b.t = 0;
    }

    bool BubbleUpdate() {
        if (skipping) { b.st = BState::Off; return true; }   // スキップ中は会話を待たない
        ++b.age;
        switch (b.st) {
        case BState::Off: return true;
        case BState::Opening:
            if (++b.t >= kOpenT) {
                b.st = BState::Showing; b.t = 0;
                const bool isShout = b.key == "ed_04" || b.key == "ed_05" || b.key == "ed_06";
                if (!isShout) PlaySe(b.meta.who == Speaker::Player ? SeType::VoicePlayer : SeType::VoiceBoss);
            }
            return false;
        case BState::Showing: {
            const bool fast = Fast();
            const bool fullBefore = b.reveal >= (float)b.meta.w;
            const bool press = ConsumePress();
            if (press) PlaySe(SeType::MessageSkip);   // 送り・一括表示のボタン音
            if (!fullBefore) {
                b.reveal += fast ? 20.0f : 7.0f;
                if (press || b.reveal >= (float)b.meta.w) b.reveal = (float)b.meta.w;   // 押すと一気に表示
                return false;
            }
            ++b.doneWait;
            if (press || (fast && b.doneWait >= 4)) { b.st = BState::Closing; b.t = 0; }
            return false;
        }
        case BState::Closing:
            if (++b.t >= kCloseT) { b.st = BState::Off; return true; }
            return false;
        }
        return true;
    }

    void BubbleDraw() {
        if (b.st == BState::Off) return;
        const Vector2 a = AnchorNow();
        const BoxStyle st = StyleOf(b.meta.who);
        const float sc = b.meta.scale;
        const float bw = (float)b.meta.w * sc + 28.0f, bh = (float)b.meta.h * sc + 22.0f;
        const bool tail = b.meta.who != Speaker::Voice;
        float l, t;
        if (!tail) { l = a.x - bw * 0.5f; t = a.y - bh * 0.5f; }
        else { l = a.x + 22.0f; t = a.y - 46.0f - bh; }   // 話者の右上
        l = ClampF(l, 8.0f, 1280.0f - 8.0f - bw);
        t = ClampF(t, 8.0f, 720.0f - 8.0f - bh);
        const float r = l + bw, bt = t + bh;

        float open = 1.0f;
        if (b.st == BState::Opening) open = Apply(Ease::Out, (float)b.t / kOpenT);
        else if (b.st == BState::Closing) open = 1.0f - (float)b.t / kCloseT;

        // しっぽ(話者へ向かう三角)
        if (tail && open > 0.99f && a.y - 30.0f > bt) {
            const float bx = ClampF(a.x + 8.0f, l + 14.0f, r - 40.0f);
            const float tx = a.x + 4.0f, ty = a.y - 30.0f;
            GameViewport::DrawTriangle((int)bx, (int)bt - 1, (int)bx + 24, (int)bt - 1, (int)tx, (int)ty, Col(st.border, 0xFF), kFillModeSolid);
            const float ix = tx + (bx + 12.0f - tx) * 0.12f;
            GameViewport::DrawTriangle((int)bx + 4, (int)bt - 3, (int)bx + 20, (int)bt - 3, (int)ix, (int)ty - 5, Col(st.fill, 0xF0), kFillModeSolid);
        }

        const float cx = (l + r) * 0.5f, cy = (t + bt) * 0.5f;
        const float hw = bw * 0.5f * open, hh = bh * 0.5f * open;
        GameViewport::FillRect((int)(cx - hw - 3), (int)(cy - hh - 3), (int)(hw * 2 + 6), (int)(hh * 2 + 6), Col(st.border, 0xFF));
        GameViewport::FillRect((int)(cx - hw), (int)(cy - hh), (int)(hw * 2), (int)(hh * 2), Col(st.fill, 0xF0));

        if (b.st != BState::Showing) return;
        const int rw = (int)b.reveal;
        if (b.tex >= 0) {
            if (rw > 0) {
                const int x0 = (int)l + 14, y0 = (int)t + 11;
                const int dw = (int)((float)rw * sc), dh = (int)((float)b.meta.h * sc);
                GameViewport::DrawQuad(x0, y0, x0 + dw, y0, x0, y0 + dh, x0 + dw, y0 + dh,
                    0, 0, rw, b.meta.h, b.tex, 0xFFFFFFFF);   // 画像の実寸から切り出し、scale倍で表示
            }
        }
        else {
            GameViewport::ScreenPrintf((int)l + 14, (int)t + 11, "[%s.png missing]", b.key.c_str());
        }
        if (b.reveal >= (float)b.meta.w && (b.age / 20) % 2 == 0) {   // 「次へ」の点滅
            static int btnTex = -2;
            if (btnTex == -2) btnTex = TextureLoad::Optional(kNextButtonPath);
            if (btnTex >= 0) {
                const int bx0 = (int)r - 10 - kNextButtonDraw, by0 = (int)bt - 6 - kNextButtonDraw;
                GameViewport::DrawQuad(bx0, by0, bx0 + kNextButtonDraw, by0, bx0, by0 + kNextButtonDraw, bx0 + kNextButtonDraw, by0 + kNextButtonDraw,
                    0, 0, kNextButtonSrc, kNextButtonSrc, btnTex, 0xFFFFFFFF);
            }
            else {
                GameViewport::DrawTriangle((int)r - 24, (int)bt - 16, (int)r - 10, (int)bt - 16, (int)r - 17, (int)bt - 7, Col(st.border, 0xFF), kFillModeSolid);
            }
        }
    }

    //共通描画
    void LoadCommon() {
        texCurtainL = TextureLoad::Optional((std::string(kDir) + "curtain_left.png").c_str());
        texCurtainR = TextureLoad::Optional((std::string(kDir) + "curtain_right.png").c_str());
        texTentacle = TextureLoad::Optional((std::string(kPlayerDir) + "tentacle.png").c_str());
    }

    void DrawTex(int tex, Vector2 c, float w, float h, float rot,
        int sx, int sy, int sw, int sh, unsigned int color, bool flipX, unsigned int fallback) {
        if (w < 0.5f || h < 0.5f) return;
        if (tex < 0) {
            if ((fallback & 0xFF) != 0)
                GameViewport::DrawBox((int)(c.x - w * 0.5f), (int)(c.y - h * 0.5f), (int)w, (int)h, rot, fallback, kFillModeSolid);
            return;
        }
        const float hx = w * 0.5f, hy = h * 0.5f;
        const float cs = std::cos(rot), sn = std::sin(rot);
        auto P = [&](float lx, float ly) { return Vector2{ c.x + lx * cs - ly * sn, c.y + lx * sn + ly * cs }; };
        Vector2 lt = P(-hx, -hy), rt = P(hx, -hy), lb = P(-hx, hy), rb = P(hx, hy);
        if (flipX) { std::swap(lt, rt); std::swap(lb, rb); }
        auto R = [](float v) { return (int)std::floor(v + 0.5f); };   // 切り捨てだと移動・回転中に頂点ごとにずれて揺れる
        GameViewport::DrawQuad(R(lt.x), R(lt.y), R(rt.x), R(rt.y), R(lb.x), R(lb.y), R(rb.x), R(rb.y),
            sx, sy, sw, sh, tex, color);
    }

    void DrawCurtain(float amount) {
        amount = Clamp01(amount);
        static float prevCurtain = 0.0f;
        if (prevCurtain <= 0.0f && amount > 0.0f) PlaySe(SeType::SceneChange);   // カーテンが閉じ始めた瞬間
        prevCurtain = amount;
        if (amount <= 0.001f) return;
        const float off = 640.0f * amount;
        if (texCurtainL >= 0 && texCurtainR >= 0) {
            DrawTex(texCurtainL, { -640.0f + off + 320.0f, 360.0f }, 640, 720, 0, 0, 0, 640, 720, 0xFFFFFFFF, false, 0);
            DrawTex(texCurtainR, { 1280.0f - off + 320.0f, 360.0f }, 640, 720, 0, 0, 0, 640, 720, 0xFFFFFFFF, false, 0);
        }
        else {   // 素材がない場合
            GameViewport::FillRect((int)(off - 640.0f), 0, 640, 720, 0x9A1A2EFF);
            GameViewport::FillRect((int)(1280.0f - off), 0, 640, 720, 0x9A1A2EFF);
        }
    }

    // 星型ブラインドを描画する。amountは0で開き、1で閉じる。
    void DrawBlinds(float amount) {
        amount = Clamp01(amount);

        static float prevAmount = 0.0f;
        // 完全に開いた状態(0.0f)から閉じ始めた瞬間だけ1回鳴らす
        if (prevAmount <= 0.0f && amount > 0.0f) {
            PlaySe(SeType::SceneChange);
        }
        prevAmount = amount;

        if (amount <= 0.001f) return;

        static bool loaded = false;
        static int texWhite = -1, texHole = -1, texRim = -1;
        if (!loaded) {
            loaded = true;
            const std::string dir = "./resources/texture/transition/";
            texWhite = TextureLoad::Optional((dir + "white_posterized.png").c_str());
            texHole = TextureLoad::Optional((dir + "star_hole_posterized.png").c_str());
            texRim = TextureLoad::Optional((dir + "star_rim_posterized.png").c_str());
        }

        if (texWhite < 0 || texHole < 0 || texRim < 0) {   // 素材がない場合
            for (int i = 0; i < 16; ++i) {
                const float p = Clamp01(amount * 1.7f - i * 0.045f);
                const int h = (int)(720.0f * p);
                if (h <= 0) continue;
                if (i % 2 == 0) GameViewport::FillRect(i * 80, 0, 81, h, 0x000000FF);
                else GameViewport::FillRect(i * 80, 720 - h, 81, h, 0x000000FF);
            }
            return;
        }

        constexpr unsigned int kInk = 0x241747FF;   // 背景色
        constexpr unsigned int kRimColor = 0x6FDDB8FF;   // ふちの色
        const float radius = 1500.0f * (1.0f - amount) * (1.0f - amount);
        const float angle = 1.25663706f * amount;

        // 回転した四角形を描画する
        auto quad = [](int tex, int srcSize, float cx, float cy, float w, float h, float rot, unsigned int color) {
            const float c = std::cos(rot), sn = std::sin(rot), hw = w * 0.5f, hh = h * 0.5f;
            auto X = [&](float lx, float ly) { return (int)std::lround(cx + lx * c - ly * sn); };
            auto Y = [&](float lx, float ly) { return (int)std::lround(cy + lx * sn + ly * c); };
            GameViewport::DrawQuad(X(-hw, -hh), Y(-hw, -hh), X(hw, -hh), Y(hw, -hh), X(-hw, hh), Y(-hw, hh), X(hw, hh), Y(hw, hh),
                0, 0, srcSize, srcSize, tex, color);
            };

        if (radius < 2.0f) {   // 閉じた状態
            quad(texWhite, 8, 640.0f, 360.0f, 1280.0f, 720.0f, 0.0f, kInk);
            return;
        }

        const float size = 1024.0f * radius / 300.0f;
        const float half = size * 0.5f;
        quad(texHole, 1024, 640.0f, 360.0f, size, size, angle, kInk);
        if (half < 4000.0f) {   // 周囲を覆って隙間を防ぐ
            const float edge = half - 3.0f;
            const float center = (4000.0f + edge) * 0.5f;
            const float thick = 4000.0f - edge;
            const float c = std::cos(angle), sn = std::sin(angle);
            quad(texWhite, 8, 640.0f - center * c, 360.0f - center * sn, thick, 8000.0f, angle, kInk);               // 左
            quad(texWhite, 8, 640.0f + center * c, 360.0f + center * sn, thick, 8000.0f, angle, kInk);               // 右
            quad(texWhite, 8, 640.0f + center * sn, 360.0f - center * c, edge * 2.0f + 6.0f, thick, angle, kInk);    // 上
            quad(texWhite, 8, 640.0f - center * sn, 360.0f + center * c, edge * 2.0f + 6.0f, thick, angle, kInk);    // 下
        }
        quad(texRim, 1024, 640.0f, 360.0f, size, size, angle, kRimColor);
    }

    void DrawFade(unsigned int rgb, float alpha) {
        alpha = Clamp01(alpha);
        if (alpha <= 0.002f) return;
        GameViewport::FillRect(0, 0, 1280, 720, Col(rgb, (unsigned int)(255.0f * alpha)));
    }

    void DrawTentacle(Vector2 a, Vector2 bb, unsigned int tint, float time, float widthRate, bool coil) {
        const float dx = bb.x - a.x, dy = bb.y - a.y;
        const float len = std::sqrt(dx * dx + dy * dy);
        if (!std::isfinite(len) || len < 2.0f) return;
        const float ux = dx / len, uy = dy / len;
        const float nx = -uy, ny = ux;
        if (texTentacle < 0) {
            for (int k = -2; k <= 2; ++k)
                GameViewport::DrawStrip((int)(a.x + nx * k), (int)(a.y + ny * k), (int)(bb.x + nx * k), (int)(bb.y + ny * k), tint);
            return;
        }

        float px[300];
        float py[300];
        float cum[300];       // 根元からの長さ
        float perpX[300];
        float perpY[300];
        float halfDots[300];
        int count = 0;

        float endX = bb.x, endY = bb.y;
        const float coilR0 = 18.0f, coilR1 = 6.0f;
        if (coil && len > coilR0 * 3.0f) {
            endX = bb.x + nx * coilR0;    // 巻き付く円に接線で入る点
            endY = bb.y + ny * coilR0;
        }
        else {
            coil = false;
        }
        const float lineDx = endX - a.x, lineDy = endY - a.y;
        const float lineLen = std::sqrt(lineDx * lineDx + lineDy * lineDy);
        if (!std::isfinite(lineLen) || lineLen <= 0.0f) return;
        const float lnx = -lineDy / lineLen, lny = lineDx / lineLen;
        const int lineCount = static_cast<int>((std::min)(lineLen / 8.0f, 239.0f)) + 1;
        for (int i = 0; i <= lineCount; ++i) {
            const float s = i / (float)lineCount;
            const float wave = std::sin(s * 6.28318f + time * 0.11f) * std::sin(s * 3.14159f) * 9.0f;
            px[count] = a.x + lineDx * s + lnx * wave;
            py[count] = a.y + lineDy * s + lny * wave;
            ++count;
        }

        if (coil) {
            const float angle0 = std::atan2(ny, nx);
            const int coilSteps = 18;
            for (int j = 1; j <= coilSteps; ++j) {
                const float f = j / (float)coilSteps;
                const float ang = angle0 - 1.4f * 6.28318f * f;
                const float r = coilR0 * (1.0f - f) + coilR1 * f;
                px[count] = bb.x + std::cos(ang) * r;
                py[count] = bb.y + std::sin(ang) * r;
                ++count;
            }
        }

        // 点が足りない場合は、末尾を参照する前に描画を中止する。
        if (count < 2 || count > static_cast<int>(sizeof(cum) / sizeof(cum[0]))) return;
        cum[0] = 0.0f;
        for (int i = 1; i < count; ++i) {
            const float sx = px[i] - px[i - 1], sy = py[i] - py[i - 1];
            cum[i] = cum[i - 1] + std::sqrt(sx * sx + sy * sy);
        }
        const float total = cum[count - 1];
        if (total < 1.0f) return;
        for (int i = 0; i < count; ++i) {
            int prev = i - 1;
            int next = i + 1;
            if (prev < 0) prev = 0;
            if (next > count - 1) next = count - 1;
            float vx = px[next] - px[prev];
            float vy = py[next] - py[prev];
            float vl = std::sqrt(vx * vx + vy * vy);
            if (vl < 0.001f) { vx = 1.0f; vy = 0.0f; vl = 1.0f; }
            perpX[i] = -vy / vl;
            perpY[i] = vx / vl;
            const float t = cum[i] / total;
            halfDots[i] = 8.0f * (1.0f - t) + 1.0f * t;
        }

        for (int i = 0; i + 1 < count; ++i) {
            const float segLen = cum[i + 1] - cum[i];
            int srcRows = (int)(segLen + 0.5f);
            if (srcRows < 1) srcRows = 1;
            if (srcRows > 8) srcRows = 8;
            const int srcY = (i * 8) % 64;
            int srcHalfDots = (int)((halfDots[i] + halfDots[i + 1]) * 0.5f + 0.5f);
            if (srcHalfDots < 1) srcHalfDots = 1;
            const int srcHalfW = srcHalfDots * 2;
            const float wTop = halfDots[i] * 2.0f * widthRate;
            const float wBot = halfDots[i + 1] * 2.0f * widthRate;


            GameViewport::DrawQuad((int)std::floor(px[i] - perpX[i] * wTop + 0.5f), (int)std::floor(py[i] - perpY[i] * wTop + 0.5f),
                (int)std::floor(px[i] + 0.5f), (int)std::floor(py[i] + 0.5f),
                (int)std::floor(px[i + 1] - perpX[i + 1] * wBot + 0.5f), (int)std::floor(py[i + 1] - perpY[i + 1] * wBot + 0.5f),
                (int)std::floor(px[i + 1] + 0.5f), (int)std::floor(py[i + 1] + 0.5f),
                0, srcY, srcHalfW, srcRows, texTentacle, tint);

            GameViewport::DrawQuad((int)std::floor(px[i] + 0.5f), (int)std::floor(py[i] + 0.5f),
                (int)std::floor(px[i] + perpX[i] * wTop + 0.5f), (int)std::floor(py[i] + perpY[i] * wTop + 0.5f),
                (int)std::floor(px[i + 1] + 0.5f), (int)std::floor(py[i + 1] + 0.5f),
                (int)std::floor(px[i + 1] + perpX[i + 1] * wBot + 0.5f), (int)std::floor(py[i + 1] + perpY[i + 1] * wBot + 0.5f),
                32 - srcHalfW, srcY, srcHalfW, srcRows, texTentacle, tint);
        }
    }

    // シーケンス
    Sequence& Sequence::Do(std::function<void()> fn) {
        Step s;
        s.begin = [fn](Step&) { if (fn) fn(); };
        s.update = [](Step&) { return true; };
        steps_.push_back(std::move(s));
        return *this;
    }
    Sequence& Sequence::Wait(int frames) {
        Step s;
        s.update = [frames](Step& st) { return ++st.t >= frames; };
        steps_.push_back(std::move(s));
        return *this;
    }
    Sequence& Sequence::WaitFor(std::function<bool()> cond) {
        Step s;
        s.update = [cond](Step&) { return cond(); };
        steps_.push_back(std::move(s));
        return *this;
    }
    Sequence& Sequence::Frames(int frames, std::function<void(float)> fn, Ease e) {
        Step s;
        s.update = [frames, fn, e](Step& st) {
            ++st.t;
            const float k = frames <= 0 ? 1.0f : Clamp01((float)st.t / (float)frames);
            fn(Apply(e, k));
            return st.t >= frames;
            };
        steps_.push_back(std::move(s));
        return *this;
    }
    Sequence& Sequence::Tween(float* value, float to, int frames, Ease e) {
        Step s;
        s.begin = [value](Step& st) { st.f0 = *value; };
        s.update = [value, to, frames, e](Step& st) {
            ++st.t;
            const float k = frames <= 0 ? 1.0f : Clamp01((float)st.t / (float)frames);
            *value = st.f0 + (to - st.f0) * Apply(e, k);
            return st.t >= frames;
            };
        steps_.push_back(std::move(s));
        return *this;
    }
    int Sequence::LineIndex(const char* key) {
        for (size_t i = 0; i < lines_.size(); ++i) if (lines_[i].key == key) return (int)i;
        Line l;
        l.key = key;
        lines_.push_back(l);
        return (int)lines_.size() - 1;
    }
    Sequence& Sequence::SayImpl(const char* key, bool over, Vector2 anchor) {
        const int idx = LineIndex(key);
        Step s;
        s.begin = [this, idx, over, anchor](Step&) {
            LineMeta m = GetLineMeta(lines_[idx].key);
            if (lines_[idx].w > 0 && lines_[idx].h > 0) { m.w = lines_[idx].w; m.h = lines_[idx].h; }   // 枠を画像サイズに合わせる
            BubbleOpen(lines_[idx].tex, lines_[idx].key, m, over, anchor);
            };
        s.update = [](Step&) { return BubbleUpdate(); };
        steps_.push_back(std::move(s));
        return *this;
    }
    Sequence& Sequence::Say(const char* key) { return SayImpl(key, false, {}); }
    Sequence& Sequence::SayAt(const char* key, Vector2 anchor) { return SayImpl(key, true, anchor); }
    Sequence& Sequence::OnFinish(std::function<void()> fn) { onFinish_ = std::move(fn); return *this; }

    void Sequence::Clear() {
        steps_.clear();
        lines_.clear();
        onFinish_ = nullptr;
        index_ = 0;
        started_ = running_ = finished_ = false;
    }
    void Sequence::LoadTextures() {
        if (!tableLoaded) LoadLineTable(kLineTable);
        for (Line& l : lines_) {
            const std::string path = std::string(kLineDir) + l.key + ".png";
            l.tex = TextureLoad::Optional(path.c_str());
            if (l.tex >= 0) GetPngSize(path.c_str(), l.w, l.h);
        }
    }
    void Sequence::Start() {
        index_ = 0;
        started_ = false;
        running_ = !steps_.empty();
        finished_ = false;
    }
    void Sequence::Tick() {
        if (!running_) return;
        for (int guard = 0; guard < 256 && index_ < steps_.size(); ++guard) {
            Step& s = steps_[index_];
            if (!started_) {
                s.t = 0;
                if (s.begin) s.begin(s);
                started_ = true;
            }
            if (!s.update(s)) return;
            ++index_;
            started_ = false;
        }
        if (index_ >= steps_.size()) {
            running_ = false;
            finished_ = true;
            std::function<void()> f = std::move(onFinish_);
            onFinish_ = nullptr;
            if (f) f();   // シーケンス終了後に実行
        }
    }

} // namespace Cutscene
