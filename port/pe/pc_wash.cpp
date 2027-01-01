// A mod that washes the player calls three natives: off with the dirt, off with the blood, and the character's own
// dirt forgotten. The game's own shower does more than that, in this order: blood, dirt, the wet look of body and hair,
// the marks on the skin, the character's dirt turned down to nothing, and only a second later that dirt forgotten.
// So a mod's wash is finished the way the game finishes its own, and once more when the clothes are back on.
// Dirt that is turned down is only hidden, and so would be all the dirt after it: it is turned up again at the end.
#include "pc_wash.h"

#include <string.h>

#include "host_api.h"

extern "C" {
void nativeInit(uint64_t id);
void nativePush64(uint64_t value);
uint64_t* nativeCall();
}

namespace vp {
namespace pe {
void logf(const char* format, ...) __attribute__((format(printf, 1, 2)));
namespace {

constexpr uint64_t kDirt = 0x597BAD5A9A7A26AA, kBlood = 0x5A5BA7E8701DD98A, kForget = 0xB97DFBC724BFCF47;
constexpr uint64_t kPlayer = 0x6471F11FF69D8A77, kDress = 0xCB938A84ADA7AA53;
constexpr uint64_t kBodyWet = 0x93CA7214A2F6FBF2, kHairWet = 0x10128FD6A87EE4A5, kMarks = 0xFDF5C2281251A7EC;
constexpr uint64_t kShows = 0x8F569CB89CA9B778, kShown = 0xD3772573BB676DDD, kHowDirty = 0xE9FD50E9639E69CC;
constexpr uint64_t kAllOver = 17, kWhole = 0x3F800000;  // 1.0f
constexpr uint32_t kForgetAfter = 1000, kDressedAfter = 1000, kLookEvery = 2000, kFor = 60000;
constexpr float kClean = 0.05f;
constexpr int kCells = 2, kMostAgain = 3;

enum Step { kNothing, kFinish, kThenForget, kLook };

uint64_t g_ped[kCells], g_character;
bool g_dirt, g_blood;
Step g_step;
uint32_t g_due, g_washed_at;
int g_again;
float g_last, g_before;

const uint64_t* ask(uint64_t id, const uint64_t* cells, int count) {
    nativeInit(id);
    for (int i = 0; i < count; i++) nativePush64(cells[i]);
    return nativeCall();
}
void tell(uint64_t id, uint64_t value) {
    const uint64_t cells[kCells + 1] = {g_ped[0], g_ped[1], value};
    ask(id, cells, kCells + 1);
}
float number(const uint64_t* r) {
    float f = -1;
    if (r) memcpy(&f, r, sizeof f);
    return f;
}
bool is_player(const uint64_t* ped) {
    const uint64_t* const r = ask(kPlayer, nullptr, 0);
    return r && !memcmp(r, ped, sizeof g_ped);
}
void next(Step step, uint32_t in) { g_step = step, g_due = host_ms() + in; }
float how_dirty() { return number(ask(kHowDirty, g_ped, kCells)); }
float shown() { return number(ask(kShown, &g_character, 1)); }
uint32_t since() { return host_ms() - g_washed_at; }

void finish() {
    const uint64_t hidden[2] = {g_character, 0};
    ask(kBlood, g_ped, kCells), ask(kDirt, g_ped, kCells);
    tell(kBodyWet, 0), tell(kHairWet, 0), tell(kMarks, kAllOver);
    ask(kShows, hidden, 2);
    next(kThenForget, kForgetAfter);
}
void forget() {
    ask(kForget, &g_character, 1);
    g_last = how_dirty();
    next(kLook, kLookEvery);
}
void turn_up() {
    const float shows = shown();
    if (shows < 0 || shows >= 1) return;
    const uint64_t whole[2] = {g_character, kWhole};
    ask(kShows, whole, 2);
}
void look() {
    turn_up();
    const float now = how_dirty();
    if (now > g_last + kClean) {
        logf("[pe] dirty again %u ms after the mod's wash: %.3f, it was %.3f", since(), static_cast<double>(now), static_cast<double>(g_last));
        g_last = now;
        if (g_again++ < kMostAgain) return next(kFinish, 0);
    }
    next(kLook, kLookEvery);
}

}

void pc_wash_heard(uint64_t native, const uint64_t* cells, uint32_t count) {
    if (native == kDirt && count == kCells) {
        g_blood = false;
        if (!(g_dirt = is_player(cells))) return;
        if (g_step) turn_up();
        memcpy(g_ped, cells, sizeof g_ped);
        g_step = kNothing, g_before = how_dirty();
    } else if (native == kBlood && count == kCells) {
        g_blood = g_dirt && !memcmp(g_ped, cells, sizeof g_ped);
    } else if (native == kForget && count == 1 && g_dirt && g_blood) {
        g_character = cells[0], g_washed_at = host_ms(), g_again = 0, g_dirt = g_blood = false;
        logf("[pe] a mod washes the player: finished like the game's own shower. Dirt was %.3f", static_cast<double>(g_before));
        next(kFinish, 0);
    } else if (native == kDress && count > kCells && g_step && !memcmp(g_ped, cells, sizeof g_ped)) {
        next(kFinish, kDressedAfter);
    }
}
void pc_wash_turn() {
    if (!g_step || static_cast<int32_t>(host_ms() - g_due) < 0) return;
    if (!is_player(g_ped)) return g_step = kNothing, turn_up();
    if (g_step == kFinish) return finish();
    if (g_step == kThenForget) return forget();
    if (since() > kFor) return static_cast<void>(g_step = kNothing);
    look();
}

}
}
