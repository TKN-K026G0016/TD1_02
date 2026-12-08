#pragma once
#include "GameViewport.h"
#include "PortalMath.h"
#include "RenderCamera.h"
#include "Camera.h"
#include "Tool.h"
#include <Novice.h>
#include <cmath>

// ポータルのワールド座標を既存のCameraに合わせて描画する。
// オリジナル版の「720-y」固定スクリーン変換から変更。
namespace PortalDraw {
    inline bool showPlayerHitbox = false;
    inline Vector2i ToScreen(Vector2 p) {
        return ConvertVector2(Transform(p, GetWorldToScreenMatrix()));
    }
    inline int Scale(float value) {
        int px = static_cast<int>(std::round(value * GetCameraZoom()));
        return px > 0 ? px : 1;
    }
    inline void Circle(Vector2 p, float r, unsigned int c, bool fill = true) {
        if (!RenderCamera::Visible())return;
        Vector2i s = ToScreen(p);
        GameViewport::DrawEllipse(s.x, s.y, Scale(r), Scale(r), 0.0f, c,
            fill ? kFillModeSolid : kFillModeWireFrame);
    }
    inline void Line(Vector2 a, Vector2 b, unsigned int c) {
        if (!RenderCamera::Visible())return;
        Vector2i p = ToScreen(a);
        Vector2i q = ToScreen(b);
        GameViewport::DrawLine(p.x, p.y, q.x, q.y, c);
    }
    inline void DrawStrip(Vector2 a, Vector2 b, unsigned int color) {
        if (!RenderCamera::Visible()) return;
        const Vector2i start = ToScreen(a), end = ToScreen(b);
        GameViewport::DrawStrip(start.x, start.y, end.x, end.y, color);
    }
    inline void Box(Vector2 center, float w, float h, unsigned int c) {
        if (!RenderCamera::Visible())return;
        Vector2i s = ToScreen(center);
        int width = Scale(w);
        int height = Scale(h);
        GameViewport::DrawBox(s.x - width / 2, s.y - height / 2,
            width, height, 0.0f, c, kFillModeSolid);
    }
    inline void WarningBox(Vector2 center, float w, float h, unsigned int color) {
        if (!RenderCamera::Visible()) return;
        const Vector2i point = ToScreen(center);
        const int width = Scale(w), height = Scale(h);
        GameViewport::DrawWarningBox(point.x - width / 2, point.y - height / 2,
            width, height, color, kFillModeSolid);
    }
    inline void FillRect(Vector2 center, float w, float h, unsigned int color) {
        if (!RenderCamera::Visible()) return;
        const Vector2i point = ToScreen(center);
        const int width = Scale(w), height = Scale(h);
        GameViewport::FillRect(point.x - width / 2, point.y - height / 2, width, height, color);
    }
    // 【空中回転攻撃の描画】BOXのみ回転させる。物理判定は回転させない。
    // Noviceの描画角はスクリーン基準なので、+Y上向きの角度を反転する。
    inline void RotatedBox(Vector2 center, float w, float h, float worldAngle, unsigned int c) {
        if (!RenderCamera::Visible())return;
        Vector2i s = ToScreen(center);
        const int width = Scale(w);
        const int height = Scale(h);
        GameViewport::DrawBox(s.x - width / 2, s.y - height / 2, width, height,
            -worldAngle, c, kFillModeSolid);
    }
}
