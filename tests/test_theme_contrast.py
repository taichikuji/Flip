"""Check the real palette on the quantized RGB565 panel colors."""
import re
from pathlib import Path


def luminance(rgb):
    rgb = int(rgb, 16)
    channels = [((rgb >> shift) & 255) for shift in (16, 8, 0)]
    channels = [round(c * levels / 255) / levels for c, levels in zip(channels, (31, 63, 31))]
    channels = [c / 12.92 if c <= .04045 else ((c + .055) / 1.055) ** 2.4 for c in channels]
    return sum(c * w for c, w in zip(channels, (.2126, .7152, .0722)))


def contrast(a, b):
    low, high = sorted((luminance(a), luminance(b)))
    return (high + .05) / (low + .05)


source = (Path(__file__).resolve().parents[1] / "src/theme.c").read_text()
palettes = re.findall(r'\{"([^"]+)",\s*"[^"]+",\s*0x(\w+),\s*0x(\w+),\s*0x(\w+),\s*0x(\w+)\}', source)
assert len(palettes) == 28
scores = []
for name, ink, muted, text, accent in palettes:
    for label, foreground, background in (
        ("body", text, ink), ("unselected", text, muted),
        ("highlight", ink, accent), ("accent text", accent, ink),
    ):
        score = contrast(foreground, background)
        assert score >= 4.5, (name, label, score)
        scores.append((score, name, label))
score, name, label = min(scores)
print(f"PASS: 28 palettes × 4 contrast pairs, minimum {score:.2f}:1 ({name}, {label})")
