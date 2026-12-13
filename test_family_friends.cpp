// Host the plugin with SimsModLoader's options.cpp and a small SimAntics fixture.
// Run in a temporary directory containing an empty mods folder.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "options.h"
#include "family_friends.cpp"

void Log(const char *, ...) {}
bool Log_SavedGamesDir(char *, unsigned) { return false; }

static int score, day, hour, loss = 2;
static uint32_t guid = visitGenerator;
static void *fixture[0x120 / sizeof(void *) + 1];

static short __thiscall readFixture(void *, int scope, short index, bool destination)
{
    if (destination) abort();
    if (scope == 25 && index == (guid == sharedLotController ? 1 : 3)) return score;
    if (scope == 26 && index == 0x4100) return 50;
    if (scope == 26 && index == 4) return loss;
    if (scope == 26 && index == 1) return -loss;
    if (scope == 6 && index == 0) return hour;
    if (scope == 6 && index == 28) return day;
    abort();
}

static uint32_t __thiscall fixtureId(void *) { return guid; }

static int __thiscall expression(void *, const unsigned char *args)
{
    if (args[0] != (guid == sharedLotController ? 1 : 3)) abort();
    int value = args[7] == 7 ? args[2] + 256 * args[3] : readFixture(nullptr, 26, args[2], false);
    if (args[5] == 3) score += value;
    else if (args[5] == 4) score -= value;
    else abort();
    return 1;
}

static Expression hook;
static bool capture(const char *, const OrigSig *, void *handler, void **original)
{
    hook = reinterpret_cast<Expression>(handler);
    *original = reinterpret_cast<void *>(expression);
    return true;
}

int main(int argc, char **argv)
{
    if (argc != 2) return 1;
    char dir[MAX_PATH];
    GetCurrentDirectoryA(sizeof(dir), dir);
    SimsLoaderApi api = {};
    api.size = sizeof(api);
    api.version = SIMSMOD_API_VERSION;
    api.gameBuild = SIMSMOD_GAME_LEGACY;
    api.Log = Log;
    api.Detour = capture;
    Options_Init(dir, &api);
    if (SimsMod_Init(&api) || api.OptionCount() != 1) return 2;
    int current;
    auto setting = api.OptionAt(0, &current);
    if (current != atoi(argv[1]) || duration != current || setting->nChoices != 4)
        return 3;
    readValue = readFixture;
    objectId = fixtureId;
    fixture[0x120 / sizeof(void *)] = fixture;
    const int expected[] = {88, 94, 96, 100};
    const int afterVisit[] = {76, 88, 92, 100};
    if (strcmp(setting->choices[Forever], "Forever") != 0) return 11;
    for (int mode = Normal; mode <= Forever; ++mode) {
        if (!api.SetOption(setting->mod, setting->key, mode)) return 4;
        guid = visitGenerator;
        score = 100;
        for (day = 1; day <= 6; ++day)
            if (hook(fixture, dailyLoss) != 1) return 5;
        printf("%s after six days: %d\n", setting->choices[mode], score);
        if (score != expected[mode]) return 6;
        guid = sharedLotController;
        score = 100;
        for (hour = 0; hour < 24; hour += 2)
            if (hook(fixture, sharedLotLoss) != 1) return 12;
        printf("After twelve shared-lot checks: %d\n", score);
        if (score != afterVisit[mode]) return 13;
    }
    // New friends can cross back under the threshold in the very next
    // two-hour check, even before their first 4 pm update.
    for (int initial = 50; initial <= 51; ++initial) {
        score = initial;
        for (day = 1; day <= 7; ++day) {
            for (hour = 0; hour < 24; hour += 2) {
                guid = sharedLotController;
                hook(fixture, sharedLotLoss);
                if (score != initial) return 14;
                if (hour == 16) {
                    guid = visitGenerator;
                    hook(fixture, dailyLoss);
                    if (score != initial) return 15;
                }
            }
        }
    }
    guid = sharedLotController;
    score = 49;
    hook(fixture, sharedLotLoss);
    if (score != 47) return 16;
    guid = visitGenerator;
    score = 50;
    hook(fixture, dailyLoss);
    if (score != 50) return 7;
    score = 49;
    hook(fixture, dailyLoss);
    if (score != 47) return 8;
    score = 80;
    guid = 0;
    hook(fixture, dailyLoss);
    if (score != 78) return 9;
    guid = visitGenerator;
    unsigned char other[] = {3, 0, 2, 0, 0, 4, 25, 7};
    hook(fixture, other);
    if (score != 76) return 10;
    return 0;
}
