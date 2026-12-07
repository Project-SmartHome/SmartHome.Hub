
#pragma once

#include <stdint.h>

enum class PinMode : uint8_t {
    Input,
    InputPullup,
    Output
};

enum class PinLevel : uint8_t {
    Low,
    High
};

class INodeGpio {
public:
    virtual void configure(
        uint8_t pin,
        PinMode mode
    ) = 0;

    virtual void write(
        uint8_t pin,
        PinLevel level
    ) = 0;

    virtual PinLevel read(
        uint8_t pin
    ) = 0;

    // Bring the hardware up. Native GPIO needs nothing; a bus expander opens
    // the bus here. Returns false when the hardware does not answer.
    virtual bool begin() { return true; }

    // Re-send the last requested configuration and levels. Native pins keep
    // their own state, so this does nothing there.
    virtual bool refresh() { return true; }

    // False after a write or read that did not reach the hardware.
    virtual bool healthy() const { return true; }

    virtual ~INodeGpio() = default;
};
