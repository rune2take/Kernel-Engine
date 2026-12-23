# Architecture

`knl::Kernel` owns the registry and lifecycle. `HookBackend` is the platform boundary with create, enable, disable, remove, original-callback, and batch-apply methods. The default adapter is a no-op stub. Consumer examples depend on public ports and do not appear in core headers.

`core/` owns registration and the state machine. `backend/` contains adapters. `lifecycle/` provides wait-for-idle helpers. `scheduler/` provides queued work. `ports/` checks names, enabled state, and permissions, then dispatches matching registrations by priority. `observe/` exposes logging and registry snapshots. `bindings/` examples remain optional consumers.

The scheduler owns one worker thread and a FIFO task queue. `post` enqueues work and `drain` waits until queued work completes. The queue is not internally bounded, so hosts should define their own posting limits. Calling `drain` from the worker or an active detour returns immediately.
