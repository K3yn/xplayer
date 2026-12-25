<p align="center">
  <img src="romfs/resources/images/mainTitle.png" alt="XPLAYER Main Menu" width="400" />
</p>


A homebrew multimedia player for **Nintendo Switch**.

> **Source version:** `Version 0.3.1`

Developed with the assistance of AI tools for programming, troubleshooting, and debugging.
The ideas, decisions, integration, and direction belong to its developer. AI is a development assistant, not a replacement for human creativity or oversight.

---

| Main Menu | Menu Browser | Local Network |
| :---: | :---: | :---: |
| <img src="Docs/Screenshots/Menus/01.jpg" alt="Main Menu" width="280" /> | <img src="Docs/Screenshots/Menus/02.jpg" alt="Menu Browser" width="280" /> | <img src="Docs/Screenshots/Menus/03.jpg" alt="Local Network" width="280" /> |

| USB Storage | Configuration | About |
| :---: | :---: | :---: |
| <img src="Docs/Screenshots/Menus/04.jpg" alt="USB Storage" width="280" /> | <img src="Docs/Screenshots/Menus/05.png" alt="Configuration" width="280" /> | <img src="Docs/Screenshots/Menus/06.png" alt="About" width="280" /> |

| Video Player | Video Player (Audio Tracks) | Video Player (Subtitles) |
| :---: | :---: | :---: |
| <img src="Docs/Screenshots/Player/01.jpg" alt="Video Player" width="280" /> | <img src="Docs/Screenshots/Player/02.jpg" alt="Subtitles" width="280" /> | <img src="Docs/Screenshots/Player/03.jpg" alt="Audio Tracks" width="280" /> |


## Key Features

* **Multiple Media Sources:** Browse and play media from **Local Storage** (SD card), **Local Network** (saved SMB servers), and **USB Storage** (connected drives).
* **Playback & Controls:** Powered by `libmpv` and `FFmpeg`, with full support for both controller navigation and touchscreen input, audio/subtitle track switching, playback speed cycling, screen lock, and a Switch status overlay (battery, Wi-Fi, and clock). Set the startup audio track to **Default** or prefer a language from its metadata. Configure subtitles to stay off, use the first available track, or prefer a chosen language. Enable or disable **Resume Playback** in *Configuration > Playback* to save positions per video and choose whether to resume or start over. Choose what happens at the end of a video: play the next video, repeat the current one, pause on the final frame, or return to the browser.
* **Customizable Interface:** Choose from nine visual themes, including Monochrome, Radioactive, and Paper & Ink.
* **Modular Architecture:** Structured into dedicated areas for file browsing, per-section configuration (*Playback*, *Audio*, *Subtitles*, *Interface*), and shared UI drawing helpers.

---

## Recommended Mode: Application Mode

Launching **XPLAYER** in **Application Mode** is strongly recommended (for example, using an installed forwarder or opening the Homebrew Menu from a game while holding `R`).

Running in **Applet Mode** restricts available system memory, which can cause playback instability, errors, or application crashes on demanding media files or high resolutions.

---

## Controls Overview

### Menus & File Browser
* **D-Pad / Left Stick:** Navigate menus, categories, sources, and file lists.
* **A / Right:** Open selection or move focus into content/files.
* **B / Left:** Go back, move to parent folder/sources, or return to the previous menu.
* **Y (SMB Servers):** Edit a saved SMB server configuration.
* **+ (Plus):** Exit to the main menu or close the application.

### Video Player
* **A:** Play / Pause (or confirm when navigating player controls / track selectors).
* **Left / Right:** Seek backward / forward (`10s`).
* **Stick Up / Down:** Activate/deactivate circular control bar navigation or adjust volume/brightness.
* **B:** Return to the file browser.
* **+ (Plus):** Return to the main menu.

---

## Roadmap & Upcoming Work

* Expanding the **Playback**, **Audio**, and **Subtitles** configuration sections with dedicated options.
* Continuing UI polish and stability improvements across local, SMB, and USB playback.

---

## Known Issues

- Crashes when playing videos via Samba (returns to the browser).
- Program closes when a USB drive is removed while a video is playing.
- Total crash when playing a large video in applet mode.

---

## Building from Source

Requires devkitPro (devkitA64, libnx and Switch portlibs) with SDL2 / SDL2_ttf, FFmpeg, libmpv, libass, libplacebo, libsmb2, ntfs-3g, lwext4, freetype, harfbuzz, fribidi, libpng, libjpeg and graphics codecs/dependencies (EGL, GLESv2, glad, drm_nouveau, dav1d, …) configured for Nintendo Switch. libusbhsfs is bundled in libs/. Build with make -j4.

## Credits & Disclaimer

Developer: K3yn.

XPLAYER is an independent homebrew project provided "as is", without warranties of functionality or compatibility across all files or setups.

Technologies: devkitPro / libnx, SDL2, FFmpeg, and libmpv.
