#pragma once

// The last value the dashboard sent to each pin of each room, kept in flash
// (ESP32 NVS) so it survives a gateway reboot or OTA update.
//
// The gateway sends these to a node whenever the node comes back online
// (it rebooted, lost the radio link, or was off while the button was pressed),
// so a node always ends up with the relay states the user last chose.
//
// Writes are batched: set() only marks the cache dirty, and loop() saves it
// once the commands have been quiet for a moment, so toggling a button
// repeatedly wears the flash once rather than on every press.

#include <Arduino.h>
#include <Preferences.h>
#include <string.h>

class RoomStateStore {
public:
    static constexpr size_t MAX_ENTRIES = 32;
    static constexpr size_t ROOM_ID_CAPACITY = 37;

    struct Entry {
        char roomId[ROOM_ID_CAPACITY];
        uint8_t pin;
        uint8_t on;
        uint8_t used;
    };

    void begin() {
        Preferences prefs;
        if (!prefs.begin(NAMESPACE, false)) {
            Serial.println("[State] Could not open flash storage; button states will not survive a reboot");
            return;
        }
        const size_t expected = sizeof(Blob);
        if (prefs.isKey(KEY) && prefs.getBytesLength(KEY) == expected) {
            Blob blob{};
            prefs.getBytes(KEY, &blob, expected);
            if (blob.version == VERSION) {
                memcpy(entries, blob.entries, sizeof(entries));
                for (Entry& entry : entries) {
                    entry.roomId[ROOM_ID_CAPACITY - 1] = '\0';
                }
            }
        }
        prefs.end();
        Serial.printf("[State] %u saved button state(s)\n", static_cast<unsigned>(count()));
    }

    // Remembers a value. Returns false only when the cache is full.
    bool set(const char* roomId, uint8_t pin, bool on) {
        if (roomId == nullptr || roomId[0] == '\0' || strlen(roomId) >= ROOM_ID_CAPACITY) return false;

        Entry* free = nullptr;
        for (Entry& entry : entries) {
            if (entry.used && entry.pin == pin && strcmp(entry.roomId, roomId) == 0) {
                if (entry.on != (on ? 1 : 0)) {
                    entry.on = on ? 1 : 0;
                    markDirty();
                }
                return true;
            }
            if (!entry.used && free == nullptr) free = &entry;
        }
        if (free == nullptr) {
            Serial.println("[State] Cache full; this state will not be restored after a node restart");
            return false;
        }
        strncpy(free->roomId, roomId, ROOM_ID_CAPACITY - 1);
        free->roomId[ROOM_ID_CAPACITY - 1] = '\0';
        free->pin = pin;
        free->on = on ? 1 : 0;
        free->used = 1;
        markDirty();
        return true;
    }

    size_t count() const {
        size_t total = 0;
        for (const Entry& entry : entries) {
            if (entry.used) ++total;
        }
        return total;
    }

    // Visits every saved state of one room.
    template <typename Visitor>
    void forRoom(const char* roomId, Visitor visit) const {
        for (const Entry& entry : entries) {
            if (entry.used && strcmp(entry.roomId, roomId) == 0) {
                visit(entry.pin, entry.on != 0);
            }
        }
    }

    // Call from loop().
    void loop() {
        if (!dirty || millis() - dirtyAt < SAVE_DELAY_MS) return;
        dirty = false;

        Preferences prefs;
        if (!prefs.begin(NAMESPACE, false)) return;
        Blob blob{};
        blob.version = VERSION;
        memcpy(blob.entries, entries, sizeof(entries));
        if (prefs.putBytes(KEY, &blob, sizeof(blob)) != sizeof(blob)) {
            Serial.println("[State] Could not save button states");
        }
        prefs.end();
    }

private:
    static constexpr const char* NAMESPACE = "sh-state";
    static constexpr const char* KEY = "rooms";
    static constexpr uint8_t VERSION = 1;
    static constexpr uint32_t SAVE_DELAY_MS = 2000;

    struct Blob {
        uint8_t version;
        Entry entries[MAX_ENTRIES];
    };

    void markDirty() {
        dirty = true;
        dirtyAt = millis();
    }

    Entry entries[MAX_ENTRIES] = {};
    bool dirty = false;
    uint32_t dirtyAt = 0;
};
