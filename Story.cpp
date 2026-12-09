#include "GameViewport.h"
#include "Story.h"
#include "Cutscene.h"
#include "Tutorial.h"
#include "Scene_Manager.h"
#include "Bgm.h"
#include "PortalDraw.h"
#include "RenderCamera.h"
#include "Texture.h"
#include "TextureLoad.h"
#include "Camera.h"
#include "AssetEditor.h"
#include "BossHelpers.h"
#include "ExactPlayerBattle.h"
#include "Effect.h"
#include "Se.h"
#include <Novice.h>
#include <algorithm>
#include <cmath>
#include <string>

using namespace Cutscene;

void SetCameraZoomOverride(float zoom);   // Camera.cpp: 演出でカメラを引く(1未満)/戻す(0)
float GetCameraZoom(void);                // Camera.cpp(Camera.hにあれば重複宣言でも問題なし)

namespace {

    // ---- イベント用SE(差し替えやすいようここにまとめる)
    constexpr SeType kSeGate = SeType::PassForm2;             // ゲート(ワープ)が開く
    constexpr SeType kSeJump = SeType::Jump;                  // 主人公のジャンプ
    constexpr SeType kSeThud = SeType::BreakPartsByPeelOff2;  // 着地・ドン
    constexpr SeType kSeTentacle = SeType::ShootTenacle;          // 触手を振りかぶる
    constexpr SeType kSeSlam = SeType::BreakPartsByPeelOff1;  // 触手で叩きつけて背景がはがれる
    constexpr SeType kSeSmoke = SeType::Thunder;               // 不穏な煙
    constexpr SeType kSeFusion = SeType::FusionBossToObj;       // 黒丸の顕現・吸収
    constexpr SeType kSeSurprise = SeType::SearchAlarm;           // 「!」
    constexpr SeType kSeBoom = SeType::Explosion;             // 爆発・大きな衝撃
    constexpr SeType kSeWarning = SeType::WarningEventJingle;    // 古代兵器の出現
    constexpr SeType kSeWhoosh = SeType::FlyCutter;             // 黒丸・飛行機などが飛んでいく
    constexpr SeType kSeRumble = SeType::WingScrew;             // 地鳴り・震え

    // ---------------------------------------------------------------- 定数
    const char kDir[] = "./resources/texture/cutscene/";
    const char kPlayerDir[] = "./resources/texture/player/video_sample/";
    constexpr float kPi = 3.14159265f;
    constexpr float kFallX = 640.0f;   // 町へ落ちていくプレイヤーのx(画面の中央)
    constexpr float kPullZoom = 1.0f;   // 撃破後の演出でカメラを引く倍率(1.0=引かない)

    // 画面イメージ.png の配置(和室の帯)
    constexpr float kRoomL = 137.0f, kRoomT = 196.0f, kRoomW = 961.0f, kRoomH = 285.0f;
    constexpr Vector2 kPlayerRoom = { 713.0f, 411.0f };
    constexpr Vector2 kKotatsu = { 609.0f, 419.0f };
    constexpr Vector2 kBox = { 609.0f, 372.0f };
    constexpr Vector2 kEyeGateRoom = { 500.0f, 350.0f };
    constexpr Vector2 kPlayerGateRoom = { 830.0f, 405.0f };
    constexpr Vector2 kLandingGate = { 420.0f, 300.0f };
    constexpr Vector2 kLanding = { 420.0f, 610.0f };   // 第一ボス戦のプレイヤー初期位置(ワールド420,110)の画面座標
    constexpr Vector2 kVanish = { 640.0f, 90.0f };     // 「奥」の消失点

    // OPクロール
    constexpr int kCrawlW = 760, kCrawlH = 1800;       // crawl_op.png のサイズ
    constexpr float kCrawlSpeed = 1.2f;                // px/フレーム(最初の速さ)
    constexpr float kCrawlAccel = 5.0f;                // 最後は最初の(1+この値)倍の速さ。進むほど速くなる
    constexpr float kCrawlEndExtra = 260.0f;           // 最後の行がこの奥行きまで来たら止める
    constexpr float kHorizon = 120.0f, kBottom = 720.0f, kDepth = 620.0f;
    constexpr int kSlice = 12;
    constexpr int kBands = 12, kBandH = 60;            // 引きはがしの短冊

    constexpr unsigned int kPink = 0xFF78BCFFu, kGreen = 0x62E07AFFu, kPurple = 0x9060D0FFu;

    // ---------------------------------------------------------------- テクスチャ
    struct Tex {
        int space = -1, crawl = -1, note = -1, room = -1, kotatsu = -1, boxBody = -1, boxLid = -1;
        int cup = -1, smoke = -1, eye = -1, junk = -1, gate = -1, player = -1, plane = -1, stake = -1, castle = -1, weapon = -1;
        int skipKey = -1, skipPad = -1;   // チュートリアルと同じ「SKIP: TAB」「SKIP: (START)」(330x64)
    } tex;
    int T(const char* n) { return TextureLoad::Optional((std::string(kDir) + n).c_str()); }
    int TP(const char* n) { return TextureLoad::Optional((std::string(kPlayerDir) + n).c_str()); }
    constexpr int kPlayerAnimFrames = 6, kPlayerAnimSpeed = 5;   // 本編(ExactPlayerBattle)のplayerIdleと同じ: 6コマを5フレームごとに送る
    void LoadTextures() {
        LoadCommon();
        tex.space = T("space_bg.png");   tex.crawl = T("crawl_op.png");   tex.note = T("note_skip.png");
        tex.room = T("washitsu_bg.png"); tex.kotatsu = T("kotatsu.png");
        tex.boxBody = T("manju_box.png"); tex.boxLid = T("manju_lid.png"); tex.cup = T("teacup.png");
        tex.smoke = T("smoke.png");      tex.eye = T("black_eye.png");    tex.junk = T("junk.png");
        tex.plane = T("plane_far.png");
        tex.stake = TP("chip_grip.png");
        tex.castle = TextureLoad::Optional("./resources/texture/stage/form4/background.png");   // 本番の背景があれば優先
        if (tex.castle < 0) tex.castle = T("castle_bg.png");                                    // なければ仮の背景
        tex.weapon = TextureLoad::Optional("./resources/texture/boss/form4/boss_new.png");      // 古代兵器 = ボス4本体の絵
        tex.gate = TP("gate.png");
        // プレイヤーは本編と同じplayerIdle(AssetEditor経由)を、描く時に毎回取得する(playerIdle1.pngはもう使わない)
        tex.skipKey = TextureLoad::Optional("./resources/tutorial/ui/skip_key.png");
        tex.skipPad = TextureLoad::Optional("./resources/tutorial/ui/skip_pad.png");
    }

    // ---------------------------------------------------------------- 状態
    enum class Bg { Black, Space, Room, Falling, Town, Stage, Castle };
    struct Smoke { Vector2 p = {}, v = {}; int life = 0, maxLife = 1; float size = 0; };
    struct Junk { Vector2 p0 = {}, p = {}, v = {}; float rot = 0, vr = 0, delay = 0; int cell = 0; bool on = false; };
    constexpr int kSmoke = 40, kJunk = 40;
    constexpr int kWeaponSourceW = 3000, kWeaponSourceH = 1800;
    constexpr float kWeaponScale = 0.35f; // 1280×720のカットシーン座標に合わせる。
    constexpr Vector2 kWeaponPos = { 640.0f, 350.0f };      // 古代兵器の着地点(プレイヤーの背後)
    constexpr Vector2 kWeaponEyeOffset = { 0.0f, 5.0f };    // 本編の目は本体中心の少し下
    struct Band { float dx = 0, dy = 0, rot = 0, sc = 1, ext = 0, pull = 0, vx = 0, vy = 0, vr = 0; bool hit = false, gone = false; };

    struct World {
        Bg bg = Bg::Black;
        bool tutorial = false;
        float curtain = 0, white = 0, black = 0, blinds = 0;
        float blindsFadeSpeed = 0.03f;
        // クロールと引きはがし
        bool crawlOn = false, crawlDone = false, paper = false, peeling = false, peelDone = false;
        float crawlFront = 0, note = 0, peelT = 0, peelShake = 0;
        bool paperHit = false;                 // 触手が叩きつけて、背景が吹き飛び始めたか
        float paperVx = 0, paperVy = 0, paperVr = 0, peelFlash = 0;
        // 主人公
        bool playerOn = false, faceRight = false, hidePlayer = false, hideBoss = false;
        Vector2 player = kPlayerRoom;
        float pScale = 1, pRot = 0, squash = 0, playerAlpha = 1;
        int animFrame = 0;
        // 和室の小物
        float tea = 0, boxOn = 0, lid = 0, boxDy = 0;   // boxDy: 箱の縦ずれ(上から落ちてくる演出)
        float smokeGather = 0;   // 0〜1: 煙が目玉の位置へ集まる強さ
        Vector2 smokeTarget = {};
        bool smokeOn = false;   // trueの間、おまんじゅうから黒い煙を出し続ける(場面が変わるまで)
        // 黒丸
        bool eyeOn = false, eyeFloat = false;
        Vector2 eye = kBox, eyeFrom = {};
        float eyeScale = 0, eyeBob = 0, eyeAlpha = 1;
        // ゲート
        Vector2 gateA = kEyeGateRoom, gateB = kPlayerGateRoom;
        float gateAOpen = 0, gateBOpen = 0;
        float gateARot = 0;   // ゲートAの向き(ラジアン)。pi/2で下向きに開く横長のゲート
        unsigned int gateAColor = kPurple, gateBColor = kPink;
        float fallT = 0;
        int junkMode = 0;   // 0なし 1集まる 2飛び散る
        float gather = 0;
        bool rocketOn = false, rocketCoil = false;   // rocketCoil: 触手の先端が相手に巻き付く
        Vector2 bossOff = {};                        // 倒れた機械を動かす量(画面px)
        // 第2ボス用: 背景奥の飛行機 / 驚きマーク / 流れてくるGP
        bool planeOn = false;
        Vector2 planePos = { 1000.0f, 190.0f };
        float planeScale = 0.55f, planeTaken = 0, planeRot = 0;
        float surprise = 0;
        bool gpOn = false, gpCaught = false;
        Vector2 gp = {};
        // 第二ボス後: 上から落ちてきて、足場になる杭
        static constexpr int kStakeN = 4;
        Vector2 stake[kStakeN] = {};
        float stakeVy[kStakeN] = {}, stakeTargetY[kStakeN] = {};
        bool stakeFall[kStakeN] = {};   // 落下中
        int stakeN = 0;                 // 表示している杭の数
        float stakeBaseX = 0.0f;
        // 第4ボス用: 古代兵器
        float weaponA = 0, weaponGlow = 0, shakeAmp = 0;
        bool battleFade = false;
        Vector2 weaponPos = kWeaponPos;
        Vector2 rocketTip = {};
        Vector2 playerScreen = {}, bossScreen = {};
        Smoke smoke[kSmoke];
        Junk junk[kJunk];
        Band bands[kBands];
    };
    World w;

    Sequence seqOpening, seqTutorial, seqPre, seqPost, seqPre2, seqPost2, seqPre4;
    Sequence* cur = nullptr;
    bool openingRequested = true;   // InitStoryで流すもの。true=OP(起動時・タイトルのOPENING) / false=チュートリアル(START)
    bool lingerBlack = false;
    std::function<void()> afterFade;   // 黒フェードが明けてから呼ぶ(ROUND演出の開始)
    std::function<void()> afterBlinds; // 星型ブラインドが開ききってから呼ぶ
    std::function<void()> afterWhite;  // 白フェードが明けてから呼ぶ(第一ボスのROUND演出の開始。黒フェード側のafterFadeと同じ流れにそろえる)
    bool holdPlayer = false;   // 第一ボス前の演出のあと、戦闘の最初の1フレームまで、演出側のプレイヤー絵を出し続ける(本物の位置が決まるまでの間)
    bool overlay = false, lingerWhite = false, lingerBlinds = false, pendingPre = false, pendingPre2 = false, pendingPre3 = false;
    Vector2 gPlayerScreen = { 420.0f, 610.0f }, gBossScreen = { 860.0f, 210.0f };
    Vector2 gPlayerWorld = {};   // SetActorsで渡されたプレイヤーのワールド座標(演出の着地点と同じ場所)
    Vector2 gBossWorld = {};
    bool actorsNeedProjection = false;

    unsigned int rng = 12345u;
    float Rand01() { rng = rng * 1664525u + 1013904223u; return (float)((rng >> 8) & 0xffffff) / 16777215.0f; }
    float RandR(float a, float b) { return a + (b - a) * Rand01(); }
    float L(float a, float b, float t) { return a + (b - a) * t; }
    float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
    Vector2 LerpV(Vector2 a, Vector2 b, float t) { return { L(a.x, b.x, t), L(a.y, b.y, t) }; }
    void Shake(float power, int frames) { if (overlay) ShakeCamera(power, frames); }

    Vector2 EyePos() {
        Vector2 p = w.eye;
        if (w.eyeFloat) p.y += std::sin(w.eyeBob) * 8.0f;
        return p;
    }

    // ---------------------------------------------------------------- 更新部品
    void EmitSmoke(Vector2 o, int n) {
        for (int i = 0; i < n; ++i) {
            for (Smoke& s : w.smoke) {
                if (s.life > 0) continue;
                s.p = { o.x + RandR(-20, 20), o.y + RandR(-10, 6) };
                s.v = { RandR(-1.2f, 1.2f), RandR(-3.2f, -1.2f) };
                s.maxLife = s.life = 50 + (int)RandR(0, 30);
                s.size = RandR(30, 52);
                break;
            }
        }
    }
    void UpdateSmoke() {
        for (Smoke& s : w.smoke) {
            if (s.life <= 0) continue;
            --s.life;
            s.p.x += s.v.x; s.p.y += s.v.y;
            s.v.x *= 0.99f;
            s.size += 0.8f;
            if (w.smokeGather > 0.01f) {   // 煙が一点(目玉の位置)へ吸い寄せられる
                const float g = w.smokeGather;
                const float dx = w.smokeTarget.x - s.p.x, dy = w.smokeTarget.y - s.p.y;
                s.p.x += dx * 0.10f * g; s.p.y += dy * 0.10f * g;
                s.size -= 1.3f * g;
                if (s.size < 14.0f) s.size = 14.0f;
                if (g > 0.3f && dx * dx + dy * dy < 14.0f * 14.0f) s.life = 0;
            }
        }
    }
    void InitGather() {
        for (int i = 0; i < kJunk; ++i) {
            Junk& j = w.junk[i];
            const int edge = static_cast<int>(RandR(0.0f, 4.0f));
            if (edge == 0) j.p0 = { -RandR(40.0f, 200.0f), RandR(0.0f, 720.0f) };
            else if (edge == 1) j.p0 = { 1280.0f + RandR(40.0f, 200.0f), RandR(0.0f, 720.0f) };
            else if (edge == 2) j.p0 = { RandR(0.0f, 1280.0f), -RandR(40.0f, 200.0f) };
            else j.p0 = { RandR(0.0f, 1280.0f), 720.0f + RandR(40.0f, 200.0f) };
            j.delay = RandR(0.0f, 0.5f);
            j.cell = i % 4;
            j.rot = RandR(0, 6.28f);
            j.vr = RandR(-0.25f, 0.25f);
            j.on = true;
        }
        w.junkMode = 1;
    }
    void SpawnBurst(Vector2 o, int n) {
        for (int i = 0; i < kJunk && i < n; ++i) {
            Junk& j = w.junk[i];
            j.p = { o.x + RandR(-40, 40), o.y + RandR(-40, 20) };
            j.v = { RandR(-9, 9), RandR(-16, -4) };
            j.rot = RandR(0, 6.28f);
            j.vr = RandR(-0.3f, 0.3f);
            j.cell = i % 4;
            j.on = true;
        }
        w.junkMode = 2;
    }
    void EmitBossExplosionBurst(Vector2 center, float screenOffsetY = 0.0f) {
        const float halfWidth = RenderCamera::stage == 1
            ? BossHelpers::Stage2VisualHalfWidth()
            : BossStage1::kBossWidth * 0.5f;
        const float halfHeight = RenderCamera::stage == 1
            ? BossHelpers::Stage2VisualHalfHeight()
            : BossStage1::kBossHeight * 0.5f;
        const float zoom = GetCameraZoom();
        Vector2i screenCenter;
        {
            RenderCamera::Scope camera(RenderCamera::Attack);
            screenCenter = PortalDraw::ToScreen(center);
        }
        screenCenter.y += static_cast<int>(screenOffsetY);
        const float screenHalfWidth = halfWidth * zoom;
        const float screenHalfHeight = halfHeight * zoom;
        if (screenCenter.x + screenHalfWidth < 0.0f || screenCenter.x - screenHalfWidth > 1280.0f ||
            screenCenter.y + screenHalfHeight < 0.0f || screenCenter.y - screenHalfHeight > 720.0f) return;

        center.y -= screenOffsetY / zoom;
        for (int i = 0; i < 2; ++i) {
            CreateExplosionEffect({ center.x + RandR(-halfWidth * 0.85f, halfWidth * 0.85f),
                center.y + RandR(-halfHeight * 0.75f, halfHeight * 0.75f) }, TypeDrawEffect::Obj);
        }
    }
    void UpdateJunk() {
        if (w.junkMode == 1) {
            for (Junk& j : w.junk) j.rot += j.vr;
        }
        else if (w.junkMode == 2) {
            for (Junk& j : w.junk) {
                if (!j.on) continue;
                j.p.x += j.v.x; j.p.y += j.v.y;
                j.v.y += 0.7f;
                j.rot += j.vr;
                if (j.p.y > 800.0f) j.on = false;
            }
        }
    }
    // 触手で背景を叩きつける。衝撃で背景が左下へ飛び、触手は引っ込む。
    constexpr float kPeelWind = 18.0f;      // 振りかぶる(触手が出てきて持ち上がる)フレーム
    constexpr float kPeelHold = 6.0f;       // 一瞬ためる
    constexpr float kPeelSlam = 5.0f;       // 叩きつける(速い)
    constexpr float kPeelStay = 8.0f;       // 叩きつけたまま押さえる
    constexpr float kPeelBack = 12.0f;      // 触手が戻るフレーム
    constexpr float kPeelGravity = 1.6f;
    const Vector2 kPeelOrigin = { 1340.0f, 360.0f };
    const Vector2 kPeelRaise = { 820.0f, -60.0f };    // 振りかぶった先端(画面の右上)
    const Vector2 kPeelImpact = { 520.0f, 470.0f };   // 叩きつける先(背景の真ん中あたり)
    constexpr float kPeelHitT = kPeelWind + kPeelHold + kPeelSlam;
    void UpdatePeel() {
        w.peelT += 1.0f;
        w.peelShake *= 0.86f;
        w.peelFlash *= 0.80f;
        Band& p = w.bands[0];   // 背景全体の動き
        if (!w.paperHit && w.peelT >= kPeelHitT) {   // 叩きつけた瞬間 → 背景が吹き飛ぶ
            w.paperHit = true;
            w.paperVx = -36.0f;
            w.paperVy = -10.0f;
            w.paperVr = -0.03f;
            w.peelShake = 26.0f;
            PlaySe(kSeSlam);
            PlayBgmFade(BgmType::OpeningPeel, 0.04f);   // 背景が吹き飛ばされる瞬間にBGM変更
        }
        if (w.paperHit) {
            w.paperVy += kPeelGravity;
            p.dx += w.paperVx;
            p.dy += w.paperVy;
            p.rot += w.paperVr;
            if (p.dx < -1900.0f || p.dy > 1100.0f) {
                p.gone = true;
                w.peelDone = true;
            }
        }
        for (int b = 1; b < kBands; ++b) w.bands[b] = p;
    }

    void Ambient() {
        ++w.animFrame;
        if (w.crawlOn && !w.crawlDone) {
            w.crawlFront += kCrawlSpeed * (1.0f + kCrawlAccel * Clamp01(w.crawlFront / (float)kCrawlH));   // 進むたびに加速
            if (w.crawlFront >= kCrawlH + kCrawlEndExtra) w.crawlDone = true;
        }
        if (w.bg == Bg::Falling) w.fallT += 1.0f;
        if (w.peeling) UpdatePeel();
        for (int i = 0; i < w.stakeN; ++i) {   // 杭の落下(重力。止まる高さに着いたら地面に刺さって止まる)
            if (!w.stakeFall[i]) continue;
            w.stakeVy[i] += 1.6f;
            w.stake[i].y += w.stakeVy[i];
            if (w.stake[i].y >= w.stakeTargetY[i]) {
                w.stake[i].y = w.stakeTargetY[i];
                w.stakeFall[i] = false;
                Shake(3.0f, 5);
            }
        }
        if (w.eyeOn && w.eyeFloat) w.eyeBob += 0.07f;
        if (w.planeOn) w.planePos.x -= 0.35f;                 // 背景奥をゆっくり流れる
        if (w.surprise > 0.0f) w.surprise -= 1.0f;
        if (w.shakeAmp > 0.05f) w.shakeAmp *= 0.92f; else w.shakeAmp = 0.0f;
        if (w.smokeOn && w.animFrame % 2 == 0) EmitSmoke(kBox, 1);
        if (w.smokeOn && w.smokeGather > 0.01f) EmitSmoke(kBox, 2);   // 集まっている間は多めに出す
        UpdateSmoke();
        UpdateJunk();
        anchors.player = w.player;
        anchors.black = EyePos();
        anchors.voice = { 640.0f, 150.0f };
    }

    // Tab / パッドのスタートでイベントを飛ばす(チュートリアル中はチュートリアル側のスキップを使う)
    bool skipPrev = false;
    int skipHintT = 0;          // 「SKIP: TAB」を出している残りフレーム(ボタンを押すたびに戻る)
    bool skipHintPad = false;   // 最後に押したのがパッドなら、パッド用の絵を出す
    bool hintPrevPad = false;
    char hintPrevKeys[256] = {};
    constexpr int kSkipHintFrames = 180;
    // スキップ時の黒フェード。BeginOverlayでwが作り直されても残るように、Worldの外に置く
    constexpr float kSkipFadeStep = 1.0f / 20.0f;   // 20フレームで暗転 / 明転
    bool skipOut = false;       // 暗転中(暗くなりきったら残りを一気に進める)
    float skipFade = 0.0f;      // 0=透明 1=真っ黒
    bool SkipPressed() {
        char k[256] = {};
        Novice::GetHitKeyStateAll(k);
        const bool now = k[DIK_TAB] != 0 || Novice::IsPressButton(0, kPadButton4) != 0;
        const bool edge = now && !skipPrev;
        skipPrev = now;
        return edge;
    }

    void StepOnce() {
        PollInput();
        {   // 何かボタンを押したら、スキップの案内を左下に出す
            char hk[256] = {};
            Novice::GetHitKeyStateAll(hk);
            bool anyKey = false;
            for (int k = 0; k < 256; ++k) {
                // 会話を送るボタン(Space / Enter / J / Z)ではスキップの案内を出さない
                const bool talkKey = k == DIK_SPACE || k == DIK_RETURN || k == DIK_NUMPADENTER || k == DIK_J || k == DIK_Z;
                if (!talkKey && hk[k] != 0 && hintPrevKeys[k] == 0) anyKey = true;
                hintPrevKeys[k] = hk[k];
            }
            bool padNow = false;
            for (int b = 0; b < 16; ++b) {
                if (b == kPadButton10) continue;   // 会話を送るボタン(パッドA)では案内を出さない
                if (Novice::IsPressButton(0, static_cast<PadButton>(b)) != 0) padNow = true;
            }
            if (padNow && !hintPrevPad) { skipHintT = kSkipHintFrames; skipHintPad = true; }
            else if (anyKey) { skipHintT = kSkipHintFrames; skipHintPad = false; }
            else if (skipHintT > 0) --skipHintT;
            hintPrevPad = padNow;
        }
        const bool skipEdge = SkipPressed();
        if (!skipOut && !w.tutorial && skipEdge && cur && cur->IsRunning()) { skipOut = true; skipFade = 0.0f; PlaySe(SeType::Confirm); }
        if (skipOut) {
            skipHintT = 0;
            skipFade = Clamp01(skipFade + kSkipFadeStep);
            if (skipFade < 1.0f) { Ambient(); return; }   // 暗くなるまで、イベントは進めずに待つ
            skipOut = false;
            SetSkipping(true);
        }
        if (IsSkipping()) {
            // 最後まで一気に進める(フェードや移動も含めて終わらせてから通常再生へ戻す)
            for (int i = 0; i < 4000 && cur && cur->IsRunning() && !w.tutorial; ++i) {
                Ambient();
                cur->Tick();
            }
            if (!cur || !cur->IsRunning() || w.tutorial) {
                SetSkipping(false);
                w.white = 0.0f; lingerWhite = false;      // 黒の直後に白フラッシュを出さない
                skipFade = overlay ? 1.0f : 0.0f;         // 戦闘画面は黒から明ける。OPは次のタイトルが黒から始まる
            }
            return;
        }
        const int n = (!w.tutorial && Fast()) ? 4 : 1;   // チュートリアル中は長押しでも演出を高速化しない
        for (int i = 0; i < n; ++i) {
            Ambient();
            if (!cur || !cur->IsRunning()) break;
            cur->Tick();
        }
    }

    // ---------------------------------------------------------------- 描画部品
    void DrawPlayerSprite() {
        if (!w.playerOn) return;
        // 本編と同じplayerIdle。コマの大きさと倍率はAssetEditorの設定を使う(Tutorial::DrawBodyAnimと同じ)
        const int playerTex = AssetEditor::Handle(AssetEditor::PlayerIdle);
        const int frame = (w.animFrame / kPlayerAnimSpeed) % kPlayerAnimFrames;
        int srcX = frame * 64, srcY = 0, srcW = 64, srcH = 64;
        float drawScale = 1.0f;
        if (playerTex >= 0) {
            const AssetEditor::Slot slot = AssetEditor::PlayerSlotForHandle(playerTex);
            const AssetEditor::FrameSource fs = AssetEditor::GetFrame(slot, frame);
            srcX = fs.x; srcY = fs.y; srcW = fs.w; srcH = fs.h;
            drawScale = AssetEditor::Scale(slot);
        }
        const float baseW = srcW * drawScale * w.pScale;
        const float baseH = srcH * drawScale * w.pScale;
        const float sx = baseW * (1.0f + w.squash);
        const float sy = baseH * (1.0f - w.squash);
        Vector2 c = w.player;
        c.y += (baseH - sy) * 0.5f;   // 足元を固定してつぶす
        const unsigned int playerA = (unsigned int)(255.0f * Clamp01(w.playerAlpha));
        DrawTex(playerTex, c, sx, sy, w.pRot, srcX, srcY, srcW, srcH, 0xFFFFFF00u | playerA, !w.faceRight, 0xFF78BC00u | playerA);
    }
    // ボタンを押したら左下に出す「SKIP: TAB」(チュートリアルと同じ絵・同じ位置・同じ点滅)
    void DrawSkipHint() {
        if (w.tutorial || skipHintT <= 0 || IsSkipping()) return;   // チュートリアル中はTutorial側が出す
        const float blink = 0.5f + 0.5f * std::sin(w.animFrame * 0.2f);
        float alpha = 110.0f + 145.0f * blink;
        if (skipHintT < 30) alpha = alpha * skipHintT / 30.0f;       // 消える前の30フレームでフェード
        const int hintTex = skipHintPad ? tex.skipPad : tex.skipKey;
        if (hintTex < 0) {
            GameViewport::ScreenPrintf(30, 610, skipHintPad ? "SKIP: START" : "SKIP: TAB");
            return;
        }
        DrawTex(hintTex, { 185.0f, 620.0f }, 330.0f, 64.0f, 0, 0, 0, 330, 64, 0xFFFFFF00u | (unsigned int)alpha, false, 0xFFFFFFFF);
    }
    void DrawGate(Vector2 c, float open, unsigned int tint, float rot = 0.0f) {
        if (open <= 0.01f) return;
        DrawTex(tex.gate, c, 60.0f * open, 170.0f * open, rot, 0, 0, 64, 192, tint, false, tint & 0xFFFFFFA0u);
    }
    void DrawEye() {
        if (!w.eyeOn || w.eyeScale <= 0.01f) return;
        const float s = 110.0f * w.eyeScale;
        const unsigned int eyeA = (unsigned int)(255.0f * Clamp01(w.eyeAlpha));
        DrawTex(tex.eye, EyePos(), s, s, 0, 0, 0, 128, 128, 0xFFFFFF00u | eyeA, false, 0x15101E00u | eyeA);
    }
    Vector2 ShakeOff() {
        return { std::sin(w.animFrame * 3.1f) * w.shakeAmp, std::cos(w.animFrame * 2.3f) * w.shakeAmp };
    }
    void DrawCastle() {   // 天空の崩れた城(ボス4の背景の使いまわし) + 古代兵器
        const Vector2 so = ShakeOff();
        DrawTex(tex.castle, { 640.0f + so.x, 360.0f + so.y }, 1310.0f, 750.0f, 0, 0, 0, 1280, 720, 0xFFFFFFFF, false, 0x26384AFF);
        if (w.weaponA > 0.01f) {
            const unsigned int a = (unsigned int)(255.0f * Clamp01(w.weaponA));
            const Vector2 pos = { w.weaponPos.x + so.x, w.weaponPos.y + so.y };
            DrawTex(tex.weapon, pos, kWeaponSourceW * kWeaponScale, kWeaponSourceH * kWeaponScale,
                0, 0, 0, kWeaponSourceW, kWeaponSourceH,
                0x080B12u << 8 | a, false, 0x080B12FFu);
            if (w.weaponGlow > 0.01f) {
                const float pulse = 0.8f + 0.3f * std::sin(w.animFrame * 0.25f);
                const float ex = pos.x + kWeaponEyeOffset.x;
                const float ey = pos.y + kWeaponEyeOffset.y;
                const float radius[] = { 90.0f, 58.0f, 30.0f };
                const unsigned int alpha[] = { 50, 110, 220 };
                for (int i = 0; i < 3; ++i) {
                    const int r = static_cast<int>(radius[i] * w.weaponGlow * pulse);
                    GameViewport::DrawEllipse(static_cast<int>(ex), static_cast<int>(ey), r, r, 0.0f,
                        0xFF302000u | static_cast<unsigned int>(alpha[i] * w.weaponGlow), kFillModeSolid);
                }
                GameViewport::DrawEllipse(static_cast<int>(ex), static_cast<int>(ey),
                    static_cast<int>(10.0f * w.weaponGlow), static_cast<int>(10.0f * w.weaponGlow),
                    0.0f, 0xFFE0D0FFu, kFillModeSolid);
            }
        }
        DrawPlayerSprite();
    }
    void DrawPlane() {
        if (!w.planeOn) return;
        const unsigned int t = (unsigned int)(255.0f - 110.0f * w.planeTaken);   // 乗っ取られると紫がかる
        DrawTex(tex.plane, w.planePos, 160.0f * w.planeScale, 64.0f * w.planeScale, w.planeRot, 0, 0, 160, 64,
            (0xFFu << 24) | (t << 16) | ((unsigned int)(255.0f - 150.0f * w.planeTaken) << 8) | 0xFFu, false, 0x7080A0FF);
    }
    void DrawGp() {   // 第二ボス後に落ちてくる杭(本編と同じ画像・サイズ)
        for (int i = 0; i < w.stakeN; ++i) {
            const Vector2 p = w.stake[i];
            if (tex.stake >= 0) {
                DrawTex(tex.stake, p, 64.0f, 64.0f, 0.0f, 0, 0, 64, 64, 0xFFFFFFFF, false, 0);
            }
            else {
                GameViewport::DrawBox((int)p.x - 7, (int)p.y - 26, 14, 56, 0.0f, 0x7A5A3CFF, kFillModeSolid);
                GameViewport::DrawBox((int)p.x - 15, (int)p.y - 34, 30, 12, 0.0f, 0xC9A27AFF, kFillModeSolid);
                GameViewport::DrawBox((int)p.x - 3, (int)p.y + 30, 6, 10, 0.0f, 0x4A3A2AFF, kFillModeSolid);
            }
        }
    }
    void DrawSmoke() {
        for (const Smoke& s : w.smoke) {
            if (s.life <= 0) continue;
            const unsigned int a = (unsigned int)(200.0f * s.life / s.maxLife);
            const unsigned int col = 0x2A1E3A00u | a;
            if (tex.smoke >= 0) DrawTex(tex.smoke, s.p, s.size, s.size, 0, 0, 0, 64, 64, col, false, 0);
            else GameViewport::DrawEllipse((int)s.p.x, (int)s.p.y, (int)(s.size * 0.5f), (int)(s.size * 0.5f), 0.0f, col, kFillModeSolid);
        }
    }
    void DrawJunk() {
        if (w.junkMode == 0) return;
        for (const Junk& j : w.junk) {
            if (!j.on) continue;
            Vector2 p = j.p;
            float size = 34.0f;
            if (w.junkMode == 1) {
                const float kk = Clamp01((w.gather - j.delay) / 0.5f);
                if (kk >= 1.0f) continue;   // 吸収された
                const float e = kk * kk;
                const Vector2 eye = EyePos();
                float dx = j.p0.x - eye.x, dy = j.p0.y - eye.y;
                const float ang = e * 2.2f;   // 画面外の初期位置から回転しながら寄る
                const float cs = std::cos(ang), sn = std::sin(ang);
                p = { eye.x + (dx * cs - dy * sn) * (1.0f - e), eye.y + (dx * sn + dy * cs) * (1.0f - e) };
                size = 34.0f * (1.0f - 0.4f * e);
            }
            DrawTex(tex.junk, p, size, size, j.rot, j.cell * 32, 0, 32, 32, 0xFFFFFFFF, false, 0x8890A0FF);
        }
    }

    // ---- 紙(宇宙+クロール)と引きはがし
    Vector2 BandXf(int band, Vector2 p) {
        const Band& s = w.bands[band];
        const float cx = 640.0f, cy = 360.0f;   // 背景全体が1枚として画面中央を軸に動く
        const float x = (p.x - cx) * s.sc, y = (p.y - cy) * s.sc;
        const float cs = std::cos(s.rot), sn = std::sin(s.rot);
        const float shakeX = std::sin(w.peelT * 2.9f) * w.peelShake;   // 殴った時の揺れ
        const float shakeY = std::cos(w.peelT * 2.3f) * w.peelShake;
        return { cx + x * cs - y * sn + s.dx + shakeX, cy + x * sn + y * cs + s.dy + shakeY };
    }
    float Persp(float d) { return 1.0f / (1.0f + d / kDepth); }

    void DrawPaper() {
        if (!w.paper) return;
        const bool peel = w.peeling;
        auto X = [&](int band, float x, float y) { return peel ? BandXf(band, { x, y }) : Vector2{ x, y }; };

        // 背景(宇宙)
        if (!peel) {
            if (tex.space >= 0) GameViewport::DrawQuad(0, 0, 1280, 0, 0, 720, 1280, 720, 0, 0, 1280, 720, tex.space, 0xFFFFFFFF);
            else GameViewport::FillRect(0, 0, 1280, 720, 0x0A0A24FF);
        }
        else {
            for (int b = 0; b < kBands; ++b) {
                if (w.bands[b].gone) continue;
                const float y0 = (float)(b * kBandH);
                const Vector2 p0 = X(b, 0, y0), p1 = X(b, 1280, y0), p2 = X(b, 0, y0 + kBandH), p3 = X(b, 1280, y0 + kBandH);
                if (tex.space >= 0)
                    GameViewport::DrawQuad((int)p0.x, (int)p0.y, (int)p1.x, (int)p1.y, (int)p2.x, (int)p2.y, (int)p3.x, (int)p3.y,
                        0, b * kBandH, 1280, kBandH, tex.space, 0xFFFFFFFF);
                else {
                    GameViewport::DrawTriangle((int)p0.x, (int)p0.y, (int)p1.x, (int)p1.y, (int)p2.x, (int)p2.y, 0x0A0A24FF, kFillModeSolid);
                    GameViewport::DrawTriangle((int)p1.x, (int)p1.y, (int)p3.x, (int)p3.y, (int)p2.x, (int)p2.y, 0x0A0A24FF, kFillModeSolid);
                }
            }
        }

        // クロール(奥へ消えていく遠近法。横長の短冊に刻んで台形で描く)
        if (tex.crawl >= 0) {
            const float front = w.crawlFront;
            const float yMin = (std::max)(0.0f, front - 1500.0f), yMax = (std::min)((float)kCrawlH, front);
            for (int y0 = (int)(yMin / kSlice) * kSlice; (float)y0 < yMax; y0 += kSlice) {
                const float y1 = (std::min)((float)(y0 + kSlice), yMax);
                if (y1 <= (float)y0) continue;
                const float fT = Persp(front - (float)y0), fB = Persp(front - y1);
                const float syT = kHorizon + (kBottom - kHorizon) * fT, syB = kHorizon + (kBottom - kHorizon) * fB;
                const float a = Clamp01((fB - 0.22f) / 0.25f);
                if (a <= 0.01f) continue;
                const int band = (std::max)(0, (std::min)(kBands - 1, (int)((syT + syB) * 0.5f / kBandH)));
                if (peel && w.bands[band].gone) continue;
                const float hT = kCrawlW * 0.5f * fT, hB = kCrawlW * 0.5f * fB;
                const Vector2 p0 = X(band, 640 - hT, syT), p1 = X(band, 640 + hT, syT);
                const Vector2 p2 = X(band, 640 - hB, syB), p3 = X(band, 640 + hB, syB);
                const int sh = (std::max)(1, (int)std::ceil(y1 - (float)y0));
                GameViewport::DrawQuad((int)p0.x, (int)p0.y, (int)p1.x, (int)p1.y, (int)p2.x, (int)p2.y, (int)p3.x, (int)p3.y,
                    0, y0, kCrawlW, sh, tex.crawl, 0xFFE24800u | (unsigned int)(a * 255.0f));
            }
        }
        else if (w.crawlOn || w.crawlDone) {
            GameViewport::ScreenPrintf(500, 340, "crawl_op.png missing");
        }

        // 「※読まなくていいです」
        if (w.note > 0.01f && !(peel && w.bands[0].gone)) {
            const Vector2 p0 = X(0, 380, 20), p1 = X(0, 900, 20), p2 = X(0, 380, 60), p3 = X(0, 900, 60);
            const unsigned int a = (unsigned int)(255.0f * Clamp01(w.note));
            if (tex.note >= 0)
                GameViewport::DrawQuad((int)p0.x, (int)p0.y, (int)p1.x, (int)p1.y, (int)p2.x, (int)p2.y, (int)p3.x, (int)p3.y,
                    0, 0, 520, 40, tex.note, 0xFFFFFF00u | a);
            else
                GameViewport::ScreenPrintf((int)p0.x, (int)p0.y + 10, "* you do not have to read this");
        }
    }
    void DrawPeelTentacles() {
        const float t = w.peelT;
        const float tBack = kPeelHitT + kPeelStay;
        if (t < tBack + kPeelBack) {
            Vector2 tip;
            float width = 3.0f;
            if (t < kPeelWind) {
                tip = LerpV(kPeelOrigin, kPeelRaise, Apply(Ease::Out, Clamp01(t / kPeelWind)));                 // 振りかぶる
            }
            else if (t < kPeelWind + kPeelHold) {
                tip = kPeelRaise;   // 振りかぶったまま一瞬止める
                width = 3.4f;
            }
            else if (t < kPeelHitT) {
                tip = LerpV(kPeelRaise, kPeelImpact, Apply(Ease::In, Clamp01((t - kPeelWind - kPeelHold) / kPeelSlam)));   // 叩きつける
                width = 4.4f;
            }
            else if (t < tBack) {
                tip = { kPeelImpact.x + std::sin(t * 2.9f) * w.peelShake * 0.4f, kPeelImpact.y };                // 押さえつけて震える
                width = 4.6f;
            }
            else {
                tip = LerpV(kPeelImpact, kPeelOrigin, Apply(Ease::In, Clamp01((t - tBack) / kPeelBack)));       // 引っ込む
            }
            DrawTentacle(kPeelOrigin, tip, kPink, (float)w.animFrame, width);
        }
    }

    // ---- 各背景
    void DrawRoom() {
        if (tex.room >= 0) DrawTex(tex.room, { kRoomL + kRoomW * 0.5f, kRoomT + kRoomH * 0.5f }, kRoomW, kRoomH, 0, 0, 0, 961, 285, 0xFFFFFFFF, false, 0);
        else {
            GameViewport::FillRect((int)kRoomL, (int)kRoomT, (int)kRoomW, 203, 0xEFC29BFF);
            GameViewport::FillRect((int)kRoomL, 399, (int)kRoomW, 82, 0xBFFFC6FF);
        }
        DrawTex(tex.kotatsu, kKotatsu, 140, 60, 0, 0, 0, 140, 60, 0xFFFFFFFF, false, 0xA83030FF);
        DrawSmoke();   // 煙は箱より奥
        if (w.boxOn > 0.01f) {
            const float s = w.boxOn;
            const Vector2 box = { kBox.x, kBox.y + w.boxDy };
            DrawTex(tex.boxBody, box, 64 * s, 40 * s, 0, 0, 0, 64, 40, 0xFFFFFFFF, false, 0xC8965AFF);
            const Vector2 lid = { box.x + w.lid * 22.0f, box.y - 29.0f * s - w.lid * 36.0f };
            DrawTex(tex.boxLid, lid, 64 * s, 18 * s, w.lid * 0.6f, 0, 0, 64, 18, 0xFFFFFFFF, false, 0xE0B070FF);
        }
        DrawEye();
        DrawGate(w.gateA, w.gateAOpen, w.gateAColor, w.gateARot);
        DrawPlayerSprite();
        DrawGate(w.gateB, w.gateBOpen, w.gateBColor);
    }
    void DrawFalling() {
        for (int i = 0; i < 44; ++i) {
            const float x = std::fmod(i * 397.0f, 1280.0f);
            const float sp = 18.0f + (i % 5) * 7.0f;
            const float len = 40.0f + (i % 3) * 30.0f;
            const float y = 800.0f - std::fmod(w.fallT * sp + i * 61.0f, 900.0f);
            GameViewport::DrawBox((int)x, (int)y, 2, (int)len, 0.0f, 0xFFFFFF00u | (unsigned int)(50 + (i % 4) * 30), kFillModeSolid);
        }
        DrawPlayerSprite();
    }
    void DrawTown() {
        const Texture t = GetTexture(TextureType::BackgroundForm1);
        if (t.tHandle >= 0)
            GameViewport::DrawQuad(0, 0, 1280, 0, 0, 720, 1280, 720, 0, 0, t.refSize.x > 0 ? t.refSize.x : 1280, t.refSize.y > 0 ? t.refSize.y : 720, t.tHandle, 0xFFFFFFFF);
        else GameViewport::FillRect(0, 0, 1280, 720, 0xAECBD7FF);
        GameViewport::FillRect(0, 656, 1280, 64, 0x31364EFF);   // 戦闘画面と同じ床
        GameViewport::FillRect(0, 654, 1280, 5, 0xA2A8C4FF);
        DrawGate(w.gateA, w.gateAOpen, w.gateAColor, w.gateARot);
        DrawPlayerSprite();
    }

    void DrawOverlayActors() {
        DrawPlane();
        DrawGp();
        DrawJunk();
        DrawEye();
        DrawGate(w.gateA, w.gateAOpen, w.gateAColor, w.gateARot);
        DrawGate(w.gateB, w.gateBOpen, w.gateBColor);
        if (w.rocketOn) DrawTentacle(w.gateB, w.rocketTip, kPink, (float)w.animFrame, 1.5f, w.rocketCoil);
        DrawPlayerSprite();
    }

    // ---------------------------------------------------------------- シーケンス定義
    void BuildOpening() {
        Sequence& s = seqOpening;
        s.Clear();

        // 暗転からフェードインすると宇宙
        s.Do([] {
            w.black = 1.0f;
            w.bg = Bg::Space;
            w.paper = true;
            w.crawlOn = true;
            w.crawlFront = 0;
            PlayBgmFade(BgmType::Opening);   // 画像(説明文)が流れ始める
            });
        s.Wait(25);
        s.Tween(&w.black, 0.0f, 60, Ease::InOut);
        s.Wait(20);
        s.Tween(&w.note, 1.0f, 30, Ease::Linear);
        s.WaitFor([] { return w.crawlDone; });
        s.Wait(40);

        // 「なっげ～ですわ～」→ 触手で説明文と背景を引きはがす
        s.SayAt("op_01", { 980.0f, 560.0f });
        s.Do([] { w.bg = Bg::Room; w.playerOn = true; w.faceRight = false; w.player = kPlayerRoom; w.peeling = true; PlaySe(kSeTentacle); w.peelT = 0; w.paperHit = false; w.peelFlash = 0; w.peelShake = 0; w.peelDone = false; for (auto& bd : w.bands) bd = Band{}; });
        s.WaitFor([] { return w.peelDone; });
        s.Do([] { w.paper = false; w.peeling = false; });
        s.Wait(45);

        // お茶をすすり「...ふぅ。」
        s.Wait(30);
        s.Say("op_02");
        s.Say("op_03");
        s.SayAt("op_04", { 640.0f, 120.0f });   // (まともに始めなさいよ！)
        s.Wait(10);
        s.Say("op_05");
        s.Say("op_06");
        s.Say("op_07");
        // 箱が上から落ちてきて、ドンと着地(少し跳ねる)
        s.Do([] { w.boxOn = 1.0f; w.boxDy = -(kBox.y + 60.0f); });
        s.Frames(22, [](float k) { w.boxDy = L(-(kBox.y + 60.0f), 0.0f, k); }, Ease::In);
        s.Do([] { Shake(3.0f, 6); PlaySe(kSeThud); });
        s.Do([] { w.boxDy = 0.0f; });
        s.Say("op_08");

        // おまんじゅうを開ける → 黒い煙 → 黒い目玉
        s.Wait(15);
        s.Do([] { ChangeModeBgmFade(ModeBgmFade::FadeOut, 0.02f); });   // 箱を開けたところでフェードして無音に
        s.Tween(&w.lid, 1.0f, 30, Ease::Out);
        s.Do([] { w.smokeOn = true; EmitSmoke(kBox, 6); PlaySe(kSeSmoke); });   // 煙は場面が変わる(落下)まで出し続ける
        s.Wait(45);
        s.Say("op_09");
        // 箱から出た煙が一点に集まって、黒い目玉になる(顕現)
        s.Do([] {
            w.smokeTarget = { kBox.x, kBox.y - 85.0f };
            w.eyeOn = true; w.eyeFloat = false; w.eye = w.smokeTarget; w.eyeScale = 0.4f; w.eyeAlpha = 0.0f;
            PlaySe(kSeFusion);
            PlayBgmFade(BgmType::OpeningEye);   // 黒丸が出てきたところで新しいBGM
            });
        s.Frames(70, [](float k) {
            w.smokeGather = Clamp01(k * 2.5f);
            const float m = Clamp01((k - 0.35f) / 0.65f);   // 煙が集まりきるころに目玉が濃くなる
            w.eyeAlpha = m;
            w.eyeScale = 0.4f + 0.6f * m;
            });
        s.Do([] { w.eyeAlpha = 1.0f; w.eyeScale = 1.0f; });
        s.Wait(14);
        s.Tween(&w.smokeGather, 0.0f, 10, Ease::Linear);
        s.Do([] { w.eyeFloat = true; });
        s.Wait(25);
        s.Say("op_10");
        s.Say("op_11");

        // 黒丸はゲートを開いて逃走: 「!」で固まる → 少し引いてためる → ゲートへ一直線(小さくならず、入りながら薄くなる)
        s.Wait(15);
        s.Do([] { w.gateA = kEyeGateRoom; w.gateAColor = kPurple; PlaySe(kSeGate); });
        s.Tween(&w.gateAOpen, 1.0f, 30, Ease::Out);
        s.Do([] { w.eyeFloat = false; w.surprise = 25.0f; PlaySe(kSeSurprise); w.eyeFrom = w.eye; });
        s.Wait(20);
        s.Frames(8, [](float k) { w.eye = { w.eyeFrom.x + 14.0f * k, w.eyeFrom.y + 3.0f * k }; }, Ease::Out);   // ゲートと反対へ少し引く
        s.Do([] { w.eyeFrom = w.eye; });
        s.Do([] { PlaySe(kSeWhoosh); });
        s.Frames(30, [](float k) {
            w.eye = { L(w.eyeFrom.x, kEyeGateRoom.x, k), L(w.eyeFrom.y, kEyeGateRoom.y, k) };
            if (k > 0.6f) w.eyeAlpha = 1.0f - (k - 0.6f) / 0.4f; else w.eyeAlpha = 1.0f;
            }, Ease::In);
        s.Do([] { w.eyeOn = false; w.eyeAlpha = 1.0f; });
        s.Tween(&w.gateAOpen, 0.0f, 20, Ease::In);
        s.Say("op_12");
        s.Say("op_13");

        // 主人公もゲートを出してくぐる
        s.Do([] { w.faceRight = true; w.gateB = kPlayerGateRoom; w.gateBColor = kPink; PlaySe(kSeGate); });
        s.Wait(10);
        s.Tween(&w.gateBOpen, 1.0f, 25, Ease::Out);
        s.Frames(45, [](float k) {   // 小さくならず、普通に歩いて近寄り、ゲートに入りながら薄くなる
            w.player.x = L(kPlayerRoom.x, kPlayerGateRoom.x, k);
            w.player.y = L(kPlayerRoom.y, kPlayerGateRoom.y, k);
            if (k > 0.55f) w.playerAlpha = 1.0f - (k - 0.55f) / 0.45f; else w.playerAlpha = 1.0f;
            });
        s.Do([] { w.playerOn = false; });
        s.Tween(&w.gateBOpen, 0.0f, 18, Ease::In);
        s.Wait(20);

        // 黒い画面を落ちていく
        s.Tween(&w.black, 1.0f, 25, Ease::Linear);
        s.Do([] {
            PlaySe(kSeWhoosh); w.bg = Bg::Falling; w.smokeOn = false; w.playerOn = true; w.faceRight = true;
            w.player = { kFallX, -90.0f }; w.pScale = 1.0f; w.pRot = 0.0f; w.playerAlpha = 1.0f; w.fallT = 0.0f;
            });
        s.Tween(&w.black, 0.0f, 20, Ease::Linear);
        s.Frames(170, [](float k) {
            // 上から落ちて画面の真ん中で一度止まり、少ししたらまた下へ落ちる。回転はずっと続ける
            const float kDrop = 0.26f, kHold = 0.56f;
            w.player.x = kFallX;
            if (k < kDrop) w.player.y = L(-90.0f, 360.0f, Apply(Ease::Out, k / kDrop));
            else if (k < kHold) w.player.y = 360.0f;
            else w.player.y = L(360.0f, 820.0f, Apply(Ease::In, (k - kHold) / (1.0f - kHold)));
            w.pRot = k * 16.0f;
            });

        // 暗転して、タイトルへ(タイトルは黒からフェードインする)
        s.Do([] { PlaySe(SeType::SceneChange); });
        s.Tween(&w.black, 1.0f, 18, Ease::Linear);
        s.Wait(10);

        s.OnFinish([] { ChangeScene(Scene::Title); });
    }

    void BuildTutorial() {
        Sequence& s = seqTutorial;
        s.Clear();

        // タイトルの暗転 → チュートリアル
        s.Do([] { w.tutorial = true; Tutorial::Init(); });
        s.WaitFor([] { Tutorial::Update(); return Tutorial::IsFinished(); });

        // カーテンが閉じて暗転。w.tutorialは立てたままにして、閉じきるまでチュートリアルの画面を描き続ける
        s.Do([] { ChangeModeBgmFade(ModeBgmFade::FadeOut, 0.02f); });
        s.Tween(&w.curtain, 1.0f, 45, Ease::InOut);
        s.Tween(&w.black, 1.0f, 18, Ease::Linear);
        s.Wait(10);

        // 第一ボスの画面へ。上のゲートから落ちてくるイベントは BuildPre
        s.OnFinish([] { pendingPre = true; ChangeScene(Scene::Play); });
    }

    void BuildPre(std::function<void()> fin) {
        Sequence& s = seqPre;
        s.Clear();
        // OPの暗転の続き: 暗転が明けるとそこはもう第一ボスの本物の画面(杭も床も同じ)。上のゲートから出て着地する
        w.black = 1.0f; w.hideBoss = true; w.hidePlayer = true; w.playerOn = false;
        s.Do([] { w.gateA = { w.playerScreen.x, w.playerScreen.y - 310.0f }; w.gateAColor = kPink; w.gateARot = kPi * 0.5f; PlaySe(kSeGate); });   // 下向きのゲート
        s.Tween(&w.black, 0.0f, 25, Ease::Linear);
        s.Tween(&w.gateAOpen, 1.0f, 25, Ease::Out);
        s.Do([] { w.playerOn = true; w.faceRight = true; w.player = w.gateA; w.pScale = 1.0f; w.pRot = 0.0f; w.playerAlpha = 0.0f; });
        s.Frames(40, [](float k) {   // 小さくならず、ゲートから出ながら濃くなって落ちる
            w.player.y = L(w.gateA.y, w.playerScreen.y, k);
            if (k < 0.4f) w.playerAlpha = k / 0.4f; else w.playerAlpha = 1.0f;
            }, Ease::In);
        s.Do([] { w.player = w.playerScreen; w.squash = 0.0f; Shake(4.0f, 6); PlaySe(kSeThud); ChangeModeBgmFade(ModeBgmFade::FadeOut, 0.02f); });   // 着地: ここでBGMをフェードして無音に
        s.Tween(&w.gateAOpen, 0.0f, 20, Ease::In);
        s.Do([] { w.player = w.playerScreen; w.squash = 0.0f; w.playerAlpha = 1.0f; });   // 本物のプレイヤー(同じ位置)に戻すまで、演出の絵をそのまま出し続ける
        s.Wait(10);
        s.Do([] { w.hideBoss = true; w.eyeOn = true; w.eyeFloat = false; w.eyeScale = 1.0f; w.eye = { 1500.0f, 140.0f }; });
        s.Wait(20);
        s.Say("pre_01");
        // 黒丸が画面外からふわふわ登場
        s.Do([] { PlaySe(kSeWhoosh); });
        s.Frames(90, [](float k) { w.eye = { L(1500.0f, w.bossScreen.x, k), L(140.0f, w.bossScreen.y, k) }; }, Ease::Out);
        s.Do([] { w.eyeFloat = true; });
        s.Wait(15);
        s.Say("pre_02");
        s.Say("pre_03");
        // ゴミの塊を集めて画面を白く(メタトンEX風)
        s.Do([] { InitGather(); PlaySe(kSeFusion); });
        s.Frames(170, [](float k) {
            w.gather = k;
            w.eyeScale = 1.0f + 0.9f * k * k;
            w.white = k > 0.55f ? std::pow((k - 0.55f) / 0.45f, 2.0f) : 0.0f;
            if (((int)(k * 170.0f)) % 12 == 0) Shake(3.0f + 6.0f * k, 6);
            if (((int)(k * 170.0f)) % 24 == 0) PlaySe(kSeRumble);
            });
        s.Do([] { w.white = 1.0f; PlaySe(kSeBoom); });
        s.Wait(20);
        s.OnFinish([fin] {
            w.hideBoss = false; w.junkMode = 0; w.eyeOn = false;
            holdPlayer = true;   // 戦闘が始まる最初の更新まで、演出側の絵で立たせておく(ROUND演出中に本物が別の場所に見えないように)
            // 本物のプレイヤーを、演出で着地した場所にそろえる(初期位置とのずれ防止)
            if (gPlayerWorld.x != 0.0f || gPlayerWorld.y != 0.0f) ExactPlayerBattle::SetPlayerPose(gPlayerWorld, { 0.0f, 0.0f }, false);
            lingerWhite = true;   // 白から戦闘へフェードイン
            afterWhite = fin;     // ROUND演出は白が明けきってから(それまで戦闘は止めたまま)
            });
    }

    void BuildPost(std::function<void()> fin) {
        Sequence& s = seqPost;
        s.Clear();
        // カメラを引く(演出が終わるまで引いたまま)。倒れた機械が震える(だんだん強く)
        s.Do([] { SetCameraZoomOverride(kPullZoom); w.bossOff = {}; });
        s.Frames(70, [](float k) {
            if (w.animFrame % 20 == 0) PlaySe(kSeRumble);
            w.bossOff = { std::sin(w.animFrame * 1.9f) * (1.5f + 7.0f * k), std::cos(w.animFrame * 2.7f) * (1.0f + 3.0f * k) };
            });
        // 機械が下へ落ちていく(画面の外まで)。その裏から黒い目玉が現れる
        s.Do([] { SpawnBurst({ w.bossScreen.x + w.bossOff.x, w.bossScreen.y + w.bossOff.y }, 24); w.eyeOn = true; w.eyeFloat = true; w.eyeAlpha = 0.0f; PlaySe(kSeBoom); });
        s.Frames(80, [](float k) {
            const float z = GetCameraZoom();
            w.bossOff = { std::sin(w.animFrame * 1.9f) * 8.0f * (1.0f - k), k * 1000.0f };
            if (w.animFrame % 8 == 0) {
                EmitBossExplosionBurst(gBossWorld, w.bossOff.y);
                if (w.animFrame % 16 == 0) PlaySe(kSeBoom);
            }
            float reveal = (k - 0.3f) / 0.4f;   // 機械が下がるにつれて目玉が現れる
            if (reveal < 0.0f) reveal = 0.0f;
            if (reveal > 1.0f) reveal = 1.0f;
            w.eye = w.bossScreen;
            w.eyeAlpha = reveal;
            w.eyeScale = 0.9f * z * (0.6f + 0.4f * reveal);
            }, Ease::In);
        s.Do([] { w.bossOff = {}; w.hideBoss = true; w.eyeAlpha = 1.0f; });   // 機械は画面の外へ消えた
        s.Wait(15);
        // 黒い目玉が上へ昇っていく
        s.Do([] { PlaySe(kSeWhoosh); });
        s.Frames(65, [](float k) {
            const float z = GetCameraZoom();
            w.eyeFloat = false;
            const float ex = w.bossScreen.x + std::sin(k * 6.0f) * 30.0f;
            const float ey = L(w.bossScreen.y, -500.0f, k);
            w.eye = { ex, ey };
            w.eyeScale = 0.9f * z;
            }, Ease::In);
        s.Do([] { w.eyeOn = false; });
        s.Wait(12);
        // 追いかける: 頭上に下向きのゲートを出し、しゃがんでからジャンプして飛び込む
        s.Do([] {
            Story::SetActors(gPlayerWorld, gBossWorld);
            w.playerScreen = gPlayerScreen; w.bossScreen = gBossScreen;
            actorsNeedProjection = false;
            const float z = GetCameraZoom();
            w.hidePlayer = true; w.playerOn = true; w.faceRight = true; w.pScale = z; w.pRot = 0.0f; w.playerAlpha = 1.0f;
            w.player = w.playerScreen;
            w.eyeFrom = w.player;
            w.gateA = { w.player.x, w.player.y - 260.0f * z };
            w.gateAColor = kPink; w.gateARot = kPi * 0.5f;   // 下向きのゲート
            });
        s.Do([] { PlaySe(kSeGate); });
        s.Tween(&w.gateAOpen, 1.0f, 16, Ease::Out);
        s.Wait(6);
        s.Do([] { w.eyeFrom = w.player; PlaySe(kSeJump); });
        s.Frames(26, [](float k) {                // ジャンプ: 勢いよく飛び上がってゲートへ
            w.player = { L(w.eyeFrom.x, w.gateA.x, k), L(w.eyeFrom.y, w.gateA.y, k) };
            w.playerAlpha = k > 0.7f ? 1.0f - (k - 0.7f) / 0.3f : 1.0f;
            }, Ease::Out);
        s.Do([] { w.playerOn = false; w.squash = 0.0f; w.playerAlpha = 1.0f; });
        s.Tween(&w.gateAOpen, 0.0f, 12, Ease::In);
        // トランジションで移動
        s.Tween(&w.blinds, 1.0f, 40, Ease::InOut);
        s.Wait(10);
        s.OnFinish([fin] {
            SetCameraZoomOverride(1.0f);
            w.hidePlayer = false; w.playerOn = false; w.junkMode = 0;
            pendingPre2 = true;   // 次のステージ2開始時に第二ボス前の演出を流す
            lingerBlinds = true;
            if (fin) fin();
            });
    }

    void BuildPre2(std::function<void()> fin) {
        Sequence& s = seqPre2;
        s.Clear();
        // トランジションの途中から始まる(ブラインドが閉じた状態)
        s.Do([] {
            w.hideBoss = true; w.hidePlayer = true; w.playerOn = false;
            w.planeOn = true; w.planePos = { 1000.0f, 190.0f }; w.planeScale = 0.55f;
            w.eyeOn = true; w.eyeFloat = true; w.eyeScale = 1.0f; w.eye = { 860.0f, 520.0f };   // 既にそこに居た黒丸
            });
        s.Do([] { PlaySe(SeType::SceneChange); });
        s.Tween(&w.blinds, 0.0f, 40, Ease::InOut);
        s.Wait(15);
        // ゲートは使わず、画面の下からジャンプして、地面より少し飛びすぎてから着地(背景は動いている)
        s.Do([] { w.playerOn = true; w.faceRight = true; w.player = { w.playerScreen.x, 820.0f }; w.pScale = 1.0f; w.pRot = 0.0f; w.playerAlpha = 1.0f; });
        s.Do([] { PlaySe(kSeJump); });
        s.Frames(34, [](float k) { w.player.y = L(820.0f, w.playerScreen.y - 130.0f, k); }, Ease::Out);              // 勢いよく飛び上がる(飛びすぎ)
        s.Frames(20, [](float k) { w.player.y = L(w.playerScreen.y - 130.0f, w.playerScreen.y, k); }, Ease::In);    // 落ちて着地
        s.Do([] { w.player = w.playerScreen; w.squash = 0.0f; Shake(4.0f, 6); w.surprise = 40.0f; PlaySe(kSeThud); PlaySe(kSeSurprise); });
        // 黒丸が驚く(動きは付けない)
        s.Wait(14);
        s.Wait(10);
        // 黒丸は上部画面外へ逃げ、奥で小さくなってから飛行機へ降ってくる
        s.Do([] { w.eyeFrom = w.eye; });
        s.Do([] { PlaySe(kSeWhoosh); });
        s.Frames(36, [](float k) {
            w.eyeFloat = false;
            w.eye = { L(w.eyeFrom.x, w.planePos.x, k), L(w.eyeFrom.y, -120.0f, k) };
            w.eyeScale = 1.0f;
            }, Ease::In);
        s.Do([] { w.eyeFrom = { w.planePos.x, -120.0f }; });
        s.Frames(24, [](float k) {
            w.eye = { L(w.eyeFrom.x, w.planePos.x, k), -120.0f };
            w.eyeScale = L(1.0f, 0.35f, k);
            }, Ease::In);
        s.Do([] { w.eyeFrom = { w.planePos.x, -120.0f }; });
        s.Frames(32, [](float k) {
            w.eye.x = L(w.eyeFrom.x, w.planePos.x, k);
            w.eye.y = L(w.eyeFrom.y, w.planePos.y - 8.0f, k);
            w.eyeScale = 0.35f;
            }, Ease::In);
        s.Do([] { w.eye = { w.planePos.x, w.planePos.y - 8.0f }; Shake(3.0f, 5); PlaySe(SeType::Thunder); });
        // 乗っ取り
        s.Do([] { PlaySe(kSeFusion); });
        s.Frames(30, [](float k) {
            w.planeTaken = k;
            w.eye = { w.planePos.x, w.planePos.y - 8.0f };
            if (((int)(k * 30)) % 6 == 0) Shake(2.0f, 3);
            });
        // 上へ飛んでいく
        s.Do([] { PlaySe(kSeWhoosh); });
        s.Frames(80, [](float k) {
            w.planePos.y = L(190.0f, -160.0f, k);
            w.planeRot = -0.5f * k;
            w.planeScale = L(0.55f, 0.8f, k);
            w.eye = { w.planePos.x, w.planePos.y - 8.0f };
            }, Ease::In);
        s.Do([] { w.eyeOn = false; w.planeOn = false; });
        s.Wait(20);
        s.OnFinish([fin] {
            SetCameraZoomOverride(0.0f);
            ExactPlayerBattle::SetPlayerPose(gPlayerWorld, { 0.0f, 0.0f }, false);
            w.hidePlayer = false;   // 本物のプレイヤーに戻す(同じ位置)
            // hideBossはUpdateOverlayが次フレームで解除(ボスの初期位置が1フレーム映らないように)
            if (fin) fin();
            });
    }

    void BuildPost2(std::function<void()> fin) {
        Sequence& s = seqPost2;
        s.Clear();
        // 第一ボス後と同じ: カメラを引く → 機械が震える → 下へ落ちる → その裏から黒い目玉 → 上へ昇る
        s.Do([] { SetCameraZoomOverride(kPullZoom); w.bossOff = {}; });
        s.Frames(70, [](float k) {
            if (w.animFrame % 20 == 0) PlaySe(kSeRumble);
            w.bossOff = { std::sin(w.animFrame * 1.9f) * (1.5f + 7.0f * k), std::cos(w.animFrame * 2.7f) * (1.0f + 3.0f * k) };
            });
        s.Do([] { SpawnBurst({ w.bossScreen.x + w.bossOff.x, w.bossScreen.y + w.bossOff.y }, 24); w.eyeOn = true; w.eyeFloat = true; w.eyeAlpha = 0.0f; PlaySe(kSeBoom); });
        s.Frames(80, [](float k) {
            const float z = GetCameraZoom();
            w.bossOff = { std::sin(w.animFrame * 1.9f) * 8.0f * (1.0f - k), k * 1000.0f };
            if (w.animFrame % 8 == 0) {
                EmitBossExplosionBurst(gBossWorld, w.bossOff.y);
                if (w.animFrame % 16 == 0) PlaySe(kSeBoom);
            }
            float reveal = (k - 0.3f) / 0.4f;
            if (reveal < 0.0f) reveal = 0.0f;
            if (reveal > 1.0f) reveal = 1.0f;
            w.eye = w.bossScreen;
            w.eyeAlpha = reveal;
            w.eyeScale = 0.9f * z * (0.6f + 0.4f * reveal);
            }, Ease::In);
        s.Do([] { w.bossOff = {}; w.hideBoss = true; w.eyeAlpha = 1.0f; });
        s.Wait(15);
        s.Do([] { PlaySe(kSeWhoosh); });
        s.Frames(65, [](float k) {
            const float z = GetCameraZoom();
            w.eyeFloat = false;
            const float ex = w.bossScreen.x + std::sin(k * 6.0f) * 30.0f;
            const float ey = L(w.bossScreen.y, -500.0f, k);
            w.eye = { ex, ey };
            w.eyeScale = 0.9f * z;
            }, Ease::In);
        s.Do([] { w.eyeOn = false; });
        s.Wait(10);
        // 二言
        s.Say("post2_01");
        s.Say("post2_02");
        // ボス1後と同じく、頭上にゲートを出してジャンプで飛び込む
        s.Do([] {
            Story::SetActors(gPlayerWorld, gBossWorld);
            w.playerScreen = gPlayerScreen; w.bossScreen = gBossScreen;
            actorsNeedProjection = false;
            const float z = GetCameraZoom();
            w.hidePlayer = true; w.playerOn = true; w.faceRight = true; w.pScale = z; w.pRot = 0.0f; w.playerAlpha = 1.0f;
            w.player = w.playerScreen;
            w.eyeFrom = w.player;
            w.gateA = { w.player.x, w.player.y - 260.0f * z };
            w.gateAColor = kPink; w.gateARot = kPi * 0.5f;
            w.stakeN = 0; w.rocketOn = false; w.rocketCoil = false;
            });
        s.Do([] { PlaySe(kSeGate); });
        s.Tween(&w.gateAOpen, 1.0f, 16, Ease::Out);
        s.Wait(6);
        s.Do([] { w.eyeFrom = w.player; PlaySe(kSeJump); });
        s.Frames(26, [](float k) {
            w.player = { L(w.eyeFrom.x, w.gateA.x, k), L(w.eyeFrom.y, w.gateA.y, k) };
            w.playerAlpha = k > 0.7f ? 1.0f - (k - 0.7f) / 0.3f : 1.0f;
            }, Ease::Out);
        s.Do([] { w.playerOn = false; w.squash = 0.0f; w.playerAlpha = 1.0f; });
        s.Tween(&w.gateAOpen, 0.0f, 12, Ease::In);
        s.Tween(&w.blinds, 1.0f, 60, Ease::InOut);
        s.Wait(6);
        s.OnFinish([fin] {
            SetCameraZoomOverride(1.0f);
            w.hidePlayer = false; w.playerOn = false; w.junkMode = 0; w.gpOn = false; w.stakeN = 0; w.rocketOn = false; w.rocketCoil = false;
            w.blindsFadeSpeed = 1.0f / 60.0f;
            pendingPre3 = true;   // 次のステージ3開始時に星型ブラインドを開く
            lingerBlinds = true;
            if (fin) fin();
            });
    }

    void BuildPre4(std::function<void()> fin) {
        Sequence& s = seqPre4;
        s.Clear();
        // 黒フェード明け: 天空の崩れた城に到着
        s.Do([] {
            w.bg = Bg::Castle; w.black = 1.0f;
            w.playerOn = true; w.faceRight = true; w.player = { 140.0f, 820.0f }; w.pScale = 1.0f;
            w.eyeOn = true; w.eyeFloat = true; w.eyeScale = 0.9f; w.eye = { 900.0f, 300.0f };
            });

        ChangeModeBgmFade(ModeBgmFade::FadeOut, 0.008f);

        s.Tween(&w.black, 0.0f, 30, Ease::Linear);
        s.Do([] { PlaySe(kSeJump); });
        s.Frames(45, [](float k) {
            w.player.x = L(140.0f, 300.0f, k);
            w.player.y = L(820.0f, 578.0f, k) - 360.0f * std::sin(k * kPi);   // 弧を描いて着地
            w.pRot = 0.3f * (1.0f - k);
            });
        s.Do([] { w.player = { 300.0f, 578.0f }; w.pRot = 0; w.squash = 0.0f; PlaySe(kSeThud); });
        s.Wait(10);
        s.Say("pre4_01");   // 待ちなさいまし！
        // 黒丸が画面外へ
        s.Do([] { PlaySe(kSeWhoosh); });
        s.Frames(55, [](float k) { w.eye = { L(900.0f, 1500.0f, k), L(300.0f, 220.0f, k) }; }, Ease::In);
        s.Do([] { w.eyeOn = false; });
        s.Wait(20);
        // プレイヤーの背後へ古代兵器のシルエットが落下し、着地の衝撃で画面を揺らす
        s.Do([] { w.weaponA = 0.0f; w.weaponPos = { kWeaponPos.x, -520.0f }; w.shakeAmp = 0.0f; PlaySe(kSeWarning); });
        s.Frames(42, [](float k) {
            w.weaponPos.y = L(-520.0f, kWeaponPos.y, k);
            w.weaponA = Clamp01(k * 2.0f);
            }, Ease::In);
        s.Do([] { w.weaponPos.y = kWeaponPos.y; w.shakeAmp = 22.0f; PlaySe(kSeBoom); });
        s.Do([] { PlaySe(kSeRumble); });
        s.Frames(30, [](float k) { w.shakeAmp = 22.0f * (1.0f - k); }, Ease::Out);
        s.Wait(15);
        s.Say("pre4_02");   // な、なんですのあれは...
        // 黒丸が戻ってきて古代兵器に乗り込む
        s.Do([] { w.eyeOn = true; w.eyeFloat = false; w.eyeScale = 0.9f; w.eye = { 1500.0f, 200.0f }; });
        s.Do([] { PlaySe(kSeWhoosh); });
        s.Frames(70, [](float k) {
            const Vector2 target = { w.weaponPos.x + kWeaponEyeOffset.x, w.weaponPos.y + kWeaponEyeOffset.y };
            w.eye = { L(1500.0f, target.x, k), L(200.0f, target.y, k) };
            }, Ease::In);
        s.Frames(25, [](float k) { w.eyeScale = 0.9f * (1.0f - k); });
        // 吸収時は振動だけにする
        s.Do([] { w.eyeOn = false; w.shakeAmp = 14.0f; PlaySe(kSeFusion); });
        s.Do([] { PlaySe(kSeRumble); });
        s.Wait(60);
        s.Wait(40);
        // 黒フェードで第四のプレイへ
        s.Do([] { PlaySe(SeType::SceneChange); });
        s.Frames(30, [](float k) { w.black = k; });
        s.OnFinish([fin] {
            w.bg = Bg::Stage;
            w.battleFade = true;
            w.playerOn = false; w.eyeOn = false;
            w.weaponA = 0.0f; w.weaponGlow = 0.0f;
            lingerBlack = true;       // 黒フェードを戦闘画面上で明け、ROUND演出へ
            afterFade = fin;

            //長いSE止める
            StopPlayingSe(SeType::WarningEventJingle);

            });
    }

    void BeginOverlay(bool keepBlinds = false) {
        LoadTextures();
        const float blinds = w.blinds;
        const float blindsFadeSpeed = w.blindsFadeSpeed;
        w = World{};
        if (keepBlinds) {
            w.blinds = blinds;   // 前の演出のトランジションを引き継ぐ
            w.blindsFadeSpeed = blindsFadeSpeed;
        }
        w.bg = Bg::Stage;
        w.playerScreen = gPlayerScreen;
        w.bossScreen = gBossScreen;
        w.player = gPlayerScreen;
        overlay = true;
        lingerWhite = lingerBlinds = lingerBlack = false;
        afterFade = nullptr;
        afterBlinds = nullptr;
        afterWhite = nullptr;
        BubbleReset();
        ResetInput();
    }

} // namespace

// ============================================================ シーン(OP / チュートリアル)
namespace Story {
    void RequestOpening(bool openingOnly) { openingRequested = openingOnly; }
}

void InitStory(void) {
    LoadTextures();
    w = World{};
    overlay = false;
    skipOut = false;
    skipFade = 0.0f;
    BubbleReset();
    if (openingRequested) {
        BuildOpening();
        cur = &seqOpening;
    }
    else {
        ChangeModeBgmFade(ModeBgmFade::FadeOut, 0.03f);   // チュートリアル最初の選択は無音(タイトルのBGMが残っていてもフェードで止める)
        BuildTutorial();
        cur = &seqTutorial;
    }
    cur->LoadTextures();   // このシーンで使うセリフ画像をここで読み込む
    cur->Start();
    ResetInput();
}

void UpdateStory(void) { StepOnce(); }

void DrawStory(void) {
    GameViewport::FillRect(0, 0, 1280, 720, 0x000000FF);
    switch (w.bg) {
    case Bg::Room: DrawRoom(); break;
    case Bg::Falling: DrawFalling(); break;
    case Bg::Town: DrawTown(); break;
    default: break;
    }
    DrawPaper();
    if (w.peeling) {
        DrawPeelTentacles();
    }
    if (w.tutorial) Tutorial::Draw();
    DrawCurtain(w.curtain);
    BubbleDraw();
    if (!w.tutorial) DrawEventHint();   // 早送り・スキップの案内は常時(チュートリアル中はTutorial側)
    DrawSkipHint();   // ボタンを押したら左下に出す「SKIP: TAB / START」
    DrawFade(0x000000, w.black);
    DrawFade(0xFFFFFF, w.white);
    DrawFade(0x000000, skipFade);
}

// ============================================================ オーバーレイ(ボス前後)
namespace Story {

    // 本編のプレイヤー絵の高さ(画面px)。本編は「当たり判定の箱の足元」に絵の下端をそろえて描く
    static float PlayerBodyDrawH() {
        const int playerTex = AssetEditor::Handle(AssetEditor::PlayerIdle);
        if (playerTex < 0) return 64.0f;
        const AssetEditor::Slot slot = AssetEditor::PlayerSlotForHandle(playerTex);
        const AssetEditor::FrameSource fs = AssetEditor::GetFrame(slot, 0);
        return (float)fs.h * AssetEditor::Scale(slot);
    }

    static void ProjectActors() {
        Vector2i b;
        {
            RenderCamera::Scope camera(RenderCamera::Attack);
            b = PortalDraw::ToScreen(gBossWorld);
        }
        // ステージ1・2の本編プレイヤーは画面座標で描く。Y上向きの保存座標を同じ画面座標へ戻し、足元を一致させる。
        constexpr float kPlayerHalfHeight = 64.0f;
        gPlayerScreen = { gPlayerWorld.x,
            720.0f - gPlayerWorld.y + kPlayerHalfHeight - PlayerBodyDrawH() * 0.5f };
        gBossScreen = { (float)b.x, (float)b.y };
    }

    void EmitBossClearExplosions(Vector2 bossPosition) {
        EmitBossExplosionBurst(bossPosition);
    }

    void SetActors(Vector2 playerWorld, Vector2 bossWorld) {
        gPlayerWorld = playerWorld;
        gBossWorld = bossWorld;
        actorsNeedProjection = true;
        ProjectActors();
    }

    void StartBoss1Pre(std::function<void()> onFinish) {
        BeginOverlay();
        BuildPre(std::move(onFinish));
        seqPre.LoadTextures();
        seqPre.Start();
        cur = &seqPre;
    }

    void StartBoss1Post(std::function<void()> onFinish) {
        BeginOverlay();
        BuildPost(std::move(onFinish));
        seqPost.LoadTextures();
        seqPost.Start();
        cur = &seqPost;
    }

    void CancelBattleOverlay() {
        cur = nullptr;
        w = World{};
        overlay = holdPlayer = actorsNeedProjection = false;
        lingerWhite = lingerBlinds = lingerBlack = false;
        pendingPre = pendingPre2 = pendingPre3 = false;
        afterFade = nullptr;
        afterBlinds = nullptr;
        afterWhite = nullptr;
        skipOut = false;
        skipFade = 0.0f;
        BubbleReset();
        ResetInput();
    }

    bool UpdateOverlay() {
        if (holdPlayer) ++w.animFrame;   // 待機中も立ち絵のアニメを進める
        if (!skipOut && !IsSkipping()) skipFade = Clamp01(skipFade - kSkipFadeStep);   // スキップ後の明転
        if (!overlay) return false;
        if (actorsNeedProjection) {
            ProjectActors();
            w.playerScreen = gPlayerScreen;
            w.bossScreen = gBossScreen;
            actorsNeedProjection = false;
        }
        if (cur && cur->IsRunning()) { StepOnce(); return true; }
        w.hideBoss = false;   // 演出終了の次フレームでボスを再表示
        if (lingerBlack) {    // 黒フェード明け(この間も戦闘は止める)
            w.black -= 0.03f;
            if (w.black <= 0.0f) {
                w.black = 0.0f;
                lingerBlack = false;
                std::function<void()> f = std::move(afterFade);
                afterFade = nullptr;
                if (f) f();
            }
            return true;
        }
        if (lingerWhite) { w.white -= 0.025f; if (w.white <= 0.0f) { w.white = 0.0f; lingerWhite = false; } }
        if (afterWhite) {     // 第一ボス: 白が明けきるまで戦闘は止め、ゲーム開始直後の画面で止めたままROUND演出へ
            if (lingerWhite) return true;
            std::function<void()> f = std::move(afterWhite);
            afterWhite = nullptr;
            if (f) f();
            return true;
        }
        if (lingerBlinds) {
            w.blinds -= w.blindsFadeSpeed;
            if (w.blinds <= 0.0f) { w.blinds = 0.0f; lingerBlinds = false; }
        }
        if (!lingerWhite && !lingerBlinds) {
            overlay = false;
            std::function<void()> f = std::move(afterBlinds);
            afterBlinds = nullptr;
            if (f) f();
        }
        return false;
    }

    void DrawOverlay() {
        if (!overlay) {
            if (holdPlayer) DrawPlayerSprite();   // 演出が終わったあと、戦闘が始まるまでの立ち絵
            DrawFade(0x000000, skipFade);
            return;
        }
        if (w.bg == Bg::Castle) DrawCastle();
        if (!w.battleFade) DrawOverlayActors();
        DrawBlinds(w.blinds);
        BubbleDraw();
        if (!w.tutorial) DrawEventHint();   // 早送り・スキップの案内は常時(チュートリアル中はTutorial側)
        DrawSkipHint();   // ボタンを押したら左下に出す「SKIP: TAB / START」
        DrawFade(0x000000, w.black);
        DrawFade(0xFFFFFF, w.white);
        DrawFade(0x000000, skipFade);
    }

    void StartBoss3Pre(std::function<void()> onFinish) {
        // 第2ボス後に閉じた星型ブラインドを開き、雲ステージへつなぐ
        BeginOverlay(true);
        cur = nullptr;
        skipHintT = 0;
        w.blinds = 1.0f;
        w.blindsFadeSpeed = 1.0f / 60.0f;
        PlaySe(SeType::SceneChange);   // 星型ブラインドが開き始める
        lingerBlinds = true;
        afterBlinds = [onFinish = std::move(onFinish)] {
            SetCameraZoomOverride(0.0f);
            if (onFinish) onFinish();
            };
    }

    void StartBoss4Pre(std::function<void()> onFinish) {
        BeginOverlay();
        BuildPre4(std::move(onFinish));
        seqPre4.LoadTextures();
        seqPre4.Start();
        cur = &seqPre4;
    }

    void StartBoss2Pre(std::function<void()> onFinish) {
        BeginOverlay(true);
        BuildPre2(std::move(onFinish));
        seqPre2.LoadTextures();
        seqPre2.Start();
        cur = &seqPre2;
    }

    void StartBoss2Post(std::function<void()> onFinish) {
        BeginOverlay();
        BuildPost2(std::move(onFinish));
        seqPost2.LoadTextures();
        seqPost2.Start();
        cur = &seqPost2;
    }

    bool IsPlaying() { return overlay && cur && cur->IsRunning(); }
    bool NeedsActorProjection() { return actorsNeedProjection; }
    bool HideBoss() { return overlay && w.hideBoss; }
    Vector2 BossDrawOffset() { if (!overlay) return { 0.0f, 0.0f }; return w.bossOff; }
    bool HidePlayer() { return holdPlayer || (overlay && w.hidePlayer); }
    void ReleasePlayerHold() { holdPlayer = false; }
    void RequestBoss1Pre() { pendingPre = true; }
    bool ConsumeBoss1PreRequest() { const bool r = pendingPre; pendingPre = false; return r; }
    bool ConsumeBoss3PreRequest() { const bool r = pendingPre3; pendingPre3 = false; return r; }
    bool ConsumeBoss2PreRequest() { const bool r = pendingPre2; pendingPre2 = false; return r; }

} // namespace Story
