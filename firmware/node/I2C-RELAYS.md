# Node relays over I2C (MCP23017)

A node still talks to the gateway over ESP-NOW. What changed is how it drives its relays: they hang
off an **MCP23017** 16-bit I2C expander instead of the ESP's own pins. That gives every node 16
relay channels (`D0`..`D15`) on two wires, and frees the pins that used to be spread over
boot-strap-sensitive GPIOs.

Nothing outside the node changes. The dashboard, the App hub (`RoomHub`, pins 0..15), the API
(`DigitalPinSeeder`, `D0`..`D15`) and the gateway protocol already used the channel number `n` of
`D<n>`; the node now maps it to expander pin `n`.

| Channel | Expander pin | Channel | Expander pin |
|---|---|---|---|
| D0..D7  | GPA0..GPA7 | D8..D15 | GPB0..GPB7 |

## Wiring

| MCP23017 | Connect to |
|---|---|
| VDD, GND | 3V3, GND of the ESP (the chip is 1.8–5.5 V; use 3V3 so the bus levels match) |
| SDA, SCL | ESP32 GPIO21 / GPIO22. ESP8266: GPIO4 (D2) / GPIO5 (D1) |
| SDA, SCL pull-ups | 4.7 kΩ each to 3V3 (skip them only if your breakout already has them) |
| RESET | **3V3** through 10 kΩ. Do not leave it floating |
| A0, A1, A2 | GND for address 0x20; tie high to select 0x21..0x27 |
| GPA0..GPB7 | relay board `IN1`..`IN16` (D0 → IN1, ..., D15 → IN16) |

* Power the relay coils from their own 5 V supply and join its GND to the ESP's GND. Use a relay
  board with optocouplers, and keep the I2C wires short (under about 30 cm inside the enclosure).
* Most relay boards switch **on when the input is LOW**. That is the default
  (`SH_RELAY_ACTIVE_LOW=1`); build with `-D SH_RELAY_ACTIVE_LOW=0` for active-high boards.
* The MCP23017 powers up with every pin as an input. A board with pull-ups on its inputs therefore
  starts with all relays off, and the firmware restores the saved states within the first moments
  of `setup()`. The expander also keeps its outputs across an ESP reset, so relays do not click.

## Build flags

Set them in `platformio.ini` (`build_flags`) when the defaults do not fit.

| Flag | Default | Meaning |
|---|---|---|
| `SH_I2C_ADDR` | `0x20` | 7-bit address of the expander |
| `SH_I2C_SDA` / `SH_I2C_SCL` | 21 / 22 (ESP32), 4 / 5 (ESP8266) | bus pins |
| `SH_I2C_FREQ` | `100000` | bus clock in Hz |
| `SH_RELAY_ACTIVE_LOW` | `1` | `0` for relay boards that switch on HIGH |
| `SH_RELAY_DRIVER_GPIO` | not set | drive relays from the ESP's own pins, as before the move |

## Behaviour

* `RelayController::begin()` opens the bus, then writes each channel's saved level into the output
  latch before turning the pin into an output, so it never drives the wrong level.
* Every change is one 16-bit write of the whole latch (mirrored in RAM), never a read-modify-write.
* `RelayController::update()` runs from `loop()` and re-sends the latch and direction registers
  every 2 s. If the expander lost power, or a write was lost on the bus, the relays are put right
  within that time. If the bus is stuck, it is cleared with up to 9 clock pulses.
* If a command does not reach the expander, the node answers the gateway with "not switched", keeps
  the saved state unchanged and logs `[Relay] Dn not switched`. A missing expander at boot shows up as
  `[I2C] No MCP23017 at 0x20`.

## More than 16 relays

One node is limited to 16 channels, because the protocol carries the channel in the command and the
saved state is a 16-bit mask. For more relays, register another node (another ESP) per room.
