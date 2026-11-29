#!/usr/bin/env python3
"""Generate an original test melody, or convert a local track for the 3.97 player."""
import argparse
import math
from pathlib import Path
import shutil
import struct
import subprocess
import wave


def tone(output):
    output.parent.mkdir(parents=True, exist_ok=True)
    rate = 16000
    # Original arpeggio exercise, deliberately quiet to test the small speaker.
    notes = [261.63, 329.63, 392.00, 523.25, 440.00, 349.23, 293.66, 392.00]
    with wave.open(str(output), "wb") as stream:
        stream.setparams((1, 2, rate, 0, "NONE", "not compressed"))
        for bar in range(4):
            for frequency in notes:
                frames = bytearray()
                for i in range(rate // 2):
                    t = i / rate
                    envelope = min(1.0, t / 0.02) * max(0.0, 1 - t / 0.48)
                    value = int(4500 * envelope * (math.sin(2 * math.pi * frequency * t) +
                                                  0.2 * math.sin(4 * math.pi * frequency * t)))
                    frames.extend(struct.pack("<h", value))
                stream.writeframes(frames)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, help="Local audio file to convert (requires ffmpeg)")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if args.output.exists():
        parser.error("Output already exists; choose a new filename")
    if args.input:
        executable = shutil.which("ffmpeg")
        if not executable:
            parser.error("ffmpeg is required for conversion")
        args.output.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run([executable, "-n", "-i", str(args.input), "-vn", "-ac", "1", "-ar", "16000",
                        "-c:a", "pcm_s16le", str(args.output)], check=True)
    else:
        tone(args.output)
    print(args.output)


if __name__ == "__main__":
    main()
