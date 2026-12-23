#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Run the attributed INSERT oracle with named-block definitions enabled."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from attributed_insert_profile_oracle import main

if __name__ == "__main__":
    main(with_definitions=True)
