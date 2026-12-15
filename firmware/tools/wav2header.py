import pathlib, struct, sys, wave, urllib.request, json, os

GITHUB_API_URL = "https://api.github.com/repos/oramics/sampled/contents/DM/TR-909/Detroit/samples"

def download_sample_pack(wav_dir):
    wav_dir.mkdir(parents=True, exist_ok=True)
    try:
        req = urllib.request.Request(
            GITHUB_API_URL,
            headers={"User-Agent": "PicoDrumMachine-Builder"}
        )
        with urllib.request.urlopen(req) as resp:
            data = json.loads(resp.read().decode())
            for item in data:
                if item["type"] == "file" and item["name"].endswith(".wav"):
                    dest = wav_dir / item["name"].lower().replace("-", "_")
                    if not dest.exists():
                        print(f"Downloading {item['name']}...")
                        urllib.request.urlretrieve(item["download_url"], str(dest))
    except Exception as e:
        print(f"Note: Could not fetch GitHub directory listing ({e}). Using existing local wavs.")

def main():
    if len(sys.argv) < 3:
        print("Usage: python3 wav2header.py <wav_folder> <output_header.h>")
        sys.exit(1)

    wav_dir = pathlib.Path(sys.argv[1]).resolve()
    out_path = pathlib.Path(sys.argv[2]).resolve()

    download_sample_pack(wav_dir)

    out_lines = [
        "#pragma once",
        "#include <stddef.h>",
        "#include <stdint.h>",
        ""
    ]

    wav_files = sorted(wav_dir.glob("*.wav"))
    if not wav_files:
        print(f"Warning: No .wav files found in {wav_dir}. Generating fallback sample arrays.")
        out_lines.extend([
            "static const size_t kick_len = 1;",
            "static const int16_t kick_data[1] = { 0 };",
            "static const size_t snare_len = 1;",
            "static const int16_t snare_data[1] = { 0 };",
            "static const size_t hihat_closed_len = 1;",
            "static const int16_t hihat_closed_data[1] = { 0 };",
            "static const size_t clap_1_len = 1;",
            "static const int16_t clap_1_data[1] = { 0 };",
            ""
        ])
    else:
        for wav_path in wav_files:
            name = wav_path.stem.lower().replace("-", "_").replace(" ", "_")
            try:
                with wave.open(str(wav_path), "rb") as w:
                    nchannels = w.getnchannels()
                    sampwidth = w.getsampwidth()
                    nframes = w.getnframes()
                    raw = w.readframes(nframes)

                all_samples = []
                if sampwidth == 2:
                    # 16-bit signed
                    fmt = f"<{len(raw) // 2}h"
                    all_samples = list(struct.unpack(fmt, raw))
                elif sampwidth == 1:
                    # 8-bit unsigned -> 16-bit signed
                    all_samples = [(s - 128) << 8 for s in raw]
                elif sampwidth == 3:
                    # 24-bit signed
                    for i in range(0, len(raw) - 2, 3):
                        b = raw[i:i+3]
                        val = int.from_bytes(b, byteorder='little', signed=True)
                        all_samples.append(val >> 8) # scale 24-bit to 16-bit
                elif sampwidth == 4:
                    # 32-bit signed
                    for i in range(0, len(raw) - 3, 4):
                        b = raw[i:i+4]
                        val = int.from_bytes(b, byteorder='little', signed=True)
                        all_samples.append(val >> 16) # scale 32-bit to 16-bit
                else:
                    print(f"Skipping {wav_path.name}: unsupported sample width {sampwidth}")
                    continue

                if nchannels == 2:
                    samples = []
                    for i in range(0, len(all_samples) - 1, 2):
                        samples.append((all_samples[i] + all_samples[i+1]) // 2)
                    samples = tuple(samples)
                else:
                    samples = tuple(all_samples)

                if not samples:
                    continue

                out_lines.append(f"static const size_t {name}_len = {len(samples)};")
                out_lines.append(f"static const int16_t {name}_data[{len(samples)}] = {{")
                for i in range(0, len(samples), 12):
                    chunk = ", ".join(str(s) for s in samples[i : i + 12])
                    out_lines.append(f"    {chunk},")
                out_lines.append("};\n")
                print(f"Processed {wav_path.name}: {len(samples)} samples (sampwidth={sampwidth}, ch={nchannels})")
            except Exception as e:
                print(f"Error processing {wav_path}: {e}")

    out_path.write_text("\n".join(out_lines))
    print(f"Successfully generated {out_path} from {len(wav_files)} WAV files.")

if __name__ == "__main__":
    main()
