#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Instrument a disposable LibreDWG checkout to extract the pinned type-775 frame.

Run only on LibreDWG d613631303af6599e1c36ef3a45c581c95fcc96c.
Set LIBREDWG_FRAME_DUMP to an existing directory when running dwgread.
The numeric class type is specific to the ACadSharp witness, not a dispatch rule.
"""
import argparse
import hashlib
from pathlib import Path

SHA256 = "eea94d3a8c9dc0785c8079dfeaea9528bcf709b2f2513a37aada96b632f1f37f"
ANCHOR = "  restartpos = bit_position (dat); // relative\n  if (prescan_objects == 1)"
INSERT = """  if (obj->type == 775 && prescan_objects != 1 && getenv ("LIBREDWG_FRAME_DUMP"))
    {
      char path[1024];
      snprintf (path, sizeof (path), "%s/%zu-%u.bin", getenv ("LIBREDWG_FRAME_DUMP"),
                obj->address, (unsigned)obj->type);
      FILE *out = fopen (path, "wb");
      if (out) { fwrite (dat->chain, 1, obj->size, out); fclose (out); }
    }
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("decode_c", type=Path)
    args = parser.parse_args()
    raw = args.decode_c.read_bytes()
    if hashlib.sha256(raw).hexdigest() != SHA256:
        raise SystemExit("unexpected decode.c; use the pinned pristine source")
    text = raw.decode()
    if text.count(ANCHOR) != 1:
        raise SystemExit("unexpected insertion point")
    args.decode_c.write_text(text.replace(ANCHOR, INSERT + ANCHOR))


if __name__ == "__main__":
    main()
