#!/usr/bin/env bash
# Usage: packaging/build-portable.sh JAMMY_ROOT WHEELS RUNTIME
set -euo pipefail
jammy=$(realpath "$1")
wheels=$(realpath "$2")
runtime=$(realpath "$3")
cd "$(dirname "$0")/.."
name=OpenOSC-Mirror-0.1-ubuntu22.04plus-x86_64.AppImage
out=${OUT:-$PWD/release}
[[ ! -e "$out/$name" && ! -e "$out/$name.sha256" ]]
grep -q 'VERSION_ID="22.04"' "$jammy/usr/lib/os-release"
echo "617aa77314d57c8b8e4fae9c3f0b35af7b30d5529cb69e98f64f92510ed98a46  $runtime" | sha256sum -c -
(cd "$wheels"; sha256sum -c - <<'SUMS'
36bf48e3df3a6ff536e703315d155480ef4e260396eb5469eb7a875bc5bb7ab4  PyQt6-6.8.1-cp39-abi3-manylinux_2_28_x86_64.whl
fb6d0acdd7d43c33fb8b9d2dd7922d381cdedd00da316049fbe01fc1973e6f05  PyQt6_Qt6-6.8.2-py3-none-manylinux_2_28_x86_64.whl
0422781c77b85eefd7a26f104c5998ede178a16b0fd35212664250215b6e5e4c  PyQt6_sip-13.10.0-cp310-cp310-manylinux_2_5_x86_64.manylinux1_x86_64.whl
SUMS
)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
app=$work/Mirror.AppDir
u=$app/usr
py=$u/lib/python3.10
mkdir -p "$u/bin" "$py" "$u/share/doc" "$out"
cp packaging/openosc-mirror.{desktop,svg} "$app"
ln -s openosc-mirror.svg "$app/.DirIcon"
ln -s ../../AppRun "$u/bin/openosc-mirror"
sed 's/python3.14/python3.10/' packaging/AppRun > "$app/AppRun"
chmod +x "$app/AppRun"
cp mirror.py "$jammy/usr/bin/python3.10" "$u/bin/"
printf '[Paths]\nPrefix=..\nPlugins=plugins\n' > "$u/bin/qt.conf"
tar -C "$jammy/usr/lib/python3.10" --exclude='__pycache__' --exclude='sitecustomize.py' --exclude='config-*' --exclude='test' --exclude='tkinter' --exclude='idlelib' -cf - . | tar -C "$py" -xf -
unzip -q "$wheels"/PyQt6-6.8.1-cp39-abi3-manylinux_2_28_x86_64.whl PyQt6/{__init__.py,QtCore.abi3.so,QtGui.abi3.so,QtWidgets.abi3.so} '*.dist-info/*' -d "$py"
unzip -q "$wheels"/PyQt6_sip-13.10.0-cp310-cp310-manylinux_2_5_x86_64.manylinux1_x86_64.whl 'PyQt6/sip*.so' '*.dist-info/*' -d "$py"
unzip -q "$wheels"/PyQt6_Qt6-6.8.2-py3-none-manylinux_2_28_x86_64.whl \
    PyQt6/Qt6/lib/libQt6{Core,Gui,Widgets,DBus,WaylandClient,WaylandEglClientHwIntegration,XcbQpa,OpenGL,Svg,WlShellIntegration}.so.6 \
    'PyQt6/Qt6/lib/libicu*.so.73' PyQt6/Qt6/plugins/platforms/libq{xcb,offscreen,wayland-egl,wayland-generic}.so \
    PyQt6/Qt6/plugins/{wayland-shell-integration,wayland-graphics-integration-client,wayland-decoration-client,xcbglintegrations}'/*' '*.dist-info/*' -d "$py"
mv "$py"/PyQt6/Qt6/lib/* "$u/lib/"
mv "$py/PyQt6/Qt6/plugins" "$u/"
cp -L "$jammy/lib/x86_64-linux-gnu/libexpat.so.1" "$u/lib/"
# Use Jammy's XCB, xkb and Wayland helpers. Never copy host glibc or GPU drivers.
for glob in 'libxcb*.so.?' 'libxkbcommon*.so.?' 'libwayland-*.so.?' 'libX11-xcb.so.1' 'libSM.so.6' 'libICE.so.6'; do
    cp -L "$jammy"/usr/lib/x86_64-linux-gnu/$glob "$u/lib/"
done
for pkg in "$jammy"/usr/share/doc/{libexpat1,libpython3.10-stdlib,libxcb*,libwayland-*,libxkbcommon*,libsm6,libice6,libx11-xcb1}; do
    if [[ -f "$pkg/copyright" ]]; then cp -L "$pkg/copyright" "$u/share/doc/${pkg##*/}.copyright"; fi
done
cp README.md CHANGELOG.md "$u/share/doc/"
"$app/AppRun" --version
mksquashfs "$app" "$work/fs" -noappend -all-root -comp zstd -no-progress -processors 4 > "$work/log"
cat "$runtime" "$work/fs" > "$work/$name"
chmod +x "$work/$name"
"$work/$name" --appimage-extract-and-run --version
cp "$work/$name" "$out"
cd "$out"
sha256sum "$name" > "$name.sha256"
sha256sum -c "$name.sha256"
