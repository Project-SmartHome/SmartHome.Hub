#pragma once

#include <stdint.h>

#include "../INodeGpio.h"

// Build-time wiring of the expander. Override with -D in platformio.ini.
//   SH_I2C_SDA / SH_I2C_SCL  I2C pins (defaults: the board's standard Wire pins)
//   SH_I2C_ADDR              7-bit address, 0x20..0x27 from the A0..A2 straps
//   SH_I2C_FREQ              bus clock in Hz; 100 kHz is the safe choice for relay wiring
#ifndef SH_I2C_ADDR
#define SH_I2C_ADDR 0x20
#endif

#ifndef SH_I2C_FREQ
#define SH_I2C_FREQ 100000UL
#endif

#ifndef SH_I2C_SDA
#if defined(SH_NODE_ESP8266)
#define SH_I2C_SDA 4   // D2
#else
#define SH_I2C_SDA 21
#endif
#endif

#ifndef SH_I2C_SCL
#if defined(SH_NODE_ESP8266)
#define SH_I2C_SCL 5   // D1
#else
#define SH_I2C_SCL 22
#endif
#endif

// INodeGpio over an MCP23017 16-bit I/O expander. "Pin" 0..7 is GPA0..GPA7 and
// 8..15 is GPB0..GPB7, so relay channel Dn is expander pin n.
//
// The expander's output latch is mirrored in RAM and always written as one
// 16-bit transaction, so switching a relay never reads back over the bus and
// never disturbs the other channels. Assumes the power-on register layout
// (IOCON.BANK = 0, SEQOP = 0), which is what the chip boots into.
class Mcp23017Gpio : public INodeGpio {
public:
    bool begin() override;

    void configure(
        uint8_t pin,
        PinMode mode
    ) override;

    void write(
        uint8_t pin,
        PinLevel level
    ) override;

    PinLevel read(
        uint8_t pin
    ) override;

    // Writes the latch and then the direction register again. The expander
    // forgets both when it loses power while the ESP32 stays up, and a glitch
    // on the bus can drop a write; this heals either. Latch first, direction
    // second, so a pin never turns into an output at the wrong level.
    bool refresh() override;

    bool healthy() const override { return ok; }

private:
    bool writeRegisters(uint8_t firstRegister, uint16_t value);
    bool readRegisters(uint8_t firstRegister, uint16_t& value);
    void recoverBus();

    bool started = false;
    bool ok = false;

    // Mirrors of the chip registers. 0xFFFF in iodir means "all inputs".
    uint16_t latch = 0x0000;
    uint16_t iodir = 0xFFFF;
    uint16_t pullups = 0x0000;
};
