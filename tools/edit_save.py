#!/usr/bin/env python3
"""tools/edit_save.py: changes to a COPY of a saved game (.pty), to make
test setups that playing would take hours to reach (docs/PORTING.md,
phase 8: training, the vault of a city).

    python3 tools/edit_save.py IN.pty OUT.pty [EDIT ...]
    python3 tools/edit_save.py IN.pty            (prints the members)

EDIT is one of:
    vNNN=V           ECL variable $NNN (hex, as in tools/ecldis.py and
                     docs/STRUCTURES.md: GameVars + $NNN) set to the byte V
    pos=X,Y,F        position of the party (PartyX, PartyY, PartyFacing
                     0..7: 0 north, 2 east, 4 south, 6 west)
    mK.FIELD=V       a field of the Player record of member K (0 first),
                     named as in tools/structs.json (scalar fields only;
                     FIELD[i] for an element of an array)

Values are decimal or 0x hex.  The layout is the one tools/check_records.py
reads: the ECL variables from GameVars+1, the position, the modes, the wall
set and slot, the number of members, then each member (the Player record,
its items, its effects).  The files of the game are licensed: keep the
edited copies out of the repository.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_records as cr          # noqa: E402  (layout and structs.json)

POSITION = cr.GAMEVARS_SAVED        # PartyX, PartyY, PartyFacing
MEMBERS = POSITION + 6 + 2 + 4      # number of members (word)
PLAYER = cr.STRUCTS['Player']['size']
EFFECT = cr.STRUCTS['Effect']['size']


def member_offsets(d):
    """offset of the Player record of every member"""
    pos = MEMBERS + 2
    out = []
    for _ in range(struct.unpack('>h', d[MEMBERS:MEMBERS + 2])[0]):
        out.append(pos)
        effects = struct.unpack('>I', d[pos + 4:pos + 8])[0]
        items = struct.unpack('>I', d[pos + 8:pos + 12])[0]
        pos += PLAYER
        for _ in range(items):
            kind, quantity = d[pos], d[pos + 12]
            pos += cr.ITEM_DISK_SIZE
            if kind == cr.IT_BUNDLE:
                pos += cr.ITEM_DISK_SIZE * quantity
        while effects:
            effects = struct.unpack('>I', d[pos + 6:pos + 10])[0]
            pos += EFFECT
    return out


def player_field(name):
    """(offset, size) of a Player field, name or name[i]"""
    index = 0
    if name.endswith(']'):
        name, index = name[:-1].split('[')
        index = int(index)
    for off, size, count, fname, ptr in cr.fields('Player'):
        if fname == name and not ptr and index < count:
            return off + index * size, size
    sys.exit('edit_save: no field %s in Player' % name)


def show(d):
    for k, off in enumerate(member_offsets(d)):
        rec = d[off:off + PLAYER]
        name_off, _ = player_field('name')
        race_off, _ = player_field('race')
        exp_off, exp_size = player_field('experience')
        lv_off, _ = player_field('level')
        fo_off, _ = player_field('level_former')
        name = bytes(rec[name_off:name_off + 16]).split(b'\0')[0].decode('latin-1')
        print('m%d %-16s race %d exp %d levels %s former %s' % (
            k, name, rec[race_off], int.from_bytes(rec[exp_off:exp_off + exp_size], 'big'),
            list(rec[lv_off:lv_off + 7]), list(rec[fo_off:fo_off + 7])))


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    d = bytearray(open(sys.argv[1], 'rb').read())
    if len(sys.argv) == 2:
        show(d)
        return
    members = member_offsets(d)
    for edit in sys.argv[3:]:
        key, value = edit.split('=', 1)
        if key.startswith('v'):
            d[int(key[1:], 16) - 1] = int(value, 0) & 0xff
        elif key == 'pos':
            d[POSITION:POSITION + 3] = bytes(int(a, 0) & 0xff for a in value.split(','))
        elif key.startswith('m') and '.' in key:
            k, name = key[1:].split('.', 1)
            off, size = player_field(name)
            base = members[int(k)] + off
            d[base:base + size] = (int(value, 0) & ((1 << 8 * size) - 1)).to_bytes(size, 'big')
        else:
            sys.exit('edit_save: what is %s?' % edit)
    open(sys.argv[2], 'wb').write(d)


if __name__ == '__main__':
    main()
