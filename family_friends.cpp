// Family Friends for The Sims Legacy Collection, Steam 1.10.7.
#include <stdint.h>
#include <string.h>
#include "simsmod.h"

namespace {
enum Duration { Normal, Twice, Triple, Forever };
int duration = Twice;

// VisitGenerator.iff, BHAV 4106, node 26: local 3 -= tuning 4096:4.
// The game applies this once per day in each direction of the relationship.
constexpr unsigned char dailyLoss[] = {3, 0, 4, 0, 0, 4, 25, 26};
constexpr uint32_t visitGenerator = 0xe25246d2;
// HDLTR.iff, BHAV 4106, node 14: local 1 += tuning 4096:1 (-2).
// The separate long-term gain at node 10 should still run.
constexpr unsigned char sharedLotLoss[] = {1, 0, 1, 0, 0, 3, 25, 26};
constexpr uint32_t sharedLotController = 0x94ccd331;
constexpr OrigSig expressionSite = {
    0x216e30, 16,
    {0x55, 0x8b, 0xec, 0x83, 0xe4, 0xf8, 0x83, 0xec,
     0x14, 0x53, 0x56, 0x8b, 0xf1, 0xc7, 0x44, 0x24}, 0
};

using Expression = int (__thiscall *)(void *, const unsigned char *);
using ReadValue = short (__thiscall *)(void *, int, short, bool);
using ObjectId = uint32_t (__thiscall *)(void *);
Expression evaluate;
ReadValue readValue;
ObjectId objectId;

void changeDuration(const char *, const char *, int value, void *)
{
    duration = value;
}

int scaledDeduction(int points, unsigned interval, int mode)
{
    if (mode == Forever)
        return 0;
    const unsigned period = mode == Triple ? 3 : 2;
    // Each direction uses the same clock. Stock losses of 2 become 0, 1, 1
    // across three intervals, including after reloading a lot.
    const unsigned phase = interval % period;
    return ((phase + 1) * points) / period - (phase * points) / period;
}

int __fastcall evaluateFriendship(void *object, void *, const unsigned char *operands)
{
    if (duration == Normal)
        return evaluate(object, operands);
    const bool onLot = memcmp(operands, sharedLotLoss, sizeof(sharedLotLoss)) == 0;
    if (!onLot && memcmp(operands, dailyLoss, sizeof(dailyLoss)) != 0)
        return evaluate(object, operands);

    auto selector = *reinterpret_cast<void **>(static_cast<unsigned char *>(object) + 0x120);
    if (!selector || objectId(selector) != (onLot ? sharedLotController : visitGenerator))
        return evaluate(object, operands);

    const short score = readValue(object, 25, operands[0], false);
    const short threshold = readValue(object, 26, 0x4100, false);
    if (score < threshold)
        return evaluate(object, operands);

    const int tuning = readValue(object, 26, operands[2], false);
    const int loss = onLot ? -tuning : tuning;
    if (loss <= 0)
        return evaluate(object, operands);
    // HDLTR runs every two hours. Twelve intervals per day divide evenly
    // by both supported multipliers, so the phase wraps cleanly at midnight.
    const unsigned interval = onLot ? readValue(object, 6, 0, false) / 2
                                    : uint16_t(readValue(object, 6, 28, false) - 1);
    const int points = scaledDeduction(loss, interval, duration);
    // Both paths can subtract the scaled literal from their own STR local.
    unsigned char adjusted[] = {operands[0], 0, static_cast<unsigned char>(points),
                                static_cast<unsigned char>(points >> 8), 0, 4, 25, 7};
    return evaluate(object, adjusted);
}
}

extern "C" __declspec(dllexport) const unsigned SimsMod_Games = SIMSMOD_GAME_LEGACY;

extern "C" __declspec(dllexport) int __cdecl SimsMod_Init(const SimsLoaderApi *api)
{
    if (api->version != SIMSMOD_API_VERSION || !SimsMod_HasOptions(api) ||
        SimsMod_GetGame(api) != SIMSMOD_GAME_LEGACY)
        return 1;

    readValue = reinterpret_cast<ReadValue>(api->exeBase + 0x210d90);
    objectId = reinterpret_cast<ObjectId>(api->exeBase + 0x1963c0);
    if (!api->Detour("Family Friends", &expressionSite,
                     reinterpret_cast<void *>(evaluateFriendship),
                     reinterpret_cast<void **>(&evaluate)))
        return 2;

    static const char *const choices[] = {"Normal", "Twice as long", "3 times as long", "Forever"};
    SimsModOption option = {};
    option.mod = "Family Friends";
    option.key = "duration";
    option.label = "Friendship duration";
    option.help = "Forever stops passive loss during visits and apart. Fights still count.";
    option.type = SIMSMOD_OPT_CHOICE;
    option.def = Twice;
    option.choices = choices;
    option.nChoices = 4;
    duration = api->RegisterOption(&option, changeDuration, nullptr);
    api->Log("[family_friends] Friendship duration: %s", choices[duration]);
    return 0;
}
