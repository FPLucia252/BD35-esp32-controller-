# BD35 ESP32 firmware

This is the firmware for the carrier-v1 board and a Secop BD35F with `101N0212` electronics. It listens for a RuuviTag Pro 2-in-1 over BLE, takes over the C/T loop when it is healthy, and drops the gold-contact relay if anything looks wrong so the factory thermostat is back in charge.

The board pin map comes from `hardware/kicad/carrier-v1.kicad_sch`. GPIO25 is relay enable. GPIO26 is the 5 kHz PWM into Q2. GPIO27 is the angel-ring button. GPIO14 is the angel-ring LED PWM.

## Angel-ring button on J8

The external LED button is still in the firmware. It is a 3-6 V angel-ring switch on the 4-pin `J8` header. GPIO14 drives the LED through a low-side `MMBT3904` PWM switch, so the firmware can dim and breathe the ring instead of just slamming it on and off.

The usual 16 mm APIELE switch is a 5-wire part. J8 only has 4 pins. Wire it like this:

- Pin 1: +5V, red
- Pin 2: LED-, black
- Pin 3: BTN, blue
- Pin 4: GND, green
- Yellow: the 5th NC wire. Leave it capped and unused. It does not land on J8.

GPIO27 reads the blue button wire. carrier-v1 already has the real pull-up and filter on that pin: `R8` is 10 kohm to 3V3, `C3` is 100 nF debounce to GND, and `R9` is 1 kohm in series into GPIO27. The firmware uses plain `INPUT`. The ESP32 internal pull-up is only a redundant backup if you ever run a bare DevKit with no carrier board.

GPIO14 PWM at 1 kHz feeds the MMBT3904 base. When the transistor is on, it sinks the black LED- wire.

Set `ENABLE_EXT_BUTTON` and `ENABLE_STATUS_LED` to 0 in `include/config.h` if you skip the button.

Button presses:

- Short press, under 1.5 s: toggle Boost at 3,500 RPM
- Dead zone, 1.5 s to 3.0 s: nothing happens. That gap is on purpose so a sloppy Boost press does not fall into Defrost
- Long press, 3.0 s or more: toggle Defrost / Force-Off. K1 stays on and PWM stays at 0% so the compressor stays off for a manual defrost
- Very long press, 8.0 s or more: toggle Fail-Safe Bypass. K1 drops out and the stock thermostat takes over

LED patterns, all scaled by `led_brightness_pct` (5 to 100). Night dim scales that brightness to 25%:

- Idle / satisfied, normal mode and compressor off: steady dim glow at about 20% of configured brightness
- Actively running, normal mode and compressor on: slow breathe between about 15% and 100% of configured brightness, about 3.5 s period
- Defrost / Force-Off: slow blink, about 0.5 Hz
- Boost mode: double-blink, two quick pulses, pause, repeat
- Fault / stale RuuviTag dropout: fast flash, about 5 Hz
- Fail-safe bypass: LED off
- Still waiting for the first RuuviTag reading: LED off

Brightness and night dim live in `GET /api/status`, `POST /api/config`, NVS, and the web page slider.

## Speed PWM

Q2 is an open-collector NPN from T to C. The `101N0212` speed loop is inverted from what you might guess:

- 0% duty, Q2 off: compressor off
- 100% duty, Q2 fully on, about 0 ohm: 2,000 RPM, slowest and quietest
- About 16% duty: 3,500 RPM Boost

The default table is 2000/100%, 2500/72%, 3000/44%, 3500/16%. Tune those numbers on the boat from the web UI or `POST /api/config` if your measured RPMs land a bit off.

The Secop `101N0212` always runs its own built-in 2,500 RPM startup ramp for at least 30 seconds after the compressor starts. PWM speed commands do not take over until that ramp finishes, so do not expect 2,000 or 3,500 RPM in the first half minute.

On boot, GPIO25, GPIO26, and GPIO14 go LOW first. After that the firmware attaches LEDC and only uses `ledcWrite()` on the PWM pins. Calling `pinMode()` on those pins later would detach LEDC on this Arduino core, and then Q2 and Q3 would stop seeing PWM.

## Fail-safes

On boot, GPIO25 and GPIO26 go LOW as the first thing in `setup()`. The relay stays released until the first valid RuuviTag packet arrives.

If no valid packet shows up for 10 minutes, the firmware drops K1 and sets PWM to 0% so the factory thermostat takes over. That timeout lives in config and NVS.

The hardware task watchdog is 15 s. If the firmware hangs, the ESP32 resets and R3, the 10k pulldown on GPIO25, keeps K1 released.

ArduinoOTA pauses that watchdog for the flash, drops K1, and sets PWM to 0% so the factory thermostat is in charge while the upload runs. If the upload fails, the watchdog is armed again.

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

Copy `include/secrets.h.example` to `include/secrets.h` and put your Wi-Fi SSID, password, and RuuviTag MAC in that local file. `secrets.h` is gitignored. Leave the MAC as `00:00:00:00:00:00` if you want the controller to lock onto the first RAWv2 tag it hears. After that it ignores every other tag. `GET /api/status` shows `ruuvi_locked_mac` so you can copy the real MAC into the web page or `secrets.h`.

Optional `API_TOKEN` in `secrets.h` locks the POST endpoints. Leave it empty for an open LAN. When it is set, send the same value as header `X-API-Token`, header `token`, or query `token=`. The web page has a token box for that.

Board target is `esp32dev` for the ELEGOO `EL-SM-012` 30-pin ESP-WROOM-32.

## Wi-Fi, web UI, and OTA

Wi-Fi reconnect is non-blocking. BLE scanning, the button, and compressor control keep running if the access point is gone.

Once it joins, open `http://<esp-ip>/` for a compact status page. The page polls `/api/status` every 3 seconds and only updates the status readout, so it will not wipe the form while you are typing. JSON lives at:

- `GET /api/status`
- `POST /api/boost`
- `POST /api/defrost`
- `POST /api/failsafe`
- `POST /api/normal`
- `POST /api/config` with setpoint, hysteresis, profile, Ruuvi MAC, PWM calibration, `led_brightness_pct`, and `night_dim`

`POST /api/config` rejects bad numbers with HTTP 400. Setpoint has to sit between -20.0 F and 60.0 F. Hysteresis has to sit between 0.5 F and 10.0 F. LED brightness has to sit between 5 and 100.

ArduinoOTA is on. Put an optional password in `secrets.h`.

## Control defaults

Fridge profile: 37.0 F setpoint, +/- 1.5 F hysteresis.

Freezer profile: 0.0 F setpoint, +/- 2.0 F hysteresis.

Near setpoint the compressor cruises around 2,000 to 2,500 RPM. When the box is warm it ramps toward 3,000 to 3,500 RPM.
