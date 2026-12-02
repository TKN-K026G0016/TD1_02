#include "Effect.h"
#include "ScrewManagementEditor.h"
#include "RenderCameraDraw.h"
#include "CameraBackgroundTuning.h"
#include "AssetEditor.h"
#include "Stage4.h"
#include "PortalArena.h"
#include "PortalDraw.h"
#include "BossPartsEditor.h"
#include "GameHudEditor.h"
#include "PlayerTuning.h"
#include "Scene_Manager.h"
#include "GameOver.h"
#include <Novice.h>
#include <dinput.h>
#include <cmath>
#include <algorithm>
#include <array>
#include "GameOver.h"
#include "ScoreSystem.h"

// 第4形態の攻撃AI。プレイヤー・ネジ・カメラは共通処理。ワールドは右・上が正。
namespace {
    constexpr float W = 2500.0f, H = 1080.0f, Floor = 64.0f;

    constexpr float AimSpeed = 0.045f, BulletSpeed = 19.0f, CutterSpeed = 13.0f;
    constexpr int NapalmCount = 5, NapalmStep = 22;
    constexpr int NapalmStart = 75, NapalmBlast = 18, NapalmEnd = 80;
    constexpr float NapalmHalfWidth = 122.5f, FlameHeight = 80.0f;
    constexpr float PlayerRadius = 24.0f;
    // 攻撃の間隔は攻撃終了後の休憩フレームで管理する。
    int restFrames = 65;
    constexpr Vector2 body = { 1740,515 }, eye = { 1740,520 };
    constexpr std::array<Vector2, 4> defaultPartPos = { {{1300,850},{1100,490},{2200,780},{2200,320}} };
    std::array<Vector2, 4> partPos = defaultPartPos;
    constexpr std::array<Vector2, 8> gpPos = { {{150,400},{450,750},{800,500},{1050,980},{1450,980},{1850,1000},{2300,960},{2400,550}} };
    struct Shot { Vector2 p{}, v{}; int life = 0; bool cutter = false; int owner = -1; };
    struct State {
        Vector2 p = { 420,128 }, aim = { 420,128 }, locked = {};
        std::array<int, 4> parts = { {1,1,1,1} }; std::array<bool, 8> gp = { {true,true,true,true,true,true,true,true} };
        std::array<Shot, 96> shots{}; int bossHp = 100, frame = 0, attack = -1, age = 0, next = 0, removed = -1, coreCooldown = 0, repair = -1;
        int rest = 90, repairWait = 0, repairAge = 0;
        bool custom[PeelEditor::kTargetCount - PeelEditor::kCustomFirst]{};
        int maxParts = 0;
        bool cleared = false;
        int clearWait = 0;

    };
    State s;
    PortalArena arena;
    int art = -1;
#ifdef USE_IMGUI
    bool editorOpen = false, editorKey = false;
#endif
    float clamp(float x, float lo, float hi) { return (std::max)(lo, (std::min)(hi, x)); }
    Vector2 sub(Vector2 a, Vector2 b) { return { a.x - b.x,a.y - b.y }; }
    float len(Vector2 a) { return std::sqrt(a.x * a.x + a.y * a.y); }
    Vector2 unit(Vector2 a) { float d = len(a);return d > 0.001f ? Vector2{ a.x / d,a.y / d } : Vector2{ 1,0 }; }
    int sx(float x) { return PortalDraw::ToScreen({ x,0.0f }).x; }
    int sy(float y) { return PortalDraw::ToScreen({ 0.0f,y }).y; }
    int sc(float x) { return PortalDraw::Scale(x); }
    void line(Vector2 a, Vector2 b, unsigned int c) { if (!RenderCamera::Visible())return; Novice::DrawLine(sx(a.x), sy(a.y), sx(b.x), sy(b.y), c); }
    void circle(Vector2 p, float r, unsigned int c, bool fill = true) { if (!RenderCamera::Visible())return; Novice::DrawEllipse(sx(p.x), sy(p.y), sc(r), sc(r), 0, c, fill ? kFillModeSolid : kFillModeWireFrame); }
    void box(Vector2 p, float w, float h, unsigned int c, bool fill = true) { if (!RenderCamera::Visible())return; Novice::DrawBox(sx(p.x - w / 2), sy(p.y + h / 2), sc(w), sc(h), 0, c, fill ? kFillModeSolid : kFillModeWireFrame); }
    bool damage(int n, Vector2 source) {
        if (!GameHudEditor::UsesHp()) return false;
        if (!arena.GetPlayer().TakeDamage(n, source)) return false;
        // 共通サンプル側の触手も解除して、被弾時に接続が残らないようにする。
        ExactPlayerBattle::RequestReleaseAllGrips();
        return true;
    }
    void spawn(Vector2 p, Vector2 v, bool cutter) {
        if (cutter) { p.x = clamp(p.x, 34, W - 34); p.y = clamp(p.y, Floor + 34, H - 34); }
        for (auto& b : s.shots)if (!b.life) { b = { p,v,cutter ? 480 : 180,cutter,cutter ? 2 : 1 };return; }
    }
    float napalmX(int i) { return clamp(s.locked.x - 400, 125, 1375) + 250.0f * i; }
    int remaining() { int n = 0;for (int hp : s.parts)if (hp > 0)++n;for (bool a : s.custom)if (a)++n;return n; }
    bool canRemoveGrip() { return std::count(s.gp.begin(), s.gp.end(), true) > 3; }
    bool usableAttack(int i) { return s.parts[i] > 0 && (i != 3 || canRemoveGrip()); }
    void endAttack() { s.attack = -1; s.age = 0; s.removed = -1; s.rest = restFrames; }
    void stopPart(int i) {
        if (s.attack == i) endAttack();
        for (auto& b : s.shots) if (b.owner == i) b.life = 0;
        if (i == 3 || s.repair == i + 1) { s.repair = -1; s.repairAge = 0; }
    }
    // 前フレームからの移動線分も調べ、高速弾がプレイヤーをすり抜けないようにする。
    bool hitSegment(Vector2 a, Vector2 b, float radius) {
        const Vector2 d = sub(b, a), toward = sub(s.p, a);
        const float t = clamp((toward.x * d.x + toward.y * d.y) / (d.x * d.x + d.y * d.y + 0.0001f), 0, 1);
        return len(sub(s.p, { a.x + d.x * t, a.y + d.y * t })) <= radius + PlayerRadius;
    }
    void updateShots() {
        for (auto& b : s.shots) {
            if (b.life <= 0) continue;
            --b.life;
            const Vector2 previous = b.p;
            b.p.x += b.v.x; b.p.y += b.v.y;
            if (b.cutter) {
                // 余った移動距離まで反射し、壁際で止まらないようにする。
                constexpr float r = 34;
                if (b.p.x < r) { b.p.x = 2 * r - b.p.x; b.v.x = -b.v.x; }
                else if (b.p.x > W - r) { b.p.x = 2 * (W - r) - b.p.x; b.v.x = -b.v.x; }
                if (b.p.y < Floor + r) { b.p.y = 2 * (Floor + r) - b.p.y; b.v.y = -b.v.y; }
                else if (b.p.y > H - r) { b.p.y = 2 * (H - r) - b.p.y; b.v.y = -b.v.y; }
            }
            if (b.life && hitSegment(previous, b.p, b.cutter ? 34.0f : 10.0f)) {
                damage(b.cutter ? 20 : 8, b.p);
                if (!b.cutter) b.life = 0;
            }
            if (!b.cutter && (b.p.x < 0 || b.p.x > W || b.p.y < Floor || b.p.y > H)) b.life = 0;
        }
    }
    void updateRepair() {
        if (s.repairWait > 0) --s.repairWait;
        const auto& cfg = BossCombatEditor::values;
        if (!cfg.repairEnabled || s.parts[3] <= 0) { s.repair = -1; return; }
        if (s.attack >= 0) return;
        if (s.repair < 0 && s.repairWait == 0) {
            float best = 0.0f;
            for (int id = 1; id < PeelEditor::kTargetCount; ++id) {
                if (id == 9 || !arena.ScrewExists(id) || (id > 4 && !PeelEditor::CustomTarget(id))) continue;
                const float loosen = arena.GetPartLoosen(id);
                if (loosen >= cfg.repairThreshold && loosen > best) { best = loosen; s.repair = id; }
            }
            if (s.repair >= 0) s.repairAge = 0;
        }
        if (s.repair >= 0) {
            // 最初の30Fは予兆。巻き直し中は別の攻撃を開始しない。
            ++s.repairAge;
            if (s.repairAge > 30) arena.TightenScrew(s.repair, cfg.repairPerFrame);
            if (!arena.ScrewExists(s.repair) || arena.GetPartLoosen(s.repair) <= 0.0f ||
                s.repairAge >= 30 + cfg.repairDuration) {
                s.repair = -1; s.repairAge = 0; s.repairWait = cfg.repairCooldown;
            }
        }
    }
}
// 共通のネジID: 1～4をForm4の4部位へ割り当てる。0と9は破壊不可。
static void SyncTargets() {
    Vector2 armor[BossBattleSettings::kArmorHooks] = { body,partPos[0],partPos[1],partPos[2] };
    bool enabled[BossBattleSettings::kArmorHooks] = { true,s.parts[0] > 0,s.parts[1] > 0,s.parts[2] > 0 };
    Vector2 extra[PortalArena::kExtraBossPoints] = { partPos[3],{},{},{},{},eye };
    bool ex[PortalArena::kExtraBossPoints] = { s.parts[3] > 0,false,false,false,false,remaining() == 0 };
    arena.SetBossArmorTargets(armor, enabled);arena.SetBossExtraTargets(extra, ex);
    for (int target = PeelEditor::kCustomFirst;target < PeelEditor::kTargetCount;++target) {
        int id = PeelEditor::LogicalId(3, target);Vector2 p = body;
        if (id >= 1 && id <= PeelEditor::RuntimeCount(3)) { const auto& screw = PeelEditor::runtime[3].screws[id - 1];p.x += screw.x;p.y += screw.y; }
        arena.SetCustomScrew(target, p, s.custom[target - PeelEditor::kCustomFirst]);
    }
}
void Stage4::Init() {
    InitEffect();
    InitGameOver();
    s = State{}; PeelEditor::Apply(3); partPos = defaultPartPos; for (int i = 0;i < 4;++i) { const auto& screw = PeelEditor::runtime[3].screws[i]; s.parts[i] = PeelEditor::Enabled(3, i + 1) ? 1 : 0; if (screw.customPosition) partPos[i] = { body.x + screw.x,body.y + screw.y }; } for (int id = 5;id <= PeelEditor::RuntimeCount(3);++id)if (PeelEditor::Enabled(3, id))s.custom[PeelEditor::TargetId(3, id) - PeelEditor::kCustomFirst] = true;
    s.maxParts = remaining();arena.Initialize();arena.ConfigureForm4(gpPos.data());SyncTargets();
    BossPartsEditor::selectedBoss = 3; BossPartsEditor::ResetAnimation();GameHudEditor::SelectAndReset(4);
    SetLargeArenaCamera(true, 420.0f, 128.0f);
    if (art < 0)art = Novice::LoadTexture("./resources/texture/boss/form4/boss_new.png");
}
void Stage4::Update() {
#ifdef USE_IMGUI
    char keys[256] = {};Novice::GetHitKeyStateAll(keys);
    const bool pressed = keys[DIK_F5] != 0;
    if (pressed && !editorKey)editorOpen = !editorOpen;
    editorKey = pressed;
    if (editorOpen)return;
#endif
    // 撃破後は「CLEAR!」を少し見せてからリザルトへ。
    if (s.cleared) { if (++s.clearWait == 120) ChangeScene(Scene::Result); return; }
    SyncTargets();
    if (arena.Update()) { Init();return; }
    auto& player = arena.GetPlayer();s.p = player.GetPosition();
    SetLargeArenaCamera(true, s.p.x, s.p.y);
    ++s.frame; if (s.coreCooldown > 0)--s.coreCooldown;
    BossPartsEditor::TickAnimation();
    GameHudEditor::Tick(!player.IsDefeated());
    const int peel = player.ConsumeArmorPeelRequest();
    if (PeelEditor::CustomTarget(peel) && s.custom[peel - PeelEditor::kCustomFirst]) {
        { const Vector2 sp = arena.GetScrewWorldPosition(peel); ScoreSystem::OnScrewPeeled(sp.x, sp.y); }
        s.custom[peel - PeelEditor::kCustomFirst] = false;arena.NotifyArmorPeeled(peel);player.OnArmorPeeled();SyncTargets();
    }
    if (peel >= 1 && peel <= 4 && s.parts[peel - 1] > 0) {
        { const Vector2 sp = arena.GetScrewWorldPosition(peel); ScoreSystem::OnScrewPeeled(sp.x, sp.y); }
        s.parts[peel - 1] = 0;arena.NotifyArmorPeeled(peel);player.OnArmorPeeled();
        stopPart(peel - 1);
        SyncTargets();
    }
    // 全部位を外した後、共通触手で目に接続してコアへダメージ。
    const auto snap = ExactPlayerBattle::GetSnapshot();
    constexpr int coreIndex = 8 + BossBattleSettings::kArmorHooks + PortalArena::kExtraBossPoints - 1;
    if (remaining() == 0 && s.coreCooldown == 0 && (snap.handGripIndex[0] == coreIndex || snap.handGripIndex[1] == coreIndex || player.HitTestEnemy(eye, 65.0f) != PortalAttackKind::None)) {
        s.bossHp = (std::max)(0, s.bossHp - 10);s.coreCooldown = 30;s.cleared = s.bossHp == 0;
        ScoreSystem::AddWorld(ScoreSystem::kCoreHit, eye.x, eye.y);
        if (s.cleared) ScoreSystem::OnFinalClear(player.GetHp(), player.GetMaxHp());
    }
    if (s.cleared) {
        endAttack(); s.repair = -1;
        for (auto& b : s.shots) b.life = 0;
        return;
    }
    if (!GameHudEditor::UsesHp())player.SetCurrentHpForEditor(player.GetMaxHp());
    if (player.IsDefeated() || GameHudEditor::IsTimeUp()) { ChangeScene(Scene::GameOver);return; }
    // 攻撃用の内部目標座標。常時照準・レーザーは表示しない。
    s.aim.x += (s.p.x - s.aim.x) * AimSpeed;s.aim.y += (s.p.y - s.aim.y) * AimSpeed;
    updateRepair();
    if (s.attack < 0 && s.repair < 0 && remaining() > 0) {
        if (s.rest > 0) --s.rest;
        else for (int j = 0; j < 4; ++j) {
            const int i = (s.next + j) % 4;
            if (!usableAttack(i)) continue;
            s.attack = i; s.next = (i + 1) % 4; s.age = 0; s.locked = s.aim; s.removed = -1;
            if (i == 3) {
                float best = 1e9f;
                for (int k = 0;k < 8;++k) if (s.gp[k]) {
                    const float d = len(sub(gpPos[k], s.p));
                    if (d < best) { best = d; s.removed = k; }
                }
            }
            break;
        }
    }
    if (s.attack >= 0) {
        ++s.age;
        switch (s.attack) {
        case 0: // ナパーム：固定した落下地点を順番に攻撃し、床に炎が残る。
            for (int i = 0;i < NapalmCount;++i) {
                const int t = s.age - NapalmStart - i * NapalmStep;
                const float x = napalmX(i), dx = std::fabs(s.p.x - x);
                if (t >= 0 && t < NapalmBlast && dx < NapalmHalfWidth + PlayerRadius)
                    damage(15, { x,s.p.y });
                else if (t >= NapalmBlast && t < NapalmEnd && dx < 115 + PlayerRadius &&
                    s.p.y - PlayerRadius < Floor + FlameHeight) damage(5, { x,Floor });
            }
            if (s.age >= NapalmStart + (NapalmCount - 1) * NapalmStep + NapalmEnd) endAttack();
            break;
        case 1: // 連射：予兆で照準を固定し、3回の連射ごとに狙い直す。
            if (s.age >= 45 && s.age < 210) {
                const int burst = (s.age - 45) % 55;
                if (burst == 0) s.locked = s.aim;
                if (burst < 36 && burst % 6 == 0) {
                    const Vector2 u = unit(sub(s.locked, partPos[1]));
                    spawn(partPos[1], { u.x * BulletSpeed,u.y * BulletSpeed }, false);
                }
            }
            if (s.age >= 210) endAttack();
            break;
        case 2: // 反射カッター：斜めに2発、残り2部位以下なら3発。
            if (s.age == 45 || s.age == 80 || (remaining() <= 2 && s.age == 115)) {
                const Vector2 d = sub(s.locked, partPos[2]);
                const float v = CutterSpeed * 0.70710678f;
                const float vy = d.y < 0 ? -v : v;
                spawn(partPos[2], { d.x < 0 ? -v : v,s.age == 80 ? -vy : vy }, true);
            }
            if (s.age > 125) endAttack();
            break;
        case 3: // GP引き抜き：予兆中に別のGPへ逃げる。最低3点は残す。
            if (s.age == 75 && s.removed >= 0 && canRemoveGrip()) {
                s.gp[s.removed] = false;
                arena.RemoveForm4Grip(s.removed);
            }
            if (s.age >= 95) endAttack();
            break;
        }
    }
    updateShots();
}
void Stage4::Draw() {
    RenderCamera::Scope camera(RenderCamera::Background);
    Novice::DrawBox(0, 0, 1280, 720, 0, 0x182333FF, kFillModeSolid);
    box({ W / 2,H / 2 }, W, H, 0x26384AFF);
    camera.Set(RenderCamera::Floor); box({ W / 2,Floor / 2 }, W, Floor, 0x566879FF);
    DrawEffectAsBG();
    camera.Set(RenderCamera::Boss);
    if (BossPartsEditor::Active(3)) { BossPartsEditor::SetMode(remaining() == 0 ? 2 : (s.attack >= 0 ? 1 : 0));BossPartsEditor::DrawWorld(3, body, false, [](int link) {if (link >= 100) { int id = link - 100;return PeelEditor::CustomTarget(id) && s.custom[id - PeelEditor::kCustomFirst]; }if (link >= 1 && link <= 3)return s.parts[link - 1] > 0;if (link == 10)return s.parts[3] > 0;return true;}); }
    else if (art >= 0 && RenderCamera::Visible())Novice::DrawSprite(sx(body.x - 750), sy(body.y + 450), art, GetCameraZoom(), GetCameraZoom(), 0, 0xFFFFFFFF);else box(body, 1500, 900, 0x607080FF);

    //if (BossPartsEditor::Active(3)) { BossPartsEditor::SetMode(remaining() == 0 ? 2 : (s.attack >= 0 ? 1 : 0));
    //BossPartsEditor::DrawWorld(3, static_cast<float>(sx(body.x)), static_cast<float>(sy(body.y)), GetCameraZoom(), false, 0.0f, [](int link) {if (link >= 1 && link <= 3)return s.parts[link - 1] > 0;if (link == 10)return s.parts[3] > 0;return true;}); }
    //else if (art >= 0)Novice::DrawSprite(sx(body.x - 750), sy(body.y + 450), art, 1.0f, 1.0f, 0, 0xFFFFFFFF);else box(body, 1500, 900, 0x607080FF);

    arena.DrawCustomScrews();
    camera.Set(RenderCamera::Grip);
    for (int i = 0;i < 4;++i) { circle(partPos[i], 48, s.parts[i] > 0 ? 0xE5B65CFF : 0x444444FF, false);if (s.parts[i] > 0 && RenderCamera::Visible())Novice::ScreenPrintf(sx(partPos[i].x) - 12, sy(partPos[i].y) - 8, "%d: %d%%", i + 1, static_cast<int>(arena.GetPartLoosen(i + 1) * 100.0f)); }
    if (!remaining())circle(eye, 65, 0xFF7055FF, false);
    camera.Set(RenderCamera::Attack);
    // 常時照準は描画しない。攻撃固有の予兆だけを表示する。
    if (s.attack == 0)for (int i = 0;i < NapalmCount;++i) {
        const int t = s.age - NapalmStart - i * NapalmStep; const float x = napalmX(i);
        if (t < 0) { box({ x,Floor + 5.0f }, NapalmHalfWidth * 2.0f, 10.0f, 0xF4C85AFF);box({ x,(H + Floor) / 2 }, NapalmHalfWidth * 2.0f, H - Floor, 0xF4C85A66, false); }
        else if (t < NapalmBlast) {
            box({ x,(H + Floor) / 2 }, NapalmHalfWidth * 2.0f, H - Floor, 0xFF6335A0);box({ x,(H + Floor) / 2 }, 95.0f, H - Floor, 0xFFE2A5C0);
            const float flashY = H - (H - Floor) * static_cast<float>(t) / NapalmBlast;
            circle({ x,flashY }, 42.0f, 0xFFF3C8FF);
        }
        else if (t < NapalmEnd) { for (int j = 0;j < 7;++j) { float h = 60.0f + 20.0f * std::fabs(std::sin(static_cast<float>(s.frame) * 0.18f + static_cast<float>(j)));box({ x - 105.0f + 35.0f * static_cast<float>(j),Floor + h / 2 }, 30.0f, h, 0xFF8035A0); } }
    }
    if (s.attack == 1) { const Vector2 p = partPos[1];if (s.age < 45)circle(p, 20.0f + static_cast<float>(s.age) * 0.7f, 0xFFCB65FF, false);else if ((s.age - 45) % 55 % 6 < 2 && (s.age - 45) % 55 < 36) { circle(p, 38.0f, 0xFFB54AFF);circle(p, 18.0f, 0xFFF1B0FF); } }
    if (s.attack == 2 && s.age < 45)circle(partPos[2], 25.0f + static_cast<float>(s.age), 0xD8E5F0FF, false);
    if (s.attack == 3 && s.removed >= 0 && s.age < 95) {
        const Vector2 a = partPos[3], target = gpPos[s.removed];
        if (s.age < 75) {
            circle(target, 45.0f + 8.0f * std::sin(s.age * 0.2f), 0xFF6666FF, false);
            circle(target, 55.0f, 0xFFCC66FF, false);
        }
        const float reach = s.age < 45 ? clamp(static_cast<float>(s.age) / 45.0f, 0.0f, 1.0f) : (s.age < 75 ? 1.0f : clamp(1.0f - static_cast<float>(s.age - 75) / 20.0f, 0.0f, 1.0f));
        const Vector2 tip = { a.x + (target.x - a.x) * reach,a.y + (target.y - a.y) * reach };
        for (int j = -2;j <= 2;++j) { const float offset = static_cast<float>(j) * 3.0f;line({ a.x + offset,a.y }, { tip.x + offset,tip.y }, 0xDA8EFFFF); }
        circle(tip, 24.0f, 0xDA8EFFFF, false);if (s.age >= 75)circle(tip, 12.0f, 0xE5B65CFF);
    }
    for (const auto& b : s.shots)if (b.life) {
        for (int j = 1;j <= 4;++j) { const float f = static_cast<float>(j) * 1.4f;circle({ b.p.x - b.v.x * f,b.p.y - b.v.y * f }, b.cutter ? 18.0f : 5.0f, b.cutter ? 0xA6C8E040 : 0xFFB54A70); }
        circle(b.p, b.cutter ? 34.0f : 10.0f, b.cutter ? 0xD8E5F0FF : 0xFFCB65FF);
        if (b.cutter) { const float a = static_cast<float>(s.frame) * 0.25f;for (int i = 0;i < 8;++i) { const float q = a + static_cast<float>(i) * 0.78539816f;line(b.p, { b.p.x + std::cos(q) * 48.0f,b.p.y + std::sin(q) * 48.0f }, 0xFFFFFFFF); } }
        else circle(b.p, 4.0f, 0xFFF4C8FF);
    }
    if (s.repair >= 0) {
        const Vector2 target = arena.GetScrewWorldPosition(s.repair);
        line(partPos[3], target, s.repairAge <= 30 ? 0xFFE080AA : 0x80FF80FF);
        circle(target, 55.0f, 0x80FF80FF, false);
    }
    camera.Set(RenderCamera::None);
    PrepareGameOverStagePlayerDraw();
    DrawEffectAsObj();
    PrepareGameOverStagePlayerDraw();
    arena.DrawPlayer();
    DrawEffectAsUI();
    GameHudEditor::Draw(arena.GetPlayer().GetHp(), arena.GetPlayer().GetMaxHp(), s.bossHp, 100, remaining(), s.maxParts, false);
    camera.Set(RenderCamera::Text);
    RenderCameraDraw::Print(20, 190, "FORM 4 / PARTS %d/%d", remaining(), s.maxParts);
    // ボスが画面外でも次の攻撃を把握できるよう、画面固定の短い予告を表示。
    const char* attackNames[] = { "NAPALM", "BURST", "CUTTER", "GRIP BREAK" };
    if (s.attack >= 0) RenderCameraDraw::Print(20, 212, "%s", attackNames[s.attack]);
    else if (s.repair >= 0) RenderCameraDraw::Print(20, 212, "REPAIR / PART %d", s.repair);
    else if (!remaining() && !s.cleared) RenderCameraDraw::Print(20, 212, "CORE OPEN");
    else if (!s.cleared) RenderCameraDraw::Print(20, 212, "REST");
    if (s.cleared)RenderCameraDraw::Print(550, 350, "CLEAR!");
    camera.Set(RenderCamera::None);
    DrawGameOverStageOverlay();
#ifdef USE_IMGUI
    camera.Set(RenderCamera::None);
    if (editorOpen) {
        ImGui::SetNextWindowSize(ImVec2(640, 680), ImGuiCond_FirstUseEver);
        if (ImGui::Begin("ゲーム調整エディター / ステージ4###Stage4Editor", &editorOpen)) {
            ImGui::Text("ステージ4 / ボスHP：%d / 残り部位：%d", s.bossHp, remaining());
            ImGui::TextUnformatted("F5: 開閉 / F7: ステージ切替");
            if (ImGui::Button("カメラ設定をまとめて保存")) {
                RenderCamera::Save();
                CameraBackgroundTuning::Save((AssetEditor::resourceRoot + "/camera_background_settings.txt").c_str());
            }
            ImGui::SameLine();if (ImGui::Button("カメラ設定を再読込")) {
                RenderCamera::Load();
                CameraBackgroundTuning::Load((AssetEditor::resourceRoot + "/camera_background_settings.txt").c_str());
            }
            if (ImGui::BeginTabBar("Stage4EditTabs", ImGuiTabBarFlags_FittingPolicyScroll)) {
                if (ImGui::BeginTabItem("ボス")) {
                    if (ImGui::BeginTabBar("Stage4BossManagement")) {
                        if (ImGui::BeginTabItem("攻撃")) {
                            ImGui::SliderInt("攻撃後の休憩(F)", &restFrames, 20, 300);
                            ImGui::EndTabItem();
                        }
                        if (ImGui::BeginTabItem("ネジ管理")) {
                            Vector2 offsets[4]{};
                            for (int i = 0;i < 4;++i)offsets[i] = sub(defaultPartPos[i], body);
                            float loose = 0.f;arena.MostLooseScrew(&loose);
                            ScrewManagementEditor::Draw(3, nullptr, offsets, loose, s.repair);
                            if (ImGui::Button("戦闘リスタート（個別ネジ反映）"))Stage4::Init();
                            ImGui::EndTabItem();
                        }
                        if (ImGui::BeginTabItem("パーツ")) { BossPartsEditor::DrawPanel();ImGui::EndTabItem(); }
                        ImGui::EndTabBar();
                    }
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("プレイヤー")) { PlayerTuning::DrawPanel();ImGui::EndTabItem(); }
                if (ImGui::BeginTabItem("HUD・ルール")) { GameHudEditor::DrawPanel();ImGui::EndTabItem(); }
                if (ImGui::BeginTabItem("カメラ・背景")) { CameraBackgroundTuning::DrawPanel();ImGui::EndTabItem(); }
                if (ImGui::BeginTabItem("カメラ影響")) { RenderCamera::DrawPanel();ImGui::EndTabItem(); }
                ImGui::EndTabBar();
            }
        }ImGui::End();
    }
#endif
}
