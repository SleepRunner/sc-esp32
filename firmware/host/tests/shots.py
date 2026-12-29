"""Runs the screenshots program, turns its output into PNG and builds overview pages."""
import subprocess
import sys
from pathlib import Path

from PIL import Image

program, out = sys.argv[1], Path(sys.argv[2])
out.mkdir(parents=True, exist_ok=True)
code = subprocess.run([program, str(out)]).returncode
for lang in ("en", "ru"):
    images = []
    for p in sorted(out.glob(f"*-{lang}.ppm")):
        im = Image.open(p).convert("RGB")
        im.save(p.with_suffix(".png"))
        images.append(im)
        p.unlink()
    sheet = Image.new("RGB", (3 * 330 + 10, (len(images) + 2) // 3 * 180 + 10), "#444")
    for n, im in enumerate(images):
        sheet.paste(im, (10 + n % 3 * 330, 10 + n // 3 * 180))
    sheet.save(out / f"overview-{lang}.png")
sys.exit(code)
