#!/usr/bin/env python3
"""Homebrew Menu icon from YOUR disc: the title image of default.xex (XDBF image 0x8000, 64x64), enlarged to 256x256
with the game's name under it. Written to tenchu/assets/icon.jpg, which is never committed (.gitignore); configure
with -DDI_ICON_DEL_DISCO=ON (tools/build_linux.sh does when the file exists).

    make_icon.py <image_82000000.bin> [out.jpg]

The image is the decrypted XEX the codegen tool writes with REX_DUMP_SECTIONS=<dir> (tools/rexglue-dump-sections.patch).
Needs Pillow.
"""
import os, struct, sys
from io import BytesIO
from PIL import Image, ImageDraw, ImageFilter, ImageFont

IMAGE_BASE = 0x82000000
VERSION = os.environ.get("TZ_VERSION", "0.2.1")
# The XDBF resource is the last block of the image and its position moves with the title's XEX header
# (0x83420000 for Tenchu Z), so find it by magic instead of trusting an offset.  # noqa: E501

src = sys.argv[1]
out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(__file__), "..", "assets", "icon.jpg")
img = open(src, "rb").read()
o = img.find(b"XDBF")
if o < 0:
    sys.exit("no XDBF resource in the image: is this Tenchu Z's default.xex?")
d = img[o:]
_, _, tbl_len, tbl_num, free_len, _ = struct.unpack_from(">4sIIIII", d, 0)
data = 24 + tbl_len * 18 + free_len * 8
png = None
for i in range(tbl_num):
    ns, eid, off, ln = struct.unpack_from(">HQII", d, 24 + i * 18)
    if ns == 2 and eid == 0x8000:
        png = d[data + off:data + off + ln]
if not png:
    sys.exit("no title image (XDBF image 0x8000)")

face = Image.open(BytesIO(png)).convert("RGB")
S = 256
canvas = Image.new("RGB", (S, S), (10, 10, 12))
big = face.resize((S, S), Image.LANCZOS).filter(ImageFilter.UnsharpMask(radius=2, percent=60, threshold=2))
canvas.paste(big, (0, 0))

# Dark band with the name at the bottom, and a thin red rule above it.
band = Image.new("L", (S, S), 0)
ImageDraw.Draw(band).rectangle([0, 192, S, S], fill=200)
canvas.paste(Image.new("RGB", (S, S), (8, 8, 8)), (0, 0), band)
draw = ImageDraw.Draw(canvas)
draw.rectangle([0, 190, S, 192], fill=(150, 20, 20))


def font(size):
    for f in ("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", "/Library/Fonts/Arial Bold.ttf",
              "C:/Windows/Fonts/arialbd.ttf"):
        if os.path.exists(f):
            return ImageFont.truetype(f, size)
    return ImageFont.load_default()


draw.text((S // 2, 210), "TENCHU Z", font=font(34), fill=(225, 225, 225), anchor="mm")
draw.text((S // 2, 236), "NINTENDO SWITCH", font=font(12), fill=(170, 40, 40), anchor="mm")
draw.text((S // 2, 250), f"Ipungsx  v{VERSION}", font=font(11), fill=(150, 150, 150), anchor="mm")
os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
canvas.save(out, quality=92)
print("wrote", out)
