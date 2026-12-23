# Kernel — 内核引擎

Kernel is a lightweight, game-agnostic hook runtime and microkernel for offline single-player game modding. It provides one lifecycle owner, a backend boundary, a hook registry, ports, and diagnostics. It is not a game engine or a feature collection.

Kernel is intended for offline, single-player modification and reverse-engineering research. Do not use it to bypass anti-cheat systems or to interfere with online services.

## Why

As hook counts grow, scattered installation and teardown can become difficult to reason about. A leftover patch can crash a process during unload. Consumers also need a stable interface instead of reaching through hook internals. Kernel centralizes registration, dependency ordering, activation, dispatch through ports, and reverse-order teardown.

## Architecture

```mermaid
flowchart LR
  Consumers[Optional consumers] --> Ports[Versioned ports and permission gates]
  Ports --> Core[knl::Kernel and registry]
  Core --> Scheduler[Queue and scheduler]
  Core --> Backend[HookBackend interface]
  Backend --> Adapter[Platform adapter or safe stub]
  Core --> Observe[Logs and diagnostics]
```

The core does not include consumer bindings. The default backend is a compileable no-op stub. It does not patch process memory. A real adapter must provide its own platform-specific implementation.

## Build

Requires CMake 3.16 or newer and a C++17 compiler. Build output stays in `build/`.

```sh
cd Kernel-Engine
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

All examples and tests are enabled by default. Disable them with `-DKERNEL_BUILD_EXAMPLES=OFF` and `-DKERNEL_BUILD_TESTS=OFF`. Consumer sketches are controlled by `-DKERNEL_BUILD_BINDINGS=OFF`. `KERNEL_FETCH_OPTIONAL_DEPS` defaults to off and no third-party dependency is declared. No dependency download is required. `standard_ports()` provides versioned `native`, `event`, and `menu` schemas for hosts to declare.

## Quick start

```cpp
auto kernel = knl::Kernel::create();
kernel->declare_port({"native", "1.0.0", "{\"functions\":[{\"name\":\"Foo\"}]}", 0, true});
knl::HookSpec spec;
spec.name = "Foo";
spec.target = "ExampleModule!Foo";
spec.port = "native";
auto handle = kernel->register_hook(spec, [](const auto& args) {
    return knl::Value{args.empty() ? "empty" : args.front().text};
});
if (!handle || !kernel->boot()) return 1;
knl::Value result;
kernel->port_invoke("native", "Foo", {{"hello"}}, result);
kernel->shutdown();
```

`HookHandle` is move-only and releases its registration on destruction. The Kernel owns shutdown and removes any remaining registrations.

## API and ports

Public API is in `include/kernel/kernel.hpp`. It exposes lifecycle state, hook registration, enable and disable, original callback access when an adapter supplies one, scheduler posting, port declaration and invocation, registry enumeration, and active-call counts. `PortSpec` publishes a stable name, semantic version, machine-readable schema string, permissions, and enabled state. `PortView` creates a consumer-specific view with its own grant mask and switch. Port names and schemas should be treated as contracts. Make incompatible changes with a new version.

The example set demonstrates a native-style port and consumer-side Lua, bridge, and tool-registry sketches. Those examples do not include a Lua runtime, a network server, or an AI protocol dependency. External bridges should default to disabled and require explicit permission for operations that can modify process state. Port invocation dispatches all matching enabled registrations from highest to lowest priority and returns the first successful result. Dedicated event subscription APIs remain future work.

## Teardown safety

Shutdown rejects new detour entries, disables each enabled hook, waits for active callbacks to return, removes the backend hook, then calls uninitialization. Hooks are processed in reverse order. Trampoline storage must remain valid until backend `remove` completes after the active count reaches zero. A backend may implement a conservative retain-trampoline policy. The built-in stub allocates no trampoline.

Do not perform blocking teardown under the Windows loader lock or destroy the Kernel object from inside a detour or scheduler callback. Calls to `shutdown()` or RAII release from a detour are queued for the scheduler after the callback returns. This repository does not provide a `DllMain` detach shim because waiting for active calls under the loader lock can deadlock. A host DLL must call `shutdown()` before unload. A real adapter must document its calling-convention and thread-suspension guarantees. The backend contract requires disable to prevent new entries before returning and batch operations to be atomic. If unsafe teardown fails, Kernel retains that backend and entry for process lifetime.

## Diagnostics

Provide a `LogSink` to receive registration, lifecycle, and failure messages. `dump_registry()` reports registered hook metadata and active-call counts. `active_calls(id)` returns zero after removal.

## Repository metadata

Suggested GitHub description: `A lightweight, game-agnostic hook runtime and microkernel for offline single-player modding.`

Suggested topics: `cpp`, `hooking`, `modding`, `reverse-engineering`, `single-player`, `microkernel`.

Replace `<Your Name>` in `LICENSE` before publication.
