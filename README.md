<div align="center">

<img src="resources/icons/app.svg" alt="Subtitle Generator AI app icon: a video screen with an audio waveform, subtitle lines and an AI sparkle" width="128" height="128" />

# Subtitle Generator AI

### Free offline AI subtitle generator for Windows, macOS and Linux  powered by OpenAI Whisper

**Turn any video into accurate subtitles (SRT) or burned-in captions with one click.<br/>
100% local: no cloud, no account, no upload, no subscription.**

[![Download for Windows](https://img.shields.io/badge/Download-Windows%20Installer-E8872A?style=for-the-badge&logo=windows&logoColor=white)](https://github.com/InboraStudio/Subtitle-Generator-AI/releases/latest)
[![Latest release](https://img.shields.io/github/v/release/InboraStudio/Subtitle-Generator-AI?style=for-the-badge&color=2b2b2b)](https://github.com/InboraStudio/Subtitle-Generator-AI/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/InboraStudio/Subtitle-Generator-AI/total?style=for-the-badge&color=2b2b2b)](https://github.com/InboraStudio/Subtitle-Generator-AI/releases)
[![Discord](https://img.shields.io/badge/Discord-Join%20the%20community-5865F2?style=for-the-badge&logo=discord&logoColor=white)](https://discord.gg/pVA8NZ5mru)

[![Platforms](https://img.shields.io/badge/platform-Windows%20%7C%20macOS%20%7C%20Linux-informational?style=flat-square)](#download)
[![Engine](https://img.shields.io/badge/engine-whisper.cpp-informational?style=flat-square)](https://github.com/ggml-org/whisper.cpp)
[![Built with](https://img.shields.io/badge/built%20with-C%2B%2B17%20%2B%20Qt%206-informational?style=flat-square)](#build-from-source)
[![GPU](https://img.shields.io/badge/GPU-Vulkan%20%7C%20CUDA%20%7C%20ROCm%20%7C%20Metal-informational?style=flat-square)](#gpu-acceleration)

<br/>

<img src="docs/images/offline-ai-subtitle-generator-batch-processing.png" alt="Subtitle Generator AI batch-processing five videos offline with Whisper: live progress, ETA and per-file status" width="900" />

<sub>Batch subtitling five videos on a laptop CPU  everything runs on your own machine.</sub>

</div>

---

**Subtitle Generator AI** is a free desktop app that automatically creates subtitles for
video files using [OpenAI Whisper](https://github.com/openai/whisper) speech recognition,
running entirely on your own computer through
[whisper.cpp](https://github.com/ggml-org/whisper.cpp). Drop in videos, press **Start**,
and get time-synced `.srt` subtitle files  plus, if you want, a copy of each video with
the subtitles burned in. It supports **99 spoken languages**, processes **whole folders in
one batch**, and works **offline after a one-time model download**. Made by
[Inbora Studio](https://github.com/InboraStudio).

## Contents

- [Why Subtitle Generator AI](#why-subtitle-generator-ai)
- [Download](#download)
- [How to generate subtitles for a video](#how-to-generate-subtitles-for-a-video-in-3-steps)
- [Features](#features)
- [Screenshots](#screenshots)
- [Choosing a Whisper model](#choosing-a-whisper-model)
- [FAQ](#faq)
- [How it works](#how-it-works)
- [Build from source](#build-from-source)
- [Changelog](#changelog)
- [Roadmap](#roadmap)
- [Community and support](#community-and-support)

## Why Subtitle Generator AI

| | Subtitle Generator AI | Typical online subtitle tools |
| :--- | :--- | :--- |
| **Privacy** | Video never leaves your PC | Video is uploaded to a server |
| **Cost** | Free, unlimited minutes | Often per-minute pricing or monthly plans |
| **Internet** | Only for the one-time model download | Required for every video |
| **Batch processing** | Whole folders, parallel jobs | Usually one file at a time |
| **Burned-in captions** | Built in, with live style preview | Often a separate paid step |
| **Accuracy** | Choose Whisper Tiny → Large v3 | Fixed by the service |

Ideal for **YouTubers, podcasters, educators, students, journalists, translators,
accessibility work** and anyone who needs captions for **sensitive or unpublished footage**
that must not be uploaded.

## Download

| Platform | File | Notes |
| :--- | :--- | :--- |
| **Windows 10 / 11 (64-bit)** | [`SubtitleGeneratorAI-Setup-<version>.exe`](https://github.com/InboraStudio/Subtitle-Generator-AI/releases/latest) | One-click installer. No admin rights needed. |
| Windows (no install) | [`SubtitleGeneratorAI-Windows-<version>-portable.zip`](https://github.com/InboraStudio/Subtitle-Generator-AI/releases/latest) | Unzip anywhere and run `SubtitleGeneratorAI.exe`. |
| macOS (Apple Silicon / Intel) | [`.dmg`](https://github.com/InboraStudio/Subtitle-Generator-AI/releases/latest) | Metal GPU acceleration on Apple Silicon. |
| Linux (x86-64) | [`.AppImage`](https://github.com/InboraStudio/Subtitle-Generator-AI/releases/latest) | `chmod +x` and run. Needs `ffmpeg` installed. |

> If a release does not list a file for your platform yet, [build from source](#build-from-source) 
> it is a few commands on Linux and macOS.

**Nothing else to install.** The Windows installer bundles the Whisper engine, FFmpeg and
every runtime library, so there are no "missing DLL" errors and no FFmpeg setup. On first
launch the app offers to download a Whisper model sized for your PC; after that it works
fully offline.

## How to generate subtitles for a video in 3 steps

1. **Install and open** Subtitle Generator AI. On first launch, click **Choose a Model** and
   download the model the Model Manager recommends for your PC (one-time).
2. **Add videos**  drag and drop files or whole folders onto the window, or use
   **Add Files / Add Folder**. You can also drop videos straight onto the app's desktop
   icon.
3. **Press Start Processing.** Each video gets a `.srt` subtitle file in your output folder,
   and (optionally) a `<name>_subbed.mp4` copy with the subtitles burned in.

That's it  open the `.srt` in any video player (VLC, MPC-HC, mpv, Windows Media Player),
upload it to YouTube, or import it into Premiere Pro, DaVinci Resolve or CapCut.

## Features

**Transcription**
- **Automatic speech-to-text** with OpenAI Whisper, from Tiny (fast) to Large v3 (most accurate)
-  **99 spoken languages** with automatic language detection
-  **Fast mode** (greedy decoding) or **accurate mode** (beam search)
-  **GPU acceleration**: NVIDIA (CUDA), AMD (ROCm/HIP or Vulkan), Intel (Vulkan), Apple Silicon (Metal)  or CPU only

**Workflow**
-  **Batch processing**: queue hundreds of videos, scan folders recursively, run several jobs in parallel
-  **Pause, resume and cancel** a batch; live progress, elapsed time and ETA per batch
-  Works with **MP4, MKV, AVI, MOV, WEBM, FLV, WMV, M4V, TS, MTS, M2TS, MPG, MPEG**
-  **Model Manager** recommends the best Whisper model for your RAM and downloads it in one click

**Output**
-  **SRT subtitle files** with accurate timestamps, ready for YouTube and any editor
-  **Burned-in (hardcoded) subtitles** exported as MP4 (H.264 + AAC)
-  **Subtitle styling**  font, size, colour, outline and position  with a **live preview**
-  **Optional translation** into 24 languages through a self-hosted [LibreTranslate](https://github.com/LibreTranslate/LibreTranslate) server

**Desktop app**
-  **100% offline and private**  no telemetry, no account, no cloud
-  Clean dark interface with live CPU / RAM / GPU usage and a filterable log console
-  Remembers all settings, window size and position between sessions
-  Keyboard shortcuts for everything (see [FAQ](#are-there-keyboard-shortcuts))

## Screenshots

<table>
<tr>
<td width="50%"><img src="docs/images/subtitle-generator-ai-video-queue.png" alt="Video queue: drag and drop videos and folders into Subtitle Generator AI" /><br/><b>Video queue</b> — drop files or whole folders.</td>
<td width="50%"><img src="docs/images/subtitle-generator-ai-settings-live-preview.png" alt="Subtitle style settings with live preview of burned-in captions" /><br/><b>Settings</b> — model, subtitle style with live preview, export and translation.</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/whisper-model-manager-download.png" alt="Whisper Model Manager recommending and downloading the best model for the PC" /><br/><b>Model Manager</b> — recommends a Whisper model for your RAM.</td>
<td width="50%"><img src="docs/images/subtitle-generator-ai-batch-complete.png" alt="Batch complete: all five videos subtitled successfully" /><br/><b>Done</b> — open the output folder straight from each row.</td>
</tr>
</table>

**Burned-in subtitles** produced by the app (white text, black outline, bottom centre):

<img src="docs/images/burned-in-subtitles-example.png" alt="Example frame of a video with AI-generated subtitles burned in" width="720" />

**The generated `.srt` file** for that video:

```srt
1
00:00:00,000 --> 00:00:04,020
Good morning everyone, and thank you for joining us.

2
00:00:04,020 --> 00:00:11,460
Today we are introducing a faster, simpler way to create subtitles for every video you publish.

3
00:00:11,460 --> 00:00:16,000
It works offline, it is free, and it takes a single click.
```

## Choosing a Whisper model

Download models from the in-app **Model Manager**; it highlights the recommended one for
your PC. Bigger models are more accurate but slower and need more memory.

| Model | Download | RAM needed | Languages | Best for |
| :--- | ---: | ---: | :--- | :--- |
| Tiny / Tiny (English) | 75 MB | ~0.5 GB | 99 / English | Quick drafts, very old PCs |
| Base / Base (English) | 142 MB | ~1 GB | 99 / English | Fast everyday English captions |
| Small / Small (English) | 466 MB | ~2 GB | 99 / English | Good balance of speed and accuracy |
| Medium / Medium (English) | 1.5 GB | ~5 GB | 99 / English | High accuracy, accents, noisy audio |
| Large v2 | 2.8 GB | ~10 GB | 99 | Very high accuracy |
| **Large v3** | 2.8 GB | ~10 GB | 99 | **Best accuracy**, especially non-English |

> **Tip:** the `(English)` models are faster and slightly more accurate for English-only
> videos. For any other language, use a multilingual model.

Models are stored outside the app, so updates and reinstalls keep them:
`%LOCALAPPDATA%\SubtitleGeneratorAI\models` (Windows),
`~/Library/Application Support/SubtitleGeneratorAI/models` (macOS),
`~/.local/share/SubtitleGeneratorAI/models` (Linux).

## FAQ

### How do I generate subtitles for a video for free, without uploading it?
Install Subtitle Generator AI, download a Whisper model once from the Model Manager, add
your videos and press **Start Processing**. Transcription runs locally with whisper.cpp,
so the video never leaves your computer and there is no usage limit or fee.

### Does it work offline?
Yes. Internet is only used to download a Whisper model the first time (and optionally to
check for updates). After that, transcription, subtitle export and burning captions into
video all work with no connection.

### Is it really free?
Yes. There are no accounts, subscriptions, watermarks or per-minute limits.

### Which languages does it support?
Whisper recognises **99 spoken languages**, including English, Spanish, French, German,
Hindi, Arabic, Chinese, Japanese, Korean, Portuguese, Russian, Indonesian and Turkish.
Leave the language on **Auto Detect** or pick it in Settings. Optional translation of the
subtitles into 24 languages is available through a self-hosted LibreTranslate server.

### What subtitle formats does it create?
It writes standard **SubRip (`.srt`)** files, which work with YouTube, VLC, Premiere Pro,
DaVinci Resolve, Final Cut (via import), CapCut and almost every player. It can also export
an **MP4 with hardcoded (burned-in) subtitles** for social media, where soft subtitles are
often not supported.

### How accurate is it?
Accuracy depends on the model and the audio. Large v3 is very accurate on clear speech; Small and Medium are a good balance on most PCs; Tiny and Base are fast but
make more mistakes with names, accents and background noise. You can always edit the
`.srt` in any text editor.

### How fast is it? Do I need a GPU?
No GPU is required. On a modern CPU, small models transcribe faster than real time; the
demo above (five short clips, Tiny model) finished in 13 seconds including burning in the
subtitles. A GPU (NVIDIA, AMD, Intel or Apple Silicon) makes the large models much faster.

### Why isn't my NVIDIA GPU used? I installed the CUDA Toolkit / cuDNN.
You don't need the CUDA Toolkit or cuDNN. Windows releases use **Vulkan**, which works on
NVIDIA, AMD and Intel GPUs with just a normal, up-to-date graphics driver. Releases before
v2.1 were built CPU-only, so update to the latest release. After loading a model the log
shows the device in use, for example `Inference: GPU - NVIDIA GeForce RTX 4070 (Vulkan0)`.
If it says `Inference: CPU`, update your graphics driver. A native CUDA build is also
possible from source; see [GPU acceleration](#gpu-acceleration).

### Is there a maximum video length?
No. Hour-long videos work; time and disk space are the only costs. The app writes a
temporary 16 kHz audio track (about 115 MB per hour) and, when burning subtitles in,
re-encodes the whole video, which on a CPU can take roughly as long as the video itself.
If burning in fails, the `.srt` is kept and the job shows FFmpeg's error message.

### Can I subtitle many videos at once?
Yes. Add files or whole folders (subfolders are scanned too), then press Start. Increase
**Parallel Jobs** in Settings to process several videos at the same time if you have
enough RAM. You can pause, resume or cancel the batch at any time.

### Can I change how burned-in subtitles look?
Yes. In **Settings → Subtitle Appearance** choose the font, size, colour, outline thickness
and position (nine positions). The preview next to the controls shows exactly how the
captions will be rendered.

### Is it a good alternative to paid or cloud subtitle services?
For most videos, yes: it runs OpenAI's open Whisper speech-recognition models locally,
for free and without limits, and keeps your footage private. Cloud tools can still be handy
for collaborative editing in a browser.

### Are there keyboard shortcuts?
| Shortcut | Action |
| :--- | :--- |
| `Ctrl+O` / `Ctrl+Shift+O` | Add files / add a folder |
| `Ctrl+Enter` | Start processing |
| `Ctrl+1` / `Ctrl+2` / `Ctrl+3` | Input / Settings / Progress page |
| `Ctrl+M` | Open the Model Manager |
| ``Ctrl+` `` | Show or hide the log console |
| `Delete` | Remove selected files from the queue |
| `F11` | Maximise / restore the window |

### Where are my settings and logs?
Settings are saved automatically (Windows registry under
`HKCU\Software\SubtitleGeneratorAI`). Logs are in
`%LOCALAPPDATA%\SubtitleGeneratorAI\SubtitleGeneratorAI\logs` on Windows; you can also view,
filter, copy and save them from the in-app **Console**.

### Windows SmartScreen warns about the installer. Is it safe?
New, unsigned apps can trigger SmartScreen until they build up reputation. Click
**More info → Run anyway**. You can verify the download against `SHA256SUMS.txt` attached to
every release, or build the app yourself from this repository.

## How it works

```mermaid
flowchart LR
    A[Video file<br/>MP4 MKV MOV ...] -->|FFmpeg| B[16 kHz mono audio]
    B -->|whisper.cpp<br/>Whisper model| C[Timed transcript]
    C -->|optional| D[LibreTranslate<br/>translation]
    C --> E[.srt subtitles]
    D --> E
    E -->|FFmpeg + libass<br/>optional| F[MP4 with<br/>burned-in subtitles]
```

- **Audio extraction:** FFmpeg decodes the video's audio track to 16 kHz mono PCM.
- **Speech recognition:** [whisper.cpp](https://github.com/ggml-org/whisper.cpp), a C/C++
  port of OpenAI Whisper, runs the selected model on the CPU or GPU (via ggml).
- **Subtitles:** segments with start/end timestamps are written as SubRip `.srt`.
- **Burn-in:** FFmpeg's `subtitles` filter (libass) renders the captions with your style
  and re-encodes the video as H.264/AAC MP4.
- **App:** native C++17 with Qt 6  a small, fast desktop app with no Python, Electron
  or browser runtime.

## Build from source

<details>
<summary><b>Requirements</b></summary>

- CMake 3.25+
- A C++17 compiler: GCC 13+, Clang 15+ or MSVC 2022
- Qt 6.8+ (Widgets, Core, Concurrent, Network)
- FFmpeg at runtime (bundled automatically in Windows release builds)
- Internet access on the first configure: whisper.cpp is pinned as `third_party/whisper.cpp`,
  and CMake downloads that exact commit automatically when the folder is empty (a fresh
  `git clone` or the GitHub "Source code" archive)

</details>

```bash
git clone https://github.com/InboraStudio/Subtitle-Generator-AI.git
cd Subtitle-Generator-AI
```

<details>
<summary><b>Windows (MSYS2 UCRT64)  one-step installer build</b></summary>

Install [MSYS2](https://www.msys2.org) and [Inno Setup 6](https://jrsoftware.org/isdl.php), then in a UCRT64 shell:

```bash
pacman -S mingw-w64-ucrt-x86_64-toolchain mingw-w64-ucrt-x86_64-cmake \
          mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-qt6-base \
          mingw-w64-ucrt-x86_64-qt6-tools
```

Double-click **`build_installer.bat`** (or run `bash scripts/package-windows.sh`). It fetches
the pinned whisper.cpp, builds a release, bundles Qt, the runtime and FFmpeg, verifies that
no DLL is missing on a clean PC, and writes the installer and portable zip to `dist\`.

For a quick development build instead:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./deploy.sh            # copy Qt + runtime DLLs next to the exe
```

> **"The procedure entry point `qResourceFeatureZstd` could not be located"** means a
> different `Qt6Core.dll` was picked up from `PATH`. Run `./deploy.sh` so the exe ships
> with its own matching DLLs.

</details>

<details>
<summary><b>Linux</b></summary>

```bash
# Arch / CachyOS
sudo pacman -S base-devel cmake ninja qt6-base ffmpeg
# Debian / Ubuntu
sudo apt install build-essential cmake ninja-build qt6-base-dev libgl1-mesa-dev ffmpeg
# Fedora
sudo dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel ffmpeg

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/bin/SubtitleGeneratorAI
```

For a Vulkan build, also install the Vulkan headers, loader, SPIR-V headers and `glslc`
(e.g. `vulkan-headers spirv-headers shaderc vulkan-icd-loader` on Arch,
`libvulkan-dev spirv-headers glslc` on Debian/Ubuntu) and add `-DGPU_BACKEND=vulkan`.

</details>

<details>
<summary><b>macOS (Apple Silicon or Intel)</b></summary>

```bash
make deps      # brew install cmake ninja qt ffmpeg
make           # fetches the pinned whisper.cpp, configures and builds
make run
```

The `Makefile` builds for the machine's native architecture (arm64 on Apple Silicon, even
from a Rosetta terminal). `make doctor` prints the detected toolchain. Metal GPU
acceleration is enabled automatically.

</details>

### GPU acceleration

Inference runs on the CPU by default. Choose a GPU backend when configuring:

| `-DGPU_BACKEND=` | Hardware | Extra build dependencies |
| :--- | :--- | :--- |
| `none` *(default)* | CPU only | — |
| `vulkan` | AMD, Intel, NVIDIA | Vulkan headers + loader, `glslc`, SPIR-V headers |
| `cuda` | NVIDIA | CUDA Toolkit |
| `hip` | AMD (ROCm) | ROCm / HIP toolchain |

On macOS, Metal is enabled automatically  leave `GPU_BACKEND` at `none`. Vulkan is the
recommended choice for AMD and Intel GPUs: no vendor SDK, and recent hardware gets
cooperative-matrix (tensor core) kernels through ggml.

**Windows:** `scripts/package-windows.sh` / `build_installer.bat` build with Vulkan by
default (`GPU_BACKEND=none` for CPU-only). Add the Vulkan build tools to MSYS2 first:

```bash
pacman -S mingw-w64-ucrt-x86_64-vulkan-headers mingw-w64-ucrt-x86_64-vulkan-loader \
          mingw-w64-ucrt-x86_64-shaderc mingw-w64-ucrt-x86_64-spirv-headers
```

**CUDA on Windows** needs Visual Studio 2022 (MSVC), because `nvcc` does not work with the
MinGW toolchain. Use CUDA Toolkit 12.8+ for RTX 50-series cards. From a
*x64 Native Tools Command Prompt for VS 2022*, with Qt for MSVC installed:

```bat
cmake -S . -B build-cuda -G Ninja -DCMAKE_BUILD_TYPE=Release -DGPU_BACKEND=cuda ^
      -DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64
cmake --build build-cuda
```

After loading a model, the log line `Inference: GPU - <device>` confirms the GPU is in use.

### Making a release

Releases build themselves. GitHub Actions ([`release.yml`](.github/workflows/release.yml))
builds the Windows installer, portable zip, Linux AppImage and macOS DMGs (Apple Silicon and
Intel) and attaches them, plus `SHA256SUMS.txt`, to the release. It takes about 30–45 minutes.
Do either of these:

- **On the website:** *Releases → Draft a new release*, choose or create a tag (e.g.
  `v2.1.0`), write notes, and press **Publish**. Don't upload files yourself; they are
  added automatically.
- **From the command line:**

  ```bash
  git tag v2.1.0
  git push origin v2.1.0      # creates the release with auto-generated notes
  ```

Use version tags like `v2.1.0`; the number becomes the app's version. Other tag names
(e.g. `beta`) still build, using the version from `CMakeLists.txt`.

Every push to `main` and every pull request also builds all platforms, so problems show up
before release day. Those test builds are under the run's **Artifacts** in the
[Actions tab](https://github.com/InboraStudio/Subtitle-Generator-AI/actions).

## Changelog

**Latest: v2.2.2**: no more crash when transcription starts on older CPUs
(no AVX2) or with a faulty graphics driver; new **Use GPU** setting.
**v2.2.1**: models now load from folders with non-English names
(e.g. a Windows user name in Chinese or Cyrillic). **v2.2.0**: new app icon, Stop/Cancel now really stops running jobs,
fixes for odd-size video burn-in, same-name files overwriting each other,
translation hangs and broken model downloads.
See [CHANGELOG.md](CHANGELOG.md) for every release.

## Roadmap

- [x] whisper.cpp integration with GPU backends (Vulkan, CUDA, ROCm, Metal)
- [x] Batch queue with parallel jobs, pause / resume / cancel
- [x] Burned-in subtitles with live style preview
- [x] One-click Windows installer with everything bundled
- [ ] More export formats (VTT, ASS) and a built-in subtitle editor
- [ ] Real-time microphone transcription
- [ ] Speaker diarization (who said what)

Have an idea? [Open an issue](https://github.com/InboraStudio/Subtitle-Generator-AI/issues) or tell us on Discord.

## Community and support

- **Discord:** [discord.gg/pVA8NZ5mru](https://discord.gg/pVA8NZ5mru)  help, feedback and new releases
- **Bugs and feature requests:** [GitHub Issues](https://github.com/InboraStudio/Subtitle-Generator-AI/issues)
- **Like the project?** Star the repo  it helps other people find a free, private subtitle generator.

## Credits

**Made by [Inbora Studio](https://github.com/InboraStudio) (Dr Chamyoung).**

Built on the shoulders of [OpenAI Whisper](https://github.com/openai/whisper),
[whisper.cpp / ggml](https://github.com/ggml-org/whisper.cpp), [Qt](https://www.qt.io) and
[FFmpeg](https://ffmpeg.org). Windows builds include FFmpeg from
[BtbN/FFmpeg-Builds](https://github.com/BtbN/FFmpeg-Builds) (GPL); its licence ships in the
app's `bin` folder.

<div align="center">
<sub>Subtitle Generator AI  free offline AI subtitle generator · automatic captions · speech to text · SRT generator · Whisper desktop app for Windows, macOS and Linux</sub>
</div>
