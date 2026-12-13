"""Arrange source pixels and deterministic renderer captures for the Plan06 review."""
import subprocess
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont, ImageOps
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT / "artifacts/plan05_20261201"
OUT = ROOT / "artifacts/plan06_20261202/visual_qa"
EXE = ROOT / "build/plan06/desktop_sim/CyberFish.exe"
CACHE = ROOT / "build/plan06/qa-frames"
PHASES = (("Dawn", "0"), ("Day", ".25"), ("Dusk", ".5"), ("Night", ".75"))
PANEL = "#132523"
PAPER = "#ebf3e9"
FONT = ImageFont.truetype("C:/Windows/Fonts/segoeui.ttf", 17)
TITLE = ImageFont.truetype("C:/Windows/Fonts/segoeuib.ttf", 23)


def capture(esp, phase, quality, feed=False):
    name = f"{'esp' if esp else 'windows'}-{phase}-{quality}{'-feed' if feed else ''}"
    target = CACHE / (name + ".bmp")
    command = [str(EXE), "--esp-preview" if esp else "--capture", str(target), "240", phase, quality]
    if feed:
        command.append("feed")
    subprocess.run(command, cwd=ROOT, check=True, timeout=30)
    with Image.open(target) as src:
        frame = src.convert("RGB")
    if esp:
        assert frame.size == (240, 240)
        return frame
    assert frame.size == (1180,790)
    return frame.crop((20,77,910,742))


def row(title, panels, width, height):
    canvas = Image.new("RGB", (width, height + 75), PANEL)
    draw = ImageDraw.Draw(canvas)
    draw.text((12, 6), title, font=TITLE, fill=PAPER)
    column = width // len(panels)
    for i, (label, image) in enumerate(panels):
        fitted = ImageOps.contain(image, (column-12, height), Image.Resampling.LANCZOS)
        x = i*column + (column-fitted.width)//2
        y = 40 + (height-fitted.height)//2
        canvas.paste(fitted, (x,y))
        draw.text((i*column+column//2, 44+height), label, font=FONT, fill=PAPER, anchor="mt")
    return canvas


def picture(name):
    with Image.open(BASE/name) as im:
        return im.convert("RGB")


def dither565(image):
    # Pick between neighboring representable colors using an ordered 4x4 pattern.
    # This exports an offline comparison without adding work to the device renderer.
    source = np.asarray(image, dtype=np.int16)
    rank = np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]])
    y, x = np.indices(source.shape[:2])
    threshold = (rank[y%4, x%4] + .5) / 16
    result = np.empty_like(source)
    for channel, bits in enumerate((5,6,5)):
        code = np.arange(1 << bits)
        palette = (code << (8-bits)) | (code >> (2*bits-8))
        values = source[:,:,channel]
        hi = np.clip(np.searchsorted(palette,values),1,len(palette)-1)
        low, high = palette[hi-1], palette[hi]
        result[:,:,channel] = np.where(values-low > threshold*(high-low),high,low)
    return Image.fromarray(result.astype(np.uint8))


def main():
    CACHE.mkdir(parents=True,exist_ok=True)
    width = 1200
    win = [(name, capture(False, phase, "high")) for name, phase in PHASES]
    esp = [(name, capture(True, phase, "low")) for name, phase in PHASES]
    quality = [(tier.title(),capture(False,".25",tier)) for tier in ("low","medium","high")]
    assert all(quality[i][1].tobytes() != quality[i+1][1].tobytes() for i in (0,1))
    stages = row("Device renderer  /  native RGB565 on Windows",esp,width,240)
    compare = row("Windows  /  same seed, camera and tick",quality,width,276)
    square = picture("aquarium_preview_240.png")
    reduced = picture("aquarium_preview_rgb565.png")
    dithered = dither565(square)
    dithered.save(OUT/"blender_square_dither565.png")
    for name, image in [("baseline",reduced),("dither",dithered)]:
        rgb_pixels = np.asarray(image, dtype=np.int16)
        delta = np.abs(rgb_pixels - np.asarray(square, dtype=np.int16))
        water = rgb_pixels[18:112,72:168]
        print(f"{name}: mean absolute error {delta.mean():.4f}, max {delta.max()}, "
              f"equal horizontal pixel neighbors in upper water {np.all(water[:,1:]==water[:,:-1],axis=2).mean():.2%}")
    rgb = row("Blender square preview  /  color depth",
              [("Original sRGB",square),("RGB565 before",reduced),("RGB565 ordered dither",dithered)],900,240)
    stages.save(OUT/"esp_four_stages.png")
    compare.save(OUT/"windows_quality_comparison.png")
    rgb.save(OUT/"rgb565_comparison.png")
    alpha = picture("alpha_composites.png")
    fed_esp = capture(True,".25","low",True)
    fed_win = capture(False,".25","high",True)
    assert fed_esp.tobytes() != esp[1][1].tobytes() and fed_win.tobytes() != win[1][1].tobytes()
    tiles = [
        row("Blender  /  offline environment", [("1280 x 800",picture("aquarium_preview_windows.png")),
            ("Square",square),("RGB565",reduced),("Plant alpha, light and dark",alpha)],width,210),
        row("Windows aquarium  /  High",win,width,215), stages, compare,
        row("Feeding  /  before and immediately after input",
            [("Windows",win[1][1]),("Windows + feed",fed_win),("240 x 240",esp[1][1]),("240 x 240 + feed",fed_esp)],width,240),
    ]
    sheet = Image.new("RGB",(width,sum(tile.height for tile in tiles)),PANEL)
    y = 0
    for tile in tiles:
        sheet.paste(tile,(0,y))
        y += tile.height
    sheet.save(OUT/"visual_qa_contact_sheet.png")
    print(f"Saved 4 comparison boards and {len(list(CACHE.glob('*.bmp')))} native source frames")


if __name__ == "__main__":
    main()
