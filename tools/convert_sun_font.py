import re

with open("font_sun8x16.c", "r") as f:
    content = f.read()

# The array starts after the first { ... }, {
match = re.search(r'\{ 0, 0, FONTDATAMAX, 0 \}, \{\n([\s\S]*?)\} \};', content)
if not match:
    print("Could not find font data")
    exit(1)

array_str = match.group(1)
# Extract all hex numbers
hex_nums = re.findall(r'0x[0-9a-fA-F]{2}', array_str)
nums = [int(x, 16) for x in hex_nums]

if len(nums) != 256 * 16:
    print(f"Expected 4096 bytes, got {len(nums)}")
    exit(1)

new_chars = []
for i in range(256):
    char_nums = nums[i*16:(i+1)*16]
    new_chars.append("  { " + ", ".join(f"0x{n:02x}" for n in char_nums) + " }")

new_array_str = ",\n".join(new_chars)

new_content = "/* Sun 8x16 font */\n#ifndef _FONT8X16_H\n#define _FONT8X16_H\n\n#include <stdint.h>\n\nconst uint8_t font8x16[256][16] = {\n" + new_array_str + "\n};\n\n#endif\n"

with open("kernel/font8x16.h", "w") as f:
    f.write(new_content)

print("Sun 8x16 font installed!")
