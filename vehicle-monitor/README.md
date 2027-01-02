# Vehicle Data

Install the .nbtpkg from NBT Store, then open **My Vehicle → Vehicle Data** in iDrive. The firmware determines its position in that menu. The screen follows the iDrive language and uses English for locales other than Russian. Use the controller to select a tab. Check compatibility while parked. This build targets a wide 1280 x 480 NBT Evo display. The release includes a preview with example values. The car supplies the actual readings and renders the controls.

| View | Readings |
| --- | --- |
| Sport | Road speed, RPM, accelerator pedal, throttle position, engine load, manifold pressure |
| Temperatures | Engine oil, coolant, transmission, intake air, outside air |
| G-Force | Estimated longitudinal acceleration, peak acceleration and braking, road speed |
| Vehicle | Fuel level, control module voltage, fuel rate, atmospheric pressure, air flow, road speed |

### Sources in 0.2.5

The monitor subscribes to the head unit's Car Data Service while the page is visible. Where supported, CDS fills in missing speed, RPM, coolant and oil readings. These properties update on change. An invalid update or leaving the page clears the corresponding data. Core 0.2.60-dev and later also provide passive MOST speed on pages that use it.

For diagnostics the monitor checks the shared iDriveDeck gateway setting and the settings of ID6LibraryLab, BoostDeck, WarmDeck and ShiftDeck. It accepts only an on-link vehicle address. With no setting, it prefers the vehicle link-local network when available. It sends HSFZ identification to UDP 6811 from port 7811, retrying from a dynamic source port if needed. It accepts DIAGADR10 and DIAGADR0A. Conflicting replies block that network. If no gateway responds, it tries the configured address or the on-link default of 169.254.21.3 or 10.222.125.96. Readings use TCP 6801. A failure on a dual-network HU switches to the other network.

After two connection failures, Core 0.2.66 and later can read standard engine parameters through the head unit's MOST diagnostic tunnel. The reader falls back to Ethernet if the tunnel fails. Transmission temperature still needs a compatible EGS reply to 22 DA12 over HSFZ. Neither a route to the gateway nor support for every PID is guaranteed. Fuel level and outside air temperature are ECU readings and can differ from the cluster. A dash means no current value. Compare readings against the car before relying on them.

Only the open tab requests data, with one diagnostic request outstanding at a time. HSFZ groups requests when supported. Sport requests up to four groups per second and Vehicle one. Temperatures uses a group for the engine and a separate gearbox request each second. Single PID fallback and the MOST reader wait at least 200 ms between reads. The monitor shares the iDriveDeck diagnostic lease on loopback UDP 42861. Leave the screen before using diagnostic or programming tools. G-Force estimates longitudinal acceleration from changes in reported speed over about half a second. Speed quantization, reverse travel and delayed samples affect the estimate. Peak values reset on leaving the tab.

The status below the gauges indicates missing data, a busy diagnostic session, a gateway failure or a switch to MOST. The existing Store log records the selected gateway and failure stage. The Russian menu title is **Параметры автомобиля**. On a parked car compare the readings on all four tabs with and without ENET. Check that closing the view stops the readers.

## Build

Use Python 3.10+, Pillow, Segoe UI and QNX SDP 6.5 on Windows. The default SDK location is C:/QNX650. Set QNX_SDK for a different path. Set VM_FONT and VM_BOLD to supply alternative TrueType fonts.

From the repository root run `python vehicle-monitor/build.py`, followed by `python vehicle-monitor/design.py`. The output in `dist/vehicle-monitor` contains the package, catalog index, preview and local library. Publish only the package, index and both previews under vehicle-monitor/vX.Y.Z matching the version in build.py. The release workflow for upstream binaries skips these tags.

On Linux, build and run the host tests from the repository root.

```sh
g++ -std=c++98 -Wall -Wextra vehicle-monitor/test.cpp -o /tmp/vm-test && /tmp/vm-test
g++ -std=c++98 -Wall -Wextra -rdynamic vehicle-monitor/test_cds.cpp -ldl -o /tmp/vm-cds && /tmp/vm-cds
```

These tests use local UDP and TCP sockets, simulated MOST pipe data and mock CDS callbacks. Hardware verification is still needed.

## Credits

The PluginApp bridge follows [NBT Store Manager](https://github.com/spector15155/nbt-store-manager). [iDriveDeck](https://github.com/inotbarnacle/iDriveDeck) informed the gateway settings, diagnostic lease, signal conversions, CDS properties, MOST transport and RHMI layout. [AAIdrive](https://github.com/BimmerGestalt/AAIdrive) inspired the telemetry views.

Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)

[PolyForm Noncommercial 1.0.0](LICENSE.md)
