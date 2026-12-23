# Ports

Each `PortSpec` contains a stable port name, semantic version, schema string, required permission mask, and enabled flag. `PortView` copies a consumer-specific permission mask and enabled switch. A disabled view or port, or missing permission, rejects the call. The schema is caller-provided JSON text and should be validated by a higher-level adapter.

Suggested initial port families are `native`, `event`, and `menu`, available through `standard_ports()`. Keep released names and schemas stable. Use a version change and compatibility note for breaking changes. Invocation dispatches all matching enabled registrations in descending priority order. Dedicated event subscription APIs remain future work.
