
#pragma once

#include "node_types.h"

class INodeStorage {
public:
    virtual bool begin() = 0;

    virtual bool load(
        NodeConfiguration& config
    ) = 0;

    virtual bool save(
        const NodeConfiguration& config
    ) = 0;

    // Last relay states, one bit per channel (bit n = channel Dn is on). They
    // are kept in flash so a node powers back up with its relays as they were.
    // load returns false when nothing has been saved yet.
    virtual bool loadRelayMask(uint16_t& mask) = 0;

    virtual bool saveRelayMask(uint16_t mask) = 0;

    virtual ~INodeStorage() = default;
};
