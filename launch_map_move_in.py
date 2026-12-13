"""Launch the Windows Steam edition of The Sims with neighborhood household merging."""

import argparse
import ctypes as c
from ctypes import wintypes as w
from hashlib import sha256
import os
from pathlib import Path
import re
import struct
import subprocess
import time

GAME_HASH = "b7c8765ed2383cbda8c047694d54a21d97895c8dae57dcc87716ca6e78b342e3"
MOVE_IN_OCCUPIED = 0x0A72C7
APP = 0x667044
NEIGHBORHOOD = 0x24
ROUTINES = {
    "_game": APP,
    "_dialogs": 0x663570,
    "_set_neighborhood_mode": 0x0A8E00,
    "_map_click_cleanup": 0x0A72E3,
    "_find_family": 0x14B320,
    "_find_neighbor_by_guid": 0x14B1F0,
    "_remove_family_member": 0x151F50,
    "_add_family_member": 0x1482D0,
    "_save_neighborhood": 0x152500,
    "_show_dialog": 0x0572D0,
    "_load_lot": 0x0565E0,
    "_game_events": 0x67F484,
    "_send_game_event": 0x2DBFF0,
    "_save_active_house": 0x152890,
    "_find_lot_object": 0x12E410,
    "_find_object_by_member_guid": 0x12E580,
    "_init_engine_string": 0x132CF0,
    "_engine_string_append": 0x132DF0,
    "_local_string_vtable": 0x57EBA0,
    "_find_object_tree": 0x1AE540,
    "_run_object_tree": 0x22E8E0,
}
TEXT = {
    "_confirm_title": b"Merge Households",
    "_confirm_body": b"Move the selected family into this household?",
    "_reject_body": (b"This household cannot accept the selected family. "
                     b"Both families must be available and have at most eight members combined."),
    "_error_body": b"The household merge could not be saved.",
    "_arrival_error_body": (b"The new household roster was saved, but the game "
                            b"could not finish moving everyone onto the lot."),
    "_arrival_tree": b"reset lot",
}


def original_branch(base):
    return (
        b"\x6a\x00\xff\x35" + struct.pack("<I", base + 0x665A30)
        + b"\xff\x35" + struct.pack("<I", base + 0x665A34)
        + b"\xe8" + struct.pack("<i", 0x0572D0 - 0x0A72DA)
    )


def build_patch(base, payload_address, *, test=None):
    from keystone import Ks, KsError, KS_ARCH_X86, KS_MODE_32

    symbols = {name: base + rva for name, rva in ROUTINES.items()}
    data = bytearray()
    for name, value in TEXT.items():
        symbols[name] = payload_address + len(data)
        data.extend(value + b"\0")
    source = Path(__file__).with_name("map_move_in.asm").read_text(encoding="utf-8")
    code = "\n".join(line.split(";", 1)[0] for line in source.splitlines())
    if test is not None:
        # The isolated test runs the same merge core with a predetermined selection.
        source_id, target_id, lot = test
        code = f"""
            run_test:
                push 0
                push {lot}
                push {target_id}
                push {source_id}
                call merge_families
                add esp, 16
                test eax, eax
                jnz test_finished
                push {lot}
                call open_house_and_arrive
                add esp, 4
            test_finished:
                ret 4
        """ + code
    assembler = Ks(KS_ARCH_X86, KS_MODE_32)
    code = re.sub(r"\b_[a-z_]+\b", lambda match: hex(symbols[match[0]]), code)
    entry = payload_address + len(data)
    try:
        machine_code, _ = assembler.asm(code, addr=entry, as_bytes=True)
    except KsError as error:
        raise RuntimeError(f"Could not assemble the move-in code. {error}") from error
    jump = b"\xe8" + struct.pack("<i", entry - (base + MOVE_IN_OCCUPIED + 5))
    branch = jump + b"\x90" * (len(original_branch(base)) - len(jump))
    return bytes(data) + machine_code, branch, entry


class GameProcess:
    def __init__(self, process):
        self.process = process
        self.handle = w.HANDLE(process._handle)
        self.kernel = c.WinDLL("kernel32", use_last_error=True)
        self.kernel.VirtualAllocEx.restype = c.c_void_p
        self.kernel.VirtualAllocEx.argtypes = [
            w.HANDLE, c.c_void_p, c.c_size_t, w.DWORD, w.DWORD,
        ]
        self.kernel.VirtualProtectEx.argtypes = [
            w.HANDLE, c.c_void_p, c.c_size_t, w.DWORD, c.POINTER(w.DWORD),
        ]
        pep = c.c_size_t()
        status = c.WinDLL("ntdll").NtQueryInformationProcess(
            self.handle, 26, c.byref(pep), c.sizeof(pep), None
        )
        if status or not pep.value:
            raise RuntimeError("Could not locate the 32-bit Sims process.")
        self.base = struct.unpack("<I", self.read(pep.value + 8, 4))[0]

    def read(self, address, size):
        buffer = c.create_string_buffer(size)
        count = c.c_size_t()
        if not self.kernel.ReadProcessMemory(
            self.handle, c.c_void_p(address), buffer, c.c_size_t(size), c.byref(count)
        ) or count.value != size:
            raise c.WinError(c.get_last_error())
        return buffer.raw

    def write_code(self, address, data, final_protection=None):
        previous = w.DWORD()
        if not self.kernel.VirtualProtectEx(
            self.handle, address, len(data), 0x40, c.byref(previous)
        ):
            raise c.WinError(c.get_last_error())
        try:
            written = c.c_size_t()
            if not self.kernel.WriteProcessMemory(
                self.handle, c.c_void_p(address), data, c.c_size_t(len(data)), c.byref(written)
            ) or written.value != len(data):
                raise c.WinError(c.get_last_error())
        finally:
            if not self.kernel.VirtualProtectEx(
                self.handle, address, len(data), final_protection or previous.value,
                c.byref(previous),
            ):
                raise c.WinError(c.get_last_error())
        if not self.kernel.FlushInstructionCache(
            self.handle, c.c_void_p(address), c.c_size_t(len(data))
        ):
            raise c.WinError(c.get_last_error())

    def apply(self, *, test=None):
        target = self.base + MOVE_IN_OCCUPIED
        expected = original_branch(self.base)
        deadline = time.monotonic() + 15
        while self.read(target, len(expected)) != expected:
            if self.process.poll() is not None or time.monotonic() >= deadline:
                raise RuntimeError("The game's occupied-lot handler did not match this release.")
            time.sleep(0.05)
        payload = self.kernel.VirtualAllocEx(self.handle, None, 4096, 0x3000, 0x04)
        if not payload:
            raise c.WinError(c.get_last_error())
        data, branch, entry = build_patch(self.base, payload, test=test)
        if len(data) > 4096:
            raise RuntimeError("Merge code exceeds the allocated page.")
        self.write_code(payload, data, final_protection=0x20)
        if test is None:
            self.write_code(target, branch)
        return entry


def launch(executable, startup=None):
    if sha256(executable.read_bytes()).hexdigest() != GAME_HASH:
        raise ValueError("This mod requires Steam Sims.exe from build 17905164.")
    return subprocess.Popen(
        [str(executable), "-w", "-skip_intro"],
        cwd=executable.parent,
        env=dict(os.environ, SteamAppId="3314060", SteamGameId="3314060"),
        startupinfo=startup,
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sims_exe", type=Path, help="Full path to the Steam Sims.exe")
    args = parser.parse_args()
    if os.name != "nt" or c.sizeof(c.c_void_p) != 8:
        parser.exit(1, "The move-in launcher requires 64-bit Python on Windows.\n")
    process = None
    try:
        import keystone

        running = subprocess.check_output(
            ["tasklist", "/FI", "IMAGENAME eq Sims.exe", "/FO", "CSV", "/NH"],
            creationflags=subprocess.CREATE_NO_WINDOW,
        )
        if any(line.lower().startswith(b'"sims.exe",') for line in running.splitlines()):
            raise RuntimeError("Close The Sims before opening the move-in launcher.")
        executable = args.sims_exe.resolve(strict=True)
        if ((executable.parent / "winmm.dll").is_file() and
                (executable.parent / "mods" / "neighborhood_move_in_steam.dll").is_file()):
            raise RuntimeError("Neighborhood Move-In is installed. Start The Sims from Steam.")
        process = launch(executable)
        GameProcess(process).apply()
    except ImportError:
        parser.exit(1, "The launcher needs keystone-engine. See README.md for setup.\n")
    except (OSError, RuntimeError, ValueError, subprocess.CalledProcessError) as error:
        if process is not None and process.poll() is None:
            process.terminate()
            process.wait(timeout=5)
        parser.exit(1, f"{error}\n")
    print("Household merging is enabled for this launch.")


if __name__ == "__main__":
    main()
