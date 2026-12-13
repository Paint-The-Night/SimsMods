"""Build the Steam plugin for SimReMods' SimsModLoader."""

import argparse
from pathlib import Path
import struct
import subprocess
import tempfile

from capstone import Cs, CS_ARCH_X86, CS_MODE_32
from launch_map_move_in import MOVE_IN_OCCUPIED, build_patch, original_branch


GAME_BASE = 0x00400000
PAYLOAD_BASE = 0x01000000
DELTA = 0x01131527
UINT32_MASK = 0xFFFFFFFF


def payload():
    default, _, entry = build_patch(GAME_BASE, PAYLOAD_BASE)
    game_shift, _, _ = build_patch(GAME_BASE + DELTA, PAYLOAD_BASE)
    payload_shift, _, _ = build_patch(GAME_BASE, PAYLOAD_BASE + DELTA)
    if len({len(default), len(game_shift), len(payload_shift)}) != 1:
        raise ValueError("The payload layout changed after relocating.")
    disassembler = Cs(CS_ARCH_X86, CS_MODE_32)
    disassembler.detail = True
    relocations = []
    for instruction in disassembler.disasm(default[entry - PAYLOAD_BASE:], entry):
        encoding = instruction.encoding
        for offset, size in ((encoding.imm_offset, encoding.imm_size),
                             (encoding.disp_offset, encoding.disp_size)):
            if size != 4:
                continue
            offset += instruction.address - PAYLOAD_BASE
            before, = struct.unpack_from("<I", default, offset)
            factors = []
            for shifted in (game_shift, payload_shift):
                after, = struct.unpack_from("<I", shifted, offset)
                difference = (after - before) & UINT32_MASK
                factors.append({0: 0, DELTA: 1, (-DELTA) & UINT32_MASK: -1}[difference])
            if any(factors):
                relocations.append((offset, *factors))

    for game_shift, payload_shift in ((DELTA, 0), (0, DELTA), (0x2A10000, 0xBB0000),
                                      (0xAC0000, -0xB10000)):
        fixed = bytearray(default)
        for offset, game_factor, payload_factor in relocations:
            address, = struct.unpack_from("<I", default, offset)
            address += game_factor * game_shift + payload_factor * payload_shift
            struct.pack_into("<I", fixed, offset, address & UINT32_MASK)
        expected, _, _ = build_patch(GAME_BASE + game_shift, PAYLOAD_BASE + payload_shift)
        if fixed != expected:
            raise ValueError("The native payload does not reproduce the launcher code.")
    return default, entry - PAYLOAD_BASE, relocations


def byte_array(name, data):
    lines = [", ".join(f"0x{value:02x}" for value in data[i:i + 16])
             for i in range(0, len(data), 16)]
    return f"const unsigned char {name}[] = {{\n    " + ",\n    ".join(lines) + "\n};"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("loader_repo", type=Path, help="Checkout of SimReMods/SimsModLoader")
    parser.add_argument("--zig", default="zig", help="Path to zig.exe")
    args = parser.parse_args()
    root = Path(__file__).resolve().parent
    code, entry, relocations = payload()
    output = root / "neighborhood_move_in_steam.dll"
    with tempfile.TemporaryDirectory(prefix="sims-move-in-build-") as work_dir:
        header = Path(work_dir) / "move_in_payload.h"
        fixups = ",\n".join(f"    {{{offset}, {game}, {payload}}}"
                            for offset, game, payload in relocations)
        header.write_text("\n".join([
            f"const unsigned kAssemblyGameBase = {GAME_BASE:#x};",
            f"const unsigned kAssemblyPayloadBase = {PAYLOAD_BASE:#x};",
            f"const unsigned kBranchRva = {MOVE_IN_OCCUPIED:#x};",
            f"const unsigned kPayloadEntry = {entry};",
            byte_array("kExpectedBranch", original_branch(GAME_BASE)),
            "const unsigned kBranchGameRelocations[] = {4, 10};",
            byte_array("kPayload", code),
            "const struct { unsigned offset; int game; int payload; } kPayloadRelocations[] = {",
            fixups,
            "};",
        ]) + "\n", encoding="ascii")
        subprocess.run([
            args.zig, "c++", "-target", "x86-windows-gnu", "-O2", "-shared",
            "-fno-exceptions", "-fno-rtti", "-I", str(args.loader_repo.resolve() / "include"),
            "-I", work_dir, str(root / "neighborhood_move_in.cpp"), "-o", str(output),
        ], check=True, cwd=work_dir)
    print(output)


if __name__ == "__main__":
    main()
