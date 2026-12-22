# OBS Status Overlay (windows only).

+Present version consists of following notifications :
- Stream Started/Stopped
- Recording Started/Stopped
- Replay Buffer Started/Stopped
- Replay Buffer Saved
- Microphone Muted/Unmuted
+Additionally you can customize sounds for all the above notifications separately.

I'm New to this GitHub too please download this release from "releases tab" (source files and final plugin is mixed together)
or u can download from "branches" from main repo, sorry in advance.

How to install:
- Download and extract from releases
- Close OBS program if it is opened
- Open "OBS Indicators Overlay V1" folder
- Copy "obs-plugins" folder and paste it in "C:\Program Files\obs-studio" folder (replace if you installed any previous version) and you can find the plugin in Tools tab inside OBS studio Menu bar. (Ref. Screenshot 1 from releases page)

Extra Non-Important Notes:

I've ditched telemetry bloated "Nvidia Instant Reply" and all that GeForce Experience crap long ago and moved to OBS but being used to convenience of Nvidia's in-game overlay and indications for soo long i miss that part for past couple of years but now with the help of Claude Code i have made this plugin.
I've no experience in writing programs and very little UI designing skill, First version so Test it Use it and Give feedback.
Also give additional not so complicated ideas to add to this and i want to keep this plugin simple/less bloated, Thankyou.

Auto generated info:


## What it shows

| Event | Desktop (notification) | Full screen (dot) |
|---|---|---|
| Streaming started / stopped | "Streaming started/stopped" | **Blue** dot while live, ring when stopped |
| Recording started / stopped | "Recording started/stopped" | **Red** dot while recording, ring when stopped |
| Replay buffer started / stopped | "Replay buffer started/stopped" | **Green** dot while active, ring when stopped |
| Replay clip saved | "Replay saved" | Extra green dot with a halo for a few seconds |
| Microphone / desktop audio muted / unmuted | "Microphone muted" etc. | Amber ring (muted) / dot (unmuted) |

Corner (top-left, top-right, bottom-left, bottom-right), display, margin, dot size and
notification time: **Tools -> Status Overlay Settings...** (has a Test button).
The **Sounds** tab lets you pick a custom .wav/.mp3/.wma per event (empty = silent). Sounds play through
your default output, so OBS desktop audio capture will pick them up.

## Build and install (Windows, OBS 30+)

**Option A - no tools on your PC (GitHub builds it):**
1. Create a new GitHub repository and upload everything in this folder (keep `.github/`).
2. Open the repo's **Actions** tab -> "Build OBS plugin (Windows)" -> wait for the green check.
3. Open the run and download the artifact `obs-status-overlay-windows-x64`.
4. Copy its contents (the `obs-plugins` folder) into `C:\Program Files\obs-studio\` and merge
   when asked, so the DLL ends up in `C:\Program Files\obs-studio\obs-plugins\64bit\`.

**Option B - build locally:** install Visual Studio 2022 (Desktop C++), CMake and Git, then run
`pwsh ./build-windows.ps1`. The result is in `dist\obs-status-overlay\` (and a zip next to it);
copy it into the OBS folder as in step 4.

Restart OBS, then open **Tools -> Status Overlay Settings...**. If the menu item is missing, check
**Help -> Log Files -> View Current Log** for `[obs-status-overlay]`.

## Notes / limits

* Full-screen detection and the "hide from capture" option are Windows only. Other platforms get the
  desktop notifications but no full-screen detection.
* Works over borderless/windowed-fullscreen and modern flip-model fullscreen. A game in true legacy
  exclusive fullscreen may hide any window; switch it to borderless if the dot does not appear.
* The overlay is excluded from OBS captures by default so it never appears in your recording.
