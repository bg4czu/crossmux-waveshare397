# Waveshare 3.97 local music player

The `Music` app is compiled only for `FREEINK_DEVICE_WAVESHARE_EPAPER_397`.
It keeps existing reader/tilt settings and uses the HAL audio path. Its monochrome
now-playing screen has a musical-note cover placeholder, progress, volume and an
iPod-inspired click-wheel graphic. The graphic is not a touch input surface.

MP3 software decoding uses the pinned dr_mp3 source in `lib/hal/vendor/`.
MP3, native FLAC and PCM WAV share pause/resume, next/previous, volume and mono 16 kHz output.
AAC/M4A and Ogg FLAC are not decoded by this implementation.

FLAC uses pinned dr_flac with CRC enabled, no stdio/Ogg/SIMD. STREAMINFO is
checked before decoder allocation: 8-24 bit, 8-96 kHz, one or two channels.
Its ~1 KiB wrapper/staging buffer is checked internal memory. Decoder/frame
scratch lives in one checked PSRAM allocation, capped at 768 KiB with the
standard 256 KiB free reserve and 64 KiB contiguous reserve. The actual size
depends on maximum block size and seektable, rather than song duration.
Metadata/artwork is skipped, not loaded. Extra/growing allocations are rejected;
oversized seektables or insufficient PSRAM fail gracefully. STREAMINFO provides
duration without scanning. Known-length premature EOF reports a failure.
Files with unknown total frame count end at decoder EOF; a corrupt unknown-length
stream cannot always be distinguished from a normal end. Output is converted to
16-bit/16 kHz mono, so this does not provide lossless high-resolution output.

The first song is a built-in original 16-second speaker-test melody, generated
while streaming without SD access or an embedded PCM asset. It can be tested
immediately after flashing. Copy MP3 or PCM signed 16-bit little-endian WAVs to `/music`.
The library scans at most 512 entries and retains at most 63 filenames plus the
test melody, each under 191 bytes. It supports mono
or stereo, 8–48 kHz. Other formats can be converted locally:

```
python scripts/music_audio.py --input song.mp3 --output song.wav
```

The script requires ffmpeg, produces mono 16 kHz PCM, and refuses to overwrite
an existing output. Without `--input`, it creates an original 16-second test tune.

Controls: Left/Right select songs or skip tracks. Confirm plays/pauses. Hold
Left/Right to issue logical Up/Down and change volume by 5. Back opens the list;
Back in the list exits and stops audio. Holding Confirm opens the list and
consumes that gesture's release. Playback advances to the next song, stopping
after the last one. Invalid files stop and show an error rather than retrying.
Default volume is 90%; it is session-local. Playback does not continue after exit.

The ES8311 MCLK profile currently accepts 16 kHz. The streaming HAL downmixes
stereo and linearly resamples other rates to 16 kHz; this is intended for the
onboard mono speaker, not hi-fi output. Prefer PC conversion to 16 kHz for proper
anti-alias filtering. The WAV path retains a 512-byte input buffer and two samples,
plus file/state metadata in one checked allocation. The bounded filename table
uses a separate checked 12 KiB allocation; both are released on exit. No whole
song, second framebuffer or additional audio task is allocated. The existing
8 KiB SDK audio task streams samples. Progress refreshes every five seconds.

MP3 additionally owns one checked internal-RAM block, statically capped at 64 KiB,
containing dr_mp3's transform state, 16 KiB compressed input pool and 256 stereo
PCM frames. Placement construction runs only after the HAL memory helper succeeds;
destruction uninitializes dr_mp3 before RAII frees the block. C allocation callbacks
lend only that fixed input pool and reject growth. Artwork/ID3 data is skipped.
Pause keeps decoder, PCM staging and resampler state; exit releases them all.
No decoder allocation runs on the audio worker. Existing 8 KiB audio stack is
retained and its high-water headroom is logged once after a second of MP3 output.

Xing/Info/VBRI length metadata supplies duration without an up-front full-song
scan. Untagged streams display unknown duration (`--:--`) until EOF. A truncated
tagged stream reports playback failure rather than pretending to end normally.

The app suspends button cues for its lifetime, takes a power lock while playing,
prevents auto-sleep only during playback, stops the worker before closing the
file, and releases ownership before USB storage can mount. User power/sleep and
leaving the app stop playback. SD reads use the existing storage mutex.

Host verification compiles `test/music_player/music_player_test.cpp` and
`lib/hal/HalMusicPlayer.cpp`, `lib/hal/MusicMp3.cpp` and `lib/hal/MusicFlac.cpp` with
`-DFREEINK_DEVICE_WAVESHARE_EPAPER_397=1` and
`-I test/music_player/stubs`. Tests cover 8/16/22.05/44.1/48 kHz mono/stereo,
odd-sized padded RIFF chunks, exact output length, finite repeated EOF,
stereo downmix, byte-identical pause/resume and malformed inputs.
Optional MP3 arguments exercise CBR, VBR, mono, stereo, ID3 tags, untagged
duration, byte-identical pause/resume, allocation failure, cleanup, and EOF.
Decoded test PCM is emitted next to each host fixture for independent checks.
FLAC fixtures cover 16/24-bit mono/stereo at 44.1/48/96 kHz, exact length,
pause/resume, internal/PSRAM allocation failure, malformed headers, oversized
seektables, unknown duration, CRC corruption and truncation. Independent FFmpeg
PCM decoding plus scalar integer downmix/resampling matched all 12 generated
fixtures and the 58.88-second public-domain band test track sample for sample.
The target build reports 6,390,819/6,553,600 flash bytes and 114,260 static RAM
bytes (firmware.bin 6,396,032 bytes). These figures do not include runtime heap.

Hardware FLAC acceptance: user confirmed audible playback of the 44.1 kHz,
16-bit stereo band track on COM16. Runtime reported 41,272 PSRAM decoder bytes
and 2,588 bytes of audio task stack headroom; no panic was observed. This does
not establish real-time 96 kHz playback performance or every physical control.

Further hardware checks: hear the test tune, pause/resume and skip
repeatedly, adjust volume, exit/reenter, try invalid/truncated WAVs, power sleep,
and verify reader, tilt page-turning and USB Drive after playback. Check MUSIC
logs, free heap/largest block and audio task stack watermarks. Compilation and
host tests do not establish audible quality, bus timing or physical controls.
