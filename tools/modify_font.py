import re

with open("kernel/font8x16.h", "r") as f:
    content = f.read()

# remove comments
content_no_comments = re.sub(r'/\*.*?\*/', '', content)
content_no_comments = re.sub(r'//.*', '', content_no_comments)

match = re.search(r'const uint8_t font8x16\[256\]\[16\] = \{([\s\S]*?)\};', content_no_comments)
if not match:
    print("Not found")
    exit(1)

array_str = match.group(1)
chars = re.findall(r'\{([^}]+)\}', array_str)

new_chars = []
for c in chars:
    nums = [int(x.strip(), 16) for x in c.split(',') if x.strip()]
    new_nums = []
    for y, n in enumerate(nums):
        # bold
        bold = n | (n >> 1)
        new_nums.append(bold & 0xFF)
    new_chars.append("  { " + ", ".join(f"0x{n:02x}" for n in new_nums) + " }")

new_array_str = ",\n".join(new_chars)

# substitute back into the original content_no_comments (just regenerate it)
new_content = "/* Modified Cool Font */\n#ifndef _FONT8X16_H\n#define _FONT8X16_H\n\n#include <stdint.h>\n\nconst uint8_t font8x16[256][16] = {\n" + new_array_str + "\n};\n\n#endif\n"

with open("kernel/font8x16.h", "w") as f:
    f.write(new_content)
print("Font modified!")
