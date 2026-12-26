# Building an OpenOSC extra

Each patch is a complete Git diff against one upstream commit. Choose one row. R2 already contains the full bridge. The SCPI prototypes use separate instrument modes and were verified individually. Combining patches or applying them to a newer main is untested.

| Patch | Base in bve/OpenOSC | Result in icelord75/OpenOSC |
|---|---|---|
| [Bridge R2](bridge-r2.patch) | [3eac3c56](https://github.com/bve/OpenOSC/commit/3eac3c5617936fd26f39be992050d2c3da4250e4) | [5892c9e0](https://github.com/icelord75/OpenOSC/commit/5892c9e00748ad13b1df0976ca2cc5a217ceb891) |
| [Bridge R1](bridge-r1.patch) | [92e02dd2](https://github.com/bve/OpenOSC/commit/92e02dd26b1789217b4de11b152190ed690398c1) | [0fa27207](https://github.com/icelord75/OpenOSC/commit/0fa2720704d517a0f26f0e0e37d11a922e4b150b) |
| [TX #693](uart-tx-693.patch) | [0798727f](https://github.com/bve/OpenOSC/commit/0798727f49a8fce32a7e8a6020aec380b46d4924) | [61095ad8](https://github.com/icelord75/OpenOSC/commit/61095ad8792cff907b63c773e254ce7109e25b81) |
| [RX #694](uart-rx-694.patch) | [0798727f](https://github.com/bve/OpenOSC/commit/0798727f49a8fce32a7e8a6020aec380b46d4924) | [b4ee176f](https://github.com/icelord75/OpenOSC/commit/b4ee176ff0dab641bf372e30295c229b945c4714) |

## Example for R2

Start from the root of a local copy of OpenOSC-Extras. Use a fresh sibling directory for each build. Keep the binary sections in the patches intact.

```sh
set -e
extras="$PWD/patches"
(cd "$extras" && sha256sum -c SHA256SUMS)
git clone https://github.com/bve/OpenOSC.git ../OpenOSC-r2
cd ../OpenOSC-r2
git switch --detach 3eac3c5617936fd26f39be992050d2c3da4250e4
git apply --check --index "$extras/bridge-r2.patch"
git apply --index "$extras/bridge-r2.patch"
OPENOSC_RELEASE_LANGUAGE=en pio run -e firmware
```

For another row, substitute its base, filename and a fresh destination. Read the patched README and the [upstream build guide](https://github.com/bve/OpenOSC/wiki/Building) for PlatformIO prerequisites. The RX experiment includes UART_RX.md.

## Verification

Each patch was applied to its base in a clean Git index. The complete resulting tree matched the corresponding result commit, including binary assets. This checks source content. Compiler versions and build settings can affect firmware bytes.

[Patch checksums](SHA256SUMS) · [Back to OpenOSC Extras](../README.md) · [License](../LICENSE)
