#!/usr/bin/env python3
"""Read a Windows 9x registry hive (CREG format: SYSTEM.DAT, USER.DAT) without Windows.

    python3 creg.py <hive> [filter ...]    print "Key\\Path | name = data", keys whose
                                           path contains any filter (case-insensitive)

As a module: read(path) -> {key path: {value name: (type, bytes)}}, key paths
without a root name (SYSTEM.DAT holds HKLM, USER.DAT holds HKU).
"""
import struct
import sys


def read(path):
    data = open(path, 'rb').read()
    if data[:4] != b'CREG':
        raise ValueError(f'{path}: not a CREG hive')
    rgdb_off = struct.unpack_from('<I', data, 8)[0]
    nblocks = struct.unpack_from('<H', data, 16)[0]
    rgkn = 0x20
    if data[rgkn:rgkn + 4] != b'RGKN':
        raise ValueError(f'{path}: no RGKN block')
    root = struct.unpack_from('<I', data, rgkn + 8)[0]

    # RGDB blocks hold each key's name and values, found by (block, id).
    records = {}
    pos = rgdb_off
    for _ in range(nblocks):
        if data[pos:pos + 4] != b'RGDB':
            raise ValueError(f'{path}: bad RGDB block at {pos:#x}')
        end = pos + struct.unpack_from('<I', data, pos + 4)[0]
        r = pos + 0x20
        while r + 0x14 <= end:
            rsize, kid, bnum, used, nlen, nval = struct.unpack_from('<IHHIHH', data, r)
            if rsize == 0:
                break
            if kid != 0xFFFF and used >= 0x14:
                name = data[r + 0x14:r + 0x14 + nlen].decode('cp1252', 'replace')
                v = r + 0x14 + nlen
                vals = {}
                for _ in range(nval):
                    vtype, _unk, vnl, vdl = struct.unpack_from('<IIHH', data, v)
                    vname = data[v + 12:v + 12 + vnl].decode('cp1252', 'replace')
                    vals[vname] = (vtype, data[v + 12 + vnl:v + 12 + vnl + vdl])
                    v += 12 + vnl + vdl
                records[(bnum, kid)] = (name, vals)
            r += rsize
        pos = end

    # The RGKN tree links keys: parent, first child, next sibling.
    keys = {}
    seen = set()

    def walk(rel, prefix, depth):
        while rel != 0xFFFFFFFF and rel not in seen and depth < 64:
            seen.add(rel)
            _, _, _, _parent, child, nxt, kid, bnum = struct.unpack_from('<IIIIIIHH', data, rgkn + rel)
            name, vals = records.get((bnum, kid), ('', {}))
            p = f'{prefix}\\{name}' if prefix else name
            keys[p] = vals
            walk(child, p, depth + 1)
            rel = nxt

    walk(root, '', 0)
    return keys


def value(keys, key, name):
    """A value's data, decoded: REG_SZ -> str, REG_DWORD -> int, else bytes; None if absent."""
    for k, vals in keys.items():
        if k.lower() == key.lower():
            for n, (t, d) in vals.items():
                if n.lower() == name.lower():
                    if t == 1:
                        return d.split(b'\0')[0].decode('cp1252', 'replace')
                    if t == 4 and len(d) == 4:
                        return struct.unpack('<I', d)[0]
                    return d
    return None


def fmt(t, d):
    if t == 1:
        return '"' + d.split(b'\0')[0].decode('cp1252', 'replace') + '"'
    if t == 4 and len(d) == 4:
        return f'dword:{struct.unpack("<I", d)[0]:08x}'
    return ('hex:' if len(d) <= 32 else f'hex[{len(d)}]:') + d[:32].hex(',') + ('...' if len(d) > 32 else '')


def main():
    keys = read(sys.argv[1])
    filters = [f.lower() for f in sys.argv[2:]]
    for k, vals in keys.items():
        if filters and not any(f in k.lower() for f in filters):
            continue
        if not vals:
            print(k)
        for n, (t, d) in vals.items():
            print(f'{k} | {n or "@"} = {fmt(t, d)}')


if __name__ == '__main__':
    main()
