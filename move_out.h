#pragma once

// Steam Legacy Collection 1.10.7. Only the normal residential entry handler
// is intercepted. Family Bin placement and the bulldozer have other handlers.
namespace move_out {
using Ptr = unsigned char *;
static uintptr_t base;
static void *original;
static bool busy;

template<class T> T read(Ptr p, unsigned offset) {
    T value;
    memcpy(&value, p + offset, sizeof(value));
    return value;
}
static Ptr global(unsigned offset) {
    return read<Ptr>(reinterpret_cast<Ptr>(base), offset);
}
template<class R, class... A> R call(unsigned offset, Ptr self, A... args) {
    return reinterpret_cast<R (__thiscall *)(Ptr, A...)>(base + offset)(self, args...);
}

struct Resident {
    Ptr neighbor;
    unsigned guid;
    bool adult;
    bool moving;
    char name[48];
};

static int dialog(const char *message, const char *title = "Move Out", int buttons = 0) {
    return call<int>(0x572d0, global(0x663570), message, title, buttons, 0);
}

static bool describe(Ptr app, Resident &r) {
    Ptr def = call<Ptr>(0x1738b0, read<Ptr>(app, 0x28), r.guid);
    if (!def || (read<unsigned>(def, 0xb4) & 12) != 4) return false;
    // The same character strings used by Create a Sim. Age is not reliably
    // populated in the neighborhood's cached person data between lot visits.
    Ptr strings = call<Ptr>(0x195c90, def, 0);
    if (!strings) return false;
    const char *kind = call<const char *>(0x18cd10, strings, 13, -1);
    if (!kind) return false;
    bool human = !strcmp(kind, "male") || !strcmp(kind, "female");
    const char *age = call<const char *>(0x18cd10, strings, 14, -1);
    if (!age || !*age) return false;
    int years = 0;
    for (; *age; ++age) {
        if (*age < '0' || *age > '9' || years > 99) return false;
        years = years * 10 + *age - '0';
    }
    r.adult = human && years >= 18;
    Ptr catalog = call<Ptr>(0x195fd0, def);
    if (!catalog) return false;
    unsigned length = read<unsigned>(catalog, 16);
    const char *name = read<unsigned>(catalog, 20) > 15 ?
        read<const char *>(catalog, 0) : reinterpret_cast<const char *>(catalog);
    if (!name || !length || length >= sizeof(r.name)) return false;
    memcpy(r.name, name, length);
    r.name[length] = 0;
    return true;
}

static unsigned count(Ptr family) {
    return (read<uintptr_t>(family, 0x130) - read<uintptr_t>(family, 0x12c)) / 4;
}
static unsigned member(Ptr family, unsigned index) {
    return read<unsigned>(read<Ptr>(family, 0x12c), 4 * index);
}
static bool valid(Ptr hood, Ptr family, int id, int lot) {
    return !read<int>(hood, 0x164) && call<Ptr>(0x14b320, hood, id) == family &&
           read<int>(family, 0x110) == lot && !read<int>(family, 0x13c);
}
static bool save(Ptr hood) {
    return call<int>(0x152500, hood, read<int>(global(0x667044), 0x48)) == 0;
}
enum class Result { Moved, Unchanged, RecoveryNeeded };

static Result transfer(Ptr hood, Ptr family, Resident *people, unsigned n) {
    Ptr bin = call<Ptr>(0x14f510, hood); // Create Family, including starter funds
    if (!bin) return Result::Unchanged;
    int id = read<int>(bin, 0x10c);
    if (id < 1 || id >= 2000 || count(bin) || read<int>(bin, 0x110)) {
        if (!count(bin)) call<int>(0x151ec0, hood, bin);
        return Result::Unchanged;
    }
    call<void>(0x17a540, bin, family); // family starts with its engine surname string
    unsigned moved = 0;
    bool failed = false;
    for (unsigned i = 0; i < n; ++i) {
        if (!people[i].moving) continue;
        Ptr person = people[i].neighbor;
        if (call<int>(0x151f50, hood, person) ||
            call<int>(0x1482d0, hood, person, bin) ||
            read<short>(person, 0xee) != id) {
            failed = true;
            break;
        }
        ++moved;
    }
    if (!failed && moved && count(bin) == moved && count(family) == n - moved && save(hood))
        return Result::Moved;

    // A failed add may have already detached this Sim. Never discard a
    // populated family, even when the engine refuses to undo the move.
    for (unsigned i = 0; i < n; ++i) {
        Ptr person = people[i].neighbor;
        if (!people[i].moving) continue;
        if (read<short>(person, 0xee) == id && call<int>(0x151f50, hood, person))
            return Result::RecoveryNeeded;
        if (!read<short>(person, 0xee) && call<int>(0x1482d0, hood, person, family))
            return Result::RecoveryNeeded;
    }
    if (count(bin) || count(family) != n || call<int>(0x151ec0, hood, bin))
        return Result::RecoveryNeeded;
    // AddFamilyMember appends, so restore portrait order too.
    for (unsigned i = 0; i < n; ++i)
        memcpy(read<Ptr>(family, 0x12c) + 4*i, &people[i].guid, 4);
    return save(hood) ? Result::Unchanged : Result::RecoveryNeeded;
}

static void choose(Ptr app, Ptr hood, Ptr family, int id, int lot) {
    Resident people[8] = {};
    unsigned n = count(family);
    unsigned adults = 0;
    if (!valid(hood, family, id, lot) || n > 8 || !n) {
        dialog("This household is unavailable. Return from vacation first.");
        return;
    }
    for (unsigned i = 0; i < n; ++i) {
        Resident &r = people[i];
        r.guid = member(family, i);
        r.neighbor = call<Ptr>(0x14b1f0, hood, r.guid);
        if (!r.neighbor || read<short>(r.neighbor, 0xee) != id || !describe(app, r)) {
            dialog("Could not check every resident. No changes made.");
            return;
        }
        adults += r.adult;
    }
    if (adults < 2) {
        dialog("Each household needs an adult. Use Evict to move everyone.");
        return;
    }
    char message[512] = {};
    unsigned leaving = 0, selected = 0;
    for (unsigned i = 0; i < n; ++i) {
        Resident &r = people[i];
        char title[] = "Move Out - Sim 1 of 8";
        title[15] = char('1' + i);
        title[20] = char('0' + n);
        strcpy(message, "Move ");
        strcat(message, r.name);
        strcat(message, " to the Family Bin? Choose No to keep this Sim here.");
        r.moving = dialog(message, title, 2) == 4;
        if (r.moving) {
            ++selected;
            leaving += r.adult;
        }
    }
    if (!selected) return;
    if (!leaving || leaving == adults) {
        dialog("Each household needs an adult. No changes made.");
        return;
    }
    strcpy(message, "Move to the Family Bin and save? ");
    for (unsigned i = 0; i < n; ++i) {
        if (!people[i].moving) continue;
        strcat(message, people[i].name);
        if (--selected) strcat(message, ", ");
    }
    if (dialog(message, "Confirm Move Out", 2) != 4) return;
    if (global(0x667044) != app || read<Ptr>(app, 0x24) != hood ||
        !valid(hood, family, id, lot) || count(family) != n) return;
    for (unsigned i = 0; i < n; ++i) {
        const Resident &r = people[i];
        if (member(family, i) != r.guid || call<Ptr>(0x14b1f0, hood, r.guid) != r.neighbor ||
            read<short>(r.neighbor, 0xee) != id) return;
    }
    switch (transfer(hood, family, people, n)) {
    case Result::Moved:
        dialog("Saved. Open the Family Bin to place the new household.");
        break;
    case Result::Unchanged:
        dialog("Move failed. The original household is together.");
        break;
    case Result::RecoveryNeeded:
        dialog("Save error. Quit without saving and restore your backup.");
        break;
    }
}

static void __fastcall enter(Ptr panel, void *, int lot) {
    if (busy) return;
    if ((GetKeyState(VK_SHIFT) & 0x8000) && lot > 0 && panel[0x185]) {
        Ptr app = global(0x667044);
        Ptr hood = app ? read<Ptr>(app, 0x24) : nullptr;
        Ptr record = call<Ptr>(0xa4be0, panel, lot);
        int id = record ? read<int>(record, 0x14) : -1;
        if (hood && id > 0 && id < 2000 && call<int>(0x14bf70, hood, lot) == 1) {
            Ptr family = call<Ptr>(0x14b320, hood, id);
            if (family) {
                busy = true;
                choose(app, hood, family, id, lot);
                busy = false;
                return;
            }
        }
    }
    reinterpret_cast<void (__thiscall *)(Ptr, int)>(original)(panel, lot);
}

static void install(const SimsLoaderApi *api) {
    static const OrigSig site = {0xa8090, 8, {0x55,0x8b,0xec,0x53,0x8b,0x5d,0x08,0x57}, 0};
    base = api->exeBase;
    if (api->Detour("Manage Households - Move Out", &site, (void *)enter, &original))
        api->Log("[neighborhood_move_in] Shift-click Move Out enabled.");
    else
        api->Log("[neighborhood_move_in] Move Out unavailable on this build.");
}
}
