#include "RelayController.h"

#include <Arduino.h>

// Most relay modules switch on when their input is pulled LOW. Build with
// -D SH_RELAY_ACTIVE_LOW=0 for modules that switch on HIGH.
#ifndef SH_RELAY_ACTIVE_LOW
#define SH_RELAY_ACTIVE_LOW 1
#endif

namespace {

constexpr uint8_t CHANNEL_COUNT = 16;
constexpr int16_t NOT_WIRED = -1;

#if !defined(SH_RELAY_DRIVER_GPIO)
// MCP23017 over I2C: channel Dn is expander pin n (D0..D7 = GPA0..GPA7,
// D8..D15 = GPB0..GPB7), so all 16 channels are wired and none of them is a
// boot-strap or flash pin. The expander's own pins are what the table names.
constexpr int16_t CHANNEL_PINS[CHANNEL_COUNT] = {
    0, 1, 2, 3, 4, 5, 6, 7,           // D0..D7
    8, 9, 10, 11, 12, 13, 14, 15,     // D8..D15
};
#elif defined(SH_NODE_ESP8266)
// NodeMCU labels. D3 (GPIO0), D4 (GPIO2) and D8 (GPIO15) are boot-strap pins
// and D9/D10 are the UART, so they are left out.
constexpr int16_t CHANNEL_PINS[CHANNEL_COUNT] = {
    16,         // D0
    5,          // D1
    4,          // D2
    NOT_WIRED,  // D3
    NOT_WIRED,  // D4
    14,         // D5
    12,         // D6
    13,         // D7
    NOT_WIRED,  // D8
    NOT_WIRED, NOT_WIRED, NOT_WIRED, NOT_WIRED, NOT_WIRED, NOT_WIRED, NOT_WIRED,
};
#elif defined(SH_NODE_ESP32)
// D0..D7 are CH1..CH8 of the 8-channel relay board. All of these pins are free
// of boot-strap and flash duties on an ESP32-WROOM.
constexpr int16_t CHANNEL_PINS[CHANNEL_COUNT] = {
    23, 22, 21, 19, 18, 25, 26, 27,   // D0..D7
    13, 14, 16, 17, 32, 33,           // D8..D13
    NOT_WIRED, NOT_WIRED,             // D14, D15
};
#else
#error "Select SH_NODE_ESP8266 or SH_NODE_ESP32"
#endif

// How often update() re-sends the relay levels to the hardware.
constexpr uint32_t REFRESH_INTERVAL_MS = 2000;

inline PinLevel levelFor(bool on) {
    return (on != (SH_RELAY_ACTIVE_LOW != 0)) ? PinLevel::High : PinLevel::Low;
}

inline bool isWired(uint8_t channel) {
    return channel < CHANNEL_COUNT && CHANNEL_PINS[channel] != NOT_WIRED;
}

}  // namespace

RelayController::RelayController(INodeGpio& gpio, INodeStorage& storage)
    : gpio(gpio), storage(storage) {}

void RelayController::begin() {
    storage.begin();

    // Opens the I2C bus when the relays sit behind an expander. A missing
    // expander is logged there and retried by update().
    gpio.begin();

    uint16_t saved = 0;
    if (storage.loadRelayMask(saved)) {
        mask = saved;
    }

    // Write the level first and switch to output second, so the pin never
    // drives the wrong level in between.
    for (uint8_t channel = 0; channel < CHANNEL_COUNT; ++channel) {
        if (!isWired(channel)) continue;
        const uint8_t pin = static_cast<uint8_t>(CHANNEL_PINS[channel]);
        const PinLevel level = levelFor((mask >> channel) & 1U);
        gpio.write(pin, level);
        gpio.configure(pin, PinMode::Output);
        gpio.write(pin, level);
    }
}

bool RelayController::apply(uint8_t channel, bool on) {
    gpio.write(static_cast<uint8_t>(CHANNEL_PINS[channel]), levelFor(on));
    return gpio.healthy();
}

void RelayController::update() {
    const uint32_t now = millis();
    if (now - lastRefresh < REFRESH_INTERVAL_MS) return;
    lastRefresh = now;

    // Native pins hold their own level and this does nothing there. An
    // expander can lose power or a write on a noisy bus, so the levels are
    // sent again, which also restores the relays after the chip comes back.
    gpio.refresh();
}

bool RelayController::set(uint8_t channel, bool on) {
    if (!isWired(channel)) {
        Serial.printf("[Relay] Channel D%u is not wired on this board\n", channel);
        return false;
    }

    const bool current = (mask >> channel) & 1U;
    if (current == on) {
        // Still drive the pin: it costs nothing and heals a pin that was
        // disturbed, e.g. by a brownout.
        return apply(channel, on);
    }

    if (!apply(channel, on)) {
        // The change did not reach the hardware. Put the saved level back in
        // the driver, so a later refresh() cannot switch the relay behind the
        // back of the state that is saved and reported.
        apply(channel, current);
        Serial.printf("[Relay] D%u not switched: the relay driver does not answer\n", channel);
        return false;
    }
    mask = on ? (mask | (1U << channel)) : (mask & ~(1U << channel));
    if (!storage.saveRelayMask(mask)) {
        Serial.println("[Relay] Could not save the relay state");
    }
    Serial.printf("[Relay] D%u (pin %d) -> %s\n", channel, CHANNEL_PINS[channel], on ? "ON" : "OFF");
    return true;
}

bool RelayController::isOn(uint8_t channel) const {
    return channel < CHANNEL_COUNT && ((mask >> channel) & 1U);
}

bool RelayController::handleCommand(uint8_t channel, bool on, void* context) {
    return static_cast<RelayController*>(context)->set(channel, on);
}
