#!/usr/bin/env python3
"""Generate a crisp 100x100 transparent RGBA PNG tile icon for APPLaunch."""
import struct
import sys
import zlib

W, H = 100, 100

def write_png(path, width, height, rgba_bytes):
    def chunk(tag, data):
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)

    raw = bytearray()
    stride = width * 4
    for y in range(height):
        raw.append(0)
        raw.extend(rgba_bytes[y * stride : (y + 1) * stride])

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    png = bytearray(b"\x89PNG\r\n\x1a\n")
    png.extend(chunk(b"IHDR", ihdr))
    png.extend(chunk(b"IDAT", zlib.compress(bytes(raw), 9)))
    png.extend(chunk(b"IEND", b""))
    with open(path, "wb") as f:
        f.write(png)

def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "phoenix-zero.png"
    buf = bytearray(W * H * 4)

    def put(x, y, r, g, b, a=255):
        if 0 <= x < W and 0 <= y < H:
            i = (y * W + x) * 4
            buf[i] = r; buf[i+1] = g; buf[i+2] = b; buf[i+3] = a

    # Rounded dark-space arcade tile background with subtle fiery border
    rad = 18
    for y in range(H):
        for x in range(W):
            dx = max(rad - x, 0, x - (W - 1 - rad))
            dy = max(rad - y, 0, y - (H - 1 - rad))
            d2 = dx * dx + dy * dy
            if d2 <= rad * rad:
                # Deep space gradient
                bg_b = 26 + int((y / H) * 24)
                bg_r = 10 + int((y / H) * 18)
                bg_g = 12
                if d2 >= (rad - 3) * (rad - 3) or x < 3 or x >= W - 3 or y < 3 or y >= H - 3:
                    # Fiery gold/red border
                    put(x, y, 255, 165, 24, 255)
                else:
                    put(x, y, bg_r, bg_g, bg_b, 255)

    # Twinkling arcade stars
    stars = [(16,18,(0,255,255)), (82,16,(255,255,0)), (22,74,(255,80,220)),
             (78,78,(255,255,255)), (50,14,(120,200,255)), (14,48,(255,180,60)),
             (86,50,(0,255,180))]
    for sx, sy, col in stars:
        for oy in range(2):
            for ox in range(2):
                put(sx + ox, sy + oy, col[0], col[1], col[2], 255)

    # Pixel-art Fiery Giant Phoenix centered in icon (28x12 scaled 3x -> 84x36)
    wing = [
        "111.......",
        "12211.....",
        ".122211...",
        "..1232211.",
        "..12332221",
        "...1233221",
        "....122221",
        ".....11221",
        ".......111",
        "..........",
        "..........",
        "..........",
    ]
    body = [
        "..4444..",
        ".433334.",
        ".435354.",
        "..33433.",
        "..2222..",
        ".221122.",
        ".214412.",
        ".214412.",
        "..2112..",
        "..3223..",
        ".33..33.",
        ".4....4.",
    ]
    pal = {
        '1': (255, 60, 40),
        '2': (255, 150, 20),
        '3': (255, 225, 40),
        '4': (255, 255, 255),
        '5': (0, 245, 255),
    }

    scale = 3
    ox, oy = 8, 22
    def blit_part(rows, px, py, flip=False):
        h = len(rows)
        w = len(rows[0])
        for r in range(h):
            for c in range(w):
                ch = rows[r][c]
                if ch in pal:
                    col = pal[ch]
                    dc = (w - 1 - c) if flip else c
                    for sy in range(scale):
                        for sx in range(scale):
                            put(px + dc * scale + sx, py + r * scale + sy, col[0], col[1], col[2], 255)

    blit_part(wing, ox, oy, False)
    blit_part(body, ox + 10 * scale, oy, False)
    blit_part(wing, ox + 18 * scale, oy, True)

    # Mini player ship at bottom with cyan laser firing up!
    ship = [
        "....1....",
        "...121...",
        "...131...",
        ".1.111.1.",
        "112222211",
        "11..3..11",
        "3.......3",
    ]
    spal = {'1': (255,255,255), '2': (0,240,255), '3': (255,50,50)}
    s_scale = 2
    sx0, sy0 = 41, 74
    for r, row in enumerate(ship):
        for c, ch in enumerate(row):
            if ch in spal:
                col = spal[ch]
                for sy in range(s_scale):
                    for sx in range(s_scale):
                        put(sx0 + c * s_scale + sx, sy0 + r * s_scale + sy, col[0], col[1], col[2], 255)

    # Laser bolt rising between ship and phoenix
    for y in range(60, 71):
        put(49, y, 255, 255, 255, 255)
        put(50, y, 0, 245, 255, 255)

    write_png(out, W, H, bytes(buf))
    print(f"Generated {out} ({W}x{H} RGBA PNG)")

if __name__ == "__main__":
    main()
