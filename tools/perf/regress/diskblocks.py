#!/usr/bin/env python3
"""diskblocks.py send <image> [<reference>]: writes the 1 MB blocks that differ from the reference (or from zeros) to standard output
diskblocks.py recv <image>: puts such blocks into the image. Both computers keep the same reference, so little is sent."""
import os
import struct
import sys

if sys.platform == "win32":
    import msvcrt
    msvcrt.setmode(sys.stdout.fileno(), os.O_BINARY); msvcrt.setmode(sys.stdin.fileno(), os.O_BINARY)
BLOCK = 1 << 20
if sys.argv[1] == 'send':
    image, out, at = open(sys.argv[2], 'rb'), sys.stdout.buffer, 0
    reference = open(sys.argv[3], 'rb') if len(sys.argv) > 3 else None
    out.write(struct.pack('<Q', os.path.getsize(sys.argv[2])))
    while data := image.read(BLOCK):
        if data != (reference.read(BLOCK) if reference else bytes(len(data))):
            out.write(struct.pack('<QI', at, len(data)) + data)
        at += len(data)
    out.write(struct.pack('<QI', 0, 0))          # the end: without it the receiver knows the transfer was cut off
else:
    source, sent = sys.stdin.buffer, 0
    size, = struct.unpack('<Q', source.read(8))
    image = open(sys.argv[2], 'r+b' if os.path.exists(sys.argv[2]) else 'w+b')
    image.truncate(size)
    while True:
        at, length = struct.unpack('<QI', source.read(12))
        if not length:
            break
        image.seek(at)
        image.write(source.read(length))
        sent += length
    print(f'{sent >> 20} MB written', file=sys.stderr)
