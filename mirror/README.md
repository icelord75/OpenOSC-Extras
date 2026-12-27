# OpenOSC Mirror 0.1

Show the actual ZOYI ZT703S display on your computer. Change settings on the instrument and the audience sees the same menus, traces and meter readings. Capture the window in OBS or save a clean PNG. OBS integration has not been tested.

[Download the pre-release](https://github.com/icelord75/OpenOSC-Extras/releases/tag/mirror-v0.1) · [Windows guide](windows/README.md) · [Linux guide](linux/README.md)

| Scope · Linux | Multimeter · Windows EXE under Wine |
|:---:|:---:|
| ![Two-channel scope display](../images/mirror-scope.png) | ![AC voltage in the DMM view](../images/mirror-dmm.png) |

Both images came from a physical ZT703S running OpenOSC 0.24.5-bridge-r2f. Mirror needs OpenOSC with DISP:DATA? support. The stock ZOYI firmware is unsupported. You do not need the Bridge add-on.

> **Stop USB-UART Bridge before connecting.** Mirror repeatedly requests screenshots over the USB serial port. An active bridge would forward the requests to your UART target. Close Mirror before starting Bridge.

## Choose a build

| System | Package | Connection |
|---|---|---|
| Windows x64 | [Portable ZIP](https://github.com/icelord75/OpenOSC-Extras/releases/download/mirror-v0.1/OpenOSC-Mirror-0.1-windows-x86_64.zip) | Extract and run OpenOSC-Mirror.exe. Right-click, select the instrument COM port and confirm Bridge is off. Repeat after disconnect. |
| Linux x86-64 | [AppImage](https://github.com/icelord75/OpenOSC-Extras/releases/download/mirror-v0.1/OpenOSC-Mirror-0.1-ubuntu22.04plus-x86_64.AppImage) | Make executable and run. Automatic reconnect by serial number. |

[SHA-256 checksums](https://github.com/icelord75/OpenOSC-Extras/releases/download/mirror-v0.1/SHA256SUMS)

## Presenting

Right-click for controls. Use **B** for borderless, **F11** for full screen, **T** for always on top and **1–9** for scale. **H** toggles FPS. **S** saves the native 320 × 240 image without the FPS overlay. **Q** closes the viewer.

The display uses a 4:3 aspect ratio. Expect a few updates per second. On our ZT703S the USB CDC baseline ranged from 1.8 FPS at 100 µs/div to 4.4 FPS in multimeter mode. Short events can fall between frames.

## Test coverage

- **Windows x64** — the unsigned native EXE was tested under Wine 10 on Linux. A simulated COM port supplied fragmented red and blue test frames. The same EXE then captured 12 frames from the ZT703S over a Wine COM mapping and saved a DMM screenshot. Native Windows, interactive COM selection and Windows USB drivers remain unverified.
- **Linux x86-64** — the AppImage received real USB frames in isolated Ubuntu 22.04 and 24.04 userspaces with Xvfb on a shared kernel. Eight tests passed in each environment. PNG pixels matched the captured image. Normal FUSE launch passed on Ubuntu 26.04 KDE with XWayland.

[Source license](../LICENSE) · [Back to OpenOSC Extras](../README.md)
