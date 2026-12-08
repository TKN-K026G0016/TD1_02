#pragma once
// 画面座標で描いていた旧コードを、必要な場合だけ共通カメラへ接続する。
#include "GameViewport.h"
#include "RenderCamera.h"
#include "Camera.h"
#include "Tool.h"
#include <Novice.h>
namespace RenderCameraDraw {
    inline Vector2i Point(int x, int y, int height = 720, bool legacyWorld = false) {
        if (!RenderCamera::IsOverride() && !legacyWorld) return { x,y };
        // OFFは標準720画面基準のワールド座標変換。旧画面座標のUIはそのまま。
        return ConvertVector2(Transform({ float(x),float(height - y) }, GetWorldToScreenMatrix()));
    }
    inline int Size(int n, bool legacyWorld = false) {
        return (RenderCamera::IsOverride() || legacyWorld) ? int(std::round(n * GetCameraZoom())) : n;
    }
    inline void Quad(int x0, int y0, int x1, int y1, int x2, int y2, int x3, int y3, int u, int v, int w, int h, int tex, unsigned int c) {
        if (!RenderCamera::Visible()) return;
        auto a = Point(x0, y0), b = Point(x1, y1), d = Point(x2, y2), e = Point(x3, y3);
        GameViewport::DrawQuad(a.x, a.y, b.x, b.y, d.x, d.y, e.x, e.y, u, v, w, h, tex, c);
    }
    template<class F> inline void Ellipse(int x, int y, int w, int h, float a, unsigned int c, F f) {
        if (!RenderCamera::Visible()) return;
        auto p = Point(x, y);GameViewport::DrawEllipse(p.x, p.y, Size(w), Size(h), a, c, f);
    }
    template<class F> inline void Box(int x, int y, int w, int h, float a, unsigned int c, F f) {
        if (!RenderCamera::Visible()) return;
        auto p = Point(x, y);GameViewport::DrawBox(p.x, p.y, Size(w), Size(h), a, c, f);
    }
    inline void FillRect(int x, int y, int w, int h, unsigned int color) {
        if (!RenderCamera::Visible()) return;
        const auto point = Point(x, y);
        GameViewport::FillRect(point.x, point.y, Size(w), Size(h), color);
    }
    inline void DrawStrip(int x, int y, int x2, int y2, unsigned int color) {
        if (!RenderCamera::Visible()) return;
        const auto start = Point(x, y), end = Point(x2, y2);
        GameViewport::DrawStrip(start.x, start.y, end.x, end.y, color);
    }
    template<class F> inline void Triangle(int x, int y, int x2, int y2, int x3, int y3, unsigned int c, F f) {
        if (!RenderCamera::Visible()) return;
        auto p = Point(x, y), q = Point(x2, y2), r = Point(x3, y3);GameViewport::DrawTriangle(p.x, p.y, q.x, q.y, r.x, r.y, c, f);
    }
    inline void Sprite(int x, int y, int tex, float sx, float sy, float angle, unsigned int c) {
        if (!RenderCamera::Visible()) return;
        auto p = Point(x, y);float z = RenderCamera::IsOverride() ? GetCameraZoom() : 1.0f;
        GameViewport::DrawSprite(p.x, p.y, tex, sx * z, sy * z, angle, c);
    }
    template<class... Args> inline void Print(int x, int y, const char* fmt, Args... args) {
        if (!RenderCamera::Visible()) return;
        auto p = Point(x, y);GameViewport::ScreenPrintf(p.x, p.y, fmt, args...);
    }
}
