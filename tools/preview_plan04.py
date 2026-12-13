"""Generate the offline Plan04 selection sheet from the pinned source archives."""

from io import BytesIO
from pathlib import Path
from zipfile import ZipFile

import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageOps


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "art_source/plan04"
OUTPUT = ROOT / "artifacts/plan04_20261201/candidates.png"
FONT = Path("C:/Windows/Fonts/msyh.ttc")
FIELD = "#102b30"


def render_model(archive, name):
    prefix = "Animated Fish Pack by @Quaternius/OBJ/" + name
    palette = {}
    for line in archive.read(prefix + ".mtl").decode().splitlines():
        words = line.split()
        if words[:1] == ["newmtl"]:
            material = words[1]
        elif words[:1] == ["Kd"]:
            palette[material] = np.array(words[1:], dtype=float) ** (1 / 2.2)

    vertices, faces = [], []
    for line in archive.read(prefix + ".obj").decode().splitlines():
        words = line.split()
        if words[:1] == ["v"]:
            vertices.append([float(value) for value in words[1:]])
        elif words[:1] == ["usemtl"]:
            material = words[1]
        elif words[:1] == ["f"]:
            faces.append(([int(w.split("/")[0]) - 1 for w in words[1:]], material))

    xyz = np.array(vertices)
    x, y, z = xyz.T
    uv = np.column_stack((z - 0.20 * x, -y + 0.16 * x))
    uv -= uv.min(axis=0)
    uv *= min(640 / max(uv[:, 0]), 340 / max(uv[:, 1]))
    uv += 3
    image = Image.new("RGBA", tuple(np.ceil(uv.max(axis=0) + 4).astype(int)))
    draw = ImageDraw.Draw(image)
    depth = x + 0.16 * y + 0.20 * z
    for ids, material in sorted(faces, key=lambda face: depth[face[0]].mean()):
        a, b, c = xyz[ids[:3]]
        normal = np.cross(b - a, c - a)
        normal /= max(np.linalg.norm(normal), 1e-12)
        shade = 0.66 + 0.34 * max(0, normal @ np.array([0.67, 0.66, -0.33]))
        color = tuple((255 * np.clip(palette[material] * shade, 0, 1)).astype(int))
        draw.polygon([tuple(point) for point in uv[ids]], fill=color)
    return image


def compose():
    page = Image.new("RGB", (1112, 800), "#0a1d22")
    pen = ImageDraw.Draw(page)

    def label(x, y, value, size, color):
        pen.text((x, y), value, font=ImageFont.truetype(str(FONT), size), fill=color)

    label(30, 18, "CyberFish   /   生态素材候选", 32, "#eef6ea")
    label(32, 74, "同一观察底色 · 左为原素材预览，右框为宽 36 px 的 RGB565 色彩近似", 17, "#97c1bf")
    with ZipFile(SOURCE / "kenney/fish-pack.zip") as kenney, ZipFile(
        SOURCE / "quaternius/animated-fish.zip"
    ) as quaternius:
        shrimp = Image.open(SOURCE / "commons/Blue_dream_Neocaridina_davidi.jpg")
        cards = [(shrimp.convert("RGBA"), "蓝梦米虾", "实拍 · 淡水 · 外观参考")]
        for name in ("Fish1", "Fish2", "Fish3"):
            cards.append((render_model(quaternius, name), f"Quaternius   /   {name}",
                          "低多边形 · 有游动片段 · 物种未标明"))
        for stem, title in (("fish_blue", "蓝鱼"), ("fish_pink", "粉鱼")):
            with kenney.open(f"PNG/Default/{stem}.png") as source:
                animal = Image.open(BytesIO(source.read())).convert("RGBA")
            cards.append((animal, f"Kenney   /   {title}", "矢量风格 · 静态 · 轮廓参考"))
        for i, (animal, name, detail) in enumerate(cards):
            x, y = 30 + i % 3 * 354, 126 + i // 3 * 283
            pen.rounded_rectangle((x, y, x+338, y+261), radius=14, fill=FIELD)
            large = ImageOps.contain(animal, (224, 154), Image.Resampling.LANCZOS)
            page.paste(large, (x+16+(224-large.width)//2, y+16+(154-large.height)//2), large)
            pen.rounded_rectangle((x+253, y+61, x+318, y+121), radius=6, outline="#41646a")
            small = ImageOps.contain(animal, (36, 36), Image.Resampling.LANCZOS)
            bg = Image.new("RGBA", small.size, FIELD)
            rgb = np.array(Image.alpha_composite(bg, small).convert("RGB"), dtype=np.uint16)
            levels = np.array([31, 63, 31], dtype=np.uint16)
            rgb = ((rgb * levels + 127) // 255 * 255 // levels).astype("uint8")
            page.paste(Image.fromarray(rgb), (x+286-small.width//2, y+91-small.height//2))
            label(x+17, y+179, name, 22, "#e6efdf")
            label(x+17, y+222, detail, 15, "#aac7c2")
    label(32, 706, "照片：Blue dream Neocaridina davidi — Roth 1312 / CC BY 4.0（缩放、右框量化）", 16, "#b4c8c4")
    label(32, 746, "模型：Quaternius · 图形：Kenney（CC0 1.0）   |   仅供选材，设备效果待实机核验", 16, "#b4c8c4")
    page.save(OUTPUT)


if __name__ == "__main__":
    compose()
