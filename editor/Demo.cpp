// A zone, a moving platform, a trap on a timer and an item, met by a player who follows the mouse.
#include "objects/sim/Objects.h"

#include "mealkit/editor/ModuleDemo.h"

#include <cmath>

namespace {

using mealkit::f32;
using mealkit::u32;
using mealkit::Vec3;

MEALKIT_ENUM(DemoEffect, mealkit::u8, Speed, Burn)

// What a row of the game's rule table looks like
struct Rule {
    objects::RuleWhen when = objects::RuleWhen::Inside;
    DemoEffect effect = DemoEffect::Speed;
    f32 amount = 1.0f;
    mealkit::Ticks duration;
};
enum : u32 { kMud, kFire, kRules };
constexpr f32 kWide = 24.0f, kDeep = 12.0f;
constexpr Vec3 kItem{21, 0, 2.5f};

struct Field {
    objects::Trigger mud, fire;
    objects::Path path;
    objects::Timer flames;
    objects::ItemSpawn item;
    objects::Effects effects[1];
    Vec3 player{3, 0, 9};
    f32 health = 100.0f;
};

void setUp(Field& f) {
    f = {};
    f.mud.center = {8, 0, 8.5f}, f.mud.halfSize = {3, 1, 2.2f};
    f.fire.center = {16.5f, 0, 8.5f}, f.fire.halfSize = {2, 1, 2};
    f.path.pointCount = 3;
    f.path.points[0] = {3, 0, 2.5f}, f.path.points[1] = {10, 0, 2.5f}, f.path.points[2] = {16, 0, 4.5f};
    f.path.legTicks[0] = mealkit::Ticks::seconds(2.0f), f.path.legTicks[1] = mealkit::Ticks::seconds(2.0f), f.path.legTicks[2] = mealkit::Ticks::seconds(4.0f);
    f.flames.period = mealkit::Ticks::seconds(3.0f), f.flames.onTicks = mealkit::Ticks::seconds(1.0f), f.flames.startTick = mealkit::Ticks::seconds(1.0f);
}

} // namespace

MEALKIT_MODULE_DEMO(objects_demo, "objects", "Walk through mud, fire, a platform and an item") {
    static mealkit::editor::ModuleDemo demo = mealkit::editor::ModuleDemo::atGameRate();
    static Field field;
    static Rule rules[kRules];
    static f32 respawn = 4.0f;
    static Vec3 aim{3, 0, 9};

    const u32 steps = demo.begin(window, "The things levels are made of: zones that know who is inside, platforms on a path, timers, effects from a table row, and items that come "
                                         "back. Platforms and timers are worked out from the tick alone, so rewinding or joining late can't put them anywhere else.");
    if (demo.restarted()) {
        setUp(field);
        aim = field.player;
        rules[kMud] = {objects::RuleWhen::Inside, DemoEffect::Speed, 0.4f, {}};
        rules[kFire] = {objects::RuleWhen::Enter, DemoEffect::Burn, 10.0f, mealkit::Ticks::seconds(2.0f)};
    }
    for (u32 i = 0; i < steps; ++i) {
        const u32 tick = demo.nextTick();
        objects::Effects& fx = field.effects[0];
        const f32 dt = mealkit::Ticks{1}.toSeconds();
        // The player walks to the mouse
        const Vec3 to = aim - field.player;
        const f32 far = std::sqrt(mealkit::lengthSq(to)), walk = 7.0f * objects::product(fx, static_cast<mealkit::u8>(DemoEffect::Speed), tick) * dt;
        if (far > 0.05f) field.player = field.player + to * (std::min(walk, far) / far);
        const Vec3 deck = objects::positionAt(field.path, tick - 1);
        if (std::fabs(field.player.x - deck.x) < 1.3f && std::fabs(field.player.z - deck.z) < 0.7f && far < 1.0f) {
            const Vec3 ride = objects::stepDelta(field.path, tick - 1);
            field.player = field.player + ride, aim = aim + ride;
        }

        const u32 slot = 0;
        const objects::TriggerChange mud = objects::update(field.mud, &slot, &field.player, 1);
        if (mud.entered) demo.event("into the mud");
        if (mud.exited) demo.event("out of the mud");
        objects::runZoneRule(rules[kMud], kMud, mud, field.effects, 1, tick);

        const objects::TimerEdge edge = objects::timerEdge(field.flames, tick);
        if (edge == objects::TimerEdge::Started) demo.event("the flames start");
        const u32 count = objects::timerOn(field.flames, tick) ? 1u : 0u; // nobody counts as inside while the flames are out
        const objects::TriggerChange fire = objects::update(field.fire, &slot, &field.player, count);
        if (fire.entered) demo.event("caught by the flames");
        objects::runZoneRule(rules[kFire], kFire, fire, field.effects, 1, tick);
        objects::expire(fx, tick);
        field.health = std::max(0.0f, field.health - objects::sum(fx, static_cast<mealkit::u8>(DemoEffect::Burn), tick) * dt);

        if (mealkit::lengthSq(field.player - kItem) < 1.5f && objects::tryTake(field.item, tick, mealkit::Ticks::seconds(respawn))) {
            field.health = 100.0f;
            demo.event("took the heart, health is full");
        }
    }

    demo.beginMain();
    const f32 px = ImGui::GetContentRegionAvail().x / kWide;
    const auto c = demo.canvas("##field", 0.0f, kDeep * px);
    if (c.hovered) aim = {c.mouse.x / px, 0, c.mouse.y / px};
    const auto at = [&](Vec3 p) { return c(p.x * px, p.z * px); };
    const ImU32 text = ImGui::GetColorU32(ImGuiCol_Text), dim = ImGui::GetColorU32(ImGuiCol_TextDisabled);
    const auto zone = [&](const objects::Trigger& t, ImU32 fill, const char* name) {
        const ImVec2 a = at(t.center - t.halfSize), b = at(t.center + t.halfSize);
        c.draw->AddRectFilled(a, b, fill, 4.0f);
        if (objects::isInside(t, 0)) c.draw->AddRect(a, b, text, 4.0f, 0, 2.0f);
        c.draw->AddText(ImVec2(a.x + 6.0f, a.y + 4.0f), text, name);
    };
    zone(field.mud, IM_COL32(120, 88, 56, 255), "mud");
    const bool burning = objects::timerOn(field.flames, demo.tick());
    zone(field.fire, burning ? IM_COL32(214, 92, 46, 255) : IM_COL32(84, 56, 50, 255), burning ? "flames" : "vents");
    for (u32 i = 0; i + 1 < field.path.pointCount; ++i) c.draw->AddLine(at(field.path.points[i]), at(field.path.points[i + 1]), dim, 1.5f);
    if (field.path.mode == objects::PathMode::Loop) c.draw->AddLine(at(field.path.points[field.path.pointCount - 1]), at(field.path.points[0]), dim, 1.5f);
    const Vec3 deck = objects::positionAt(field.path, demo.tick());
    c.draw->AddRectFilled(at(deck - Vec3{1.3f, 0, 0.7f}), at(deck + Vec3{1.3f, 0, 0.7f}), IM_COL32(92, 124, 168, 255), 3.0f);
    if (objects::available(field.item, demo.tick())) c.draw->AddCircleFilled(at(kItem), px * 0.5f, IM_COL32(222, 82, 110, 255));
    else {
        c.draw->AddCircle(at(kItem), px * 0.5f, dim);
        char left[16];
        std::snprintf(left, sizeof(left), "%.1f", static_cast<double>(mealkit::Ticks{field.item.respawn.remaining(demo.tick())}.toSeconds()));
        const ImVec2 size = ImGui::CalcTextSize(left), p = at(kItem);
        c.draw->AddText(ImVec2(p.x - size.x * 0.5f, p.y - size.y * 0.5f), dim, left);
    }
    c.draw->AddCircleFilled(at(field.player), px * 0.45f, text);
    demo.endCanvas(c);
    demo.endMain();

    demo.beginSide();
    demo.section("The player");
    char words[48];
    std::snprintf(words, sizeof(words), "Health %.0f", static_cast<double>(field.health));
    demo.bar(field.health / 100.0f, words);
    ImGui::TextDisabled("speed x %.1f, burning: %s", static_cast<double>(objects::product(field.effects[0], static_cast<mealkit::u8>(DemoEffect::Speed), demo.tick())),
                        objects::has(field.effects[0], static_cast<mealkit::u8>(DemoEffect::Burn), demo.tick()) ? "yes" : "no");
    demo.section("Settings");
    ImGui::PushItemWidth(-FLT_MIN);
    ImGui::SliderFloat("##mud", &rules[kMud].amount, 0.1f, 1.0f, "mud: speed x %.1f");
    f32 seconds = rules[kFire].duration.toSeconds();
    if (ImGui::SliderFloat("##burn", &seconds, 0.0f, 5.0f, seconds > 0.0f ? "flames: burns for %.1f s" : "flames: burns while inside")) rules[kFire].duration = mealkit::Ticks::seconds(seconds);
    ImGui::SliderFloat("##respawn", &respawn, 0.5f, 10.0f, "the heart is back after %.1f s");
    ImGui::PopItemWidth();
    int mode = static_cast<int>(field.path.mode);
    demo.choice("Platform loops", &mode, static_cast<int>(objects::PathMode::Loop));
    demo.choice("Platform goes there and back", &mode, static_cast<int>(objects::PathMode::PingPong));
    demo.choice("Platform goes once", &mode, static_cast<int>(objects::PathMode::Once));
    field.path.mode = static_cast<objects::PathMode>(mode);
    demo.endSide();

    demo.lookFor({{"Move the mouse into the mud", "Slow while inside: a row that says Inside."},
                  {"Get caught by the flames, then leave", "It burns on for a while: a row that says Enter with a duration."},
                  {"Stand on the platform", "It carries the player along; stop the clock and it stops with it."},
                  {"Take the heart", "It counts down where it was, then it's back."}});
    demo.events();
    demo.code("MEALKIT_FIELD(objects::Trigger, mud, {}, \"Mud\");                 // in your WorldState, read from the scene\n"
              "\n"
              "const objects::TriggerChange change = objects::update(world.state.mud, slots, points, count);\n"
              "objects::runZoneRule(world.rules[zone.rule], zone.rule, change, world.state.effects, kPlayers, tick);\n"
              "speed *= objects::product(world.state.effects[slot], kSpeed, tick);\n"
              "\n"
              "const Vec3 deck = objects::positionAt(path, tick);                // the same on every machine, nothing stored\n"
              "if (near && objects::tryTake(world.state.heart, tick, t.heartRespawn)) { ... }");
}
