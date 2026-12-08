#pragma once
#include <Novice.h>
#include "Texture.h"
#include <algorithm>
#include <cmath>

// ゲーム描画だけをエディター右側へ縮小する。ゲーム座標や入力には触れない。
namespace GameViewport {
    inline bool active = false;
    inline float scale = 1.0f;
    inline int previewLeft = 0, previewTop = 0, right = 1280, bottom = 720;
    inline constexpr int panelWidth = 414;

    inline void Begin() {
        scale = (1280.0f - panelWidth - 12.0f) / 1280.0f;
        previewLeft = panelWidth + 6;
        right = previewLeft + static_cast<int>(std::lround(1280 * scale));
        previewTop = (720 - static_cast<int>(std::lround(720 * scale))) / 2;
        bottom = previewTop + static_cast<int>(std::lround(720 * scale));
        active = true;
    }

    inline void End() {
        active = false;
#ifndef PORTAL_RELEASE
        constexpr unsigned int matte = 0x171C25FF;
        Novice::DrawBox(0, 0, previewLeft, 720, 0.0f, matte, kFillModeSolid);
        Novice::DrawBox(previewLeft, 0, 1280 - previewLeft, previewTop, 0.0f, matte, kFillModeSolid);
        Novice::DrawBox(previewLeft, bottom, 1280 - previewLeft, 720 - bottom, 0.0f, matte, kFillModeSolid);
        Novice::DrawBox(right, previewTop, 1280 - right, bottom - previewTop, 0.0f, matte, kFillModeSolid);
#endif
    }

    inline int X(int n) { return active ? previewLeft + static_cast<int>(std::lround(n * scale)) : n; }
    inline int Y(int n) { return active ? previewTop + static_cast<int>(std::lround(n * scale)) : n; }
    inline int Size(int n) { return active ? static_cast<int>(std::lround(n * scale)) : n; }
    inline float Scale(float n) { return active ? n * scale : n; }

    // 仮表示の四角は開発ビルドで確認できる。
#ifndef PORTAL_RELEASE
    template<class Fill> inline void DrawBox(int x, int y, int w, int h, float a, unsigned int c, Fill f) {
        Novice::DrawBox(X(x), Y(y), Size(w), Size(h), a, c, f);
    }
#else
    template<class Fill> inline void DrawBox(int, int, int, int, float, unsigned int, Fill) {}
#endif

    template<class Fill> inline void DrawWarningBox(int x, int y, int w, int h, unsigned int c, Fill fill) {
        Novice::DrawBox(X(x), Y(y), Size(w), Size(h), 0.0f, c, fill);
    }

    // 暗転・背景・ゲージの塗りは、共通の白テクスチャを使う。
    inline void FillRect(int x, int y, int w, int h, unsigned int color) {
        if (w <= 0 || h <= 0) return;
        const int texture = GetTexture(TextureType::White1x1).tHandle;
        if (texture < 0) return;
        const int rectLeft = X(x), rectTop = Y(y);
        const int rectRight = X(x + w), rectBottom = Y(y + h);
        Novice::DrawQuad(rectLeft, rectTop, rectRight, rectTop, rectLeft, rectBottom, rectRight, rectBottom,
            0, 0, 1, 1, texture, color);
    }
    template<class Fill> inline void DrawEllipse(int x, int y, int w, int h, float a, unsigned int c, Fill f) {
        Novice::DrawEllipse(X(x), Y(y), Size(w), Size(h), a, c, f);
    }
#ifndef PORTAL_RELEASE
    inline void DrawLine(int x, int y, int bx, int by, unsigned int color) {
        Novice::DrawLine(X(x), Y(y), X(bx), Y(by), color);
    }
#else
    inline void DrawLine(int, int, int, int, unsigned int) {}
#endif

    // 予告やワイヤーは白テクスチャの細い帯で描画する。
    inline void DrawStrip(int x, int y, int bx, int by, unsigned int color) {
        const int ax = X(x), ay = Y(y), endX = X(bx), endY = Y(by);
        const float dx = static_cast<float>(endX) - static_cast<float>(ax);
        const float dy = static_cast<float>(endY) - static_cast<float>(ay);
        const float lengthSquared = dx * dx + dy * dy;
        if (lengthSquared == 0.0f) return;
        const int texture = GetTexture(TextureType::White1x1).tHandle;
        if (texture < 0) return;

        // 端点が整数座標でも斜めの帯が潰れない幅にする。
        const float halfWidth = 0.75f / std::sqrt(lengthSquared);
        const int nx = static_cast<int>(std::lround(-dy * halfWidth));
        const int ny = static_cast<int>(std::lround(dx * halfWidth));
        Novice::DrawQuad(ax - nx, ay - ny, endX - nx, endY - ny,
            ax + nx, ay + ny, endX + nx, endY + ny, 0, 0, 1, 1, texture, color);
    }
    template<class Fill> inline void DrawTriangle(int ax, int ay, int bx, int by, int cx, int cy, unsigned int c, Fill f) {
        Novice::DrawTriangle(X(ax), Y(ay), X(bx), Y(by), X(cx), Y(cy), c, f);
    }
    inline void DrawQuad(int ax, int ay, int bx, int by, int cx, int cy, int dx, int dy, int u, int v, int w, int h, int tex, unsigned int c) {
        Novice::DrawQuad(X(ax), Y(ay), X(bx), Y(by), X(cx), Y(cy), X(dx), Y(dy), u, v, w, h, tex, c);
    }
    inline void DrawSprite(int x, int y, int tex, float sx, float sy, float a, unsigned int c) {
        Novice::DrawSprite(X(x), Y(y), tex, Scale(sx), Scale(sy), a, c);
    }
    inline void DrawSpriteRect(int x, int y, int u, int v, int w, int h, int tex, float sx, float sy, float a, unsigned int c) {
        Novice::DrawSpriteRect(X(x), Y(y), u, v, w, h, tex, Scale(sx), Scale(sy), a, c);
    }
#ifndef PORTAL_RELEASE
    template<class... Args> inline void ScreenPrintf(int x, int y, const char* fmt, Args... args) {
        Novice::ScreenPrintf(X(x), Y(y), fmt, args...);
    }
#else
    template<class... Args> inline void ScreenPrintf(int, int, const char*, Args...) {}
#endif
}
