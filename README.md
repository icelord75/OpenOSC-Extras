# OpenOSC Extras

Independent firmware and patches for the **ZOYI ZT703S** · [OpenOSC upstream](https://github.com/bve/OpenOSC) · [Source fork](https://github.com/icelord75/OpenOSC) · [Patch guide](patches/README.md)

## [OpenOSC Mirror 0.1](mirror/README.md)

Show the ZT703S display on a bigger screen while keeping the physical controls. Includes borderless mode, 4:3 scaling and PNG capture.

**[Windows x64 and Linux downloads](https://github.com/icelord75/OpenOSC-Extras/releases/tag/mirror-v0.1)** · [Setup and screenshots](mirror/README.md) · [OpenOSC Wiki · Third Party Applications](https://github.com/bve/OpenOSC/wiki/Third-Party-Applications#live-control-and-logging)

Windows testing used Wine with a real ZT703S. Native Windows testing is pending. Stop USB-UART Bridge before starting Mirror.

| Scope · Linux | DMM · Windows EXE under Wine |
|:---:|:---:|
| ![Scope mirrored over USB](images/mirror-scope.png) | ![DMM mirrored over USB](images/mirror-dmm.png) |

## USB–UART Bridge R2

Plug the ZT703S into your laptop, open a serial terminal and talk to a board. Watch commands and replies in separate panes on the instrument. Press **Hold** to scroll back while traffic keeps flowing.

**[Download R2 firmware (.OSC)](https://github.com/icelord75/OpenOSC/releases/download/v0.24.5-bridge-r2f/OpenOSC-Firmware-ZT703S-v0.24.5-bridge-r2f.OSC)** · [Release notes](https://github.com/icelord75/OpenOSC/releases/tag/v0.24.5-bridge-r2f) · [SHA-256](https://github.com/icelord75/OpenOSC/releases/download/v0.24.5-bridge-r2f/SHA256SUMS) · [Install or roll back](https://github.com/icelord75/OpenOSC/tree/v0.24.5-bridge-r2f#install-or-roll-back)

> **Experimental · STM32H7B0 ZT703S only.** Check your MCU and Recovery before flashing. GD32H737 units and the ZT706S are unsupported.

| Live traffic · HEX + ASCII | Hold · text history |
|:---:|:---:|
| ![Temperature query and reply in separate RX and TX panes](images/live.png) | ![Scrolling through saved commands and replies](images/txtHistory.png) |

*PC renders of the R2 interface. Each direction keeps 128 bytes of history.*

### Set the speed or find it

- **PC** follows the baud rate and frame requested by your terminal over USB CDC.
- **Manual** locks both settings on the ZT703S. Choose 300–115200 baud, including 74880 or a custom value. Combine 7 or 8 data bits, none/even/odd parity and 1 or 2 stop bits.
- **Detect** listens on CH1. Select the frame first, send varied data, then press **Apply** to lock the suggested speed in Manual. Start the bridge separately.

| Frame editor · PC render | Detect · ZT703S screen capture |
|:---:|:---:|
| ![Choosing 7E2 in the frame editor](images/frame7E2.png) | ![Detect suggests 9600 baud with 7E1 selected](images/detect7e1.png) |

### First connection

Read the [wiring and setup guide](https://github.com/icelord75/OpenOSC/tree/v0.24.5-bridge-r2f#before-connecting-a-board) first. Use a non-inverted logic-level UART. Never connect RS-232 or RS-485 directly. **Check GEN on your unit** against the target's input limits. We measured about 2.5 V HIGH unloaded on ours. GEN can drive low in OFF or float during Detect.

1. Disconnect the target, disable the 1 kHz reference and enable USB and **Settings → Files & USB → USB → USB-UART Bridge**. Press **MODE** to open Bridge.
2. Verify ground compatibility, connect common ground and put **CH1 ×10 on target TX** (1.65 V threshold). Leave power rails separate. For Detect leave GEN disconnected. For transmission connect **GEN to target RX** after verifying levels. We used 1 kΩ in series.
3. Press **F1 Start**, wait for USB to reconnect and open the serial port without flow control. Check the header. All bytes sent to CDC now go to the board, including SCPI commands.
4. Use **F2** for HEX/TXT and **F3** for Hold/Live. Scroll with **↑ ↓** in Hold. Let traffic drain and close the port before **F1 Stop**.

### Tested with CP2104

R2 passed all **12 frame formats at 115200 baud** with 97 bytes each way. All 24 files matched. Detect and Manual also passed at 9600 7E1 and 115200 8N2. [Bench results and test procedure](https://github.com/icelord75/OpenOSC/blob/v0.24.5-bridge-r2f/docs/bridge/README.md)

## Releases and patches

The prebuilt firmware includes everything needed for Bridge. To build from source, pick **one** patch and follow the [exact base and build instructions](patches/README.md).

| Project | What it does | Source patch |
|---|---|---|
| [Bridge R2](https://github.com/icelord75/OpenOSC/releases/tag/v0.24.5-bridge-r2f) | PC, Manual and Detect with 12 formats | [R2](patches/bridge-r2.patch) |
| [Bridge R1](https://github.com/icelord75/OpenOSC/releases/tag/v0.23.32-bridge-r1) | Original 115200 8N1 build. Tested with 10 MiB each way. | [R1](patches/bridge-r1.patch) |

### Earlier SCPI experiments

These standalone snapshots come from two upstream proposals closed without merging. Neither is required for Bridge.

- [TX #693](https://github.com/bve/OpenOSC/pull/693) sends a single UART burst through GEN. [TX patch](patches/uart-tx-693.patch)
- [RX #694](https://github.com/bve/OpenOSC/pull/694) reads UART on CH1. Live waveform updates pause while RX uses the Roll buffer. [RX patch](patches/uart-rx-694.patch)

Based on [OpenOSC by bve and contributors](https://github.com/bve/OpenOSC). [GNU GPL v3](LICENSE).
