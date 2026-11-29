dr_flac by David Reid (mackron/dr_libs).
Source: https://github.com/mackron/dr_libs
Pinned commit: dfbebc36e7a17a0f9511798c1bd77d96f0e74413
Retrieved file: dr_flac.h (unmodified).
The complete dual Unlicense / MIT No Attribution license is retained in the header.

MusicFlac.cpp defines DR_FLAC_NO_STDIO, DR_FLAC_NO_OGG and DR_FLAC_NO_SIMD.
CRC validation stays enabled. Only native FLAC, 8-24 bit, 8-96 kHz, 1-2 channels.
Decoder and frame scratch use one bounded PSRAM allocation (768 KiB maximum).
No metadata callbacks/artwork loading, full-song buffering or seeking UI.
