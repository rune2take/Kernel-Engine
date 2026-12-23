# Lifecycle

The state sequence is `INITIALIZING` to `BOOTING` to `RUNNING` to `STOPPING` to `STOPPED`. Registration is accepted during initialization. Boot validates dependencies, sorts ready hooks by declared order and priority, creates backend entries, runs initialize callbacks in dependency order, performs one atomic batch enable, then runs start callbacks. A boot failure is logged and attempts a reverse rollback.

Shutdown calls stop in reverse boot order, rejects new detour entries, batch-disables enabled hooks, waits for active calls to reach zero, removes backend entries, and runs uninitialize in reverse order. RAII handles can release a single registration. Kernel shutdown remains the final owner and clears successfully removed registrations.

Hook handles can outlive the Kernel object safely. Shutdown may block while a callback is active. Do not block from `DllMain` or while the Windows loader lock is held. Call shutdown before requesting module unload. The platform stub has no process patch to restore.
