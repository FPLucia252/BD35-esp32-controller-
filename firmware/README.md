# BD35 ESP32 firmware

This is the firmware for the carrier-v1 board and a Secop BD35F with `101N0212` electronics. It listens for a RuuviTag Pro 2-in-1 over BLE, takes over the C/T loop when it is healthy, and drops the gold-contact relay if anything looks wrong so the factory thermostat is back in charge.

The board pin map comes from `hardware/kicad/carrier-v1.kicad_sch`. GPIO25 is relay enable. GPIO26 is the 5 kHz PWM into Q2. Those two pins are the only ones the PCB itself uses.

## Optional illuminated button

Yes, the external LED button is still in the firmware. The carrier-v1 PCB does not have a connector for it, so this is an off-board add-on. GPIO27 and GPIO14 sit on J4 pins 10 and 11 and are unused by the board, which is why they were picked.

Wire it like this if you want it:

- GPIO27 to one side of a momentary switch, other side to GND. The firmware turns on the internal pull-up.
- GPIO14 through a resistor (about 330 ohm to 1 kohm) to the button LED, LED cathode to GND. Active-high is the default.

Set `ENABLE_EXT_BUTTON` and `ENABLE_STATUS_LED` to 0 in `include/config.h` if you skip the button.

Button presses:

- Short press, under 1.5 s: toggle Boost at 3,500 RPM
- Long press, 3.0 s or more: toggle Defrost / Force-Off. K1 stays on and PWM stays at 0% so the compressor stays off for a manual defrost
- Very long press, 8.0 s or more: toggle Fail-Safe Bypass. K1 drops out and the stock thermostat takes over

LED meanings:

- Off: fail-safe bypass, or still waiting for the first RuuviTag reading
- Solid on: normal control, running or holding temp
- Fast blink, 4 Hz: Boost
- Slow blink, 0.5 Hz: Defrost / Force-Off
- Double blink: RuuviTag went stale, board fell back to fail-safe

## Speed PWM

Q2 is an open-collector NPN from T to C. The `101N0212` speed loop is inverted from what you might guess:

- 0% duty, Q2 off: compressor off
- 100% duty, Q2 fully on, about 0 ohm: 2,000 RPM, slowest and quietest
- About 16% duty: 3,500 RPM Boost

The default table is 2000/100%, 2500/72%, 3000/44%, 3500/16%. Tune those numbers on the boat from the web UI or `POST /api/config` if your measured RPMs land a bit off.

## Fail-safes

On boot, GPIO25 and GPIO26 go LOW as the first thing in `setup()`. The relay stays released until the first valid RuuviTag packet arrives.

If no valid packet shows up for 10 minutes, the firmware drops K1 and sets PWM to 0% so the factory thermostat takes over. That timeout lives in config and NVS.

The hardware task watchdog is 15 s. If the firmware hangs, the ESP32 resets and R3, the 10k pulldown on GPIO25, keeps K1 released.

Boost runs at 3,500 RPM until the box hits setpoint minus 1.5 F, or 60 minutes, then it returns to normal. Defrost holds for at most 4 hours.

Short-cycle protection defaults to 180 s minimum on and 180 s minimum off.

## Build and flash

You need PlatformIO. From this `firmware/` folder:

```
pio test -e native
pio run -e esp32dev
pio run -e esp32dev -t upload
```

Host tests can also be built after PlatformIO has fetched Unity, or just use `pio test -e native`.

Copy `include/secrets.h.example` to `include/secrets.h` and put your Wi-Fi SSID, password, and RuuviTag MAC in that local file. `secrets.h` is gitignored. Leave the MAC as `00:00:00:00:00:00` if you want the controller to lock onto the first RAWv2 tag it hears, then save the real MAC from the web page.

Board target is `esp32dev` for the ELEGOO `EL-SM-012` 30-pin ESP-WROOM-32.

## Wi-Fi, web UI, and OTA

Wi-Fi reconnect is non-blocking. BLE scanning, the button, and compressor control keep running if the access point is gone.

Once it joins, open `http://<esp-ip>/` for a compact status page. JSON lives at:

- `GET /api/status`
- `POST /api/boost`
- `POST /api/defrost`
- `POST /api/failsafe`
- `POST /api/normal`
- `POST /api/config` with setpoint, hysteresis, profile, Ruuvi MAC, and PWM calibration

ArduinoOTA is on. Put an optional password in `secrets.h`.

## Control defaults

Fridge profile: 37.0 F setpoint, +/- 1.5 F hysteresis.

Freezer profile: 0.0 F setpoint, +/- 2.0 F hysteresis.

Near setpoint the compressor cruises around 2,000 to 2,500 RPM. When the box is warm it ramps toward 3,000 to 3,500 RPM.
