# Dell Brightness Bridge

A Windows service prototype for Dell Inspiron 7790 AIO systems whose backlight is controlled by the Dell AIO UART controller.

## Hardware protocol verified on the target machine

- ACPI device: `ACPI\\DELL0501\\0`
- Serial port: `COM5`
- Serial settings: 9600 baud, 8 data bits, no parity, 1 stop bit, no flow control
- Read brightness request: `6A 0C 89`
- Read response: `04 0C <brightness 0-100> <checksum>`
- Set brightness frame: `8A 0B <brightness 0-100> <checksum>`
- Set checksum: `(0x8A + 0x0B + value) XOR 0xFF`
- Expected set acknowledgement: `03 0B F1`

The target machine was manually verified to return 18% for the read request and to accept a 50% set request.

## Behavior

- Runs as the Windows service `DellBrightnessBridge` under LocalSystem.
- Subscribes to `root\\wmi:WmiMonitorBrightnessEvent`.
- Also polls `WmiMonitorBrightness.CurrentBrightness` every 750 ms as a fallback.
- For each detected percentage change, sends the Dell UART set frame and reads the controller back.
- Logs detected changes, serial errors, and read-back results to the Windows Application event log through the .NET Worker Service logging provider.

## Important limitation

This is an initial integration build, not yet validated on the target Windows installation. Windows may update the brightness slider without emitting `WmiMonitorBrightnessEvent`, and the WMI `CurrentBrightness` value may be stale or fixed at zero on this machine. If neither event nor polling reflects slider movement, the bridge cannot infer the new slider percentage; an additional Windows display/brightness integration method will be needed. Do not treat a service start as proof that slider-to-backlight bridging works.

The service opens COM5 exclusively only while applying a brightness change. Close any serial terminal before testing.

## Build

GitHub Actions workflow: `.github/workflows/dell-brightness-bridge.yml`

The workflow publishes a self-contained Windows x64 executable and packages it with `Install.cmd` and `Uninstall.cmd` as an Actions artifact.

## Install

1. Download and extract the Actions artifact on the Dell 7790.
2. Right-click `Install.cmd` and choose **Run as administrator**.
3. Move the extracted folder to a permanent location before installing, because the service runs the EXE from that folder.
4. Adjust the Windows brightness slider and inspect Event Viewer → Windows Logs → Application for `DellBrightnessBridge` messages.

To remove, run `Uninstall.cmd` as administrator, then delete the folder.

This project does not modify BIOS, firmware, bootloader, or display drivers.
