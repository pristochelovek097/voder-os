import urllib.request
import re

url = "https://raw.githubusercontent.com/dhepper/font8x8/master/font8x8_basic.h"
req = urllib.request.urlopen(url)
content = req.read().decode('utf-8')

# remove comments
content = re.sub(r'/\*.*?\*/', '', content, flags=re.DOTALL)
content = re.sub(r'//.*', '', content)

match = re.search(r'char font8x8_basic\[128\]\[8\] = \{([\s\S]*?)\};', content)
if not match:
    print("Not found")
    exit(1)

array_str = match.group(1)
chars = re.findall(r'\{([^}]+)\}', array_str)

new_chars = []
for i in range(256):
    if i < 128 and i < len(chars):
        c = chars[i]
        # extract all hex numbers
        hex_nums = re.findall(r'0x[0-9A-Fa-f]+', c)
        nums = [int(x, 16) for x in hex_nums]
        new_nums = []
        for _ in range(4): new_nums.append(0)
        for n in nums: new_nums.append(n)
        for _ in range(4): new_nums.append(0)
    else:
        new_nums = [0]*16
        
    new_chars.append("  { " + ", ".join(f"0x{n:02x}" for n in new_nums) + " }")

new_array_str = ",\n".join(new_chars)

new_content = "/* Basic 8x16 font */\n#ifndef _FONT8X16_H\n#define _FONT8X16_H\n\n#include <stdint.h>\n\nconst uint8_t font8x16[256][16] = {\n" + new_array_str + "\n};\n\n#endif\n"

with open("kernel/font8x16.h", "w") as f:
    f.write(new_content)
print("Font generated!")
