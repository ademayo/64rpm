#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Generate the demo assets. Idempotent: pass --force to rewrite."""
import math
import os
import struct
import sys
import wave
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
AUDIO = os.path.join(HERE, "audio", "01.wav")
COVER = os.path.join(HERE, "art", "cover.png")
NOTES = os.path.join(HERE, "notes")


def png_chunk(tag, data):
    return (struct.pack(">I", len(data)) + tag + data +
            struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF))


def write_cover(path):
    w, h = 320, 240
    rows = []
    for y in range(h):
        row = bytearray()
        for x in range(w):
            # dark blue/purple vertical gradient
            r = 10 + (x * 40) // w
            g = 8 + (y * 18) // h
            b = 28 + (y * 60) // h
            # ring
            dx, dy = x - 160, y - 100
            d = math.sqrt(dx * dx + dy * dy)
            if 62 < d < 70:
                r, g, b = 255, 59, 48
            # spectrum bars along the bottom
            if y > 170:
                band = (x * 16) // w
                heights = [52, 70, 44, 86, 62, 96, 74, 58, 90, 66, 82, 48, 76, 60, 88, 54]
                if h - y < heights[band]:
                    r, g, b = (255, 59, 48) if band % 2 else (10, 132, 255)
            row += bytes((r, g, b, 255))
        rows.append(bytes((0,)) + row)
    raw = b"".join(rows)
    png = (b"\x89PNG\r\n\x1a\n" +
           png_chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) +
           png_chunk(b"IDAT", zlib.compress(raw, 9)) +
           png_chunk(b"IEND", b""))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(png)


def write_audio(path):
    rate = 44100
    dur = 24.0
    n = int(rate * dur)
    bass = [55.0, 55.0, 65.41, 65.41, 49.0, 49.0, 58.27, 58.27]
    arp = [220.0, 261.63, 329.63, 392.0, 440.0, 523.25]
    frames = bytearray(n * 4)
    tau = 2.0 * math.pi
    for i in range(n):
        t = i / rate
        kick_t = t % 0.5
        step = int(t / 0.25)
        bass_f = bass[int(t) % len(bass)]
        arp_f = arp[step % len(arp)]
        arp_env = math.exp(-(t % 0.25) / 0.11)
        kick_env = math.exp(-kick_t / 0.055)
        v = (0.34 * math.sin(tau * bass_f * t) +
             0.24 * arp_env * math.sin(tau * arp_f * t) +
             0.45 * kick_env * math.sin(tau * (48.0 + 40.0 * kick_env) * kick_t))
        v = math.tanh(v * 1.3) * 0.8
        l = int(v * 32767)
        r = int(v * (0.92 if step % 2 else 1.0) * 32767)
        struct.pack_into("<hh", frames, i * 4, l, r)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(bytes(frames))


def write_note(path, variant):
    w, h = 240, 240
    rows = []
    for y in range(h):
        row = bytearray()
        for x in range(w):
            if variant == 0:
                r = 24 + (x * 90) // w
                g = 8 + (y * 16) // h
                b = 14 + (y * 24) // h
                accent = (255, 59, 48)
            else:
                r = 8 + (y * 18) // h
                g = 18 + (x * 40) // w
                b = 30 + (y * 70) // h
                accent = (10, 132, 255)
            dx, dy = x - 120, y - 112
            d = math.sqrt(dx * dx + dy * dy)
            if 54 < d < 61:
                r, g, b = accent
            if 160 < y < 168:
                r, g, b = accent
            if y >= 190 and ((x // 12) % 3 != (variant + 1) % 3):
                if y > 190 + (x * 37 + variant * 19) % 34:
                    r, g, b = accent
            row += bytes((r, g, b, 255))
        rows.append(bytes((0,)) + row)
    raw = b"".join(rows)
    png = (b"\x89PNG\r\n\x1a\n" +
           png_chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) +
           png_chunk(b"IDAT", zlib.compress(raw, 9)) +
           png_chunk(b"IEND", b""))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(png)


def main():
    force = "--force" in sys.argv
    if force or not os.path.exists(AUDIO):
        print("demo: writing audio/01.wav")
        write_audio(AUDIO)
    if force or not os.path.exists(COVER):
        print("demo: writing art/cover.png")
        write_cover(COVER)
    for i in (1, 2):
        path = os.path.join(NOTES, f"{i:02d}.png")
        if force or not os.path.exists(path):
            print(f"demo: writing notes/{i:02d}.png")
            write_note(path, i - 1)


if __name__ == "__main__":
    main()
