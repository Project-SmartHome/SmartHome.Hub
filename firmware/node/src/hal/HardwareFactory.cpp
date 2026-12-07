
#include "HardwareFactory.h"

#if defined(SH_NODE_ESP8266)

#include "esp8266/EspNowTransport.h"
#include "esp8266/EepromStorage.h"

static EspNowTransport nodeTransport;
static EepromStorage nodeStorage;

#elif defined(SH_NODE_ESP32)

#include "esp32/EspNowTransport.h"
#include "esp32/PreferencesStorage.h"

static EspNowTransport nodeTransport;
static PreferencesStorage nodeStorage;

#else

#error "Select SH_NODE_ESP8266 or SH_NODE_ESP32"

#endif

// Relays are driven through an MCP23017 I2C expander by default. Build with
// -D SH_RELAY_DRIVER_GPIO to switch relays from the ESP's own pins instead.
#if defined(SH_RELAY_DRIVER_GPIO)

#if defined(SH_NODE_ESP8266)
#include "esp8266/Gpio.h"
#else
#include "esp32/Gpio.h"
#endif
static Gpio nodeGpio;

#else

#include "common/Mcp23017Gpio.h"
static Mcp23017Gpio nodeGpio;

#endif

void HardwareFactory::begin() {

    nodeStorage.begin();

    nodeTransport.begin(1);
}

INodeTransport& HardwareFactory::transport() {
    return nodeTransport;
}

INodeStorage& HardwareFactory::storage() {
    return nodeStorage;
}

INodeGpio& HardwareFactory::gpio() {
    return nodeGpio;
}

void HardwareFactory::update() {
    nodeTransport.update();
}
