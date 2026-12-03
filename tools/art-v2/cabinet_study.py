"""Regrade the finished HD playfield using the original Windows table as a colour reference."""
from pathlib import Path
import argparse
import sys

import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from upscale import read_bitmap, read_groups, read_palette


def ramp(x, low, high):
    t = np.clip((x - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def resize(plane, size):
    return np.asarray(Image.fromarray(plane.astype(np.float32)).resize(size, Image.Resampling.BILINEAR))


def paint(original, image):
    h, w = original.shape[:2]
    r, g, b = original.transpose(2, 0, 1)
    # Native palette families of navy ink and slate/blue wisps on the backing.
    ink = ((b - r >= 16) & (b - g >= 8) & (g >= r - 2) &
           (g - r <= 50) & (b - g <= 48) & (b <= 148) & (r >= 16)).astype(np.float32)
    size = image.size
    rgb = np.asarray(image, dtype=np.float32)
    hd = np.asarray(image.resize((w, h), Image.Resampling.BOX), dtype=np.float32)
    r, g, b = rgb.transpose(2, 0, 1)
    y, x = np.ogrid[:h, :w]
    keep = np.ones((h, w), np.float32)
    # Keep the moving prints and the central illuminated lens on their own grades.
    for cx, cy, rx, ry in [(286,174,25,23),(262,22,22,15),(274,33,12,10),
                            (211,16,8,6),(76,55,9,7),(182,268,39,35)]:
        keep *= ramp(((x-cx)/rx)**2 + ((y-cy)/ry)**2, 1, 1.45)

    weight = gaussian_filter(ink, 1.8)
    backing = resize(ramp(weight, .12, .68)*keep, size)
    wet = (backing *
           ramp(g-r, 2, 17) * ramp(b-g, 10, 25) *
           (1-ramp(b, 127, 185)) * (1-ramp(b-2*g, 19, 53)))
    result = rgb.copy()
    for channel in range(3):
        # Transfer the broad, location-specific paint colour. Preserve the HD grain.
        delta = gaussian_filter((original[:,:,channel]-hd[:,:,channel])*ink, 1.8)
        delta /= np.maximum(weight, .06)
        result[:,:,channel] += .72 * wet * resize(np.clip(delta, -42, 48), size)

    # Quiet the *printed* cyan branches where they run through the navy ink.
    # Electrical pulses are drawn later by the game and retain their highlights.
    cyan = backing*ramp(g-r, 26, 78)*ramp(b, 115, 177)*ramp(b-g, 10, 25)
    luminance = .2126*r + .7152*g + .0722*b
    result += cyan[:,:,None]*(.23*(luminance[:,:,None]-rgb) - .12*rgb)

    # A gentler pass on the violet star printed between the flippers.
    star = ramp((y-310)/80, 0, 1) * (1-ramp(abs(x-182), 57, 91))
    violet = resize(star, size)*ramp(r-g, 23, 58)*ramp(b-g, 24, 55)
    result += .13 * violet[:,:,None] * (luminance[:,:,None]-rgb)
    return Image.fromarray(np.uint8(np.clip(result, 0, 255)+.5))


def print_mask(h, w):
    y, x = np.ogrid[:h, :w]
    x, y = (x + .5) * 365 / w, (y + .5) * 470 / h
    protect = np.ones((h, w), np.float32)
    for cx, cy, rx, ry in [(286,174,25,23),(262,22,22,15),(274,33,12,10),
                            (211,16,8,6),(76,55,9,7),(182,268,38,34)]:
        protect *= ramp(((x-cx)/rx)**2 + ((y-cy)/ry)**2, 1, 1.4)
    return protect


def muted_paint(image):
    """Fade cool printing on the common plate, before the existing SDR finish."""
    rgb = np.asarray(image, dtype=np.float32)
    r, g, b = rgb.transpose(2, 0, 1)
    cool = ramp(b-r, 7, 42)*ramp(b-g, 4, 28)
    ink = cool * print_mask(*rgb.shape[:2]) * (1-ramp(b, 183, 231))
    light = .2126*r + .7152*g + .0722*b
    # Keep the location-specific slate wisps and blue grain visible in the navy.
    # Slightly lift deep ink and soften the lightest blue printing.
    tone = 3.5*(1-ramp(light, 19, 63)) - 5*ramp(light, 43, 136)
    result = rgb + ink[:,:,None] * (.23*(light[:,:,None]-rgb) + tone[:,:,None])
    return Image.fromarray(np.uint8(np.clip(result, 0, 255)+.5))


def sdr_paint(image):
    """Reduce chroma and roll off the brightest printing in the SDR cabinet."""
    rgb = np.asarray(image, dtype=np.float32)
    protect = print_mask(*rgb.shape[:2])
    r,g,b = rgb.transpose(2,0,1)
    light = .2126*r + .7152*g + .0722*b
    peak = rgb.max(axis=2)
    ink = ramp(peak-rgb.min(axis=2), 14, 70) * ramp(peak, 28, 90) * protect
    chroma = (.17 + .13*ramp(peak, 75, 215))*ink
    shoulder = (.035 + .105*ramp(light, 40, 175))*ink
    result = (rgb + chroma[:,:,None]*(light[:,:,None]-rgb))*(1-shoulder[:,:,None])
    return Image.fromarray(np.uint8(np.clip(result,0,255)+.5))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("dat", type=Path)
    cli.add_argument("release_board", type=Path)
    cli.add_argument("output_board", type=Path)
    cli.add_argument("--sdr", type=Path, help="Additional print plate for SDR presentation")
    cli.add_argument("--muted", type=Path)
    cli.add_argument("--muted-sdr", type=Path)
    args = cli.parse_args()
    if args.release_board.resolve() == args.output_board.resolve():
        cli.error("Supply the release plate and a separate experimental output path.")
    groups = read_groups(args.dat)
    indices, _, _, _ = read_bitmap(groups[107][1][0])
    reference = read_palette(groups)[indices].astype(np.float32)
    with Image.open(args.release_board) as board:
        assert board.size == (4*indices.shape[1], 4*indices.shape[0])
        cabinet = paint(reference, board.convert("RGB"))
        cabinet.save(args.output_board)
        if args.sdr:
            sdr_paint(cabinet).save(args.sdr)
        if args.muted or args.muted_sdr:
            muted = muted_paint(cabinet)
            if args.muted:
                muted.save(args.muted)
            if args.muted_sdr:
                sdr_paint(muted).save(args.muted_sdr)
