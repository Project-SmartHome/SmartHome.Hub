#pragma once

#include <stdint.h>
#include "../hal/INodeGpio.h"
#include "../hal/INodeStorage.h"

// Drives the relays wired to this node.
//
// The dashboard names a button's pin "D<n>" and the gateway forwards n as the
// channel. RelayController.cpp maps a channel to a pin of the relay driver, and
// only mapped channels can be switched, so nothing sent over the air can drive
// a flash, boot-strap or UART pin.
//
// By default the driver is an MCP23017 I2C expander (channel n = expander pin
// n, 16 relays on two wires). Build with -D SH_RELAY_DRIVER_GPIO to use the
// ESP's own pins instead.
//
// Every change is saved to flash and applied again by begin(), so the relays
// come back as they were after a reset or a power cut. A node with nothing
// saved starts with every relay off.
class RelayController {
public:
    RelayController(INodeGpio& gpio, INodeStorage& storage);

    // Call first thing in setup(): it sets the pins to their saved levels
    // before anything slower runs, which keeps a reboot from clicking relays.
    void begin();

    // Call from loop(). Re-sends the relay levels now and then, so an
    // expander that lost power or missed a write is put right again.
    void update();

    // Switches a channel. Returns false when the channel is not wired, or when
    // the relay driver (the I2C expander) did not take the change.
    bool set(uint8_t channel, bool on);

    bool isOn(uint8_t channel) const;

    // For RegistrationManager::setCommandHandler.
    static bool handleCommand(uint8_t channel, bool on, void* context);

private:
    bool apply(uint8_t channel, bool on);

    INodeGpio& gpio;
    INodeStorage& storage;
    uint16_t mask = 0;
    uint32_t lastRefresh = 0;
};
