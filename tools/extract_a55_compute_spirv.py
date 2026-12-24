#!/usr/bin/env python3
"""Extract the embedded SPIR-V module from the A55 Vulkan probe source."""
from pathlib import Path
import re
import struct
import sys

source = Path(sys.argv[1]).read_text()
match = re.search(
    r"static\s+const\s+uint32_t\s+compute_spv\s*\[\s*\]\s*=\s*\{(.*?)\};",
    source,
    re.S,
)
if not match:
    raise SystemExit("SPIRV_EXTRACT=FAIL no compute_spv array found")
body = re.sub(r"/\*.*?\*/|//[^\n]*", "", match.group(1), flags=re.S)
tokens = re.findall(r"0[xX][0-9a-fA-F]+|\b[0-9]+\b", body)
words = [int(token, 0) for token in tokens]
if len(words) < 5 or words[0] != 0x07230203:
    raise SystemExit("SPIRV_EXTRACT=FAIL invalid SPIR-V header")
if words[3] <= 1 or words[3] > 10000:
    raise SystemExit("SPIRV_EXTRACT=FAIL invalid id bound")
out = Path(sys.argv[2])
out.write_bytes(struct.pack("<" + "I" * len(words), *words))
print(f"SPIRV_EXTRACT=PASS words={len(words)} bound={words[3]} output={out}")
