#!/usr/bin/env python3
"""Servo Auto-Clean v1.2 patcher for The Sims (Livin' Large expansion).

Builds the mod from YOUR OWN game files: it reads RobotDock.iff and Robot.iff out of
ExpansionPack\\ExpansionPack.far, patches their SimAntics scripts and writes the two patched files
next to the archive, where the game loads them in place of the packed originals.

  python servo_autoclean_patcher.py                    install (default Steam path)
  python servo_autoclean_patcher.py "D:\\Games\\The Sims Legacy Collection"
  python servo_autoclean_patcher.py --out some_folder  just build the files, don't install
  python servo_autoclean_patcher.py --uninstall        remove the two files again

Close the game first. Needs Python 3.8+ and nothing else.
"""
import os, struct, sys

DEFAULT_GAME = r'C:\Program Files (x86)\Steam\steamapps\common\The Sims Legacy Collection'
ERR, TRUE, FALSE = 253, 254, 255
OPN = {'>': 0, '<': 1, '==': 2, ':=': 5}
SC = {'stackAttr': 1, 'stackObj': 4, 'lit': 7, 'temp': 8, 'stackObjID': 10}
NOARGS = (-1, -1, -1, -1)
COOLDOWN = 1800

# ---------------------------------------------------------------- FAR / IFF / BHAV ----
def far_entries(path):
    d = open(path, 'rb').read()
    if d[:8] != b'FAR!byAZ':
        raise SystemExit('Not a FAR archive: ' + path)
    mo, = struct.unpack_from('<I', d, 12)
    n, = struct.unpack_from('<I', d, mo); p = mo + 4; out = {}
    for _ in range(n):
        s1, s2, off, nl = struct.unpack_from('<IIII', d, p); p += 16
        out[d[p:p + nl].decode('latin1')] = d[off:off + s1]; p += nl
    return out

class Chunk:
    def __init__(s, type, id, flags, label, data):
        s.type, s.id, s.flags, s.label, s.data = type, id, flags, label, data

def read_iff(data):
    p, chunks = 64, []
    while p + 76 <= len(data):
        size, cid, flags = struct.unpack_from('>IHH', data, p + 4)
        chunks.append(Chunk(data[p:p + 4].decode('latin1'), cid, flags, data[p + 12:p + 76], data[p + 76:p + size]))
        p += size
    return data[:64], chunks

def write_iff(header, chunks):
    out, offs = bytearray(header), {}
    for c in chunks:
        offs[id(c)] = len(out)
        out += c.type.encode('latin1') + struct.pack('>IHH', len(c.data) + 76, c.id, c.flags) + c.label + c.data
    return bytes(out), offs

def rsmp_types(data):
    n, = struct.unpack_from('<I', data, 16); p = 20; out = []
    for _ in range(n):
        out.append(data[p:p + 4][::-1].decode('latin1')); cnt, = struct.unpack_from('<I', data, p + 4); p += 8
        for _ in range(cnt):
            p += 8; e = data.index(b'\0', p) + 1
            p = e + (e - p) % 2
    return out

def build_rsmp(chunks, order, offs):
    groups = {}
    for c in chunks:
        if c.type != 'rsmp': groups.setdefault(c.type, []).append(c)
    order = [t for t in order if t in groups] + [t for t in groups if t not in order]
    body = bytearray()
    for t in order:
        body += t[::-1].encode('latin1') + struct.pack('<I', len(groups[t]))
        for c in groups[t]:
            name = c.label.split(b'\0')[0] + b'\0'
            if len(name) % 2: name += b'\0'
            body += struct.pack('<IHH', offs.get(id(c), 0), c.id, c.flags) + name
    return struct.pack('<II', 0, 0) + b'pmsr' + struct.pack('<II', 96 + len(body), len(order)) + bytes(body)

def save_iff(header, chunks):
    rs = [c for c in chunks if c.type == 'rsmp'][0]
    order = rsmp_types(rs.data)
    rs.data = build_rsmp(chunks, order, {})
    for _ in range(4):
        _, offs = write_iff(header, chunks)
        rs.data = build_rsmp(chunks, order, offs)
    out, _ = write_iff(header, chunks)
    return out

def parse_bhav(data):
    sig, = struct.unpack_from('<H', data, 0)
    if sig != 0x8002:
        raise SystemExit('Unexpected script format - is this an unmodified Livin\' Large install?')
    count, = struct.unpack_from('<H', data, 2)
    ins = [list(struct.unpack_from('<HBB', data, 12 + i * 12)) + [bytearray(data[16 + i * 12:24 + i * 12])]
           for i in range(count)]
    return {'head': data[:12], 'ins': ins, 'tail': data[12 + 12 * count:]}

def build_bhav(h):
    head = bytearray(h['head']); struct.pack_into('<H', head, 2, len(h['ins']))
    return bytes(head) + b''.join(struct.pack('<HBB', op, t, f) + bytes(o) for op, t, f, o in h['ins']) + h['tail']

def expr(ls, ld, op, rs, rd, t, f):
    return [2, t, f, bytearray(struct.pack('<HhBBBB', ld, rd, 0, OPN[op], SC[ls], SC[rs]))]

def call(bhav, args, t, f):
    return [bhav, t, f, bytearray(struct.pack('<hhhh', *args))]

def label(c): return c.label.split(b'\0')[0].decode('latin1')

def new_bhav(chunks, cid, name, template, ins):
    h = {'head': template.data[:12], 'ins': ins, 'tail': b''}
    c = Chunk('BHAV', cid, template.flags, name.encode('latin1').ljust(64, b'\0'), build_bhav(h))
    chunks.insert(max(i for i, x in enumerate(chunks) if x.type == 'BHAV') + 1, c)

def check(cond, what):
    if not cond:
        raise SystemExit('Unexpected original script (%s). Is the file already modded by something else?' % what)


# TTAB v9 uses signed, variable-width fields even for unsigned values.
SHORT_WIDTHS = (5, 8, 13, 16)
LONG_WIDTHS = (6, 11, 21, 32)
AUTO_MODE_ACTION = 4121
AUTO_MODE_INDEX = 4


def insert_auto_mode_interaction(data):
    count, version, compression = struct.unpack_from('<HHB', data)
    check((count, version, compression) == (4, 9, 1), 'dock interaction table')
    fields = ''.join(f'{value:08b}' for value in data[5:])
    pos = 0

    def read(widths):
        nonlocal pos
        if fields[pos] == '0':
            pos += 1
            return 0
        width = widths[int(fields[pos + 1:pos + 3], 2)]
        pos += 3
        value = int(fields[pos:pos + width], 2)
        pos += width
        return value - (1 << width) if value & (1 << (width - 1)) else value

    indexes = []
    for row in range(count):
        action = read(SHORT_WIDTHS)
        guard = read(SHORT_WIDTHS)
        rest_start = pos
        motive_count = read(LONG_WIDTHS)
        read(LONG_WIDTHS)  # flags
        index_start = pos
        indexes.append(read(LONG_WIDTHS))
        index_end = pos
        for _ in range(4):  # attenuation code/value, autonomy threshold, join index
            read(LONG_WIDTHS)
        for _ in range(motive_count * 3):
            read(SHORT_WIDTHS)
        if row == 0:
            check((action, guard, indexes[0]) == (4097, 4098, 0), 'dock Turn On row')
            # Clone the original permission, guard and autonomy settings.
            action_bits = '111' + f'{AUTO_MODE_ACTION:016b}'
            guard_bits = '111' + f'{guard:016b}'
            index_bits = '100' + f'{AUTO_MODE_INDEX:06b}'
            auto_mode = (action_bits + guard_bits + fields[rest_start:index_start]
                         + index_bits + fields[index_end:pos])

    check(indexes == list(range(AUTO_MODE_INDEX)) and '1' not in fields[pos:], 'dock TTAB rows')
    expanded = fields[:pos] + auto_mode
    expanded += '0' * (-len(expanded) % 8)
    return struct.pack('<HHB', count + 1, version, compression) + bytes(
        int(expanded[i:i + 8], 2) for i in range(0, len(expanded), 8)
    )


def update_menu_labels(data):
    code, count = struct.unpack_from('<hH', data)
    check(code == -3, 'dock pie-menu strings format')
    languages = {}
    pos = 4
    for _ in range(count):
        language = data[pos]
        end = data.index(b'\0', pos + 1)
        note_end = data.index(b'\0', end + 1)
        languages.setdefault(language, []).append((data[pos + 1:end], data[end + 1:note_end]))
        pos = note_end + 1
    check(languages.get(1, [(None, None)])[0][0] == b'Turn On'
          and all(len(rows) == AUTO_MODE_INDEX for rows in languages.values()), 'dock pie-menu labels')
    tail = data[pos:]
    rows = bytearray()
    for language, entries in languages.items():
        entries[0] = (b'Clean Once', entries[0][1])
        entries.append((b'Auto Mode', b''))
        for title, note in entries:
            rows += bytes([language]) + title + b'\0' + note + b'\0'
    return struct.pack('<hH', code, count + len(languages)) + rows + tail


# ------------------------------------------------------------------ charging chamber ----
def patch_dock(raw):
    header, chunks = read_iff(raw)
    bh = {c.id: c for c in chunks if c.type == 'BHAV'}
    check(4120 not in bh and AUTO_MODE_ACTION not in bh and label(bh[4096]) == 'main', 'dock main')
    new_bhav(chunks, 4120, 'auto - anything to clean?', bh[4100], [
        expr('stackObjID', 0, ':=', 'lit', 0, 1, ERR),
        [31, 2, FALSE, bytearray.fromhex('00000000800a0000')],       # every object on the lot
        call(303, NOARGS, 3, 1),                                      # global Clean test
        expr('stackObj', 25, '>', 'lit', 0, 1, TRUE),                 # skip locked-out objects
    ])
    mn = parse_bhav(bh[4096].data)
    check([i[0] for i in mn['ins']] == [2, 2, 280, 2, 280, 4106, 280, 18, 4116, 4112], 'dock main body')
    mn['ins'][2][1] = 10
    mn['ins'] += [
        expr('stackAttr', 10, '==', 'lit', 0, 15, 5),                 # 10 auto mode on?
        expr('stackObj', 15, '==', 'lit', 0, 12, 5),                  # 11 not broken?
        call(4120, NOARGS, 13, 5),                                    # 12 anything look dirty?
        expr('stackAttr', 11, ':=', 'lit', 1, 14, ERR),               # 13 mark as probe
        call(4110, NOARGS, 5, 5),                                     # 14 launch robot
        expr('stackAttr', 11, '==', 'lit', 2, 16, 11),                # 15 last probe empty?
        expr('stackAttr', 11, ':=', 'lit', 0, 17, ERR),               # 16
        call(280, (COOLDOWN, 0, 0, 0), 5, ERR),                       # 17 cool down
    ]
    bh[4096].data = build_bhav(mn)
    on = parse_bhav(bh[4097].data)
    check(on['ins'][0][0] == 27 and on['ins'][0][1] == 4 and len(on['ins']) == 7, 'Turn On')
    route = [27, 1, FALSE, on['ins'][0][3]]
    new_bhav(chunks, AUTO_MODE_ACTION, 'Interaction - Auto Mode', bh[4097], [
        route,
        expr('stackObj', 15, '==', 'lit', 0, 2, FALSE),
        expr('stackAttr', 10, ':=', 'lit', 0, 3, ERR),
        call(4109, (0, 0, 0, 0), 4, ERR),
        [49, TRUE, ERR, bytearray(8)],  # wake the dock if it is waiting to check for a mess
    ])
    # A pending auto launch can win the race while the Sim walks to the controls.
    # In that case let the current cycle finish with auto mode switched off.
    on['ins'][0][1] = 7
    on['ins'][4][1] = TRUE
    on['ins'] += [
        expr('stackObj', 15, '==', 'lit', 0, 8, FALSE),
        expr('stackAttr', 10, ':=', 'lit', 1, 9, ERR),
        expr('stackAttr', 11, ':=', 'lit', 0, 5, ERR),
    ]
    # Find the existing robot before clearing a probe that may still be in flight.
    on['ins'][8][1] = 4
    on['ins'][4][2] = 9
    bh[4097].data = build_bhav(on)
    bh[4097].label = b'Interaction - Clean Once'.ljust(64, b'\0')
    off = parse_bhav(bh[4099].data)
    check(off['ins'][0][1] == 6 and off['ins'][6][0] == 4112 and off['ins'][6][2] == FALSE, 'Turn Off')
    off['ins'][0][1] = 7; off['ins'][6][2] = 8
    off['ins'] += [expr('stackAttr', 10, ':=', 'lit', 1, 6, ERR), call(4109, (0, 0, 0, 0), TRUE, ERR)]
    bh[4099].data = build_bhav(off)
    tt = parse_bhav(bh[4100].data)
    check(len(tt['ins']) == 1, 'Turn Off TEST')
    tt['ins'][0][2] = 1
    tt['ins'].append(expr('stackAttr', 10, '==', 'lit', 0, TRUE, FALSE))
    bh[4100].data = build_bhav(tt)
    by_type = {c.type: c for c in chunks if c.id == 129}
    by_type['TTAB'].data = insert_auto_mode_interaction(by_type['TTAB'].data)
    by_type['TTAs'].data = update_menu_labels(by_type['TTAs'].data)
    return save_iff(header, chunks)

# ------------------------------------------------------------------------- Servo ----
def patch_robot(raw):
    header, chunks = read_iff(raw)
    bh = {c.id: c for c in chunks if c.type == 'BHAV'}
    check(4140 not in bh and label(bh[4124]) == 'clean test', 'robot clean test')
    notify = parse_bhav(bh[4109].data)['ins'][31]
    check(notify[0] == 49, 'robot get in')
    new_bhav(chunks, 4140, 'auto - probe for work', bh[4123], [
        call(4110, NOARGS, 1, TRUE),                                  # 0 find my dock
        expr('stackObjID', 0, ':=', 'temp', 0, 2, ERR),               # 1
        expr('stackAttr', 11, '==', 'lit', 1, 3, TRUE),               # 2 auto probe?
        expr('stackAttr', 11, ':=', 'lit', 0, 4, ERR),                # 3
        call(4124, NOARGS, 10, 5),                                    # 4 Servo's own clean test
        expr('stackAttr', 2, ':=', 'lit', 0, 6, ERR),                 # 5 nothing: dock off
        expr('stackAttr', 9, ':=', 'lit', 0, 7, ERR),                 # 6
        expr('stackAttr', 11, ':=', 'lit', 2, 8, ERR),                # 7 dock cool-down
        call(4139, NOARGS, 9, 9),                                     # 8 unlink from dock
        [49, FALSE, ERR, bytearray(notify[3])],                       # 9 wake dock, vanish
        expr('stackAttr', 2, ':=', 'lit', 1, 11, ERR),                # 10 work: dock on
        [49, TRUE, ERR, bytearray(notify[3])],                        # 11 wake dock, come out
    ])
    mn = parse_bhav(bh[4096].data)
    check([i[0] for i in mn['ins']] == [2, 4099, 18, 280, 280, 4109, 4121, 4135], 'robot Main')
    mn['ins'][7][1] = 8
    mn['ins'].append(call(4140, NOARGS, 1, 2))
    bh[4096].data = build_bhav(mn)
    return save_iff(header, chunks)

# -------------------------------------------------------------------------- main ----
def main(argv):
    args = [a for a in argv if not a.startswith('--')]
    out_dir = None
    if '--out' in argv:
        i = argv.index('--out'); out_dir = argv[i + 1]; args.remove(out_dir)
    game = args[0] if args else DEFAULT_GAME
    xp = os.path.join(game, 'ExpansionPack')
    far = os.path.join(xp, 'ExpansionPack.far')
    if '--uninstall' in argv:
        for f in ('RobotDock.iff', 'Robot.iff'):
            p = os.path.join(xp, f)
            if os.path.exists(p): os.remove(p); print('removed', p)
        return
    if not os.path.exists(far):
        raise SystemExit("Can't find %s\nPass your game folder, e.g.  python %s \"D:\\Games\\The Sims\""
                         % (far, os.path.basename(sys.argv[0])))
    files = far_entries(far)
    built = {'RobotDock.iff': patch_dock(files['RobotDock.iff']), 'Robot.iff': patch_robot(files['Robot.iff'])}
    dest = out_dir or xp
    os.makedirs(dest, exist_ok=True)
    for name, data in built.items():
        p = os.path.join(dest, name)
        try:
            open(p, 'wb').write(data)
        except PermissionError:
            raise SystemExit("Couldn't write %s - close The Sims (and run as administrator if needed)." % p)
        print('wrote', p, len(data), 'bytes')
    print('Servo Auto-Clean v1.2 ready. Start the game and enjoy a tidy house!')

if __name__ == '__main__':
    main(sys.argv[1:])
