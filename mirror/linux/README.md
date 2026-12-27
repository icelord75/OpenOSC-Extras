# OpenOSC Mirror 0.1 for Linux x86-64

Use a ZT703S with OpenOSC, USB enabled and USB-UART Bridge OFF. Close other serial clients. Give your user access to the CDC port (often the dialout group). No root access is required.

```sh
chmod +x OpenOSC-Mirror-0.1-ubuntu22.04plus-x86_64.AppImage
./OpenOSC-Mirror-0.1-ubuntu22.04plus-x86_64.AppImage --fps
```

If FUSE is unavailable add --appimage-extract-and-run before the application options. The image targets glibc 2.35 or newer with a desktop graphics stack. On KDE the default is XWayland when DISPLAY is available. Native Wayland can be requested with QT_QPA_PLATFORM=wayland. Window features depend on the compositor.

Mirror uses USBTMC for identification before requesting screen data over CDC. When USBTMC is unavailable due to permissions or missing, verify that Bridge is OFF before pressing Enter. Never run Mirror while Bridge is active. After a disconnect the viewer waits for the same serial number. Use --serial if multiple ZT703S instruments are present.

Right-click for the menu. S saves a native PNG in Pictures/OpenOSC Mirror. H shows FPS. Use 1–9 for scale, B for borderless, T for always on top, F11 for full screen, Esc to leave full screen and Q to quit. Command line options include --scale 3, --top, --borderless, --fullscreen and --folder PATH.

## Build

To run from source use python3 mirror.py with Python 3.10+ and PyQt6. Run QT_QPA_PLATFORM=offscreen python3 -m unittest -v with QtTest available.

The release uses Python 3.10.12 and Expat from Ubuntu Jammy updates. Prepare a clean Ubuntu 22.04 amd64 package tree with python3.10, libexpat1, libxcb-shape0, libxcb-cursor0, libxcb-icccm4, libxcb-image0, libxcb-keysyms1, libxcb-render-util0, libxcb-xkb1, libxcb-xinerama0, libxcb-xinput0, libxkbcommon-x11-0, libx11-xcb1, libwayland-client0, libwayland-cursor0, libwayland-egl1 and libsm6 with dependencies. Extract the packages with dpkg-deb -x into a clean directory using the original split /lib and /usr/lib layout. Use a Linux build host with bash, unzip, tar, sha256sum and mksquashfs.

```sh
pip download --only-binary=:all: --python-version 3.10 --implementation cp --abi cp310 \
  --platform manylinux_2_28_x86_64 --platform manylinux2014_x86_64 \
  -d wheels PyQt6==6.8.1 PyQt6-Qt6==6.8.2 PyQt6-sip==13.10.0
gh api -H 'Accept: application/octet-stream' repos/AppImage/type2-runtime/releases/assets/657374641 > runtime-x86_64
packaging/build-portable.sh /path/to/jammy-root wheels runtime-x86_64
```

The build script pins the runtime and wheel hashes. Run in a fresh output directory. Localized documentation and archive timestamps may differ.

## Components and source

- [Python 3.10.12 Ubuntu sources](https://launchpad.net/ubuntu/+source/python3.10/3.10.12-1~22.04.19) and [Expat](https://launchpad.net/ubuntu/+source/expat/2.4.7-1ubuntu0.14)
- [PyQt6 6.8.1 source](https://pypi.org/project/PyQt6/6.8.1/#files) under GPL v3 and [PyQt6-sip 13.10.0](https://pypi.org/project/PyQt6-sip/13.10.0/#files)
- [Qt 6.8.2 sources](https://download.qt.io/archive/qt/6.8/6.8.2/submodules/) including qtbase, qtwayland and qtsvg, distributed as shared libraries under [LGPL v3](https://www.gnu.org/licenses/lgpl-3.0.html). [Qt wheel](https://pypi.org/project/PyQt6-Qt6/6.8.2/) and [ICU 73](https://github.com/unicode-org/icu/releases/tag/release-73-2). Extract the image with --appimage-extract to inspect or replace libraries and run squashfs-root/AppRun.
- [AppImage type 2 runtime](https://github.com/AppImage/type2-runtime) and Ubuntu X11, XCB and Wayland support libraries. Package copyright notices are under usr/share/doc inside the image.
