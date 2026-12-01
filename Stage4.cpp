#include "Stage4.h"
#include "PortalArena.h"
#include "PortalDraw.h"
#include "BossPartsEditor.h"
#include "GameHudEditor.h"
#include "PlayerTuning.h"
#include "Scene_Manager.h"
#include <Novice.h>
#include <dinput.h>
#include <cmath>
#include <algorithm>
#include <array>

// 第4形態の攻撃AI。プレイヤー・ネジ・カメラは共通処理。ワールドは右・上が正。
namespace {
    constexpr float W = 2500.0f, H = 1080.0f, Floor = 64.0f;

    constexpr float AimSpeed = 0.045f, BulletSpeed = 19.0f, CutterSpeed = 13.0f;
    constexpr int AttackInterval = 300, NapalmCount = 5, NapalmStep = 22;
    constexpr Vector2 body = { 1740,515 }, eye = { 1740,520 };
    constexpr std::array<Vector2, 4> defaultPartPos = { {{1300,850},{1100,490},{2200,780},{2200,320}} };
    std::array<Vector2, 4> partPos = defaultPartPos;
    constexpr std::array<Vector2, 8> gpPos = { {{150,400},{450,750},{800,500},{1050,980},{1450,980},{1850,1000},{2300,960},{2400,550}} };
    struct Shot { Vector2 p{}, v{}; int life = 0; bool cutter = false; };
    struct State {
        Vector2 p = { 420,128 }, aim = { 420,128 }, locked = {};
        std::array<int, 4> parts = { {1,1,1,1} }; std::array<bool, 8> gp = { {true,true,true,true,true,true,true,true} };
        std::array<Shot, 96> shots{}; int bossHp = 100, frame = 0, attack = -1, age = 0, next = 0, removed = -1, coreCooldown = 0, repair = -1;
        bool cleared = false;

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
    void line(Vector2 a, Vector2 b, unsigned int c) { Novice::DrawLine(sx(a.x), sy(a.y), sx(b.x), sy(b.y), c); }
    void circle(Vector2 p, float r, unsigned int c, bool fill = true) { Novice::DrawEllipse(sx(p.x), sy(p.y), sc(r), sc(r), 0, c, fill ? kFillModeSolid : kFillModeWireFrame); }
    void box(Vector2 p, float w, float h, unsigned int c, bool fill = true) { Novice::DrawBox(sx(p.x - w / 2), sy(p.y + h / 2), sc(w), sc(h), 0, c, fill ? kFillModeSolid : kFillModeWireFrame); }
    void damage(int n) { if (GameHudEditor::UsesHp()) arena.GetPlayer().TakeDamage(n, s.aim); }
    void spawn(Vector2 p, Vector2 v, bool cutter) { for (auto& b : s.shots)if (!b.life) { b = { p,v,cutter ? 480 : 180,cutter };return; } }
    float napalmX(int i) { return clamp(s.locked.x - 400, 125, 1375) + 250.0f * i; }
    int remaining() { int n = 0;for (int hp : s.parts)if (hp > 0)++n;return n; }
}
// 共通のネジID: 1～4をForm4の4部位へ割り当てる。0と9は破壊不可。
static void SyncTargets() {
    Vector2 armor[BossBattleSettings::kArmorHooks] = { body,partPos[0],partPos[1],partPos[2] };
    bool enabled[BossBattleSettings::kArmorHooks] = { true,s.parts[0] > 0,s.parts[1] > 0,s.parts[2] > 0 };
    Vector2 extra[PortalArena::kExtraBossPoints] = { partPos[3],{},{},{},{},eye };
    bool ex[PortalArena::kExtraBossPoints] = { s.parts[3] > 0,false,false,false,false,remaining() == 0 };
    arena.SetBossArmorTargets(armor, enabled);arena.SetBossExtraTargets(extra, ex);
}
void Stage4::Init() {
    s = State{}; PeelEditor::Apply(3); partPos = defaultPartPos; for (int i = 0;i < 4;++i) { const auto& screw = PeelEditor::runtime[3].screws[i]; s.parts[i] = PeelEditor::Enabled(3, i + 1) ? 1 : 0; if (screw.customPosition) partPos[i] = { body.x + screw.x,body.y + screw.y }; } arena.Initialize();arena.ConfigureForm4(gpPos.data());SyncTargets();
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
    SyncTargets();
    if (arena.Update()) { Init();return; }
    if (s.cleared)return;
    auto& player = arena.GetPlayer();s.p = player.GetPosition();
    SetLargeArenaCamera(true, s.p.x, s.p.y);
    ++s.frame; if (s.coreCooldown > 0)--s.coreCooldown;
    BossPartsEditor::TickAnimation();
    GameHudEditor::Tick(!player.IsDefeated());
    const int peel = player.ConsumeArmorPeelRequest();
    if (peel >= 1 && peel <= 4 && s.parts[peel - 1] > 0) {
        s.parts[peel - 1] = 0;arena.NotifyArmorPeeled(peel);player.OnArmorPeeled();
        if (s.attack == peel - 1)s.attack = -1;
        if (peel == 4)s.repair = -1;
        SyncTargets();
    }
    // 全部位を外した後、共通触手で目に接続してコアへダメージ。
    const auto snap = ExactPlayerBattle::GetSnapshot();
    if (remaining() == 0 && s.coreCooldown == 0 && (snap.handGripIndex[0] == 17 || snap.handGripIndex[1] == 17 || player.HitTestEnemy(eye, 65.0f) != PortalAttackKind::None)) {
        s.bossHp = (std::max)(0, s.bossHp - 10);s.coreCooldown = 30;s.cleared = s.bossHp == 0;
    }
    if (s.cleared)return;
    if (!GameHudEditor::UsesHp())player.SetCurrentHpForEditor(player.GetMaxHp());
    if (player.IsDefeated() || GameHudEditor::IsTimeUp()) { ChangeScene(Scene::GameOver);return; }
    // 攻撃用の内部目標座標。常時照準・レーザーは表示しない。
    s.aim.x += (s.p.x - s.aim.x) * AimSpeed;s.aim.y += (s.p.y - s.aim.y) * AimSpeed;
    if (s.attack < 0 && s.frame % AttackInterval == 1 && remaining()>0) { for (int j = 0;j < 4;++j) { int i = (s.next + j) % 4;if (s.parts[i] > 0) { s.attack = i;s.next = (i + 1) % 4;s.age = 0;s.locked = s.aim;s.removed = -1;break; } } }
    if (s.attack >= 0) {
        ++s.age;
        if (s.attack == 0) { for (int i = 0;i < NapalmCount;++i) { int t = s.age - 75 - i * NapalmStep;if (t >= 0 && t < 18 && std::fabs(s.p.x - napalmX(i)) < 125)damage(15); else if (t >= 18 && t < 80 && s.p.y < Floor + 90.0f && std::fabs(s.p.x - napalmX(i)) < 115.0f && t % 20 == 0)damage(5); }if (s.age > 155 + (NapalmCount - 1) * NapalmStep)s.attack = -1; }
        else if (s.attack == 1) { if (s.age >= 45 && s.age < 210 && s.age % 6 == 0 && (s.age - 45) % 55 < 36) { Vector2 u = unit(sub(s.aim, partPos[1]));spawn(partPos[1], { u.x * BulletSpeed,u.y * BulletSpeed }, false); }if (s.age >= 210)s.attack = -1; }
        else if (s.attack == 2) { if (s.age == 45 || s.age == 80 || (remaining() <= 2 && s.age == 115)) { Vector2 d = sub(s.aim, partPos[2]);float v = CutterSpeed * 0.70710678f;spawn(partPos[2], { d.x < 0 ? -v : v,(s.age == 80 ? d.y >= 0 : d.y < 0) ? -v : v }, true); }if (s.age > 125)s.attack = -1; }
        else if (s.attack == 3) { if (s.age == 1) { float best = 1e9f;for (int i = 0;i < 8;++i)if (s.gp[i]) { float d = len(sub(gpPos[i], s.aim));if (d < best) { best = d;s.removed = i; } } }if (s.age == 75 && s.removed >= 0 && std::count(s.gp.begin(), s.gp.end(), true) > 3) { s.gp[s.removed] = false;arena.RemoveForm4Grip(s.removed); }if (s.age > 95)s.attack = -1; }
    }
    if (s.parts[3] > 0 && s.attack < 0 && BossCombatEditor::values.repairEnabled) {
        if (s.frame % 360 == 240) { float loose = 0.0f;int id = arena.MostLooseScrew(&loose);if (id >= 1 && id <= 4 && loose >= BossCombatEditor::values.repairThreshold)s.repair = id; }
        if (s.repair >= 0) { arena.TightenScrew(s.repair, BossCombatEditor::values.repairPerFrame);if (arena.GetPartLoosen(s.repair) <= 0.0f || !arena.ScrewExists(s.repair))s.repair = -1; }
    }
    for (auto& b : s.shots)if (b.life > 0) { --b.life;b.p.x += b.v.x;b.p.y += b.v.y;if (b.cutter) { constexpr float r = 34;if (b.p.x<r || b.p.x>W - r) { b.p.x = clamp(b.p.x, r, W - r);b.v.x = -b.v.x; }if (b.p.y<Floor + r || b.p.y>H - r) { b.p.y = clamp(b.p.y, Floor + r, H - r);b.v.y = -b.v.y; } } else if (b.p.x<0 || b.p.x>W || b.p.y<Floor || b.p.y>H)b.life = 0;if (b.life && len(sub(b.p, s.p)) < (b.cutter ? 58 : 34)) { damage(b.cutter ? 20 : 8);if (!b.cutter)b.life = 0; } }
}
void Stage4::Draw() {
    Novice::DrawBox(0, 0, 1280, 720, 0, 0x182333FF, kFillModeSolid);
    box({ W / 2,H / 2 }, W, H, 0x26384AFF);box({ W / 2,Floor / 2 }, W, Floor, 0x566879FF);
    if (BossPartsEditor::Active(3)) { BossPartsEditor::SetMode(remaining() == 0 ? 2 : (s.attack >= 0 ? 1 : 0));
    BossPartsEditor::DrawWorld(3, static_cast<float>(sx(body.x)), static_cast<float>(sy(body.y)), GetCameraZoom(), false, 0.0f, [](int link) {if (link >= 1 && link <= 3)return s.parts[link - 1] > 0;if (link == 10)return s.parts[3] > 0;return true;}); }
    else if (art >= 0)Novice::DrawSprite(sx(body.x - 750), sy(body.y + 450), art, 1.0f, 1.0f, 0, 0xFFFFFFFF);else box(body, 1500, 900, 0x607080FF);

    for (int i = 0;i < 4;++i) { circle(partPos[i], 48, s.parts[i] > 0 ? 0xE5B65CFF : 0x444444FF, false);if (s.parts[i] > 0)Novice::ScreenPrintf(sx(partPos[i].x) - 12, sy(partPos[i].y) - 8, "%d: %d%%", i + 1, static_cast<int>(arena.GetPartLoosen(i + 1) * 100.0f)); }
    if (!remaining())circle(eye, 65, 0xFF7055FF, false);
    // 常時照準は描画しない。攻撃固有の予兆だけを表示する。
    if (s.attack == 0)for (int i = 0;i < NapalmCount;++i) {
        const int t = s.age - 75 - i * NapalmStep; const float x = napalmX(i);
        if (t < 0) { box({ x,Floor + 5.0f }, 245.0f, 10.0f, 0xF4C85AFF);box({ x,(H + Floor) / 2 }, 245.0f, H - Floor, 0xF4C85A66, false); }
        else if (t < 18) { box({ x,(H + Floor) / 2 }, 245.0f, H - Floor, 0xFF6335A0);box({ x,(H + Floor) / 2 }, 95.0f, H - Floor, 0xFFE2A5C0); }
        else if (t < 80) { for (int j = 0;j < 7;++j) { float h = 35.0f + 25.0f * std::fabs(std::sin(static_cast<float>(s.frame) * 0.18f + static_cast<float>(j)));box({ x - 105.0f + 35.0f * static_cast<float>(j),Floor + h / 2 }, 30.0f, h, 0xFF8035A0); } }
    }
    if (s.attack == 1) { const Vector2 p = partPos[1];if (s.age < 45)circle(p, 20.0f + static_cast<float>(s.age) * 0.7f, 0xFFCB65FF, false);else if (s.age % 6 < 2 && (s.age - 45) % 55 < 36) { circle(p, 38.0f, 0xFFB54AFF);circle(p, 18.0f, 0xFFF1B0FF); } }
    if (s.attack == 2 && s.age < 45)circle(partPos[2], 25.0f + static_cast<float>(s.age), 0xD8E5F0FF, false);
    if (s.attack == 3 && s.removed >= 0 && s.age < 95) {
        const Vector2 a = partPos[3], target = gpPos[s.removed];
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
    if (s.repair >= 0)line(partPos[3], arena.GetScrewWorldPosition(s.repair), 0x80FF80FF);
    arena.DrawPlayer();
    GameHudEditor::Draw(arena.GetPlayer().GetHp(), arena.GetPlayer().GetMaxHp(), s.bossHp, 100, remaining(), 4, false);
    Novice::ScreenPrintf(20, 190, "FORM 4 / PARTS %d/4", remaining());
    if (s.cleared)Novice::ScreenPrintf(550, 350, "CLEAR!");
#ifdef USE_IMGUI
    if (editorOpen) {
        if (ImGui::Begin("Form4 共通設定", &editorOpen)) {
            if (ImGui::CollapsingHeader("パーツ・アニメーション", ImGuiTreeNodeFlags_DefaultOpen))BossPartsEditor::DrawPanel();
            if (ImGui::CollapsingHeader("プレイヤー"))PlayerTuning::DrawPanel();
            if (ImGui::CollapsingHeader("ネジ張力")) {
                ImGui::DragFloat("必要張力", &BossCombatEditor::values.requiredTensionFull, 1.0f, 1.0f, 2000.0f);
                ImGui::DragFloat("緩んだ必要張力", &BossCombatEditor::values.requiredTensionLoose, 1.0f, 1.0f, 2000.0f);
            }
            if (ImGui::CollapsingHeader("HUD"))GameHudEditor::DrawPanel();
        }ImGui::End();
    }
#endif
}
