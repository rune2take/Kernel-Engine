# Unhook safety

The critical sequence is to stop accepting entries, disable the detour, wait until the active-call counter is zero, remove the backend patch, and only then allow backend-owned trampoline memory to be freed. The Kernel waits on a condition variable signalled by the final active call guard. `HookBackend::remove` is called after that wait.

The backend contract requires disable to prevent new entries before returning and batch operations to be atomic. If a backend reports an unsafe teardown failure, Kernel retains that backend and entry for process lifetime. A conservative adapter can detach the hook from its active list while retaining trampoline storage until process exit. The no-op adapter has no trampoline allocation.

Thread suspension and instruction-pointer safety are backend responsibilities. The generic core cannot make an unsafe inline patch safe by itself.
