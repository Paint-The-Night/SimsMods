"""Build Household Move-In from Simlogical's published Move-in Fern IFF."""

import argparse
from dataclasses import dataclass
from hashlib import sha256
from pathlib import Path
from struct import pack, pack_into, unpack_from
from zipfile import ZipFile


SOURCE_HASH = "eac42ea7045a56c3e2f6ca3a97f8c3ebb5ad149cf70353f38d0a7a8f16278004"
OBJECT_GUID = 0xA19D46C7
TRUE, FALSE, ERROR = 254, 255, 253
ACTION, MENU, CANDIDATE, CAPACITY = 5600, 5611, 5612, 5620
LITERAL, PARAM, STACK, NEIGHBOR, LOCAL, FAMILY = 7, 9, 10, 24, 25, 32
GLOBAL = 6
SET, EQUAL, LESS, GREATER, ADD = 5, 2, 1, 0, 3
NEXT_NEIGHBOR = bytes.fromhex("00000000850a0000")


@dataclass
class Chunk:
    kind: bytes
    id: int
    flags: int
    label: bytes
    data: bytes


def read_chunks(data):
    offset = 64
    while offset < len(data):
        kind, size, chunk_id, flags = unpack_from(">4sIHH", data, offset)
        if size < 76 or offset + size > len(data):
            raise ValueError(f"Invalid IFF chunk at {offset}")
        yield Chunk(kind, chunk_id, flags, data[offset + 12:offset + 76],
                    data[offset + 76:offset + size])
        offset += size


def write_chunk(chunk):
    return (pack(">4sIHH", chunk.kind, 76 + len(chunk.data), chunk.id, chunk.flags)
            + chunk.label.ljust(64, b"\0") + chunk.data)


def write_iff(header, chunks):
    # Resource-map entries index the offsets of the preceding chunks.
    body = bytearray()
    entries = {}
    for chunk in chunks:
        name = chunk.label.split(b"\0", 1)[0] + b"\0"
        name += b"\0" * (len(name) % 2)
        entry = pack("<IHH", 64 + len(body), chunk.id, chunk.flags) + name
        entries.setdefault(chunk.kind, []).append(entry)
        body += write_chunk(chunk)
    index = b"".join(kind[::-1] + pack("<I", len(group)) + b"".join(group)
                     for kind, group in entries.items())
    table = pack("<II4sII", 0, 0, b"pmsr", 96 + len(index), len(entries)) + index
    return (header[:60] + pack(">I", 64 + len(body)) + body
            + write_chunk(Chunk(b"rsmp", 0, 0, b"", table)))


def instruction(opcode, yes, no, operands):
    return pack("<HBB8s", opcode, yes, no, operands)


def expression(left, op, right, yes, no=ERROR):
    left_scope, left_field = left
    right_scope, right_field = right
    return instruction(2, yes, no, pack("<HhBBBB", left_field, right_field,
                                       1, op, left_scope, right_scope))


def call(tree, yes, no, args=(-1, -1, -1, -1)):
    return instruction(tree, yes, no, pack("<hhhh", *args))


def behavior(tree, name, code, *, args=0, locals_=0, version=0):
    for ins in code:
        if any(pointer >= len(code) and pointer not in (TRUE, FALSE, ERROR)
               for pointer in ins[2:4]):
            raise ValueError(f"Invalid branch in {name!r}")
    header = pack("<HHBBHHH", 0x8002, len(code), 0, args, locals_, version, 0)
    return Chunk(b"BHAV", tree, 0x10, name, header + b"".join(code))


def strings(*values):
    return pack("<HH", 0xFFFE, len(values)) + b"".join(
        value.encode("ascii") + b"\0\0" for value in values
    )


def build(source):
    if sha256(source).hexdigest() != SOURCE_HASH:
        raise ValueError("Expected ijmoveplant.iff from Simlogical's ijmoveplant1.zip")
    chunks = [chunk for chunk in read_chunks(source)
              if chunk.kind not in (b"STR#", b"rsmp")
              and (chunk.kind != b"BHAV" or chunk.id in (4110, 4119))]
    by_key = {(c.kind, c.id): c for c in chunks}
    definition = by_key[b"OBJD", 16809]
    data = bytearray(definition.data)
    pack_into("<I", data, 28, OBJECT_GUID)
    # Buy Mode > Decorative > Plants (keep the source object's catalog category).
    definition.data = bytes(data)
    definition.label = b"Household Move-In"
    by_key[b"CTSS", 2003].data = strings(
        "Household Move-In",
        "Choose a Sim from the Family Bin and bring them into this household. "
        "Up to eight household members.",
    )
    # The original compressed TTAB exposes one interaction at string index 2.
    by_key[b"TTAs", 130].data = strings("", "", "Move in from Family Bin")
    # Primitive 50 selects the fourth string using a one-based index.
    chunks.append(Chunk(b"STR#", 301, 0x10, b"Move-in pie menu", strings(
        "", "", "", "Move in $Family.../$Neighbor",
    )))
    operation_stack = (STACK, 0)
    zero = (LITERAL, 0)
    active_family = (GLOBAL, 9)
    neighbor_family = (FAMILY, 61)
    chunks.extend((
        behavior(CANDIDATE, b"Unhoused playable Sim?", [
            expression(active_family, GREATER, zero, 1, FALSE),
            expression(neighbor_family, GREATER, zero, 2, FALSE),
            expression(neighbor_family, LESS, (LITERAL, 2000), 3, FALSE),
            expression(neighbor_family, EQUAL, active_family, FALSE, 4),
            expression((NEIGHBOR, 6), EQUAL, zero, 5, FALSE),
            expression((NEIGHBOR, 0), EQUAL, zero, TRUE, FALSE),
        ]),
        behavior(CAPACITY, b"Household has room?", [
            expression((LOCAL, 0), SET, zero, 1),
            expression(operation_stack, SET, zero, 2),
            instruction(31, 3, TRUE, NEXT_NEIGHBOR),
            expression(neighbor_family, EQUAL, active_family, 4, 2),
            expression((LOCAL, 0), ADD, (LITERAL, 1), 5),
            expression((LOCAL, 0), LESS, (LITERAL, 8), 2, FALSE),
        ], locals_=1),
        behavior(MENU, b"List Sims from the Family Bin", [
            call(CAPACITY, 1, FALSE),
            expression((LOCAL, 0), SET, zero, 2),
            expression(operation_stack, SET, zero, 3),
            instruction(31, 4, 7, NEXT_NEIGHBOR),
            call(CANDIDATE, 5, 3),
            instruction(50, 6, ERROR, bytes.fromhex("2d01000004000000")),
            expression((LOCAL, 0), ADD, (LITERAL, 1), 3),
            expression((LOCAL, 0), GREATER, zero, TRUE, FALSE),
        ], locals_=1, version=1),
        behavior(ACTION, b"Move Sim in", [
            expression((PARAM, 0), GREATER, zero, 1, FALSE),
            call(CAPACITY, 2, FALSE),
            expression(operation_stack, SET, (PARAM, 0), 3),
            call(CANDIDATE, 4, FALSE),
            instruction(1, 5, FALSE, b"\x04"),
            expression((NEIGHBOR, 0), EQUAL, zero, 6, TRUE),
            call(307, TRUE, ERROR, (1, 0, 0, 0)),
        ], args=1, locals_=2),
    ))
    return write_iff(source[:64], chunks)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="ijmoveplant1.zip or ijmoveplant.iff")
    parser.add_argument("output", type=Path, nargs="?", default=Path("HouseholdMoveIn.iff"))
    options = parser.parse_args()
    if options.source.suffix.lower() == ".zip":
        with ZipFile(options.source) as archive:
            original = archive.read("ijmoveplant.iff")
    else:
        original = options.source.read_bytes()
    options.output.write_bytes(build(original))
