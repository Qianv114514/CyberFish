"""Check the independent renders and export the device color approximation."""

import argparse
import hashlib
import json
from pathlib import Path

import numpy as np
from PIL import Image


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read_image(path, size):
    with Image.open(path) as image:
        if image.size != size or image.mode != "RGBA":
            raise ValueError(f"Unexpected {path.name}: {image.size}, {image.mode}")
        if image.info.get("gamma", .45455) < .44 or image.info.get("gamma", .45455) > .47:
            raise ValueError(f"Unexpected PNG gamma: {path.name}")
        return np.array(image)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("original", type=Path)
    parser.add_argument("rebuild", type=Path)
    args = parser.parse_args()
    metrics_path = args.original / "render_metrics.json"
    metrics = json.loads(metrics_path.read_text(encoding="utf-8"))
    metrics["software_verification"] = {}
    images = {}
    for item in metrics["renders"]:
        name = item["file"]
        path = args.original / name
        first = read_image(path, (item["width"], item["height"]))
        second = read_image(args.rebuild / name, (item["width"], item["height"]))
        delta = np.abs(first.astype(np.int16) - second)
        stats = {"same_hash": item["sha256"] == sha256(args.rebuild / name),
                 "same_pixels": bool(np.array_equal(first, second)),
                 "mean_absolute_delta": float(delta.mean()), "max_delta": int(delta.max())}
        if stats["mean_absolute_delta"] > .03 or stats["max_delta"] > 5:
            raise ValueError(f"Reproducibility check failed for {name}: {stats}")
        if name != "alpha_check.png" and not np.all(first[:, :, 3] == 255):
            raise ValueError(f"{name} should be opaque")
        metrics["software_verification"][name] = stats
        images[name] = first

    alpha = images["alpha_check.png"]
    a = alpha[:, :, 3]
    fractional = (a > 0) & (a < 255)
    if not (np.any(a == 0) and np.any(a == 255) and np.any(fractional)):
        raise ValueError("Expected transparent, opaque and antialiased plant pixels")
    foreground = Image.fromarray(alpha)
    sheet = Image.new("RGB", (960, 480))
    for idx, color in enumerate(("#e7e6d8", "#123337")):
        composite = Image.alpha_composite(Image.new("RGBA", foreground.size, color), foreground)
        sheet.paste(composite.convert("RGB"), (idx * 480, 0))
    sheet.save(args.original / "alpha_composites.png")
    metrics["alpha"] = {"transparent_pixels": int((a == 0).sum()),
                        "partial_pixels": int(fractional.sum()),
                        "opaque_pixels": int((a == 255).sum())}

    baseline = images["aquarium_preview_windows.png"][:, :, :3].astype(np.int16)
    for name in ("volume_off.png", "detail_low.png"):
        change = np.abs(baseline - images[name][:, :, :3])
        if not np.any(change):
            raise ValueError(f"Comparison did not change pixels: {name}")
        metrics["software_verification"][name]["mean_delta_from_high"] = float(change.mean())

    color = images["aquarium_preview_240.png"][:, :, :3].astype(np.uint16)
    code = color >> np.array([3, 2, 3], dtype=np.uint16)
    expanded = (code << np.array([3, 2, 3])) | (code >> np.array([2, 4, 2]))
    rgb565 = args.original / "aquarium_preview_rgb565.png"
    Image.fromarray(expanded.astype(np.uint8)).save(rgb565)
    loss = np.abs(color.astype(np.int16) - expanded)
    metrics["rgb565"] = {"file": rgb565.name, "sha256": sha256(rgb565),
                         "mean_absolute_channel_delta": float(loss.mean()),
                         "max_channel_delta": int(loss.max()), "raw_bytes": 240 * 240 * 2}
    metrics_path.write_text(json.dumps(metrics, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(metrics["software_verification"], indent=2))
    print("Alpha", metrics["alpha"], "RGB565", metrics["rgb565"])


if __name__ == "__main__":
    main()
