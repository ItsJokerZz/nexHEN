#!/usr/bin/env python3
# Copyright (C) 2026 ItsJokerZz
#
# This program is free software; you can redistribute it and/or modify it
# under the terms of the GNU General Public License as published by the
# Free Software Foundation; either version 3, or (at your option) any
# later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program; see the file COPYING. If not, see
# <http://www.gnu.org/licenses/>.

import csv
import struct
import sys

MAGIC = b"NXER"


def main():
    src, dst = sys.argv[1], sys.argv[2]
    entries = {}

    with open(src, encoding="utf-8", newline="") as table:
        for row in csv.DictReader(table):
            entries[int(row["code"], 16)] = (row["name"], row["description"])

    index = b""
    strings = b""

    for code in sorted(entries):
        name, description = entries[code]
        index += struct.pack("<II", code, len(strings))
        strings += name.encode("ascii") + b"\0" + description.encode("ascii") + b"\0"

    with open(dst, "wb") as out:
        out.write(MAGIC + struct.pack("<I", len(entries)) + index + strings)

    print("%s: %d error codes, %d bytes" % (dst, len(entries), 8 + len(index) + len(strings)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
