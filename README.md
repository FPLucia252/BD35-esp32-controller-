# BD35 ESP32 fridge controller

This is a little plug-in carrier board for Secop BD35F compressors, the ones with the `101N0212` electronics, on 12V/24V marine fridge and freezer boxes. I checked the wiring on a Vitrifrigo DW180.2RF, and the same board is aimed at an Isotherm CR90F too.

The stock thermostat still does its job. When this board is powered and the ESP32 is actually running, it can take over the C/T speed loop and run the compressor anywhere from 2,000 to 3,500 RPM. If the board loses power, or the ESP32 reboots or hangs, a gold-contact relay drops out and the factory thermostat is mechanically connected straight back to the Secop.

![carrier-v1 3D top](images/carrier-v1-3d-top.png)

![carrier-v1 schematic](images/carrier-v1-schematic.png)

PDF schematic: [docs/carrier-v1-schematic.pdf](docs/carrier-v1-schematic.pdf). Parts list: [docs/BOM.md](docs/BOM.md). Datasheet notes: [docs/DATASHEET-COMPLIANCE.md](docs/DATASHEET-COMPLIANCE.md). KiCad 9 source: [hardware/kicad/](hardware/kicad/). Independent Atopile cross-check: [hardware/atopile/](hardware/atopile/). JLCPCB gerbers, BOM, and CPL: [manufacturing/jlcpcb/](manufacturing/jlcpcb/).

## How it is put together

The 12V marine side never comes onto this PCB. An off-board sealed MEAN WELL `DDR-15G-5` takes the boat 12V (the module is rated 9-36 V) and gives isolated 5 V, with 4 kV isolation. I trim that output to 5.1-5.2 V so the relay still has coil margin when the compartment is hot. There is a 3.15 A fuse on the 12V input.

A 30-pin ESP32 DevKit plugs into J4 and J5. I am using the ELEGOO `EL-SM-012` with USB-C. It reads BLE RuuviTag Pro 2-in-1 cavity temp sensors directly, so nothing has to be drilled into the fridge box. GPIO25 is the relay enable. GPIO26 is the 5 kHz PWM speed output.

K1 is an Omron `G6K-2F-Y-DC5` DPDT relay with gold contacts. When the coil is off, the contacts pass the factory thermostat straight through to Secop C and T. That is the fail-safe path. When GPIO25 turns the relay on through Q1, the board takes the C/T loop.

Q2 is an `MMBT3904` open-collector NPN. It switches T to C with inverted 5 kHz PWM. 100% duty is 2,000 RPM. Low duty is 3,500 RPM Boost. That inverted polarity matches how the `101N0212` reads the T-C current.

There is a 4-pin JST-XH header (`J8`, `B4B-XH-A`, `C144395`) for a remote 3-6 V illuminated angel-ring momentary pushbutton, so Boost, Defrost, and the status glow can live outside the cabinet. `Q3` (`MMBT3904`) handles low-side 5 V PWM dimming from `GPIO14`, and `GPIO27` reads the switch through a 3.3 V pull-up and debounce filter. Pinout is `1=+5V Red`, `2=LED- Black`, `3=BTN Blue`, `4=GND Green`. `F1` is a 100 mA PTC resettable fuse (`nSMD010`, `C70065`) in series with `J8.1` (`+5V`), so a shorted switch cable cannot cook `Q3` or the off-board wiring. The whole board comes out to 26 placed parts (14 unique LCSC parts).

## Wiring

This is a zero-cut inline install with 4.8 mm spades.

J2 goes straight onto the bare C and T spades on the `101N0212`. That is what gives full 2,000 to 3,500 RPM control.

J3 goes to the factory thermostat loop. On the Vitrifrigo DW180.2RF, the white wire is C and the yellow wire is T. Those run through Vitrifrigo's little green `CS162 REV 3` board, a 680 ohm inline speed resistor for about 3,000 RPM. So when the fail-safe relay is released, the fridge stays at the stock 3,000 RPM.

J1 is the isolated 5 V from the MEAN WELL.

J8 is the remote angel-ring button. Plug the 4-pin XH cable in with pin 1 toward the left of the board as silkscreened: red `+5V`, black `LED-`, blue `BTN`, green `GND`.

Safety note: disconnect J1 and J2 before you plug a laptop into the USB-C port. When K1 is energized, board GND is tied to boat battery negative (`SECOP C`).

## Other open-source BD35 controllers

A few people already did the hard part of proving this compressor can be driven this way. Credit where it is due.

[AK-Homberger/BD35F-FridgeController](https://github.com/AK-Homberger/BD35F-FridgeController) is an ESP8266 project that helped prove the NPN + 5 kHz PWM T to C drive method. This board is different in a few ways: plug-in ESP32 for direct BLE RuuviTag sensing, a gold-contact mechanical fail-safe relay back to the stock thermostat, and isolated off-board MEAN WELL `DDR-15G-5` power.

[phorton1/Arduino-boat-fridgeController](https://github.com/phorton1/Arduino-boat-fridgeController) is an ESP32 controller with wired DS18B20 probes, two home-milled boards, and a manual override switch. It also proved the NPN + 5 kHz PWM drive. Here the cavity sensors are wireless BLE RuuviTag Pro units, so you do not drill into the fridge box. Fail-safe back to the stock thermostat is automatic on power loss or a crash. And it is a single 26-part JLCPCB-assembled 2-layer board.

[askpatrickw/ESPHOME-BD35-Controller](https://github.com/askpatrickw/ESPHOME-BD35-Controller) is an ESPHome / Home Assistant setup. This one is meant to run standalone without Home Assistant. The speed stage is a verified saturated NPN plus a DPDT fail-safe relay, instead of an opto or direct-GPIO setup. PWM polarity is inverted 5 kHz, aligned with the Secop `101N0212`.

## Where this actually is

Hardware rev 1, pre-fab. KiCad ERC came back 0/0, DRC had 0 violations, the parts were checked against manufacturer datasheets, and Atopile did an independent netlist and numeric check in `hardware/atopile/`. Before ordering, check J8 orientation in JLCPCB's live 3D preview.

Firmware lives in [firmware/](firmware/). It is a PlatformIO project for the ELEGOO ESP32 DevKit, with BLE RuuviTag sensing, inverted 5 kHz speed PWM, fail-safe relay control, a local web UI, and a 3-6 V angel-ring button on J8. GPIO27 reads the button. GPIO14 PWMs the ring LED through Q3 for Boost, Defrost, idle glow, and fault flash.
