# FAQ

## Does the default build patch a process?

No. It uses a no-op backend so the core, examples, and tests build without a third-party hooking library.

## How do I add a backend?

Implement `HookBackend` in a separate adapter and pass a shared instance to `Kernel::create`. Keep platform patching and trampoline lifetime rules inside that adapter.

## Are the consumer examples full integrations?

No. They show how consumers can use published port metadata. They do not bundle language runtimes, IPC servers, or external agent protocols.

## Can shutdown run in a DLL detach callback?

Blocking shutdown while the Windows loader lock is held can deadlock. Arrange orderly shutdown before unload. Treat forced process detach as a final host-level safety case, not the normal teardown path.
