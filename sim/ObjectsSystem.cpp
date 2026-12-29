// Registers the objects module's parts for module composition (docs/index.md "Designer surface"). Rule effects
// need rule rows, so they are not a system. A platform's body is the game's: it moves it to where `distance` is on its line.
#include "objects/sim/Objects.h"

#include "mealkit/core/SystemRegistry.h"

namespace objects {
namespace {

using mealkit::systems::Components;
using mealkit::systems::Context;

enum ItemEvent : u32 { kTaken, kAvailable };
enum ItemAction : u32 { kTake, kResetItem };

void stepItems(Context& c, Components<ItemSpawn> all) {
    all.forEach([&](ItemSpawn& s, u32 slot) {
        if (s.taken > 0 && s.respawn.readyTick == c.tick) c.emit(kAvailable, slot);
    });
}

bool actItem(Context& c, ItemSpawn& s, u32 slot, u32 action, f32) {
    switch (action) {
    case kTake:
        if (!tryTake(s, c.tick, c.tuningAs<ItemSpawnTuning>().respawn.value)) return false;
        c.emit(kTaken, slot);
        return true;
    case kResetItem: reset(s); return true;
    default: return false;
    }
}

enum TriggerEvent : u32 { kEnter, kInside, kExit };

// The event's slot is the zone, other is who
void stepTriggers(Context& c, Components<Trigger> all) {
    all.forEach([&](Trigger& t, u32 zone) {
        const TriggerChange change = update(t, c.pointSlots, c.points, c.pointCount);
        forEachBit(change.entered, [&](u32 who) { c.emit(kEnter, zone, who); });
        forEachBit(t.inside, [&](u32 who) { c.emit(kInside, zone, who); });
        forEachBit(change.exited, [&](u32 who) { c.emit(kExit, zone, who); });
    });
}

mealkit::u64 insideOf(const Trigger& t) { return t.inside; }

enum PlatformEvent : u32 { kArrived, kLeft };
enum PlatformAction : u32 { kGo, kStop, kTurn };

void stepPlatforms(Context& c, Components<Platform> all) {
    all.forEach([&](Platform& p, u32 slot) {
        const PlatformChange change = update(p, c.tick);
        if (change.left) c.emit(kLeft, slot);
        if (change.arrived) c.emit(kArrived, slot);
    });
}

bool actPlatform(Context&, Platform& p, u32, u32 action, f32) {
    switch (action) {
    case kGo: return go(p);
    case kStop: return stop(p);
    case kTurn: turn(p); return true;
    default: return false;
    }
}

enum TimerEvent : u32 { kStarted, kEnded };

void stepTimers(Context& c, Components<Timer> all) {
    all.forEach([&](Timer& t, u32 slot) {
        const TimerEdge edge = timerEdge(t, c.tick);
        if (edge == TimerEdge::Started) c.emit(kStarted, slot);
        if (edge == TimerEdge::Ended) c.emit(kEnded, slot);
    });
}

} // namespace

MEALKIT_SYSTEM(objectsItemSpawn, "objects.itemSpawn") {
    system.component<ItemSpawn>();
    system.tuningType<ItemSpawnTuning>();
    system.events = {"taken", "available"};
    system.actions = {"take", "reset"};
    system.onStep<ItemSpawn, &stepItems>();
    system.onAct<ItemSpawn, &actItem>();
}

MEALKIT_SYSTEM(objectsTrigger, "objects.trigger") {
    system.component<Trigger>();
    system.events = {"enter", "inside", "exit"};
    system.onStep<Trigger, &stepTriggers>();
    system.onMembers<Trigger, &insideOf>();
}

MEALKIT_SYSTEM(objectsPlatform, "objects.platform") {
    system.component<Platform>();
    system.events = {"arrived", "left"};
    system.actions = {"go", "stop", "turn"};
    system.onStep<Platform, &stepPlatforms>();
    system.onAct<Platform, &actPlatform>();
}

MEALKIT_SYSTEM(objectsTimer, "objects.timer") {
    system.component<Timer>();
    system.events = {"started", "ended"};
    system.onStep<Timer, &stepTimers>();
}

} // namespace objects
