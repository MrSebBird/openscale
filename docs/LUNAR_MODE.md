# Lunar Mode

Lunar Mode makes the Half Decent Scale present itself over Bluetooth as an Acaia Lunar 2021, so espresso machines that only support Acaia scales for brew-by-weight can use it directly. It is known to work with the Breville / Sage Oracle Jet through an external Acaia bridge using the same BLE layout; the Profitec Move 2.0 uses the same protocol.

## Turning it on

1. Hold Circle and Square together until "HDS Setup" appears.
2. Open Connections and select "Lunar Mode". The row shows X when on.
3. Leave the menu. The scale restarts and advertises as `LUNAR-xxxxxx`, where the suffix is the last three bytes of its Bluetooth address.

Select the same row again to return to the normal Decent Scale protocol.

## What changes in Lunar Mode

- BLE name `LUNAR-xxxxxx`, service `49535343-fe7d-4ae5-8fa9-9fafd205e455`, with notify `...-1e4d-...`, write `...-8841-...` and an auxiliary characteristic, plus a Device Information Service like a real Lunar 2021.
- Weight is sent as Acaia weight events at the normal 10 Hz BLE rate, in tenths of a gram.
- Acaia tare and timer start, stop and reset commands drive the scale's own tare and timer.
- Ident, notification-request and settings requests are answered with an Acaia status message carrying the battery level.
- Decent protocol packets are not sent, and the Decent heartbeat timeout is off, because Acaia clients such as the Move 2.0 never send one.

Decent apps such as Beanconqueror and the DE1 app will not find the scale while Lunar Mode is on. WiFi and USB keep working as before.

## Code

- `include/acaia_protocol.h`: Acaia frame encoding and command parsing, host-tested in `test/test_acaia_protocol`.
- `include/ble_lunar.h`: the Lunar GATT table, advertising and command handling.
- Setting key `lunar_mode` in the `hds` NVS namespace, optional and absent by default.
