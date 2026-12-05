"""Bake aligned color, tangent normal and ORM pages for the mountain demo."""

import argparse
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np
from PIL import Image


PAGE = 512
BORDER = 2


def channel(path, size, default):
    if path is None:
        return Image.new("L", size, default)
    with Image.open(path) as image:
        if image.mode.startswith("I"):
            data = np.asarray(image, dtype=np.float32) / 257
            image = Image.fromarray(np.rint(data).clip(0, 255).astype("uint8"))
        return image.convert("L").resize(size, Image.Resampling.BOX)


def save_level(image, directory, lod):
    # Pad the complete mip first so interior tile borders contain real neighbors.
    pixels = np.pad(np.asarray(image), ((BORDER, BORDER), (BORDER, BORDER), (0, 0)), mode="edge")
    for y in range(image.height // PAGE):
        for x in range(image.width // PAGE):
            left, top = x * PAGE, y * PAGE
            tile = pixels[top:top + PAGE + 2 * BORDER, left:left + PAGE + 2 * BORDER]
            Image.fromarray(tile).save(directory / f"{lod}_{x}_{y}.png")


def downsample(image, kind):
    if kind == "orm":
        return image.resize((image.width // 2, image.height // 2), Image.Resampling.BOX)
    # Work in strips to keep 8K source maps affordable on a laptop.
    result = Image.new("RGB", (image.width // 2, image.height // 2))
    for y in range(0, image.height, 128):
        strip = image.crop((0, y, image.width, min(y + 128, image.height)))
        a = np.asarray(strip, dtype=np.float32) / 255
        if kind == "albedo":
            a = np.where(a <= 0.04045, a / 12.92, ((a + 0.055) / 1.055) ** 2.4)
        else:
            a = a * 2 - 1
        a = a.reshape(strip.height // 2, 2, strip.width // 2, 2, 3).mean(axis=(1, 3))
        if kind == "albedo":
            a = np.where(a <= 0.0031308, 12.92 * a, 1.055 * a ** (1 / 2.4) - 0.055)
        else:
            length = np.linalg.norm(a, axis=2, keepdims=True)
            a = np.where(length > 1e-6, a / np.maximum(length, 1e-6), [0, 0, 1]) * 0.5 + 0.5
        result.paste(Image.fromarray(np.rint(a * 255).clip(0, 255).astype("uint8")), (0, y // 2))
    return result


def bake(image, kind, output):
    directory = output / kind
    directory.mkdir(parents=True, exist_ok=True)
    lod = 0
    while True:
        save_level(image, directory, lod)
        if image.width == PAGE:
            return
        image = downsample(image, kind)
        lod += 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("albedo", "normal", "roughness", "ao", "metallic"):
        parser.add_argument("--" + name, type=Path, required=name == "albedo")
    parser.add_argument("--directx-normal", action="store_true", help="Invert the normal map's green channel")
    parser.add_argument("--output", type=Path, default=Path("assets/mountain"))
    args = parser.parse_args()
    with Image.open(args.albedo) as source:
        size = source.size
        width, height = size
        if width != height or width < PAGE or width > PAGE * 256 or width & (width - 1):
            parser.error("albedo must be a square power of two, from 512 to 131072 texels")
        albedo = (channel(args.albedo, size, 0) if source.mode.startswith("I") else source).convert("RGB")
    if args.normal:
        with Image.open(args.normal) as source:
            if source.size != size:
                parser.error("normal and albedo maps must have the same dimensions")
            normal = source.convert("RGB")
        if args.directx_normal:
            r, g, b = normal.split()
            normal = Image.merge("RGB", (r, g.point(lambda v: 255 - v), b))
    else:
        normal = Image.new("RGB", size, (128, 128, 255))
    orm = Image.merge("RGB", (channel(args.ao, size, 255), channel(args.roughness, size, 200),
                              channel(args.metallic, size, 0)))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=args.output.parent) as tmp:
        stage = Path(tmp)
        for name, image in (("albedo", albedo), ("normal", normal), ("orm", orm)):
            bake(image, name, stage)
        (stage / "grid.txt").write_text(f"{width // PAGE}\n", encoding="ascii")
        args.output.mkdir(exist_ok=True)
        (args.output / "grid.txt").unlink(missing_ok=True)
        for layer in ("albedo", "normal", "orm"):
            destination = args.output / layer
            destination.mkdir(exist_ok=True)
            for page in (stage / layer).iterdir():
                page.replace(destination / page.name)
        (stage / "grid.txt").replace(args.output / "grid.txt")


if __name__ == "__main__":
    main()
