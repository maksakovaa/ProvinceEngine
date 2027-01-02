# Silent video playback

The SDL media backend uses FFmpeg libraries to decode video frames on a dedicated
worker thread. The worker converts decoded frames to RGBA and places them in a
bounded queue (four frames). The main thread consumes due frames and uploads
them to an SDL streaming texture; SDL renderer and texture operations never run
on the decoder thread. Audio streams are intentionally ignored: the engine does
not open an audio device or decode audio packets.

## Build dependencies

CMake discovers FFmpeg through pkg-config and requires these development
modules: `libavformat`, `libavcodec`, `libavutil`, and `libswscale`.

Debian/Ubuntu:

```sh
sudo apt install pkg-config libavformat-dev libavcodec-dev libavutil-dev libswscale-dev
```

CachyOS / Arch Linux:

```sh
sudo pacman -S --needed pkgconf ffmpeg
```

MSYS2 UCRT64:

```sh
pacman -S mingw-w64-ucrt-x86_64-pkgconf mingw-w64-ucrt-x86_64-ffmpeg
```

Run CMake from the matching toolchain environment so pkg-config resolves the
same architecture as SDL3.

## Runtime

A C++ `Location` requests a video using its logical media ID and
`MediaType::Video`. The media catalog maps that ID to a relative file path.
The backend validates the path, opens the first decodable video stream, ignores
all other streams, and exposes the current frame as an SDL texture for the
Viewport. Video resources are released with their media handle. Releasing a video signals
the worker to stop and joins it before its decoder state is destroyed. If the
frame queue fills, decoding waits for the main thread to consume frames rather
than growing memory without bound.

Supported containers and codecs depend on the FFmpeg build installed on the
target system. The first implementation loops video from the beginning and
does not provide audio, seeking, or user-facing playback controls.
