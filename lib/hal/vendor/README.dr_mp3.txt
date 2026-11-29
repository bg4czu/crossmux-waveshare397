dr_mp3 by David Reid (mackron/dr_libs).
Source: https://github.com/mackron/dr_libs
Pinned commit: dfbebc36e7a17a0f9511798c1bd77d96f0e74413
Retrieved file: dr_mp3.h (unmodified).
The complete dual Unlicense / MIT No Attribution license is retained in the header.
Underlying minimp3 CC0 notice is also retained there.

Local integration defines DR_MP3_NO_STDIO, DR_MP3_NO_SIMD, DR_MP3_ONLY_MP3,
and DRMP3_DATA_CHUNK_SIZE=16384 only in MusicMp3.cpp. Transform scratch and
compressed/PCM buffers live in one checked internal-RAM allocation.
Callbacks lend the fixed 16 KiB input pool and reject growth. Metadata is
skipped without loading artwork. No SDK audio-task stack change, full-song
buffer, network decoder or additional worker is introduced.
