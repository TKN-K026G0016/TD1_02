#include "Camera.h"
#include "RenderCamera.h"

#include "Vector2.h"
#include "Common.h"
#include "Matrix.h"
#include "Tool.h"
#include "CameraBackgroundTuning.h"
#include <cmath>
#include <algorithm>


struct Camera {
    //座標
    Vector2 pos = { 640, 360 };
    Vector2 shakeOffset = {};
    int shakeRemaining = 0;
    int shakeTotal = 0;
    float shakePower = 0.0f;
    int shakeTick = 0;
    bool bossMashCamera = false;
    Vector2 mashFocus = { 640.0f,360.0f };
    float followTargetY = 360.0f; // 上下スクロール用の目標値
    float zoomPunch = 0.0f;
    int zoomPunchRemaining = 0;
    int zoomPunchTotal = 0;

    //ズーム率
    float zoom = 1.0f; // 【サイズ厳守】ボス256x256を画面上でも1倍表示

    //回転量
    float rotateTheta = 0.0f;

    //描画範囲
    Vector2 viewSize = { ToFloat(kWindowSize.x), ToFloat(kWindowSize.y) };

    //画面変換行列
    Matrix3x3 worldToScreenMatrix = {};
};
Camera camera;
static bool largeArenaCamera = false;
static float zoomOverride = 0.0f;         // 0より大きい間は、この倍率へ寄る/引く(1未満=引き。演出用)
static Vector2 extraScreenOffset = {};    // 画面上のずらし量(px・Y下向き)。ボスだけを動かす演出用
void SetCameraZoomOverride(float zoom) { zoomOverride = zoom; }
static bool freeArenaCamera = false;   // true: 大型アリーナでもステージ外まで映す(撃破後イベント用。足りない所は描画側で地面を伸ばす)
void SetLargeArenaCameraFree(bool enabled) { freeArenaCamera = enabled; }
void SetExtraScreenOffset(float x, float y) { extraScreenOffset = { x,y }; }
static Vector2 largeTarget{};
void SetLargeArenaCamera(bool enabled, float x, float y) {
    if (enabled && !largeArenaCamera) camera.zoom = (std::max)(1.0f, CameraBackgroundTuning::Current().zoom);
    largeArenaCamera = enabled;largeTarget = { x,y };
}

/// <summary>
/// 画面変換行列の更新処理
/// </summary>
/// <param name=""></param>
static void UpdateWorldToScreenMatrix(void) {
    //ワールド行列作成
    Matrix3x3 worldMatrix = MakeWorldMatrix({ 1.0f / camera.zoom, 1.0f / camera.zoom }, camera.rotateTheta,
        { camera.pos.x + camera.shakeOffset.x, camera.pos.y + camera.shakeOffset.y });
    //ビュー行列
    Matrix3x3 viewMatrix = Inverse(worldMatrix);
    //正射影行列
    Matrix3x3 orthoMatrix = MakeOrthoMatrix(camera.viewSize);
    //ビューポート行列
    Matrix3x3 viewportMatrix = MakeViewportMatrix(camera.viewSize);


    camera.worldToScreenMatrix = Multiply(viewMatrix, orthoMatrix);
    camera.worldToScreenMatrix = Multiply(camera.worldToScreenMatrix, viewportMatrix);
}


void InitCamera(void) {
    camera = {};
    largeArenaCamera = false;
    freeArenaCamera = false;
    largeTarget = {};
    zoomOverride = 0.0f;
    extraScreenOffset = {};
    UpdateWorldToScreenMatrix();   // ゼロ行列のままToScreenが呼ばれると w==0 でassertする
}

void SetBossMashCamera(bool enabled, float bossX, float bossY) {
    camera.bossMashCamera = enabled;
    camera.mashFocus = { bossX,bossY };
}

void SetCameraFollowY(float playerWorldY) {
    // 【ステージ1】固定カメラ。ワイヤー回避中も視界を上下させない。
    // 関数名はほかのステージが使っても困らないよう残している。
    (void)playerWorldY;
    camera.followTargetY = 360.0f;
}

static bool cameraHold = false;
static int blendFrames = 0, blendT = 0;
static float blendStartZoom = 1.0f;
static Vector2 blendStartPos = {};

void HoldCameraNeutral(bool enabled) {
    cameraHold = enabled;
    if (enabled && !largeArenaCamera) {
        blendT = blendFrames = 0;
        camera.zoom = 1.0f;
        camera.pos = { 640.0f, 360.0f };
        camera.shakeOffset = {};
        UpdateWorldToScreenMatrix();
    }
}

void BlendCameraToGoal(int frames) {
    blendStartZoom = camera.zoom;
    blendStartPos = camera.pos;
    blendFrames = frames > 0 ? frames : 0;
    blendT = 0;
}

void UpdateCamera(void) {
    if (cameraHold && !largeArenaCamera) {   // ラウンド演出中は等倍・中央のまま動かさない
        camera.zoom = 1.0f;
        camera.pos = { 640.0f, 360.0f };
        camera.shakeOffset = {};
        UpdateWorldToScreenMatrix();
        return;
    }
    // 座標をいきなり変えず、8%ずつ追従。描画を一切増やさず滑らかにする。
    // カメラ設定：従来の固定モードを初期値として維持。
    if (largeArenaCamera) {
        const auto& cfg = CameraBackgroundTuning::Current();
        const float baseZoom = (std::max)(1.0f, cfg.zoom);
        const float largeGoal = zoomOverride > 0.0f ? zoomOverride
            : camera.bossMashCamera ? (std::max)(1.28f, baseZoom) : baseZoom;
        camera.zoom += (largeGoal - camera.zoom) * 0.15f;
        const float hx = 640.0f / camera.zoom, hy = 360.0f / camera.zoom;
        const Vector2 focus = camera.bossMashCamera ? camera.mashFocus : largeTarget;
        const float x = freeArenaCamera ? focus.x : (std::max)(hx, (std::min)(2500.0f - hx, focus.x));
        const float y = freeArenaCamera ? focus.y : (std::max)(hy, (std::min)(1080.0f - hy, focus.y));
        const float ease = camera.bossMashCamera ? 0.12f : cfg.followEase;
        camera.pos.x = camera.pos.x + (x - camera.pos.x) * ease;
        camera.pos.y = camera.pos.y + (y - camera.pos.y) * ease;
        if (!freeArenaCamera) {
            camera.pos.x = (std::max)(hx, (std::min)(2500.0f - hx, camera.pos.x));
            camera.pos.y = (std::max)(hy, (std::min)(1080.0f - hy, camera.pos.y));
        }
        CameraBackgroundTuning::cameraX = camera.pos.x; CameraBackgroundTuning::cameraY = camera.pos.y;
        if (camera.shakeRemaining > 0) {
            const float decay = float(camera.shakeRemaining) / float((std::max)(1, camera.shakeTotal));
            ++camera.shakeTick;
            camera.shakeOffset = { std::sin(camera.shakeTick * 2.37f) * camera.shakePower * decay,std::cos(camera.shakeTick * 1.71f) * camera.shakePower * decay };
            --camera.shakeRemaining;
        }
        else camera.shakeOffset = {};
        UpdateWorldToScreenMatrix(); return;
    }
    auto& t = CameraBackgroundTuning::Current();
    float goalZoom = camera.bossMashCamera ? 1.28f
        : (std::max)(1.0f, t.zoom); // ステージより広い範囲を見せない
    if (zoomOverride > 0.0f) goalZoom = zoomOverride;   // 演出で引く時だけ、1未満(ステージの外が映る)を許す
    // ラウンド演出の直後は、等倍から本来の倍率・位置へ、なめらかに(ゆっくり始まりゆっくり止まる)移る
    float blendS = -1.0f;
    if (blendT < blendFrames) {
        ++blendT;
        const float k = static_cast<float>(blendT) / static_cast<float>(blendFrames);
        blendS = k * k * (3.0f - 2.0f * k);
    }
    if (blendS >= 0.0f) {
        camera.zoom = blendStartZoom + (goalZoom - blendStartZoom) * blendS;
    }
    else {
        camera.zoom += (goalZoom - camera.zoom) * 0.12f;
        if (std::fabs(camera.zoom - goalZoom) < 0.001f) camera.zoom = goalZoom;
    }
    const float wantedX = (t.follow ? CameraBackgroundTuning::targetX : 640.0f) + t.offsetX;
    const float wantedY = (t.follow ? CameraBackgroundTuning::targetY : 360.0f) + t.offsetY;
    const float focusX = camera.bossMashCamera ? camera.mashFocus.x
        : CameraBackgroundTuning::Clamp(wantedX, t.minX, t.maxX);
    const float focusY = camera.bossMashCamera ? camera.mashFocus.y
        : CameraBackgroundTuning::Clamp(wantedY, t.minY, t.maxY);
    const float ease = camera.bossMashCamera ? 0.12f : CameraBackgroundTuning::Clamp(t.followEase, 0.01f, 1.0f);
    if (blendS >= 0.0f) {
        camera.pos.x = blendStartPos.x + (focusX - blendStartPos.x) * blendS;
        camera.pos.y = blendStartPos.y + (focusY - blendStartPos.y) * blendS;
    }
    else {
        camera.pos.x += (focusX - camera.pos.x) * ease;
        camera.pos.y += (focusY - camera.pos.y) * ease;
    }
    // 【ステージ外の映り込み防止】カメラの画面端がステージ境界を越えないよう制限。
    // 画面と同じ1280x720の固定ステージでは、等倍ならカメラ中心は固定になる。
    // 拡大中は、見える範囲に応じた分だけ追従できる。
    const float halfViewX = camera.viewSize.x * 0.5f / camera.zoom;
    const float halfViewY = camera.viewSize.y * 0.5f / camera.zoom;
    const float midX = 640.0f, midY = 360.0f;
    const float limitX = (std::max)(0.0f, midX - halfViewX);
    const float limitY = (std::max)(0.0f, midY - halfViewY);
    camera.pos.x = (std::max)(midX - limitX, (std::min)(midX + limitX, camera.pos.x));
    camera.pos.y = (std::max)(midY - limitY, (std::min)(midY + limitY, camera.pos.y));
    CameraBackgroundTuning::cameraX = camera.pos.x;
    CameraBackgroundTuning::cameraY = camera.pos.y;
    // ボス着地や外装剥がれでは、一瞬だけ世界を拡大する。オブジェクト追加なし。
    if (camera.zoomPunchRemaining > 0) {
        // ズームは上の専用補間で制御。既存のPunch演出はシェイク優先。
        --camera.zoomPunchRemaining;
    }
    else {
        // 通常時は上の補間で1.0fへ戻す。
    }
    if (camera.shakeRemaining > 0) {
        float decay = static_cast<float>(camera.shakeRemaining) /
            static_cast<float>(camera.shakeTotal > 0 ? camera.shakeTotal : 1);
        ++camera.shakeTick;
        camera.shakeOffset.x = std::sin(camera.shakeTick * 2.37f) * camera.shakePower * decay;
        camera.shakeOffset.y = std::cos(camera.shakeTick * 1.71f) * camera.shakePower * decay;
        --camera.shakeRemaining;
    }
    else {
        camera.shakeOffset = {};
    }
    UpdateWorldToScreenMatrix();
}

void PunchCamera(float zoomAmount, int frames) {
    if (zoomAmount <= 0.0f || frames <= 0) return;
    camera.zoomPunch = zoomAmount;
    camera.zoomPunchRemaining = frames;
    camera.zoomPunchTotal = frames;
}

void ShakeCamera(float power, int frames) {
    if (frames <= 0 || power <= 0.0f) return;
    camera.shakePower = power;
    camera.shakeTotal = frames;
    camera.shakeRemaining = frames;
    camera.shakeTick = 0;
}

#pragma region 関数: 外部参照用

/// <summary>
/// カメラの拡大率取得
/// </summary>
/// <returns>camera.zoom</returns>
float GetCameraZoom(void) {
    const auto* s = RenderCamera::Current();
    if (!s || s->mode == RenderCamera::Legacy) return camera.zoom;
    return s->scale * (s->mode == RenderCamera::Linked && s->zoom ? camera.zoom : 1.0f);
}

/// <summary>
/// 画面変換行列の取得
/// </summary>
/// <returns>camera.worldToScreenMatrix</returns>
static Matrix3x3 WorldToScreenBase(void) {
    const auto* s = RenderCamera::Current();
    if (!s || s->mode == RenderCamera::Legacy) return camera.worldToScreenMatrix;
    const bool linked = s->mode == RenderCamera::Linked;
    const float z = GetCameraZoom();
    const float cx = linked && s->x ? camera.pos.x : 640.0f;
    const float cy = linked && s->y ? camera.pos.y : 360.0f;
    const float shx = linked && s->shake ? camera.shakeOffset.x : 0.0f;
    const float shy = linked && s->shake ? camera.shakeOffset.y : 0.0f;
    Matrix3x3 m = { {{z,0,0},{0,-z,0},{640.0f - (cx + shx) * z + s->offsetX,360.0f + (cy + shy) * z + s->offsetY,1}} };
    return m;
}

/// <summary>
/// 画面変換行列の取得(SetExtraScreenOffsetのずらしを含む)
/// </summary>
Matrix3x3 GetWorldToScreenMatrix(void) {
    const Matrix3x3 base = WorldToScreenBase();
    if (extraScreenOffset.x == 0.0f && extraScreenOffset.y == 0.0f) return base;
    const Matrix3x3 shift = MakeWorldMatrix({ 1.0f, 1.0f }, 0.0f, extraScreenOffset);   // 画面座標で(x,y)pxずらす
    return Multiply(base, shift);
}

#pragma endregion
