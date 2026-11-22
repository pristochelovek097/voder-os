import urllib.request
import re

url = "https://raw.githubusercontent.com/skuhl/sys-prog-examples/master/simple-os/font8x16.h"
req = urllib.request.urlopen(url)
content = req.read().decode('utf-8')

match = re.search(r'unsigned char font8x16\[256\*16\] = \{([\s\S]*?)\};', content)
if not match:
    # let's try another URL if first fails
    url = "https://raw.githubusercontent.com/rust-osdev/vga/master/src/fonts/font8x16.rs"
    req = urllib.request.urlopen(url)
    content = req.read().decode('utf-8')
    match = re.search(r'\[u8; 4096\] = \[([\s\S]*?)\];', content)

if match:
    array_str = match.group(1)
    hex_nums = re.findall(r'0x[0-9A-Fa-f]+', array_str)
    nums = [int(x, 16) for x in hex_nums]
    
    new_chars = []
    for i in range(256):
        new_nums = []
        for j in range(16):
            if i*16 + j < len(nums):
                n = nums[i*16 + j]
                bold = n | (n >> 1)
                new_nums.append(bold & 0xFF)
            else:
                new_nums.append(0)
        new_chars.append("  { " + ", ".join(f"0x{n:02x}" for n in new_nums) + " }")
    
    new_array_str = ",\n".join(new_chars)
    new_content = "/* Cooler Bold 8x16 font */\n#ifndef _FONT8X16_H\n#define _FONT8X16_H\n\n#include <stdint.h>\n\nconst uint8_t font8x16[256][16] = {\n" + new_array_str + "\n};\n\n#endif\n"
    
    with open("kernel/font8x16.h", "w") as f:
        f.write(new_content)
    print("Cool bold font restored!")
else:
    print("Could not find array")

