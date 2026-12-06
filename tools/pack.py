#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Packer: release.json + WAV + PNG + LRC -> runtime assets and release_data.c."""
import array
import json
import math
import os
import re
import shutil
import struct
import sys
import wave

BANDS = 16
FPS = 30
WINDOW = 1024

TIME_RE = re.compile(r"\[(\d{1,3}):(\d{1,2}(?:\.\d{1,3})?)\]")


def die(msg):
    print(f"pack: error: {msg}", file=sys.stderr)
    sys.exit(1)


def cstr(s):
    out = []
    for b in s.encode("utf-8"):
        if b == 0x5C:
            out.append("\\\\")
        elif b == 0x22:
            out.append('\\"')
        elif b == 0x0A:
            out.append("\\n")
        elif 32 <= b < 127:
            out.append(chr(b))
        else:
            out.append("\\%03o" % b)
    return '"' + "".join(out) + '"'


def parse_color(s):
    s = s.lstrip("#")
    if len(s) == 6:
        s += "ff"
    if len(s) != 8:
        die(f"bad color {s!r}")
    return int(s, 16)


def safe_color(value, fallback):
    try:
        s = str(value).lstrip("#")
        if len(s) == 6:
            s += "ff"
        if len(s) != 8:
            return fallback
        return int(s, 16)
    except ValueError:
        return fallback


def safe_id(value, fallback):
    return "".join(ch for ch in str(value) if ch.isalnum() or ch in "_-") or fallback


def read_wav_mono(path):
    with wave.open(path, "rb") as w:
        channels = w.getnchannels()
        width = w.getsampwidth()
        rate = w.getframerate()
        raw = w.readframes(w.getnframes())
    if width == 2:
        samples = array.array("h")
        samples.frombytes(raw)
        if sys.byteorder != "little":
            samples.byteswap()
    elif width == 1:
        samples = array.array("B", raw)
    else:
        die(f"{path}: only 8/16-bit PCM WAV is supported in M1")
    if channels == 1:
        mono = samples if width == 2 else array.array("h", ((v - 128) << 8 for v in samples))
    else:
        mono = array.array("h", [0]) * (len(samples) // channels)
        for i in range(len(mono)):
            base = i * channels
            mono[i] = sum(samples[base + c] for c in range(channels)) // channels
    return mono, rate


def goertzel(x, start, coeff, window):
    end = min(start + window, len(x))
    s1 = s2 = 0.0
    for i in range(start, end):
        s0 = x[i] + coeff * s1 - s2
        s2 = s1
        s1 = s0
    return math.sqrt(max(0.0, s1 * s1 + s2 * s2 - coeff * s1 * s2)) / window


def wav_duration(path):
    with wave.open(path, "rb") as w:
        return w.getnframes() / w.getframerate()


def analyze(path):
    mono, rate = read_wav_mono(path)
    duration = len(mono) / rate
    frames = max(1, int(duration * FPS))
    window = min(WINDOW, len(mono))
    freqs = []
    top = min(12000.0, rate * 0.45)
    for i in range(BANDS):
        freqs.append(60.0 * (top / 60.0) ** (i / (BANDS - 1)))
    coeffs = [2.0 * math.cos(2.0 * math.pi * f / rate) for f in freqs]

    raw = []
    for frame in range(frames):
        start = int(frame * len(mono) / frames)
        row = []
        for c in coeffs:
            mag = goertzel(mono, start, c, window)
            row.append(20.0 * math.log10(mag + 1e-9))
        raw.append(row)

    flat = sorted(v for row in raw for v in row)
    p95 = flat[min(len(flat) - 1, int(len(flat) * 0.95))]
    floor = p95 - 42.0

    prev = [0.0] * BANDS
    out = bytearray()
    for row in raw:
        for i, db in enumerate(row):
            v = (db - floor) / 42.0
            v = 0.0 if v < 0.0 else (1.0 if v > 1.0 else v)
            if v > prev[i]:
                prev[i] = v
            else:
                prev[i] = max(v, prev[i] * 0.82)
            out.append(int(prev[i] * 255.0))
    return duration, bytes(out), frames


def parse_lrc(path):
    lines = []
    with open(path, encoding="utf-8") as f:
        for raw in f:
            stamps = TIME_RE.findall(raw)
            if not stamps:
                continue
            body = TIME_RE.sub("", raw).strip()
            if not body:
                continue
            for minutes, seconds in stamps:
                lines.append((int(minutes) * 60.0 + float(seconds), body))
    lines.sort(key=lambda e: e[0])
    return lines


def copy_asset(src, dst):
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    shutil.copyfile(src, dst)


def main():
    if len(sys.argv) != 3:
        die("usage: pack.py PROJECT_DIR RUNTIME_DIR")
    project = os.path.abspath(sys.argv[1])
    runtime = os.path.abspath(sys.argv[2])
    manifest_path = os.path.join(project, "release.json")
    with open(manifest_path, encoding="utf-8") as f:
        rel = json.load(f)

    tracks = rel.get("tracks") or []
    if not tracks:
        die("manifest has no tracks")
    resolution = rel.get("build", {}).get("resolution", "320x240")
    if resolution not in ("320x240", "640x480"):
        die(f"unsupported resolution {resolution!r}")
    hires = 1 if resolution == "640x480" else 0
    # A build is for exactly one release: drop converted assets from the last one.
    shutil.rmtree(os.path.join(runtime, "filesystem"), ignore_errors=True)
    shutil.rmtree(os.path.join(runtime, "generated"), ignore_errors=True)
    shutil.rmtree(os.path.join(runtime, "extras"), ignore_errors=True)

    assets = os.path.join(runtime, "assets")
    shutil.rmtree(os.path.join(assets, "extras"), ignore_errors=True)
    os.makedirs(os.path.join(assets, "vis"), exist_ok=True)
    os.makedirs(os.path.join(runtime, "src", "generated"), exist_ok=True)
    os.makedirs(os.path.join(runtime, "generated"), exist_ok=True)
    for name in os.listdir(assets):
        if name.startswith("track") or name == "cover.png":
            p = os.path.join(assets, name)
            if os.path.isfile(p):
                os.unlink(p)

    fs_files = []
    c = []
    c.append('// Generated by tools/pack.py. Do not edit.\n')
    c.append('#include "release.h"\n\n')

    meta = rel.get("metadata", {})
    theme = rel.get("theme", {})
    bg = parse_color(theme.get("bg", "#101014"))
    fg = parse_color(theme.get("fg", "#f2f2f2"))
    accent = parse_color(theme.get("accent", "#ff3b30"))

    cover_rel = (rel.get("artwork") or {}).get("cover")
    cover_c = "NULL"
    bg_c = "NULL"
    if cover_rel:
        src = os.path.join(project, cover_rel)
        if not os.path.isfile(src):
            die(f"cover not found: {cover_rel}")
        copy_asset(src, os.path.join(assets, "cover.png"))
        fs_files.append("filesystem/cover.sprite")
        cover_c = '"rom:/cover.sprite"'
        # Full-bleed background: same image, scaled to the screen at runtime.
        copy_asset(src, os.path.join(assets, "bg.png"))
        fs_files.append("filesystem/bg.sprite")
        bg_c = '"rom:/bg.sprite"'

    visual_plugins = {}
    for e in rel.get("extras") or []:
        if e.get("type") == "visual":
            visual_plugins[safe_id(e.get("id", ""), "plugin")] = e

    track_structs = []
    for i, t in enumerate(tracks):
        num = i + 1
        audio_rel = t.get("audio")
        if not audio_rel:
            die(f"track {num}: missing audio")
        audio_src = os.path.join(project, audio_rel)
        if not os.path.isfile(audio_src):
            die(f"track {num}: audio not found: {audio_rel}")
        if not audio_rel.lower().endswith(".wav"):
            die(f"track {num}: packer needs WAV input")
        wav_name = f"track{num:02d}.wav"
        copy_asset(audio_src, os.path.join(assets, wav_name))
        fs_files.append(f"filesystem/track{num:02d}.wav64")

        vis_name = f"track{num:02d}.vis"
        vis_path = os.path.join(assets, "vis", vis_name)
        cache_path = vis_path + ".src"
        cache_key = (f"{audio_src}\n{os.path.getsize(audio_src)}\n"
                     f"{os.path.getmtime(audio_src):.0f}\n{BANDS}\n{FPS}\nv2\n")
        if (os.path.isfile(vis_path) and os.path.isfile(cache_path) and
                open(cache_path, encoding="utf-8").read() == cache_key):
            with open(vis_path, "rb") as f:
                header = f.read(16)
            duration = wav_duration(audio_src)
            frames = struct.unpack(">8sHHI", header)[3]
            print(f"pack: cached {audio_rel}")
        else:
            print(f"pack: analyzing {audio_rel}")
            duration, vis_data, frames = analyze(audio_src)
            with open(vis_path, "wb") as f:
                f.write(struct.pack(">8sHHI", b"RPMVIS1\0", FPS, BANDS, frames))
                f.write(vis_data)
            with open(cache_path, "w", encoding="utf-8") as f:
                f.write(cache_key)
        fs_files.append(f"filesystem/vis/{vis_name}")

        art_c = "NULL"
        art_rel = t.get("artwork")
        if art_rel:
            art_src = os.path.join(project, art_rel)
            if not os.path.isfile(art_src):
                die(f"track {num}: artwork not found: {art_rel}")
            art_name = f"track{num:02d}art.png"
            copy_asset(art_src, os.path.join(assets, art_name))
            fs_files.append(f"filesystem/track{num:02d}art.sprite")
            art_c = f'"rom:/track{num:02d}art.sprite"'

        lyrics_c = "NULL, NULL"
        nlyrics = 0
        if t.get("lyrics"):
            lrc_path = os.path.join(project, t["lyrics"])
            if not os.path.isfile(lrc_path):
                die(f"track {num}: lyrics not found: {t['lyrics']}")
            entries = parse_lrc(lrc_path)
            if not entries:
                plain = [ln.strip() for ln in open(lrc_path, encoding="utf-8")
                         if ln.strip() and not ln.lstrip().startswith("[")]
                entries = [(duration * i / max(1, len(plain)), line)
                           for i, line in enumerate(plain)]
            nlyrics = len(entries)
            if entries:
                c.append(f"static const float lt_{i}[] = {{")
                c.append(", ".join(f"{tm:.3f}f" for tm, _ in entries))
                c.append("};\n")
                c.append(f"static const char *const ll_{i}[] = {{")
                for _, text_ in entries:
                    c.append(f"    {cstr(text_)},")
                c.append("};\n")
                lyrics_c = f"lt_{i}, ll_{i}"

        title = t.get("title", f"Track {num}")
        vis_conf = t.get("visualizer") or {}
        preset_name = vis_conf.get("preset", "bars")
        preset = {"bars": 0, "wave": 1, "rings": 2, "plugin": 3}.get(preset_name, 0)
        visual_dso_c = "NULL"
        if preset == 3:
            plugin_id = safe_id(vis_conf.get("plugin", ""), "plugin")
            if plugin_id not in visual_plugins:
                die(f"track {num}: visualizer plugin not found: {plugin_id!r}")
            visual_dso_c = f'"rom:/extras/{safe_id(plugin_id, "plugin")}.dso"'
        palette = vis_conf.get("palette") or []
        color1 = safe_color(palette[0], accent) if len(palette) > 0 else accent
        color2 = safe_color(palette[1], 0x0a84ffff) if len(palette) > 1 else 0x0a84ffff
        track_structs.append(
            f'    {{ {cstr(title)}, "rom:/track{num:02d}.wav64", '
            f'"rom:/vis/{vis_name}", {art_c}, {duration:.3f}f, '
            f'{nlyrics}, {lyrics_c}, {preset}, 0x{color1:08x}, 0x{color2:08x}, '
            f'{visual_dso_c} }},'
        )

    note_structs = []
    for i, note in enumerate(rel.get("notes") or []):
        num = i + 1
        title = note.get("title", f"Page {num}")
        body = note.get("text", "")
        if body and "\n" not in body:
            text_path = os.path.join(project, body)
            if os.path.isfile(text_path):
                with open(text_path, encoding="utf-8") as f:
                    body = f.read().strip()
        image_c = "NULL"
        image_rel = note.get("image")
        if image_rel:
            image_src = os.path.join(project, image_rel)
            if not os.path.isfile(image_src):
                die(f"note {num}: image not found: {image_rel}")
            image_name = f"note{num:02d}.png"
            copy_asset(image_src, os.path.join(assets, image_name))
            fs_files.append(f"filesystem/note{num:02d}.sprite")
            image_c = f'"rom:/note{num:02d}.sprite"'
        note_structs.append(f'    {{ {cstr(title)}, {cstr(body)}, {image_c} }},')

    if note_structs:
        c.append("static const rpm64_note_t notes[] = {")
        c.extend(note_structs)
        c.append("};\n")

    extra_structs = []
    extra_mk = []
    seen_ids = set()
    for i, extra in enumerate(rel.get("extras") or []):
        num = i + 1
        kind = extra.get("type", "app")
        if kind not in ("app", "visual"):
            die(f"extra {num}: type must be 'app' or 'visual'")
        source_rel = extra.get("source")
        if not source_rel:
            die(f"extra {num}: missing source")
        source_path = os.path.join(project, source_rel)
        if not os.path.isfile(source_path):
            die(f"extra {num}: source not found: {source_rel}")
        extra_id = safe_id(extra.get("id", f"plugin{num}"), f"plugin{num}")
        while extra_id in seen_ids:
            extra_id += f"_{num}"
        seen_ids.add(extra_id)
        title = extra.get("title", extra_id)
        copy_asset(source_path, os.path.join(runtime, "extras", f"{extra_id}.c"))
        dso_path = f'"rom:/extras/{extra_id}.dso"'

        icon_c = "NULL"
        icon_rel = extra.get("icon")
        if icon_rel:
            icon_src = os.path.join(project, icon_rel)
            if not os.path.isfile(icon_src):
                die(f"extra {num}: icon not found: {icon_rel}")
            icon_ext = os.path.splitext(icon_rel)[1].lower() or ".png"
            icon_dest = os.path.join(assets, "extras", extra_id, "icon" + icon_ext)
            copy_asset(icon_src, icon_dest)
            icon_target = f"filesystem/extras/{extra_id}/icon.sprite"
            icon_c = f'"rom:/extras/{extra_id}/icon.sprite"'
            extra_mk.append(f"EXTRA_FILES += {icon_target}")
            extra_mk.append(f"{icon_target}: assets/extras/{extra_id}/icon{icon_ext}")
            extra_mk.append(f"\t@mkdir -p $(dir $@)")
            extra_mk.append(f"\t@$(N64_MKSPRITE) -o $(dir $@) $<")

        asset_files = []
        for asset_rel in extra.get("assets") or []:
            src = os.path.join(project, asset_rel)
            if os.path.isdir(src):
                for root, _, files in os.walk(src):
                    for name in files:
                        full = os.path.join(root, name)
                        rel = os.path.relpath(full, src)
                        asset_files.append((full, rel))
            elif os.path.isfile(src):
                asset_files.append((src, os.path.basename(src)))
            else:
                die(f"extra {num}: asset not found: {asset_rel}")

        for full, rel in asset_files:
            dest_rel = os.path.join(extra_id, rel)
            dest_src = os.path.join(assets, "extras", dest_rel)
            copy_asset(full, dest_src)
            if rel.lower().endswith((".png", ".jpg", ".jpeg")):
                target_rel = os.path.splitext(dest_rel)[0] + ".sprite"
                target = "filesystem/extras/" + target_rel.replace(os.sep, "/")
                source = "assets/extras/" + dest_rel.replace(os.sep, "/")
                extra_mk.append(f"EXTRA_FILES += {target}")
                extra_mk.append(f"{target}: {source}")
                extra_mk.append("\t@mkdir -p $(dir $@)")
                extra_mk.append("\t@$(N64_MKSPRITE) -o $(dir $@) $<")
            else:
                target = "filesystem/extras/" + dest_rel.replace(os.sep, "/")
                source = "assets/extras/" + dest_rel.replace(os.sep, "/")
                extra_mk.append(f"EXTRA_FILES += {target}")
                extra_mk.append(f"{target}: {source}")
                extra_mk.append("\t@mkdir -p $(dir $@)")
                extra_mk.append("\t@cp $< $@")

        extra_structs.append(
            f'    {{ {cstr(extra_id)}, {cstr(title)}, {dso_path}, {cstr(kind)}, {icon_c} }},'
        )
        extra_mk.append(f"EXTRA_DSOS += filesystem/extras/{extra_id}.dso")
        extra_mk.append(f"filesystem/extras/{extra_id}.dso: $(BUILD_DIR)/extras/{extra_id}.o")
    if extra_structs:
        c.append("static const rpm64_extra_t extras[] = {")
        c.extend(extra_structs)
        c.append("};\n")

    credits = []
    for entry in meta.get("credits", []):
        role = entry.get("role", "").strip()
        name = entry.get("name", "").strip()
        if name:
            credits.append(f"{role}: {name}" if role else name)
    if credits:
        c.append("static const char *const credits[] = {")
        for line in credits:
            c.append(f"    {cstr(line)},")
        c.append("};\n")

    c.append("static const rpm64_track_t tracks[] = {")
    c.extend(track_structs)
    c.append("};\n")
    c.append("const rpm64_release_t rpm64_release = {")
    c.append(f"    {cstr(meta.get('title', 'Untitled'))},")
    c.append(f"    {cstr(meta.get('artist', 'Unknown Artist'))},")
    c.append(f"    {cover_c},")
    c.append(f"    {bg_c},")
    c.append(f"    0x{bg:08x}, 0x{fg:08x}, 0x{accent:08x},")
    c.append(f"    {len(tracks)}, tracks,")
    c.append(f"    {len(note_structs)}, {'notes' if note_structs else 'NULL'},")
    c.append(f"    {len(extra_structs)}, {'extras' if extra_structs else 'NULL'},")
    c.append(f"    {len(credits)}, {'credits' if credits else 'NULL'},")
    c.append("};")

    with open(os.path.join(runtime, "src", "generated", "release_data.c"), "w", encoding="utf-8") as f:
        f.write("\n".join(c) + "\n")

    with open(os.path.join(runtime, "generated", "assets.mk"), "w") as f:
        f.write("FS_FILES := " + " ".join(fs_files) + "\n")
        f.write("GEN_SRC := src/generated/release_data.c\n")
    with open(os.path.join(runtime, "generated", "build.mk"), "w") as f:
        f.write(f"HIRES := {hires}\n")
    with open(os.path.join(runtime, "generated", "extras.mk"), "w") as f:
        f.write("\n".join(extra_mk) + ("\n" if extra_mk else ""))

    print(f"pack: {len(tracks)} track(s), {len(fs_files)} converted asset(s)")


if __name__ == "__main__":
    main()
