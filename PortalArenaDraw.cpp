#include "GameViewport.h"
#include "RenderCameraDraw.h"
#include "GameHudEditor.h"
#include "AssetEditor.h"
#include "CameraBackgroundTuning.h"
#include "PortalArena.h"
#include "ExactPlayerBattle.h"
#include "MiniUnityEditor.h"
#include "PortalDraw.h"
#include "PortalMath.h"
#include "BossBase.h"
#include "Play_Ui.h"

#include "Texture.h"
#include "Effect.h"

#include <Novice.h>
#include <cmath>

#pragma region データ: Coaster

struct DataCoaster {
    int limit = 6;

    Vector2 startPos = { 110, 60 };
    float intervalX = 210;

    Vector2 size = { 256, 128 };

    Texture texture = {};
    bool onceLoad = false;
};
static DataCoaster dataCoaster;

#pragma endregion

using namespace PortalMath;
namespace {
    // 背景のみスクロール。ワールド座標/当たり判定へは干渉しない。
    // 描画済み画像ハンドルを再利用するので、フレーム中に画像をロードしない。
    bool DrawParallax(AssetEditor::Slot background, const Texture* fallback = nullptr) {
        using namespace CameraBackgroundTuning;
        const Settings& cfg = Current();
        if (!cfg.parallax) {
            if (AssetEditor::DrawBackground(background)) return true;
            if (!fallback || !CanDrawTexture(*fallback)) return false;
            DrawTextureAsObj(*fallback, { 640, 360 }, { 1280, 720 }, 0.0f, false);
            return true;
        }
        // 追加PNG 1・2はステージ2の中景・近景として描画する。
        const AssetEditor::Slot slots[] = { background, AssetEditor::Custom1, AssetEditor::Custom2 };
        const int layerCount = BackgroundLayerCount(background == AssetEditor::Background2);
        bool drew = false;
        for (int i = 0; i < layerCount; ++i) {
            const auto& a = AssetEditor::assets[slots[i]];
            const bool registered = a.handle >= 0 && a.width > 0 && a.height > 0;
            const bool useFallback = !registered && i == 0 && fallback && CanDrawTexture(*fallback);
            if (!registered && !useFallback) continue;
            const int handle = useFallback ? fallback->tHandle : a.handle;
            const int sourceW = useFallback ? fallback->refSize.x : a.width;
            const int sourceH = useFallback ? fallback->refSize.y : a.height;
            const float scale = useFallback ? 1.0f : AssetEditor::Scale(slots[i]);
            const int w = (std::max)(1, int(1280.0f * scale));
            const int h = (std::max)(1, int(720.0f * scale));
            if (w > 8192 || h > 8192) continue;
            const float raw = (RenderCamera::IsOverride() ? 0.0f : (cameraX - 640.0f) * cfg.speeds[i]) + backgroundTime * cfg.autoSpeed[i];
            const float wrapped = std::fmod(raw, float(w));
            const float shift = wrapped < 0 ? wrapped + float(w) : wrapped;
            const int y = (720 - h) / 2;
            // 必要な枚数だけを描画。無制限の繰り返しを避ける。
            for (int x = -int(shift) - w;x < 1280;x += w) {
                RenderCameraDraw::Quad(x, y, x + w, y, x, y + h, x + w, y + h,
                    0, 0, sourceW, sourceH, handle, WHITE);
            }
            drew = true;
        }
        return drew;
    }
    void DrawCoaster(int frame) {
        //背景
        RenderCamera::Scope camera(RenderCamera::Background);
        if (!DrawParallax(AssetEditor::Background2))
            PortalDraw::Box({ 640, 360 }, 1500, 800, 0x19364CFF);
        const int farShift = (frame % 240) * 3;
        for (int i = -1; i < 10; ++i) {
            const float x = static_cast<float>(i * 240 - farShift);
            const float height = 100.0f + ((i + 1) % 3) * 40.0f;
            PortalDraw::Box({ x, 70.0f + height * 0.5f }, 160, height, 0x28526AFF);
        }


        camera.Set(RenderCamera::Floor);

        //レールの描画
        const int railShift = (frame % 10) * 12;
        PortalDraw::Box({ 640, 15 }, 1400, 7, 0x86ACB5FF);
        for (int i = 0; i < 12; ++i) {
            const float x = static_cast<float>(i * 120 - railShift);
            PortalDraw::Line({ x, 15 }, { x - 38.0f, -7 }, 0x43667DFF);
        }

        PortalDraw::Box({ 640, 44 }, 1270, 34, 0x2B3555FF);
        PortalDraw::Box({ 640, 62 }, 1270, 5, 0xFFBB62FF);

        //コースターの描画
        if (!dataCoaster.onceLoad) {
            dataCoaster.texture = GetTexture(TextureType::Coaster);
            dataCoaster.onceLoad = true;
        }

        UpdateAnimation(dataCoaster.texture);
        for (int i = 0; i < dataCoaster.limit; i++) {
            if (GetIsCoasterBroken() && (i == 2 || i == 3)) continue;

            Vector2 pos = { dataCoaster.startPos.x + dataCoaster.intervalX * i, dataCoaster.startPos.y };
            DrawTextureAsObj(dataCoaster.texture, pos, dataCoaster.size, 0.0f, false);
        }

        //コースターの描画
        //for (int i = 0; i < 8; ++i) {
        //    const float x = 80.0f + 160.0f * i;
        //    PortalDraw::Box({ x, 44 }, 110, 16, 0x52658AFF);
        //    PortalDraw::Circle({ x, 21 }, 12.0f, 0x141C30FF);
        //}

        //上空のガイドライン
        //PortalDraw::Line({ 55, 515 }, { 1225, 515 }, 0x648DA4FF);
    }
}

// ------------------------------------------------------------------------
// 【関数】PortalArena::DrawWorld()
// 何をする？ 背景、床、移動杭などを描画。ボスより先に呼ぶ。
// 読み方：引数を確認 → ifで早期終了する条件 → 最後に更新/戻り値を確認。
// ------------------------------------------------------------------------
void PortalArena::DrawWorld() const {
    RenderCamera::Scope camera(RenderCamera::Background);
#pragma region 背景描画
    // 【描画制限対策】固定アリーナは背景1BOX＋床2BOXのみ。
    // 上空の出口や高い壁は置かず、ワイヤーを「攻撃回避」に使わせる。
    if (coasterStage_) {
        DrawCoaster(frame_);
        camera.Set(RenderCamera::Floor);
        AssetEditor::DrawImageRect(AssetEditor::Floor2, 0, 656, 1280, 64);
        if (stage2_.IsSplit()) {
            //PortalDraw::Box({ 640.0f,44.0f }, 180.0f, 52.0f, 0x19364CFF);
            //PortalDraw::Box({ 535.0f,44.0f }, 14.0f, 60.0f, 0xEB687AFF);
            //PortalDraw::Box({ 745.0f,44.0f }, 14.0f, 60.0f, 0xEB687AFF);

            //DrawTextureAsObj(bg1Form2Texture, { 640, 360 }, { 1280, 720 }, 0.0f, false);
            //DrawTextureAsObj(bg2Form2Texture, { 640, 360 }, { 1280, 720 }, 0.0f, false);
            //DrawTextureAsObj(bg3Form2Texture, { 640, 360 }, { 1280, 720 }, 0.0f, false);
        }
    }
    else {
        if (!DrawParallax(AssetEditor::Background1, &bgForm1Texture))
            PortalDraw::Box({ 640.0f,360.0f }, 1500.0f, 800.0f, 0xAECBD7FF);
        camera.Set(RenderCamera::Floor);
        if (!AssetEditor::DrawImageRect(AssetEditor::Floor1, 0, 656, 1280, 64))
            PortalDraw::Box({ 640.0f,26.0f }, 1270.0f, 76.0f, 0x31364EFF);

        PortalDraw::Box({ 640.0f,64.0f }, 1270.0f, 5.0f, 0xA2A8C4FF);


        //DrawTextureAsObj(bg1Stage2Texture, { 640, 360 }, { 1280, 720 }, 0.0f, false);
        //DrawTextureAsObj(bg2Stage2Texture, { 640, 360 }, { 1280, 720 }, 0.0f, false);
        //DrawTextureAsObj(bg3Stage2Texture, { 640, 360 }, { 1280, 720 }, 0.0f, false);


    }

    DrawPlayUiAsBackground();
    //背景エフェクト
    DrawEffectAsBG();

#pragma endregion

    // 背景GPと照準は共通プレイヤーの描画に任せる。

}

// ------------------------------------------------------------------------
// 【関数】PortalArena::DrawPlayer()
// 何をする？ プレイヤーと触手を描画。ボスより後に呼ぶことで手前になる。
// 読み方：引数を確認 → ifで早期終了する条件 → 最後に更新/戻り値を確認。
// ------------------------------------------------------------------------
void PortalArena::DrawPlayer() const {
    // ボスの描画後に呼ぶと、プレイヤーと触手がボスより手前に描かれる。
    if (coasterStage_) { RenderCamera::Scope camera(RenderCamera::Attack); stage2_.Draw(); }
    ExactPlayerBattle::Draw();
    player_.DrawDamageHitboxes(GameHudEditor::UsesHp());
}

// ------------------------------------------------------------------------
// 【関数】PortalArena::Draw()
// 何をする？ 現在の状態を画面に表示する。基本的にゲームの座標やHPは変えない。
// 読み方：引数を確認 → ifで早期終了する条件 → 最後に更新/戻り値を確認。
// ------------------------------------------------------------------------
void PortalArena::Draw() const {
    // 互換用。Stage.cppでは DrawWorld/DrawPlayer を別々に呼ぶ。
    DrawWorld();
    DrawPlayer();
}

// ------------------------------------------------------------------------
// 【関数】PortalArena::DrawHUD()
// 何をする？ 操作説明やHP等の固定UIを描く。カメラを通さない。
// 読み方：引数を確認 → ifで早期終了する条件 → 最後に更新/戻り値を確認。
// ------------------------------------------------------------------------
void PortalArena::DrawHUD() const {
    RenderCamera::Scope camera(RenderCamera::Text);
    if (coasterStage_) stage2_.DrawHud();
    RenderCameraDraw::Print(18, 12, "A/D MOVE  SPACE JUMP  Q/J LEFT ARM  E/K RIGHT ARM  SHIFT RELEASE");
    RenderCameraDraw::Print(18, 32, "HOLD: GRAB AND REEL / RELEASE: LET GO (100%%: PEEL)");
    const int screw = armorTension_.DisplayTarget();
    if (screw >= 0 && ScrewExists(screw)) {
        const float loose = armorTension_.Loosen(screw);
        RenderCameraDraw::Print(18, 106, "SCREW %d  LOOSEN %d%%", screw, static_cast<int>(loose * 100.0f));
    }
    if (armorTension_.ResultFrames() > 0)
        RenderCameraDraw::Print(18, 160, "%s", armorTension_.LastSuccess() ? "ARMOR REMOVED" : "ROPE SNAPPED");
}


// 追加ネジは画像が未登録でも独立した破壊対象として描く。
void PortalArena::DrawCustomScrews() const {
    RenderCamera::Scope camera(RenderCamera::Grip);
    for (int id = PeelEditor::kCustomFirst;id < PeelEditor::kTargetCount;++id)if (ScrewExists(id)) {
        auto p = GetScrewWorldPosition(id);
        PortalDraw::Circle(p, 22, 0xE5B65CFF);
        PortalDraw::Circle(p, 15, 0x384053FF);
        PortalDraw::Line({ p.x - 10,p.y }, { p.x + 10,p.y }, 0xFFFFFFFF);
        const float loosen = GetPartLoosen(id);
        if (RenderCamera::Visible()) {
            const Vector2i label = PortalDraw::ToScreen({ p.x,p.y + 31 });
            GameViewport::ScreenPrintf(label.x - 12, label.y - 8, "%d%%", static_cast<int>(loosen * 100.0f));
        }
    }
}
