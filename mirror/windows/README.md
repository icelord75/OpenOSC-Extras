# OpenOSC Mirror 0.1 for Windows x64

This experimental viewer shows the ZT703S screen over USB. Extract the ZIP and run OpenOSC-Mirror.exe. The executable is unsigned and uses Windows system DLLs. No Python or installer is required.

1. Use OpenOSC firmware with USB enabled. Stop USB-UART Bridge and close other serial clients.
2. Check the ZT703S port in Device Manager. In Mirror, right-click or press Enter and choose **Connect to ZT703S** and the correct COM port. Confirm only if Bridge is OFF.
3. Operate the instrument with its physical buttons. Use the right-click menu for window settings. S saves a 320 × 240 PNG under Pictures → OpenOSC Mirror. H shows average FPS since connection. Use 1–9 for scale, B for borderless, T for always on top, F11 for full screen, Esc to leave full screen and Q to quit.
4. Disconnect before using Bridge. After USB reconnects, choose the port again and confirm its mode. Mirror sends repeated DISP:DATA? requests. Selecting an unrelated port or an active Bridge can send these bytes to external equipment.

## Batch capture

Only after verifying the instrument and its mode, replace COM7 with its actual port and run from PowerShell.

```powershell
$p = Start-Process .\OpenOSC-Mirror.exe -ArgumentList '--capture','COM7','--bridge-off' -PassThru -Wait
$p.ExitCode
```

The flag explicitly confirms Bridge is off. The app requests 12 frames and saves the last one. Exit codes are 0 for success, 1 for initialization failure, 2 for invalid arguments, 3 for a link or frame error, 4 for a PNG error and 5 for timeout.

## Build and test

Run ./build.sh with MinGW-w64 on Linux. Set CC to your x86_64 Windows compiler if needed. The release was built with x86_64-w64-mingw32-gcc-win32 10.3.0.

Tested under Wine 10 on Linux with a simulated port and a real ZT703S running OpenOSC 0.24.5-bridge-r2f. Batch capture passed. Native Windows, its USB drivers and the interactive port picker still need testing.
