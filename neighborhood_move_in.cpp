#include <windows.h>
#include <stdint.h>
#include <string.h>
#include "simsmod.h"
#include "move_in_payload.h"
#include "move_out.h"

extern "C" __declspec(dllexport) const unsigned SimsMod_Games = SIMSMOD_GAME_LEGACY;

extern "C" __declspec(dllexport) int __cdecl SimsMod_Init(const SimsLoaderApi *api)
{
    if (api->version != SIMSMOD_API_VERSION ||
        SimsMod_GetGame(api) != SIMSMOD_GAME_LEGACY)
        return 1;

    auto *branch = reinterpret_cast<unsigned char *>(api->exeBase + kBranchRva);
    unsigned char original[sizeof(kExpectedBranch)];
    memcpy(original, kExpectedBranch, sizeof(original));
    for (unsigned offset : kBranchGameRelocations) {
        uint32_t address;
        memcpy(&address, original + offset, sizeof(address));
        address += api->exeBase - kAssemblyGameBase;
        memcpy(original + offset, &address, sizeof(address));
    }
    if (memcmp(branch, original, sizeof(original)) != 0) {
        api->Log("[neighborhood_move_in] occupied-house code differs. Merge unavailable.");
        return 2;
    }

    auto *payload = static_cast<unsigned char *>(
        VirtualAlloc(nullptr, sizeof(kPayload), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!payload)
        return 3;

    const uint32_t gameDelta = api->exeBase - kAssemblyGameBase;
    const uint32_t payloadDelta = reinterpret_cast<uintptr_t>(payload) - kAssemblyPayloadBase;
    memcpy(payload, kPayload, sizeof(kPayload));
    for (const auto &fixup : kPayloadRelocations) {
        uint32_t address;
        memcpy(&address, payload + fixup.offset, sizeof(address));
        address += fixup.game * gameDelta + fixup.payload * payloadDelta;
        memcpy(payload + fixup.offset, &address, sizeof(address));
    }

    DWORD previous;
    if (!VirtualProtect(payload, sizeof(kPayload), PAGE_EXECUTE_READ, &previous) ||
        !FlushInstructionCache(GetCurrentProcess(), payload, sizeof(kPayload))) {
        VirtualFree(payload, 0, MEM_RELEASE);
        return 4;
    }
    unsigned char patch[sizeof(original)];
    memset(patch, 0x90, sizeof(patch));
    patch[0] = 0xe8;
    const uint32_t call = reinterpret_cast<uintptr_t>(payload + kPayloadEntry) -
                          reinterpret_cast<uintptr_t>(branch + 5);
    memcpy(patch + 1, &call, sizeof(call));
    if (!api->WriteCode(branch, patch, sizeof(patch))) {
        VirtualFree(payload, 0, MEM_RELEASE);
        api->Log("[neighborhood_move_in] could not patch the occupied-house code.");
        return 5;
    }

    api->Log("[neighborhood_move_in] enabled Family Bin move-in.");
    move_out::install(api);
    return 0;
}
