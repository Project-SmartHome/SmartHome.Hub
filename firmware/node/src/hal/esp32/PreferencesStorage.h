
#pragma once

#include "../INodeStorage.h"
#include <Preferences.h>

class PreferencesStorage : public INodeStorage {
public:
    bool begin() override;

    bool load(
        NodeConfiguration& config
    ) override;

    bool save(
        const NodeConfiguration& config
    ) override;

    bool loadRelayMask(uint16_t& mask) override;

    bool saveRelayMask(uint16_t mask) override;

private:
    Preferences preferences;
    bool started = false;
};
