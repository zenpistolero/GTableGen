#!/usr/bin/env python3
"""Spot-check raw gtable_x.bin / gtable_y.bin samples and known generator G."""

from __future__ import annotations

import argparse
import binascii
import sys
from pathlib import Path

POINT_SIZE = 32

# secp256k1 generator G
GEN_X = "79be667ef9dcbbac55a06295ce870b07029bfcdb2dce28d959f2815b16f81798"
GEN_Y = "483ada7726a3c4655da4fbfc0e1108a8fd17b448a68554199c47d08ffb10d4b8"


def extract_values(path: Path, indices: list[int], point_size: int) -> list[str]:
    data = path.read_bytes()
    values: list[str] = []
    for idx in indices:
        offset = idx * point_size
        if offset + point_size <= len(data):
            values.append(binascii.hexlify(data[offset : offset + point_size]).decode("ascii"))
        else:
            values.append("OUT_OF_BOUNDS")
    return values


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--x", type=Path, default=Path("gtable_x.bin"), help="X table path")
    parser.add_argument("--y", type=Path, default=Path("gtable_y.bin"), help="Y table path")
    parser.add_argument(
        "--indices",
        type=int,
        nargs="+",
        default=[0, 1000, 5000, 10000, 15000],
        help="Indices to dump",
    )
    parser.add_argument("-o", "--output", type=Path, default=None, help="Optional output text file")
    parser.add_argument(
        "--require-g",
        action="store_true",
        help="Exit non-zero if index 0 is not the known generator",
    )
    args = parser.parse_args()

    lines: list[str] = []
    x_values: list[str] | None = None
    y_values: list[str] | None = None

    if args.x.is_file():
        x_values = extract_values(args.x, args.indices, POINT_SIZE)
        lines.append("gTableX:")
        for idx, val in zip(args.indices, x_values):
            lines.append(f"Index {idx}: {val}")
        n = args.x.stat().st_size // POINT_SIZE
        lines.append(f"(file points ≈ {n}, size {args.x.stat().st_size} bytes)")
    else:
        lines.append(f"Missing X file: {args.x}")

    lines.append("")

    if args.y.is_file():
        y_values = extract_values(args.y, args.indices, POINT_SIZE)
        lines.append("gTableY:")
        for idx, val in zip(args.indices, y_values):
            lines.append(f"Index {idx}: {val}")
        n = args.y.stat().st_size // POINT_SIZE
        lines.append(f"(file points ≈ {n}, size {args.y.stat().st_size} bytes)")
    else:
        lines.append(f"Missing Y file: {args.y}")

    text = "\n".join(lines) + "\n"
    sys.stdout.write(text)
    if args.output:
        args.output.write_text(text, encoding="utf-8")

    if args.require_g:
        ok = True
        if x_values is not None and 0 in args.indices:
            i = args.indices.index(0)
            if x_values[i].lower() != GEN_X:
                print("ERROR: index 0 X is not generator G", file=sys.stderr)
                ok = False
        if y_values is not None and 0 in args.indices:
            i = args.indices.index(0)
            if y_values[i].lower() != GEN_Y:
                print("ERROR: index 0 Y is not generator G", file=sys.stderr)
                ok = False
        if not ok:
            return 1
        print("OK: index 0 matches generator G")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
