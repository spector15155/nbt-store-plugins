# Vehicle Data

Install the .nbtpkg from NBT Store, then open **My Vehicle → Vehicle Data** in iDrive. The firmware determines its position in that menu. The screen follows the iDrive language and uses English for locales other than Russian. Use the controller to select a tab. Check compatibility while parked. This build targets a wide 1280 x 480 NBT Evo display. The release includes a preview with example values. The car supplies the actual readings and renders the controls.

| View | Readings |
| --- | --- |
| Sport | Road speed, RPM, accelerator pedal, throttle position, engine load, manifold pressure |
| Temperatures | Engine oil, coolant, transmission, intake air, outside air |
| G-Force | Estimated longitudinal acceleration, peak acceleration and braking, road speed |
| Vehicle | Fuel level, control module voltage, fuel rate, atmospheric pressure, air flow, road speed |

With NBT Core 0.2.60-dev or later the app first listens for road speed from the head unit. The Core reader observes MOST status messages only on pages that use speed. It closes when the page releases the pipe. Other readings and stale or missing speed use the diagnostic gateway. The app sends HSFZ identification from UDP 7811 to the vehicle subnet broadcast and, when on-link, the known gateway address. It accepts both DIAGADR10 and DIAGADR0A replies. It uses TCP 6801 for readings. If identification gets no response, it tries 10.222.125.96 on the matching ENET subnet or 169.254.21.3 on link-local. On dual-network HUs a failed connection retries on the other vehicle network. The TCP connection uses the same local address as identification. Conflicting replies on one network block selection. It uses standard OBD current data and a transmission temperature read for compatible gearboxes. Cars with different gateway addresses, unsupported parameters or different temperature encodings may show missing or incorrect readings. A dash means no current value. Compare readings against the car before relying on them.

Only the open tab requests data, with one outstanding request at a time. When grouped reads are supported, Sport requests up to four groups per second and Vehicle one. Temperatures uses a group for the engine and a separate gearbox request each second. G-Force reads speed locally when available. Diagnostic speed fallback and single-parameter fallback are paced at 200 ms. The dashboard publishes a whole cycle together, so an unresponsive ECU may delay a group. Unsupported readings are skipped until the tab reopens. The gateway may forward diagnostic traffic to vehicle buses. These limits count requests from the plugin, not CAN frames. The connection closes when the screen loses focus. Leave the screen before using diagnostic or programming tools. Peak values reset when you leave the tab or reconnect. Acceleration is an estimate from changes in reported speed over about half a second. Speed quantization, reverse travel and delayed samples affect the result. There is no lateral acceleration, pitch or roll sensor input in this version.

If the instruments stay blank, check the message below the gauges. It distinguishes no identification reply, a TCP connection failure after identification, a dropped connection, a silent control unit and rejected data requests. The existing Store log records the selected gateway and failure stage. The Russian menu title is **Параметры автомобиля**.

## Build

Use Python 3.10+, Pillow, Segoe UI and QNX SDP 6.5 on Windows. The default SDK location is C:/QNX650. Set QNX_SDK for a different path. Set VM_FONT and VM_BOLD to supply alternative TrueType fonts.

From the repository root run `python vehicle-monitor/build.py`, followed by `python vehicle-monitor/design.py`. The output in `dist/vehicle-monitor` contains the package, catalog index, preview and local library. Publish only the package, index and both previews under vehicle-monitor/vX.Y.Z matching the version in build.py. The release workflow for upstream binaries skips these tags.

On Linux, run `g++ -std=c++98 -Wall -Wextra vehicle-monitor/test.cpp -o /tmp/vm-test && /tmp/vm-test`. Tests use a local socket pair.

## Credits

The PluginApp bridge follows [NBT Store Manager](https://github.com/spector15155/nbt-store-manager). [iDriveDeck](https://github.com/inotbarnacle/iDriveDeck) informed the gateway and RHMI layout choices. [AAIdrive](https://github.com/BimmerGestalt/AAIdrive) inspired the telemetry views.

Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)

[PolyForm Noncommercial 1.0.0](LICENSE.md)
