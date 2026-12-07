#include "Mcp23017Gpio.h"

#include <Arduino.h>
#include <Wire.h>

namespace {

// IOCON.BANK = 0 register map: the A and B ports are consecutive, and with
// SEQOP = 0 the address pointer rolls from A to B, so one transaction can
// write both ports.
constexpr uint8_t REG_IODIR = 0x00;   // 1 = input, 0 = output
constexpr uint8_t REG_GPPU = 0x0C;    // 1 = 100k pull-up on an input
constexpr uint8_t REG_GPIO = 0x12;    // pin levels
constexpr uint8_t REG_OLAT = 0x14;    // output latch

}  // namespace

bool Mcp23017Gpio::begin() {
    if (!started) {
#if defined(SH_NODE_ESP8266)
        Wire.begin(SH_I2C_SDA, SH_I2C_SCL);
#else
        Wire.begin(static_cast<int>(SH_I2C_SDA), static_cast<int>(SH_I2C_SCL));
#endif
        Wire.setClock(SH_I2C_FREQ);
#if defined(SH_NODE_ESP32)
        Wire.setTimeOut(20);  // ms; a dead expander must not stall the loop
#endif
        started = true;
    }

    Wire.beginTransmission(static_cast<uint8_t>(SH_I2C_ADDR));
    ok = Wire.endTransmission() == 0;
    if (ok) {
        Serial.printf("[I2C] MCP23017 found at 0x%02X (SDA %d, SCL %d)\n",
                      SH_I2C_ADDR, SH_I2C_SDA, SH_I2C_SCL);
    } else {
        Serial.printf("[I2C] No MCP23017 at 0x%02X (SDA %d, SCL %d); check wiring, A0-A2 and power\n",
                      SH_I2C_ADDR, SH_I2C_SDA, SH_I2C_SCL);
    }
    return ok;
}

bool Mcp23017Gpio::writeRegisters(uint8_t firstRegister, uint16_t value) {
    Wire.beginTransmission(static_cast<uint8_t>(SH_I2C_ADDR));
    Wire.write(firstRegister);
    Wire.write(static_cast<uint8_t>(value & 0xFF));         // port A
    Wire.write(static_cast<uint8_t>((value >> 8) & 0xFF));  // port B
    return Wire.endTransmission() == 0;
}

bool Mcp23017Gpio::readRegisters(uint8_t firstRegister, uint16_t& value) {
    Wire.beginTransmission(static_cast<uint8_t>(SH_I2C_ADDR));
    Wire.write(firstRegister);
    if (Wire.endTransmission(false) != 0) return false;

    if (Wire.requestFrom(static_cast<uint8_t>(SH_I2C_ADDR), static_cast<uint8_t>(2)) != 2) {
        return false;
    }
    const uint8_t a = Wire.read();
    const uint8_t b = Wire.read();
    value = static_cast<uint16_t>(a | (b << 8));
    return true;
}

void Mcp23017Gpio::configure(uint8_t pin, PinMode mode) {
    if (pin > 15) return;
    const uint16_t bit = static_cast<uint16_t>(1U << pin);

    if (mode == PinMode::Output) {
        iodir &= ~bit;
    } else {
        iodir |= bit;
        if (mode == PinMode::InputPullup) {
            pullups |= bit;
        } else {
            pullups &= ~bit;
        }
    }

    ok = writeRegisters(REG_GPPU, pullups) && writeRegisters(REG_IODIR, iodir);
}

void Mcp23017Gpio::write(uint8_t pin, PinLevel level) {
    if (pin > 15) return;
    const uint16_t bit = static_cast<uint16_t>(1U << pin);

    // The mirror is updated even when the write fails, so refresh() brings the
    // chip to the last level that was asked for once the bus works again.
    if (level == PinLevel::High) {
        latch |= bit;
    } else {
        latch &= ~bit;
    }

    ok = writeRegisters(REG_OLAT, latch);
}

PinLevel Mcp23017Gpio::read(uint8_t pin) {
    uint16_t levels = 0;
    if (pin > 15 || !readRegisters(REG_GPIO, levels)) {
        ok = false;
        return PinLevel::Low;
    }
    return ((levels >> pin) & 1U) ? PinLevel::High : PinLevel::Low;
}

bool Mcp23017Gpio::refresh() {
    bool good = writeRegisters(REG_OLAT, latch) &&
                writeRegisters(REG_GPPU, pullups) &&
                writeRegisters(REG_IODIR, iodir);

    if (!good) {
        // A slave stuck holding SDA low blocks every transfer until the clock
        // is pulsed. Free the bus now, so the next refresh has a chance.
        recoverBus();
    }

    if (good != ok) {
        Serial.printf("[I2C] MCP23017 %s\n", good ? "is back" : "does not answer");
    }
    ok = good;
    return good;
}

void Mcp23017Gpio::recoverBus() {
#if !defined(SH_NODE_ESP8266)
    Wire.end();  // the ESP8266 core has no end(); its begin() below re-inits the bus
#endif

    pinMode(SH_I2C_SDA, INPUT_PULLUP);
    pinMode(SH_I2C_SCL, OUTPUT);
    for (uint8_t i = 0; i < 9 && digitalRead(SH_I2C_SDA) == LOW; ++i) {
        digitalWrite(SH_I2C_SCL, LOW);
        delayMicroseconds(5);
        digitalWrite(SH_I2C_SCL, HIGH);
        delayMicroseconds(5);
    }

#if defined(SH_NODE_ESP8266)
    Wire.begin(SH_I2C_SDA, SH_I2C_SCL);
#else
    Wire.begin(static_cast<int>(SH_I2C_SDA), static_cast<int>(SH_I2C_SCL));
#endif
    Wire.setClock(SH_I2C_FREQ);
}
