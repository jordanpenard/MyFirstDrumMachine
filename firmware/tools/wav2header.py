import pathlib, struct, sys, wave, urllib.request, os
try:
    from PIL import Image
except ImportError:
    sys.exit("error: Pillow is required to generate samples.h "
             "(pip install Pillow, or apt install python3-pil)")
from io import BytesIO

# Define the collections structure with display names, raw GitHub source URLs, and per-instrument default gains
COLLECTIONS = [
    {
        "mode": 0,
        "name": "Standard (LM-2/TR-505)",
        "instruments": [
            {"name": "Kick", "url": "https://github.com/oramics/sampled/raw/refs/heads/master/DM/LM-2/samples/kick.wav", "gain": 220, "icon": "kick.bmp"},
            {"name": "Snare", "url": "https://github.com/oramics/sampled/raw/refs/heads/master/DM/LM-2/samples/snare-m.wav", "gain": 200, "icon": "snare.bmp"},
            {"name": "Hi-hat closed", "url": "https://github.com/oramics/sampled/raw/refs/heads/master/DM/LM-2/samples/hihat-closed-short.wav", "gain": 160, "icon": "hi-hat_closed.bmp"},
            {"name": "Hi-hat open", "url": "https://github.com/oramics/sampled/raw/refs/heads/master/DM/LM-2/samples/hihat-open.wav", "gain": 170, "icon": "hi-hat_open.bmp"},
            {"name": "Clap", "url": "https://github.com/oramics/sampled/raw/refs/heads/master/DM/LM-2/samples/clap.wav", "gain": 180, "icon": "clap.bmp"},
            {"name": "Rimshot", "url": "https://github.com/oramics/sampled/raw/refs/heads/master/DM/TR-505/samples/tr505-rim.wav", "gain": 150, "icon": "rimshot.bmp"},
            {"name": "Tom high", "url": "https://github.com/oramics/sampled/raw/refs/heads/master/DM/LM-2/samples/tom-h.wav", "gain": 190, "icon": "tom_high.bmp"},
            {"name": "Tom low", "url": "https://github.com/oramics/sampled/raw/refs/heads/master/DM/LM-2/samples/tom-l.wav", "gain": 210, "icon": "tom_low.bmp"},
        ]
    },
    {
        "mode": 1,
        "name": "Percussion (CR-78/MRK-2)",
        "instruments": [
            {"name": "Cowbell", "url": "https://github.com/oramics/sampled/raw/refs/heads/master/DM/CR-78/samples/cowbell.wav", "gain": 180, "icon": "cowbell.bmp"},
            {"name": "Bongo", "url": "https://github.com/oramics/sampled/raw/refs/heads/master/DM/CR-78/samples/bongo-h.wav", "gain": 190, "icon": "bongo.bmp"},
            {"name": "Guiro", "url": "https://github.com/oramics/sampled/raw/refs/heads/master/DM/CR-78/samples/guiro-short.wav", "gain": 170, "icon": "guiro.bmp"},
            {"name": "Tambourine", "url": "https://github.com/oramics/sampled/raw/refs/heads/master/DM/CR-78/samples/tamb-short.wav", "gain": 160, "icon": "tambourine.bmp"},
            {"name": "Cabasa", "url": "https://github.com/oramics/sampled/raw/refs/heads/master/DM/LM-2/samples/cabasa.wav", "gain": 150, "icon": "cabasa.bmp"},
            {"name": "Claves", "url": "https://github.com/oramics/sampled/raw/refs/heads/master/DM/MRK-2/samples/clave.wav", "gain": 170, "icon": "claves.bmp"},
            {"name": "Conga", "url": "https://github.com/oramics/sampled/raw/refs/heads/master/DM/LM-2/samples/conga-h.wav", "gain": 200, "icon": "conga.bmp"},
            {"name": "Timbal", "url": "https://github.com/oramics/sampled/raw/refs/heads/master/DM/TR-505/samples/tr505-timbal.wav", "gain": 190, "icon": "timbal.bmp"},
        ]
    }
]

def download_collections(wav_dir, allow_missing=False):
    wav_dir.mkdir(parents=True, exist_ok=True)
    for col in COLLECTIONS:
        col_dir = wav_dir / f"mode_{col['mode']}"
        col_dir.mkdir(parents=True, exist_ok=True)
        for inst in col["instruments"]:
            filename = inst["name"].lower().replace(" ", "_").replace("-", "_") + ".wav"
            dest = col_dir / filename
            if not dest.exists():
                print(f"Downloading Mode {col['mode']} - {inst['name']} from {inst['url']}...")
                # Download to a temporary file and rename atomically
                # on success, so a failed/interrupted download never
                # leaves a partial file that later builds mistake for
                # a complete sample.
                tmp_dest = dest.with_suffix(".wav.part")
                try:
                    req = urllib.request.Request(
                        inst["url"],
                        headers={"User-Agent": "PicoDrumMachine-Builder"}
                    )
                    with urllib.request.urlopen(req) as resp, open(tmp_dest, "wb") as f:
                        f.write(resp.read())
                    tmp_dest.replace(dest)
                except Exception as e:
                    tmp_dest.unlink(missing_ok=True)
                    msg = f"failed to download {inst['name']} from {inst['url']}: {e}"
                    if not allow_missing:
                        raise SystemExit(f"error: {msg}")
                    print(f"Warning: {msg}")

# Must match SAMPLE_RATE in firmware/src/config.h: the firmware plays
# every sample at this rate, so sources are resampled to it here.
TARGET_SAMPLE_RATE = 44100

def resample_linear(samples, src_rate, dst_rate):
    """Linear-interpolation resample. Adequate for drum one-shots;
    not a substitute for a proper anti-aliased converter for
    sustained/tonal material."""
    if src_rate == dst_rate or not samples:
        return samples
    out_len = max(1, round(len(samples) * dst_rate / src_rate))
    out = []
    for i in range(out_len):
        pos = i * src_rate / dst_rate
        idx = int(pos)
        frac = pos - idx
        a = samples[idx]
        b = samples[idx + 1] if idx + 1 < len(samples) else a
        out.append(round(a + (b - a) * frac))
    return tuple(out)

def process_wav(wav_path):
    with wave.open(str(wav_path), "rb") as w:
        nchannels = w.getnchannels()
        sampwidth = w.getsampwidth()
        framerate = w.getframerate()
        nframes = w.getnframes()
        raw = w.readframes(nframes)

    if nchannels not in (1, 2):
        raise ValueError(
            f"{wav_path}: unsupported channel count {nchannels} "
            "(only mono or stereo; refusing to guess a downmix)")
    if framerate <= 0:
        raise ValueError(f"{wav_path}: invalid sample rate {framerate}")
    expected_bytes = nframes * nchannels * sampwidth
    if len(raw) < expected_bytes:
        raise ValueError(
            f"{wav_path}: truncated WAV, header claims {nframes} frames "
            f"({expected_bytes} bytes) but only {len(raw)} bytes present")

    all_samples = []
    if sampwidth == 2:
        fmt = f"<{len(raw) // 2}h"
        all_samples = list(struct.unpack(fmt, raw))
    elif sampwidth == 1:
        all_samples = [(s - 128) << 8 for s in raw]
    elif sampwidth == 3:
        for i in range(0, len(raw) - 2, 3):
            b = raw[i:i+3]
            val = int.from_bytes(b, byteorder='little', signed=True)
            all_samples.append(val >> 8)
    elif sampwidth == 4:
        for i in range(0, len(raw) - 3, 4):
            b = raw[i:i+4]
            val = int.from_bytes(b, byteorder='little', signed=True)
            all_samples.append(val >> 16)
    else:
        raise ValueError(f"Unsupported sample width {sampwidth}")

    if nchannels == 2:
        mono = [(all_samples[i] + all_samples[i + 1]) // 2
                for i in range(0, len(all_samples) - 1, 2)]
    else:
        mono = all_samples

    if framerate != TARGET_SAMPLE_RATE:
        print(f"Resampling {pathlib.Path(wav_path).name}: {framerate} Hz -> "
              f"{TARGET_SAMPLE_RATE} Hz")
    return resample_linear(tuple(mono), framerate, TARGET_SAMPLE_RATE)

def bmp_to_c_array(bmp_path: str, array_name: str) -> str:
    """
    Reads a 1-bit .bmp file and returns a formatted C 'const uint8_t[]'
    declaration ready for daschr/pico-ssd1306's ssd1306_bmp_show_image* functions.
    """
    with open(bmp_path, "rb") as f:
        raw_bytes = f.read()

    # Generates a 32x32 smaller version of the image as well
    with Image.open(bmp_path) as img:
        img = img.convert("1", dither=Image.Dither.NONE)
        img = img.resize((32, 32), Image.Resampling.NEAREST)

        buffer = BytesIO()
        img.save(buffer, format="BMP")
        small_raw_bytes = buffer.getvalue()

    lines = [f"static const uint8_t {array_name}[{len(raw_bytes)}] = {{"]
    for i in range(0, len(raw_bytes), 16):
        chunk = ", ".join(f"0x{b:02X}" for b in raw_bytes[i:i + 16])
        comma = "," if i + 16 < len(raw_bytes) else ""
        lines.append(f"    {chunk}{comma}")
    lines.append("};")

    lines.append(f"static const uint8_t {array_name}_small[{len(small_raw_bytes)}] = {{")
    for i in range(0, len(small_raw_bytes), 16):
        chunk = ", ".join(f"0x{b:02X}" for b in small_raw_bytes[i:i + 16])
        comma = "," if i + 16 < len(small_raw_bytes) else ""
        lines.append(f"    {chunk}{comma}")
    lines.append("};")

    return "\n".join(lines)

def main():
    # Missing/unreadable samples are a build error by default: a
    # silently silent instrument is worse than a failed build.
    # --allow-missing-samples restores the old silent fallback for
    # development without network/sample access.
    args = [a for a in sys.argv[1:] if a != "--allow-missing-samples"]
    allow_missing = len(args) != len(sys.argv) - 1
    if len(args) < 3:
        print("Usage: python3 wav2header.py <wav_folder> <bmp_folder> "
              "<output_header.h> [--allow-missing-samples]")
        sys.exit(1)

    wav_dir = pathlib.Path(args[0]).resolve()
    bmp_dir = pathlib.Path(args[1]).resolve()
    out_path = pathlib.Path(args[2]).resolve()

    download_collections(wav_dir, allow_missing)

    out_lines = [
        "#pragma once",
        "#include <stddef.h>",
        "#include <stdint.h>",
        "",
        "typedef struct {",
        "    const char *name;",
        "    const int16_t *data;",
        "    const uint8_t *icon;",
        "    const uint8_t *icon_small;",
        "    size_t len;",
        "    uint8_t default_gain;",
        "} InstrumentSample;",
        "",
        "typedef struct {",
        "    int mode_id;",
        "    const char *collection_name;",
        "    InstrumentSample instruments[8];",
        "} InstrumentCollection;",
        ""
    ]

    all_collection_structs = []

    for col in COLLECTIONS:
        col_dir = wav_dir / f"mode_{col['mode']}"
        inst_struct_entries = []
        
        for inst in col["instruments"]:
            filename = inst["name"].lower().replace(" ", "_").replace("-", "_") + ".wav"
            wav_path = col_dir / filename
            var_prefix = f"mode{col['mode']}_{filename[:-4]}"
            
            samples = (0,)
            if wav_path.exists():
                try:
                    samples = process_wav(wav_path)
                    print(f"Processed Mode {col['mode']} / {inst['name']}: {len(samples)} samples")
                except Exception as e:
                    if not allow_missing:
                        raise SystemExit(f"error: processing {wav_path}: {e}")
                    print(f"Warning: processing {wav_path}: {e}; using silent fallback")
            elif not allow_missing:
                raise SystemExit(
                    f"error: sample not found: {wav_path} "
                    "(use --allow-missing-samples for a silent fallback)")
            else:
                print(f"Warning: {wav_path} not found. Using silent fallback.")

            out_lines.append(f"static const size_t {var_prefix}_len = {len(samples)};")
            out_lines.append(f"static const int16_t {var_prefix}_data[{len(samples)}] = {{")
            for i in range(0, len(samples), 12):
                chunk = ", ".join(str(s) for s in samples[i : i + 12])
                out_lines.append(f"    {chunk},")
            out_lines.append("};\n")
            out_lines.append(bmp_to_c_array(bmp_dir / inst["icon"], f"{var_prefix}_icon"))

            gain = inst.get("gain", 200)

            inst_struct_entries.append(
                f'    {{"{inst["name"]}", {var_prefix}_data, {var_prefix}_icon, {var_prefix}_icon_small, {var_prefix}_len, {gain}}}'
            )

        col_struct_name = f"instrument_collection_mode_{col['mode']}"
        entries_str = ",\n".join(inst_struct_entries)
        out_lines.append(f"static const InstrumentCollection {col_struct_name} = {{")
        out_lines.append(f"    .mode_id = {col['mode']},")
        out_lines.append(f"    .collection_name = \"{col['name']}\",")
        out_lines.append(f"    .instruments = {{\n{entries_str}\n}}")
        out_lines.append("};\n")
        
        all_collection_structs.append(col_struct_name)

    col_pointers = ", ".join([f"&{s}" for s in all_collection_structs])
    out_lines.append(f"#define NUM_COLLECTIONS {len(COLLECTIONS)}")
    out_lines.append(f"static const InstrumentCollection *const instrument_collections[NUM_COLLECTIONS] = {{")
    out_lines.append(f"    {col_pointers}")
    out_lines.append("};")

    out_path.write_text("\n".join(out_lines))
    print(f"Successfully generated flexible multi-collection {out_path}.")

if __name__ == "__main__":
    main()
