# win-loudness-eq-vst

A VST 2.4 effect version of the Windows "Loudness Equalization" broadband
automatic gain control.  It is a stereo plugin with no GUI.  The DSP is the
same clean-room port of `WMALFXGFXDSP.dll` used by
[`pw-loudness-eq`](https://github.com/xoxorwr/pw-loudness-eq).

## Build

With the MSVC toolchain (Visual Studio 2022 + Windows SDK):

```bat
build.bat
```

The resulting plugin is `build\win-loudness-eq.dll` (64-bit).  If the VST2 SDK
is not at `..\vstsdk2.4`, set `VSTSDK_DIR` before running the script.

A CMake build is also supported:

```bat
cmake -S . -B build-cmake -G "Visual Studio 17 2022" -A x64
cmake --build build-cmake --config Release
```

The DLL is then at `build-cmake\Release\win-loudness-eq.dll`.

## Test

```bat
test.bat
```

This builds the plugin and runs a smoke test that loads the DLL, checks the
metadata and parameters, verifies the impulse latency, and compares a random
stereo signal against a direct call to the reference DSP.

## Parameters

| Index | Name | Range | Default |
|---|---|---|---|
| 0 | Release | 0..8 (8 behaves like 7) | 4 |

The plugin reports its latency (`N` frames, 512 at 44.1/48 kHz) to the host.
It is an effect, not an instrument, and does not implement an editor.

## How it works

`src/leq.c` / `src/leq.h` are the unmodified DSP from the original
`pw-loudness-eq` project (MIT).  The wrapper in `src/loudness_eq.cpp`
interleaves the host's planar buffers, runs `leq_process()`, and
deinterleaves the result.  Because it uses internal buffers, in-place
processing is safe.

The algorithm sums 25 weighted bands from a 50%-overlapped real FFT, computes
a Stevens-style loudness value, and moves the gain instantly on attacks and
slowly on release.  See the original project's README for the details.
