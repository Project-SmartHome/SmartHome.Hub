# Device registration bridge

The node sends a version-1 `NodeFrame` over ESP-NOW. The gateway replies to discovery,
then publishes registration requests to Ably MQTT. Discovery, `RegisterRequest` and
`Heartbeat` frames carry the node's `firmwareVersion`, and their payload holds its
firmware target (e.g. `node-nodemcuv2`); the gateway uses both to push firmware
updates to the node (see `../OTA.md`). The gateway returns `Registered`,
`RegisterPending`, or `RegisterRejected` to the node only after receiving the matching
cloud response (it sends `RegisterPending` while the cloud decision is outstanding).

## Ably channel contract

Each gateway is owned by one user (`SH_USER_ID` in `include/secrets.h`), and every
channel is scoped to that user. The gateway publishes JSON to
`smarthome/<userId>/device-registration/requests`:

```json
{
  "event": "device.register.request",
  "requestId": "sh-device-id",
  "deviceId": "sh-device-id",
  "mac": "AA:BB:CC:DD:EE:FF",
  "firmwareVersion": "0.1.0",
  "homeId": "",
  "roomId": "",
  "gatewayId": "gateway-AA-BB-CC-DD-EE-FF",
  "userId": "<userId>"
}
```

A backend/service must consume that channel, perform the actual device registration,
then publish to `smarthome/<userId>/device-registration/acks/<deviceId>`. Its JSON response is:

```json
{"requestId":"sh-device-id","status":"registered","homeId":"...","roomId":"..."}
```

`status` is `pending`, `registered`, or `rejected`. A later final response can be
published to the same acknowledgement channel using the same `requestId`. The stable
device ID is the idempotency key, so the backend should process retries idempotently.
Ably Pub/Sub transports these events; it does not itself persist/register devices.

## Room buttons and device status

Once a node is registered the gateway also carries its room's buttons and its
presence. All channels are scoped to the owner, like the registration ones.

**Commands** (hub → gateway). The dashboard calls the hub's `UpdateButtonState`, and the hub
publishes to `smarthome/<userId>/rooms/<roomId>/commands`:

```json
{"pin": 3, "value": "on"}
```

`roomId` is the room's user-room id (the one given in the registration ack), and `pin` is the
number `n` of the button's `D<n>` pin. The gateway subscribes to this channel for every room it
has a node in (it learns the room from the node's heartbeat), saves the value, and sends the
node a `Command` frame (`payload[0]` = pin, `payload[1]` = 1/0). The node answers with a
`CommandAck` (`payload[2]` = 0 if that pin is not wired) and the gateway resends every 500 ms
until it arrives (6 attempts). The node maps `D<n>` to a relay output in `node/src/core/RelayController.cpp`
(by default pin `n` of an MCP23017 I2C expander, see `node/I2C-RELAYS.md`) and refuses pins that are
not listed there. It also answers `payload[2]` = 0 when the expander does not take the change, so
a node whose expander is unplugged or unpowered does not report the relay as switched.

The same channel also takes a snapshot of a whole room, which the gateway handles as one command per pin:

```json
{"states":[{"pin":1,"value":"on"},{"pin":2,"value":"off"}]}
```

The dashboard sends a snapshot of the room as saved in the database each time it loads a room's
buttons (`SyncRoomState` on the hub), so the database stays the source of truth and hardware that never
received a command ends up as saved. The hub also remembers the latest value of every pin it has
seen; when a gateway reports a node as `"restored": true` in its status (below), the hub sends that
room's snapshot, which covers commands published while the gateway was down. The hub's memory is
lost on restart, after which the next dashboard visit to the room resyncs it.

**Restoring state.** The last value of every pin is kept in two places: the gateway saves it in
flash (`RoomStateStore`) and the node saves its relay states in flash. A node powers up with its
saved states. The gateway also sends its saved states to a node whenever the node (re)appears:
after a reboot (its `Discovery` frame), or when its first heartbeat arrives after being
offline. So a button pressed while a node was off is applied when it returns.

**Status** (gateway → hub). Each node heartbeat (every 30 s) makes the gateway publish to
`smarthome/<userId>/device-status`:

```json
{"deviceId":"sh-807d3a3e0e1a","status":"online","roomId":"...","firmwareVersion":"0.1.0","gatewayId":"gateway-..."}
```

The first status after a node (re)appears also carries `"restored": true`, meaning the gateway has
just sent it its saved states. A node it has not heard from for 95 s is published once as `"status":"offline"`. The hub keeps
the latest status per device and marks a device offline itself if nothing arrives for 120 s
(for example when the gateway is down), and the Devices page shows it.

The gateway's Ably key therefore needs, in addition to the registration permissions:
subscribe on `smarthome/<userId>/rooms/*` and publish on `smarthome/<userId>/device-status`.

## Gateway setup

Copy `include/secrets.example.h` to `include/secrets.h`, set Wi-Fi credentials and
`SH_USER_ID`, and flash over USB once; the values are saved to flash and kept across
OTA updates. Create a dedicated Ably API key with publish permission for
`smarthome/<userId>/device-registration/requests` and subscribe permission for
`smarthome/<userId>/device-registration/acks/*` (plus the room and status permissions above). The device ID is `sh-` followed by the
node's MAC address, so it stays the same across reflashing and storage resets. Do not reuse the
room-node key, which should remain subscribe-only. The gateway joins Wi-Fi and follows
the access point's channel; the node scans ESP-NOW channels until it discovers it.