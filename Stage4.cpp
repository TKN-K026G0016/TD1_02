#include "Effect.h"
#include "ScrewManagementEditor.h"
#include "RenderCameraDraw.h"
#include "AssetEditor.h"
#include "Stage4.h"
#include "PortalArena.h"
#include "PortalDraw.h"
#include "BossPartsEditor.h"
#include "GameHudEditor.h"
#include "Scene_Manager.h"
#include "GameOver.h"
#include <Novice.h>
#include <fstream>
#include <iomanip>
#include <cmath>
#include <algorithm>
#include <array>
#include "ScoreSystem.h"
#include "Se.h"

// 第4形態の攻撃AI。プレイヤー・ネジ・カメラは共通処理。ワールドは右・上が正。
namespace {
    constexpr float W = 2500.0f, H = 1080.0f, Floor = 64.0f;

    constexpr float AimSpeed = 0.045f;
    constexpr int NapalmCount = 5, NapalmStep = 22;
    constexpr int NapalmBlast = 18, NapalmEnd = 80;
    constexpr float NapalmHalfWidth = 122.5f, FlameHeight = 80.0f;
    enum Weapon { Napalm, Burst, Cutter, GripArm, WeaponCount };
    struct Tuning {
        int restFrames = 65;
        int playerMaxHp = 100;
        float patrolSpeed = 3.2f;
        float bulletSpeed = 19.0f;
        float cutterSpeed = 13.0f;
        int flameDamage = 5;
        std::array<bool, WeaponCount> enabled = { { true,true,true,true } };
        std::array<int, WeaponCount> warning = { { 75,45,45,75 } };
        std::array<int, GripArm> damage = { { 15,8,20 } };

        bool Valid() const {
            const auto between = [](auto v, auto lo, auto hi) { return v >= lo && v <= hi; };
            return between(restFrames, 0, 300) && between(playerMaxHp, 1, 1000) &&
                between(patrolSpeed, 0.0f, 15.0f) && between(bulletSpeed, 1.0f, 60.0f) &&
                between(cutterSpeed, 1.0f, 50.0f) && between(flameDamage, 0, 100) &&
                std::all_of(warning.begin(), warning.end(), [&](int v) { return between(v, 1, 180); }) &&
                std::all_of(damage.begin(), damage.end(), [&](int v) { return between(v, 0, 100); });
        }
    };
    Tuning tuning;
    std::string tuningPath() { return AssetEditor::resourceRoot + "/stage4_battle_tuning.txt"; }
    constexpr int PeelForm = 3;
    static_assert(WeaponCount == PeelEditor::kBuiltInScrewCount[PeelForm]);
    constexpr Vector2 StartBody = { 1340.0f, Floor + 438.0f };
    constexpr Vector2 EyeOffset = { 204.0f, -104.0f };
    constexpr float PatrolLeft = 800.0f, PatrolRight = 1840.0f;
    constexpr int PeelStaggerFrames = 24;
    constexpr int CoreMaxHp = 100, RushHitDamage = 4, CoreDamagePerScore = 10;
    // 左からネジID 1〜4。初期ネジ位置と攻撃の発生位置は別々に調整できる。
    constexpr std::array<Vector2, WeaponCount> defaultScrewOffsets = { {
        { 227,251 },{ -344,-170 },{ 535,-17 },{ -171,146 }
    } };
    constexpr std::array<Vector2, WeaponCount> emitterOffsets = { {
        { 100,221 },{ -424,-149 },{ 535,-17 },{ -172,375 }
    } };
    constexpr const char* weaponNames[] = {
        "ナパーム砲", "連射砲", "反射カッター", "GP引き抜き・巻き直しアーム"
    };
    constexpr unsigned int screwColors[] = { 0xFA986CFF, 0xFFD170FF, 0x7EE0F8FF, 0xDB9BFFFF };
    // 背景GPは車体の走行範囲から離す。中央手前は左端の足掛かりとして使う。
    constexpr std::array<Vector2, 8> gpPos = { {
        {150,400},{450,750},{270,520},{1050,980},{1450,980},{1850,1000},{2300,960},{2400,720}
    } };
    constexpr int CoreGripIndex = static_cast<int>(gpPos.size()) + 9;
    struct Shot { Vector2 p{}, v{}; int life = 0; bool cutter = false; int owner = -1; };
    struct State {
        Vector2 p = { 420,128 }, aim = { 420,128 }, locked = {};
        Vector2 body = StartBody;
        float patrolDirection = -1.0f;
        int stagger = 0;
        std::array<Vector2, WeaponCount> screwOffsets = defaultScrewOffsets;
        std::array<bool, WeaponCount> parts{};
        std::array<bool, 8> gp = { {true,true,true,true,true,true,true,true} };
        std::array<Shot, 96> shots{};
        int bossHp = CoreMaxHp, frame = 0, attack = -1, age = 0, next = 0;
        int removed = -1, repair = -1, warning = 0;
        int rest = 90, repairWait = 0, repairAge = 0;
        std::array<bool, PeelEditor::kTargetCount - PeelEditor::kCustomFirst> custom{};
        int maxParts = 0;
        bool rushing = false, cleared = false;
        int clearWait = 0;
    };
    State s;
    PortalArena arena;
    std::vector<BossPartsEditor::Part> defaultArt;

    constexpr int partLink(Weapon weapon) {
        // 共通エディターはネジ1〜3を装甲、ネジ4をアクセサリーID 10として扱う。
        return weapon == GripArm ? 10 : weapon + 1;
    }

    void loadDefaultArt() {
        if (defaultArt.empty()) {
            struct Piece { const char* name; const char* file; float x, y; int link; float scale = 1.0f; };
            const Piece pieces[] = {
                { "排気管", "form4/boss_box5.png", 169,122,-1 },
                { "GP引き抜き・巻き直しアーム", "form4/part_beam.png", -180,152,partLink(GripArm) },
                { "ナパーム砲", "form4/part_napalm.png", 202,220,partLink(Napalm) },
                { "上部フレーム", "form4/boss_box4.png", 127,71,-1 },
                { "連射砲・上部", "form4/boss_box3.png", -271,36,partLink(Burst) },
                { "カッター支持アーム", "form4/boss_cutter_arm.png", 485,-10,partLink(Cutter) },
                { "本体", "form4/boss_body.png", 0,-290,-1 },
                { "左側フレーム", "form4/boss_box2.png", -154,-99,-1 },
                { "右側フレーム", "form4/boss_box1.png", 216,-116,-1 },
                { "左履帯", "form4/boss_caterpiller.png", -352,-356,-1 },
                { "右履帯", "form4/boss_caterpiller.png", 351,-356,-1 },
                { "連射砲・下部", "form4/part_cannon.png", -338,-218,partLink(Burst) },
                { "反射カッター", "form2/arms/cutter2.png", 535,-17,partLink(Cutter),1.65f },
                { "目", "form4/boss_eye.png", 261,-83,-1 },
            };
            for (const auto& piece : pieces) {
                BossPartsEditor::Part part;
                part.name = piece.name;
                part.x = piece.x;
                part.y = piece.y;
                part.layer = static_cast<int>(defaultArt.size());
                part.link = piece.link;
                part.scale = piece.scale;
                BossPartsEditor::SetImage(part, std::string("./resources/texture/boss/") + piece.file);
                defaultArt.push_back(std::move(part));
            }
        }
        // 旧設定にボス4のパーツが登録されていない場合は、そのままGUIでも編集できるようにする。
        auto& profile = BossPartsEditor::profiles[PeelForm];
        if (profile.parts.empty()) {
            profile.parts = defaultArt;
            profile.enabled = true;
        }
    }

    Vector2 onBoss(Vector2 offset) { return { s.body.x + offset.x,s.body.y + offset.y }; }
    Vector2 emitter(Weapon weapon) { return onBoss(emitterOffsets[weapon]); }
    bool customAttached(int target) {
        return PeelEditor::CustomTarget(target) && s.custom[target - PeelEditor::kCustomFirst];
    }
    bool linkedPartVisible(int link) {
        if (link >= 100) return customAttached(link - 100);
        if (link >= 1 && link <= 3) return s.parts[link - 1];
        if (link == partLink(GripArm)) return s.parts[GripArm];
        return true;
    }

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
        return arena.GetPlayer().TakeDamage(n, source);
    }
    void spawn(Vector2 p, Vector2 v, Weapon weapon) {
        const bool cutter = weapon == Cutter;
        if (cutter) { p.x = clamp(p.x, 34, W - 34); p.y = clamp(p.y, Floor + 34, H - 34); }
        for (auto& b : s.shots)if (!b.life) { b = { p,v,cutter ? 480 : 180,cutter,weapon };return; }
    }
    float napalmX(int i) { return clamp(s.locked.x - 400, 125, 1375) + 250.0f * i; }
    int remaining() {
        return static_cast<int>(std::count(s.parts.begin(), s.parts.end(), true) +
            std::count(s.custom.begin(), s.custom.end(), true));
    }
    bool canRemoveGrip() { return std::count(s.gp.begin(), s.gp.end(), true) > 3; }
    bool usableAttack(int i) {
        if (!s.parts[i]) return false;
        if (i != GripArm) return true;
        if (!canRemoveGrip()) return false;
        for (int id = 0; id < static_cast<int>(gpPos.size()); ++id) {
            if (arena.IsForm4GripAvailable(id)) return true;
        }
        return false;
    }
    void endAttack() { s.attack = -1; s.age = 0; s.removed = -1; s.rest = tuning.restFrames; }

    void beginAttack(int attack) {
        s.attack = attack;
        s.age = 0;
        s.warning = tuning.warning[attack];
        s.locked = s.aim;
        s.removed = -1;
        if (attack == GripArm) {
            float best = 1e9f;
            for (int i = 0; i < static_cast<int>(gpPos.size()); ++i) {
                if (!arena.IsForm4GripAvailable(i)) continue;
                const float distance = len(sub(gpPos[i], s.p));
                if (distance < best) { best = distance; s.removed = i; }
            }
        }
    }

    void stopWeapon(Weapon weapon) {
        // 予兆・ナパームの残り火・発射済みの弾も、剥がした武器の分だけ即座に止める。
        if (s.attack == weapon) endAttack();
        for (auto& shot : s.shots) if (shot.owner == weapon) shot.life = 0;
    }

    void hitCoreInRush() {
        if (s.bossHp <= 0) return;
        const Vector2 eye = onBoss(EyeOffset);
        const int damageBefore = CoreMaxHp - s.bossHp;
        s.bossHp = (std::max)(0, s.bossHp - RushHitDamage);
        const int damageAfter = CoreMaxHp - s.bossHp;
        if (damageAfter / CoreDamagePerScore > damageBefore / CoreDamagePerScore) {
            ScoreSystem::AddWorld(ScoreSystem::kCoreHit, eye.x, eye.y);
        }
        const Vector2 impact = { eye.x + static_cast<float>(GetRand(-27, 27)),
            eye.y + static_cast<float>(GetRand(-27, 27)) };
        CreateFinishRushHitEffect(impact, TypeDrawEffect::Obj);
        CreatePieceEffect(impact, WHITE, TypePieceEffect::S, TypeDrawEffect::Obj);
        PlaySe(SeType::HitFinishRush);
        ShakeCamera(s.bossHp > 0 ? 5.0f : 12.0f, s.bossHp > 0 ? 7 : 18);
    }

    void startCoreRush(Vector2 eye) {
        s.rushing = true;
        ExactPlayerBattle::SetFinishRushTarget(eye);
        ExactPlayerBattle::SetFinishRushHitCallback(hitCoreInRush);
        ExactPlayerBattle::SetIsFinishRush(true);
        TriggerFinishRushScreenEffect(true);
    }

    void stopCoreRush() {
        s.rushing = false;
        ExactPlayerBattle::SetIsFinishRush(false);
        ExactPlayerBattle::SetFinishRushHitCallback(nullptr);
        ExactPlayerBattle::RequestReleaseAllGrips();
        TriggerFinishRushScreenEffect(false);
        SetBossMashCamera(false, 640.0f, 360.0f);
    }

    void updatePatrol() {
        if (s.stagger > 0) {
            --s.stagger;
            return;
        }
        // 弱点が露出したら停車し、目に触手を繋げる時間を確保する。
        if (remaining() == 0 || tuning.patrolSpeed <= 0.0f) return;
        const float speed = tuning.patrolSpeed * (s.attack >= 0 ? 0.65f : 1.0f);
        const float next = s.body.x + speed * s.patrolDirection;
        s.body.x = clamp(next, PatrolLeft, PatrolRight);
        if (next <= PatrolLeft || next >= PatrolRight) s.patrolDirection = -s.patrolDirection;
    }
    // 前フレームからの移動線分も調べ、高速弾がプレイヤーをすり抜けないようにする。
    bool hitSegment(Vector2 a, Vector2 b, float radius) {
        const Vector2 d = sub(b, a);
        for (Vector2 center : arena.GetPlayer().DamageCenters()) {
            const Vector2 toward = sub(center, a);
            const float t = clamp((toward.x * d.x + toward.y * d.y) / (d.x * d.x + d.y * d.y + 0.0001f), 0, 1);
            if (len(sub(center, { a.x + d.x * t, a.y + d.y * t })) <= radius + PortalPlayer::DamageRadius())
                return true;
        }
        return false;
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
            if (b.life && GameHudEditor::UsesHp() && arena.GetPlayer().CanTakeDamage() &&
                hitSegment(previous, b.p, b.cutter ? 34.0f : 10.0f) &&
                damage(tuning.damage[b.cutter ? Cutter : Burst], b.p) && !b.cutter) {
                b.life = 0;
            }
            if (!b.cutter && (b.p.x < 0 || b.p.x > W || b.p.y < Floor || b.p.y > H)) b.life = 0;
        }
    }
    void updateRepair() {
        if (s.repairWait > 0) --s.repairWait;
        const auto& cfg = BossCombatEditor::values;
        if (!cfg.repairEnabled || !s.parts[GripArm]) { s.repair = -1; return; }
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
// 共通のネジID 1〜4は武装、9は弱点の目。車体中央の接続枠0は無効にしておく。
static void SyncTargets() {
    Vector2 armor[BossBattleSettings::kArmorHooks] = {
        {}, onBoss(s.screwOffsets[Napalm]),
        onBoss(s.screwOffsets[Burst]), onBoss(s.screwOffsets[Cutter])
    };
    bool enabled[BossBattleSettings::kArmorHooks] = {
        false, s.parts[Napalm], s.parts[Burst], s.parts[Cutter]
    };
    Vector2 extra[PortalArena::kExtraBossPoints] = { onBoss(s.screwOffsets[GripArm]),{},{},{},{},onBoss(EyeOffset) };
    bool ex[PortalArena::kExtraBossPoints] = { s.parts[GripArm],false,false,false,false,remaining() == 0 };
    arena.SetBossArmorTargets(armor, enabled);
    arena.SetBossExtraTargets(extra, ex);
    const int count = PeelEditor::RuntimeCount(PeelForm);
    for (int id = WeaponCount + 1; id <= count; ++id) {
        const int target = PeelEditor::TargetId(PeelForm, id);
        const auto& screw = PeelEditor::runtime[PeelForm].screws[id - 1];
        arena.SetCustomScrew(target, onBoss({ screw.x,screw.y }), customAttached(target));
    }
}

static void PeelPart(int target, PortalPlayer& player) {
    const bool weaponTarget = target >= 1 && target <= WeaponCount;
    if (weaponTarget ? !s.parts[target - 1] : !customAttached(target)) return;

    const Vector2 point = arena.GetScrewWorldPosition(target);
    ScoreSystem::OnScrewPeeled(point.x, point.y);
    if (weaponTarget) {
        const auto weapon = static_cast<Weapon>(target - 1);
        s.parts[weapon] = false;
        stopWeapon(weapon);
    }
    else {
        s.custom[target - PeelEditor::kCustomFirst] = false;
    }
    if (target == GripArm + 1 || s.repair == target) {
        s.repair = -1;
        s.repairAge = 0;
    }
    s.stagger = PeelStaggerFrames;
    arena.NotifyArmorPeeled(target);
    player.OnArmorPeeled();
    SyncTargets();
}

bool Stage4::SaveTuning() {
    if (!tuning.Valid()) return false;
    const std::string path = tuningPath();
    const std::string temporary = path + ".tmp";
    std::ofstream file(temporary, std::ios::trunc);
    if (!file) return false;
    file << "STAGE4_TUNING_V1\n" << std::setprecision(9)
        << tuning.restFrames << ' ' << tuning.playerMaxHp << ' ' << tuning.patrolSpeed << ' '
        << tuning.bulletSpeed << ' ' << tuning.cutterSpeed << ' ' << tuning.flameDamage << '\n';
    for (bool enabled : tuning.enabled) file << static_cast<int>(enabled) << ' ';
    file << '\n';
    for (int warning : tuning.warning) file << warning << ' ';
    file << '\n';
    for (int damage : tuning.damage) file << damage << ' ';
    file << '\n';
    file.close();
    if (!file || !MoveFileExA(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::remove(temporary.c_str());
        return false;
    }
    return true;
}

bool Stage4::LoadTuning() {
    const std::string path = tuningPath();
    std::ifstream file(path);
    // 旧版からの移行時はファイルがないため初期値を使用する。
    if (!file) return GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES;
    std::string version;
    Tuning candidate;
    if (!(file >> version) || version != "STAGE4_TUNING_V1") return false;
    if (!(file >> candidate.restFrames >> candidate.playerMaxHp >> candidate.patrolSpeed
        >> candidate.bulletSpeed >> candidate.cutterSpeed >> candidate.flameDamage)) return false;
    for (auto& enabled : candidate.enabled) {
        int raw = 0;
        if (!(file >> raw) || (raw != 0 && raw != 1)) return false;
        enabled = raw != 0;
    }
    for (int& warning : candidate.warning) if (!(file >> warning)) return false;
    for (int& damage : candidate.damage) if (!(file >> damage)) return false;
    if (!candidate.Valid()) return false;
    tuning = candidate;
    return true;
}

PortalPlayer& Stage4::GetPlayer() { return arena.GetPlayer(); }
int Stage4::GetBossHp() { return s.bossHp; }
int Stage4::GetBossMaxHp() { return CoreMaxHp; }
int& Stage4::PlayerMaxHpSetting() { return tuning.playerMaxHp; }

void Stage4::Init() {
    stopCoreRush();
    InitEffect();
    InitGameOver();
    s = State{};
    PeelEditor::Apply(PeelForm);
    for (int i = 0; i < WeaponCount; ++i) {
        const auto& screw = PeelEditor::runtime[PeelForm].screws[i];
        s.parts[i] = PeelEditor::Enabled(PeelForm, i + 1);
        if (screw.customPosition) s.screwOffsets[i] = { screw.x,screw.y };
    }
    for (int id = WeaponCount + 1; id <= PeelEditor::RuntimeCount(PeelForm); ++id) {
        const int target = PeelEditor::TargetId(PeelForm, id);
        s.custom[target - PeelEditor::kCustomFirst] = PeelEditor::Enabled(PeelForm, id);
    }

    s.maxParts = remaining();
    arena.Initialize();
    arena.GetPlayer().SetMaxHp(tuning.playerMaxHp);
    arena.ConfigureForm4(gpPos.data());
    SyncTargets();
    loadDefaultArt();
    BossPartsEditor::selectedBoss = PeelForm;
    BossPartsEditor::ResetAnimation();
    GameHudEditor::SelectAndReset(4);
    SetLargeArenaCamera(true, s.p.x, s.p.y);
}
void Stage4::Update() {
    // 初回だけ入力側を更新してラッシュの触手を解除し、リザルトまで撃破画面を保持する。
    if (s.cleared) {
        if (s.clearWait == 0 && arena.Update()) { Init(); return; }
        if (++s.clearWait == 120) ChangeScene(Scene::Result);
        return;
    }
    updatePatrol();
    SyncTargets();
    if (arena.Update()) { Init();return; }
    auto& player = arena.GetPlayer();
    s.p = player.GetPosition();
    SetLargeArenaCamera(true, s.p.x, s.p.y);
    ++s.frame;
    BossPartsEditor::TickAnimation();
    const Vector2 eye = onBoss(EyeOffset);
    if (s.rushing) {
        // プレイヤーと目を同時に映し、既存のラッシュ集中線と打撃効果を重ねる。
        SetBossMashCamera(true, (s.p.x + eye.x) * 0.5f, (s.p.y + eye.y) * 0.5f);
        if (s.bossHp <= 0) {
            stopCoreRush();
            CreateExplosionEffect(eye, TypeDrawEffect::Obj);
            s.cleared = true;
            ScoreSystem::OnFinalClear(player.GetHp(), player.GetMaxHp());
        }
        return;
    }

    GameHudEditor::Tick(!player.IsDefeated());
    if (!GameHudEditor::UsesHp()) player.SetCurrentHpForEditor(player.GetMaxHp());
    if (player.IsDefeated() || GameHudEditor::IsTimeUp()) { ChangeScene(Scene::GameOver); return; }
    for (int part = player.ConsumeArmorPeelRequest(); part >= 0; part = player.ConsumeArmorPeelRequest()) {
        PeelPart(part, player);
    }
    if (remaining() == 0) {
        const auto snap = ExactPlayerBattle::GetSnapshot();
        const bool grippedEye = (snap.handGripIndex[0] == CoreGripIndex && snap.handAttached[0]) ||
            (snap.handGripIndex[1] == CoreGripIndex && snap.handAttached[1]);
        if (grippedEye || player.HitTestEnemy(eye, 65.0f) != PortalAttackKind::None) startCoreRush(eye);
        return;
    }
    // 攻撃用の内部目標座標。常時照準・レーザーは表示しない。
    s.aim.x += (s.p.x - s.aim.x) * AimSpeed;s.aim.y += (s.p.y - s.aim.y) * AimSpeed;
    if (s.stagger == 0) updateRepair();
    if (s.attack < 0 && s.repair < 0 && s.stagger == 0 && remaining() > 0) {
        if (s.rest > 0) --s.rest;
        else for (int j = 0; j < WeaponCount; ++j) {
            const int i = (s.next + j) % WeaponCount;
            if (!tuning.enabled[i] || !usableAttack(i)) continue;
            beginAttack(i);
            s.next = (i + 1) % WeaponCount;
            break;
        }
    }
    if (s.attack >= 0) {
        ++s.age;
        switch (s.attack) {
        case Napalm: // ナパーム：固定した落下地点を順番に攻撃し、床に炎が残る。
            for (int i = 0;i < NapalmCount;++i) {
                const int t = s.age - s.warning - i * NapalmStep;
                const float x = napalmX(i);
                const float radius = PortalPlayer::DamageRadius();
                for (Vector2 center : player.DamageCenters()) {
                    const float dx = std::fabs(center.x - x);
                    if (t >= 0 && t < NapalmBlast && dx < NapalmHalfWidth + radius) {
                        if (damage(tuning.damage[Napalm], { x,center.y })) break;
                    }
                    else if (t >= NapalmBlast && t < NapalmEnd && dx < 115 + radius &&
                        center.y - radius < Floor + FlameHeight) {
                        if (damage(tuning.flameDamage, { x,Floor })) break;
                    }
                }
            }
            if (s.age >= s.warning + (NapalmCount - 1) * NapalmStep + NapalmEnd) endAttack();
            break;
        case Burst: // 連射：55フレームごとに狙い直す。
            if (s.age >= s.warning && s.age < s.warning + 165) {
                const int burst = (s.age - s.warning) % 55;
                if (burst == 0) s.locked = s.aim;
                if (burst < 36 && burst % 6 == 0) {
                    const Vector2 origin = emitter(Burst);
                    const Vector2 u = unit(sub(s.locked, origin));
                    spawn(origin, { u.x * tuning.bulletSpeed,u.y * tuning.bulletSpeed }, Burst);
                }
            }
            if (s.age >= s.warning + 165) endAttack();
            break;
        case Cutter: // 反射カッター：斜めに2発、残り2部位以下なら3発。
            if (s.age == s.warning || s.age == s.warning + 35 || (remaining() <= 2 && s.age == s.warning + 70)) {
                const Vector2 origin = emitter(Cutter);
                const Vector2 d = sub(s.locked, origin);
                const float v = tuning.cutterSpeed * 0.70710678f;
                const float vy = d.y < 0 ? -v : v;
                spawn(origin, { d.x < 0 ? -v : v,s.age == s.warning + 35 ? -vy : vy }, Cutter);
            }
            if (s.age > s.warning + 80) endAttack();
            break;
        case GripArm: // GP引き抜き：予兆中に別のGPへ逃げる。最低3点は残す。
            if (s.age == s.warning && s.removed >= 0 && arena.IsForm4GripAvailable(s.removed) && canRemoveGrip()) {
                s.gp[s.removed] = false;
                arena.RemoveForm4Grip(s.removed);
            }
            if (s.age >= s.warning + 20) endAttack();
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
    BossPartsEditor::SetMode(remaining() == 0 || s.stagger > 0 ? 2 : (s.attack >= 0 ? 1 : 0));
    BossPartsEditor::DrawWorld(PeelForm, s.body, false, linkedPartVisible, 0.0f, 0.0f, &defaultArt);

    arena.DrawCustomScrews();
    camera.Set(RenderCamera::Grip);
    for (int i = 0; i < WeaponCount; ++i) {
        if (!s.parts[i]) continue;
        const Vector2 screw = onBoss(s.screwOffsets[i]);
        circle(screw, 38, screwColors[i], false);
        if (RenderCamera::Visible()) {
            Novice::ScreenPrintf(sx(screw.x) - 16, sy(screw.y) - 8, "%d: %d%%",
                i + 1, static_cast<int>(arena.GetPartLoosen(i + 1) * 100.0f));
        }
    }
    if (remaining() == 0 && !s.rushing && !s.cleared) circle(onBoss(EyeOffset), 65, 0xFF7055FF, false);
    camera.Set(RenderCamera::Attack);
    // 常時照準は描画しない。攻撃固有の予兆だけを表示する。
    if (s.attack == Napalm && s.age < s.warning) {
        circle(emitter(Napalm), 24.0f + s.age * 0.4f, screwColors[Napalm], false);
    }
    if (s.attack == Napalm)for (int i = 0;i < NapalmCount;++i) {
        const int t = s.age - s.warning - i * NapalmStep; const float x = napalmX(i);
        if (t < 0) { box({ x,Floor + 5.0f }, NapalmHalfWidth * 2.0f, 10.0f, 0xF4C85AFF);box({ x,(H + Floor) / 2 }, NapalmHalfWidth * 2.0f, H - Floor, 0xF4C85A66, false); }
        else if (t < NapalmBlast) {
            box({ x,(H + Floor) / 2 }, NapalmHalfWidth * 2.0f, H - Floor, 0xFF6335A0);box({ x,(H + Floor) / 2 }, 95.0f, H - Floor, 0xFFE2A5C0);
            const float flashY = H - (H - Floor) * static_cast<float>(t) / NapalmBlast;
            circle({ x,flashY }, 42.0f, 0xFFF3C8FF);
        }
        else if (t < NapalmEnd) { for (int j = 0;j < 7;++j) { float h = 60.0f + 20.0f * std::fabs(std::sin(static_cast<float>(s.frame) * 0.18f + static_cast<float>(j)));box({ x - 105.0f + 35.0f * static_cast<float>(j),Floor + h / 2 }, 30.0f, h, 0xFF8035A0); } }
    }
    if (s.attack == Burst) { const Vector2 p = emitter(Burst);if (s.age < s.warning)circle(p, 20.0f + static_cast<float>(s.age) * 0.7f, 0xFFCB65FF, false);else if ((s.age - s.warning) % 55 % 6 < 2 && (s.age - s.warning) % 55 < 36) { circle(p, 38.0f, 0xFFB54AFF);circle(p, 18.0f, 0xFFF1B0FF); } }
    if (s.attack == Cutter && s.age < s.warning)circle(emitter(Cutter), 25.0f + static_cast<float>(s.age), 0xD8E5F0FF, false);
    if (s.attack == GripArm && s.removed >= 0 && s.age < s.warning + 20) {
        const Vector2 a = emitter(GripArm), target = gpPos[s.removed];
        if (s.age < s.warning) {
            circle(target, 45.0f + 8.0f * std::sin(s.age * 0.2f), 0xFF6666FF, false);
            circle(target, 55.0f, 0xFFCC66FF, false);
        }
        const float extension = static_cast<float>((std::min)(45, s.warning));
        const float reach = s.age < s.warning ? clamp(s.age / extension, 0.0f, 1.0f)
            : clamp(1.0f - static_cast<float>(s.age - s.warning) / 20.0f, 0.0f, 1.0f);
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
        line(emitter(GripArm), target, s.repairAge <= 30 ? 0xFFE080AA : 0x80FF80FF);
        circle(target, 55.0f, 0x80FF80FF, false);
    }
    camera.Set(RenderCamera::None);
    PrepareGameOverStagePlayerDraw();
    DrawEffectAsObj();
    arena.DrawPlayer();
    DrawEffectAsUI();
    GameHudEditor::Draw(arena.GetPlayer().GetHp(), arena.GetPlayer().GetMaxHp(), s.bossHp, CoreMaxHp, remaining(), s.maxParts, s.rushing);
    camera.Set(RenderCamera::Text);
    RenderCameraDraw::Print(20, 190, "FORM 4 / PARTS %d/%d", remaining(), s.maxParts);
    // ボスが画面外でも次の攻撃を把握できるよう、画面固定の短い予告を表示。
    const char* attackNames[] = { "NAPALM", "BURST", "CUTTER", "GRIP BREAK" };
    if (s.rushing) RenderCameraDraw::Print(20, 212, "FINISH RUSH!");
    else if (s.attack >= 0) RenderCameraDraw::Print(20, 212, "%s", attackNames[s.attack]);
    else if (s.repair >= 0) RenderCameraDraw::Print(20, 212, "REPAIR / PART %d", s.repair);
    else if (!remaining() && !s.cleared) RenderCameraDraw::Print(20, 212, "CORE OPEN");
    else if (!s.cleared) RenderCameraDraw::Print(20, 212, "REST");
    if (s.cleared)RenderCameraDraw::Print(550, 350, "CLEAR!");
    camera.Set(RenderCamera::None);
    DrawGameOverStageOverlay();
}

#ifdef USE_IMGUI
void Stage4::DrawMovementPanel() {
    ImGui::SliderFloat("巡回速度 (px/F)", &tuning.patrolSpeed, 0.0f, 15.0f, "%.1f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderInt("攻撃後の休憩 (F)", &tuning.restFrames, 0, 300, "%d", ImGuiSliderFlags_AlwaysClamp);
    ImGui::Text("ボス座標  X %.0f / Y %.0f", s.body.x, s.body.y);
    ImGui::Text("残り部位  %d / %d", remaining(), s.maxParts);
    if (ImGui::Button("ボス4の調整値を初期値に戻す")) {
        tuning = Tuning{};
        arena.GetPlayer().SetMaxHp(tuning.playerMaxHp);
    }
}

void Stage4::DrawAttackPanel() {
    static const char* testMessage = "";
    ImGui::TextUnformatted("予兆の変更は次に始まる攻撃から反映されます。");
    for (int i = 0; i < WeaponCount; ++i) {
        ImGui::PushID(i);
        if (ImGui::CollapsingHeader(weaponNames[i], ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::TextUnformatted(s.parts[i] ? "装着中" : "封印済み");
            ImGui::Checkbox("自動攻撃に使用", &tuning.enabled[i]);
            ImGui::SliderInt("予兆時間 (F)", &tuning.warning[i], 1, 180, "%d", ImGuiSliderFlags_AlwaysClamp);
            if (i < GripArm) ImGui::SliderInt("ダメージ", &tuning.damage[i], 0, 100, "%d", ImGuiSliderFlags_AlwaysClamp);
            if (i == Napalm) ImGui::SliderInt("残り火のダメージ", &tuning.flameDamage, 0, 100, "%d", ImGuiSliderFlags_AlwaysClamp);
            if (i == Burst) ImGui::SliderFloat("弾速 (px/F)", &tuning.bulletSpeed, 1.0f, 60.0f, "%.1f", ImGuiSliderFlags_AlwaysClamp);
            if (i == Cutter) ImGui::SliderFloat("カッター速度 (px/F)", &tuning.cutterSpeed, 1.0f, 50.0f, "%.1f", ImGuiSliderFlags_AlwaysClamp);
            if (ImGui::Button("単独テスト")) {
                if (!s.cleared && !s.rushing && s.stagger == 0 && usableAttack(i)) {
                    for (auto& shot : s.shots) shot.life = 0;
                    s.repair = -1;
                    s.repairAge = 0;
                    beginAttack(i);
                    testMessage = "テスト開始。上部の再生または1フレーム進むで確認できます。";
                }
                else {
                    testMessage = "武装を装着し、戦闘できる状態で試してください。";
                }
            }
        }
        ImGui::PopID();
    }
    if (*testMessage) ImGui::TextWrapped("%s", testMessage);
}

void Stage4::DrawScrewPanel() {
    float loose = 0.0f;
    arena.MostLooseScrew(&loose);
    ScrewManagementEditor::Draw(PeelForm, nullptr, defaultScrewOffsets.data(), loose, s.repair);
}
#endif
