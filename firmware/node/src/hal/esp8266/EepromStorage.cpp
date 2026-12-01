
#include "EepromStorage.h"

#include <Arduino.h>
#include <EEPROM.h>
#include <stddef.h>
#include <string.h>

#define EEPROM_SIZE 256
#define STORAGE_MAGIC 0x53484E31
#define RELAY_MAGIC 0x53485231

#pragma pack(push, 1)

struct StoredConfiguration {
    uint32_t magic;
    NodeConfiguration config;
    uint32_t checksum;
};

#pragma pack(pop)

// The relay states live right after the configuration record. Both records
// share one flash sector, so a commit writes both; that is fine because the
// relay record is only rewritten when a relay actually changes.
#pragma pack(push, 1)

struct StoredRelays {
    uint32_t magic;
    uint16_t mask;
    uint32_t checksum;
};

#pragma pack(pop)

static constexpr size_t RELAY_OFFSET = (sizeof(StoredConfiguration) + 3) & ~static_cast<size_t>(3);
static_assert(RELAY_OFFSET + sizeof(StoredRelays) <= EEPROM_SIZE, "EEPROM block too small");

static uint32_t calculateChecksum(
    const uint8_t* data,
    size_t length
) {
    uint32_t hash = 2166136261UL;

    for (size_t i = 0; i < length; i++) {
        hash ^= data[i];
        hash *= 16777619UL;
    }

    return hash;
}

bool EepromStorage::begin() {
    if (!started) {
        EEPROM.begin(EEPROM_SIZE);
        started = true;
    }
    return true;
}

bool EepromStorage::loadRelayMask(uint16_t& mask) {
    StoredRelays stored{};
    EEPROM.get(RELAY_OFFSET, stored);

    if (stored.magic != RELAY_MAGIC ||
        stored.checksum != calculateChecksum(
            reinterpret_cast<const uint8_t*>(&stored),
            offsetof(StoredRelays, checksum))) {
        return false;
    }

    mask = stored.mask;
    return true;
}

bool EepromStorage::saveRelayMask(uint16_t mask) {
    StoredRelays stored{};
    stored.magic = RELAY_MAGIC;
    stored.mask = mask;
    stored.checksum = calculateChecksum(
        reinterpret_cast<const uint8_t*>(&stored),
        offsetof(StoredRelays, checksum));

    EEPROM.put(RELAY_OFFSET, stored);
    return EEPROM.commit();
}

bool EepromStorage::load(
    NodeConfiguration& config
) {

    StoredConfiguration stored{};

    EEPROM.get(0, stored);

    if (stored.magic != STORAGE_MAGIC) {
        return false;
    }

    uint32_t checksum = calculateChecksum(
        reinterpret_cast<const uint8_t*>(&stored),
        offsetof(StoredConfiguration, checksum)
    );

    if (checksum != stored.checksum) {
        return false;
    }

    config = stored.config;

    return true;
}

bool EepromStorage::save(
    const NodeConfiguration& config
) {

    StoredConfiguration stored{};

    stored.magic = STORAGE_MAGIC;
    stored.config = config;

    stored.checksum = calculateChecksum(
        reinterpret_cast<const uint8_t*>(&stored),
        offsetof(StoredConfiguration, checksum)
    );

    EEPROM.put(0, stored);

    return EEPROM.commit();
}
