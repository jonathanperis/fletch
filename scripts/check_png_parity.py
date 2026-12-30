#!/usr/bin/env python3
"""Verify two 8-bit RGB/RGBA PNG files decode cleanly, share dimensions,
contain non-flat pixel content, and stay within pixel-diff parity bounds.
"""
from __future__ import annotations

import struct
import sys
import zlib
from pathlib import Path

PNG_SIG = b"\x89PNG\r\n\x1a\n"


def paeth(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa = abs(p - a)
    pb = abs(p - b)
    pc = abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c


def decode_png_rgba(path: Path) -> tuple[int, int, int, bytes]:
    data = path.read_bytes()
    if len(data) < 8 or data[:8] != PNG_SIG:
        raise ValueError(f"{path}: invalid PNG signature")
    pos = 8
    width = height = bit_depth = color_type = interlace = 0
    seen_ihdr = False
    seen_idat = False
    seen_iend = False
    chunk_idx = 0
    idat = bytearray()
    while pos + 8 <= len(data):
        length, ctype = struct.unpack(">I4s", data[pos : pos + 8])
        pos += 8
        chunk = data[pos : pos + length]
        if len(chunk) != length or pos + length + 4 > len(data):
            raise ValueError(f"{path}: truncated chunk {ctype!r}")
        crc_expected = struct.unpack(">I", data[pos + length : pos + length + 4])[0]
        crc_actual = zlib.crc32(ctype + chunk) & 0xFFFFFFFF
        if crc_actual != crc_expected:
            raise ValueError(f"{path}: CRC mismatch in chunk {ctype!r} ({crc_actual:#x} != {crc_expected:#x})")
        pos += length + 4
        if ctype == b"IHDR":
            if chunk_idx != 0 or seen_ihdr or seen_idat:
                raise ValueError(f"{path}: IHDR must be first, unique, and precede IDAT")
            seen_ihdr = True
            if length != 13:
                raise ValueError(f"{path}: bad IHDR length {length}")
            width, height, bit_depth, color_type, comp, filt, interlace = struct.unpack(">IIBBBBB", chunk)
            if comp != 0 or filt != 0 or interlace != 0:
                raise ValueError(f"{path}: unsupported PNG flags (comp={comp}, filt={filt}, interlace={interlace})")
            if bit_depth != 8 or color_type not in (2, 6):
                raise ValueError(f"{path}: unsupported PNG format (bit_depth={bit_depth}, color_type={color_type})")
        elif ctype == b"IDAT":
            if not seen_ihdr:
                raise ValueError(f"{path}: IDAT before IHDR")
            seen_idat = True
            idat.extend(chunk)
        elif ctype == b"IEND":
            seen_iend = True
            break
        chunk_idx += 1
    if not seen_iend:
        raise ValueError(f"{path}: missing IEND chunk")
    if not seen_ihdr or width <= 0 or height <= 0:
        raise ValueError(f"{path}: missing or empty IHDR")
    bpp = 3 if color_type == 2 else 4
    stride = width * bpp
    expected = height * (1 + stride)
    dec = zlib.decompressobj()
    raw = dec.decompress(bytes(idat), expected + 1)
    if len(raw) == expected + 1 or dec.unconsumed_tail:
        raise ValueError(f"{path}: decompressed PNG exceeds expected length {expected}")
    raw += dec.flush()
    if not dec.eof:
        raise ValueError(f"{path}: truncated zlib stream")
    if len(raw) != expected:
        raise ValueError(f"{path}: decoded length {len(raw)} != expected {expected}")
    out = bytearray(width * height * 4)
    prev = bytearray(stride)
    cur = bytearray(stride)
    rpos = 0
    for y in range(height):
        ftype = raw[rpos]
        rpos += 1
        row = raw[rpos : rpos + stride]
        rpos += stride
        if ftype == 0:
            cur[:] = row
        elif ftype == 1:
            for x in range(stride):
                left = cur[x - bpp] if x >= bpp else 0
                cur[x] = (row[x] + left) & 0xFF
        elif ftype == 2:
            for x in range(stride):
                cur[x] = (row[x] + prev[x]) & 0xFF
        elif ftype == 3:
            for x in range(stride):
                left = cur[x - bpp] if x >= bpp else 0
                cur[x] = (row[x] + ((left + prev[x]) >> 1)) & 0xFF
        elif ftype == 4:
            for x in range(stride):
                left = cur[x - bpp] if x >= bpp else 0
                up = prev[x]
                ul = prev[x - bpp] if x >= bpp else 0
                cur[x] = (row[x] + paeth(left, up, ul)) & 0xFF
        else:
            raise ValueError(f"{path}: invalid filter type {ftype} at row {y}")
        base = y * width * 4
        if bpp == 4:
            out[base : base + width * 4] = cur
        else:
            for x in range(width):
                out[base + x * 4] = cur[x * 3]
                out[base + x * 4 + 1] = cur[x * 3 + 1]
                out[base + x * 4 + 2] = cur[x * 3 + 2]
                out[base + x * 4 + 3] = 255
        prev, cur = cur, prev
    return width, height, bpp, bytes(out)


def main(argv: list[str]) -> int:
    if len(argv) < 3 or len(argv) > 5:
        print("usage: check_png_parity.py <gpu.png> <sw.png> [within=3] [max_mismatch=auto]", file=sys.stderr)
        return 2
    gpu_path = Path(argv[1])
    sw_path = Path(argv[2])
    try:
        within = int(argv[3]) if len(argv) >= 4 else 3
    except ValueError:
        print("error: within must be a non-negative integer", file=sys.stderr)
        return 2
    if within < 0:
        print("error: within must be >= 0", file=sys.stderr)
        return 2

    explicit_max: int | None = None
    if len(argv) >= 5:
        try:
            explicit_max = int(argv[4])
        except ValueError:
            print("error: max_mismatch must be a non-negative integer", file=sys.stderr)
            return 2
        if explicit_max < 0:
            print("error: max_mismatch must be >= 0", file=sys.stderr)
            return 2

    gw, gh, gbpp, gpx = decode_png_rgba(gpu_path)
    sw, sh, sbpp, spx = decode_png_rgba(sw_path)
    if (gw, gh) != (sw, sh):
        print(f"error: dimension mismatch {gw}x{gh} vs {sw}x{sh}", file=sys.stderr)
        return 1

    total = gw * gh
    default_max = min(512, max(1, total // 100))
    max_mismatch = explicit_max if explicit_max is not None else default_max
    eff_bpp = max(gbpp, sbpp)
    mismatched = 0
    diff_sum = 0
    min_luma = 255
    max_luma = 0
    sw_min_luma = 255
    sw_max_luma = 0
    for i in range(0, len(gpx), 4):
        dr = abs(gpx[i] - spx[i])
        dg = abs(gpx[i + 1] - spx[i + 1])
        db = abs(gpx[i + 2] - spx[i + 2])
        da = abs(gpx[i + 3] - spx[i + 3])
        if max(dr, dg, db, da) > within:
            mismatched += 1
        diff_sum += dr + dg + db + da
        luma = (gpx[i] * 3 + gpx[i + 1] * 6 + gpx[i + 2]) // 10
        if luma < min_luma:
            min_luma = luma
        if luma > max_luma:
            max_luma = luma
        sw_luma = (spx[i] * 3 + spx[i + 1] * 6 + spx[i + 2]) // 10
        if sw_luma < sw_min_luma:
            sw_min_luma = sw_luma
        if sw_luma > sw_max_luma:
            sw_max_luma = sw_luma

    mae = diff_sum / (total * float(eff_bpp))
    span = max_luma - min_luma
    sw_span = sw_max_luma - sw_min_luma
    if span < 16:
        print(f"error: {gpu_path} appears nearly flat (luma_span={span})", file=sys.stderr)
        return 1
    if sw_span < 16:
        print(f"error: {sw_path} appears nearly flat (luma_span={sw_span})", file=sys.stderr)
        return 1
    if mismatched > max_mismatch:
        print(f"error: mismatched pixels {mismatched} > {max_mismatch}", file=sys.stderr)
        return 1
    print(f"ok: png parity {gw}x{gh} mismatched={mismatched} (max={max_mismatch}, within={within}) mae={mae:.4f} luma_span={span}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
