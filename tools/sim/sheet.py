#!/usr/bin/env python3
# contact sheet of the simulator output: sheet.py <dir> <out.png> [cols] [pattern]
import sys, glob, os
from PIL import Image, ImageDraw
d, out = sys.argv[1], sys.argv[2]
cols = int(sys.argv[3]) if len(sys.argv) > 3 else 2
pat = sys.argv[4] if len(sys.argv) > 4 else '*'
files = sorted(f for f in glob.glob(os.path.join(d, pat + '.pbm')) if 'warmup' not in f)
rows = (len(files) + cols - 1) // cols
W, H, P, L = 400, 300, 12, 16
sheet = Image.new('RGB', (cols * (W + P) + P, rows * (H + P + L) + P), (90, 100, 110))
dr = ImageDraw.Draw(sheet)
for i, f in enumerate(files):
    x = P + (i % cols) * (W + P); y = P + (i // cols) * (H + P + L)
    dr.text((x, y), os.path.basename(f)[:-4], fill=(255, 255, 255))
    sheet.paste(Image.open(f).convert('RGB'), (x, y + L))
sheet.save(out)
