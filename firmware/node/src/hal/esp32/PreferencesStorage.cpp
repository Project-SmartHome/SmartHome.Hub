
#include "PreferencesStorage.h"

#include <string.h>

bool PreferencesStorage::begin() {
    // Preferences::begin fails when called twice; the relay controller and the
    // registration manager both start the storage.
    if (!started) {
        started = preferences.begin("smarthome", false);
    }
    return started;
}

bool PreferencesStorage::loadRelayMask(uint16_t& mask) {
    if (!started || !preferences.isKey("relays")) {
        return false;
    }
    mask = preferences.getUShort("relays", 0);
    return true;
}

bool PreferencesStorage::saveRelayMask(uint16_t mask) {
    return started && preferences.putUShort("relays", mask) == sizeof(uint16_t);
}

bool PreferencesStorage::load(
    NodeConfiguration& config
) {

    size_t length = preferences.getBytesLength("config");

    if (length != sizeof(NodeConfiguration)) {
        return false;
    }

    return preferences.getBytes(
        "config",
        &config,
        sizeof(NodeConfiguration)
    ) == sizeof(NodeConfiguration);
}

bool PreferencesStorage::save(
    const NodeConfiguration& config
) {

    return preferences.putBytes(
        "config",
        &config,
        sizeof(NodeConfiguration)
    ) == sizeof(NodeConfiguration);
}
