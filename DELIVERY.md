# Delivery

## Repository contents

```text
Kernel-Engine/
├── .github/workflows/ci.yml
├── CMakeLists.txt
├── LICENSE
├── README.md
├── CHANGELOG.md
├── CONTRIBUTING.md
├── bindings/
├── docs/
├── examples/
├── include/kernel/kernel.hpp
├── src/
└── tests/kernel_tests.cpp
```

## Build and test

```sh
cd Kernel-Engine
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

The current authoring environment did not expose CMake or a C++ compiler on `PATH`, so those commands could not be run here. No build output was generated. CI is configured to build and test on Windows.

## Before publishing to GitHub

- Confirm the GitHub project and repository name are `Kernel`. The workspace folder is `Kernel-Engine` to preserve the existing `Kernel` folder.
- Confirm the README heading is `# Kernel — 内核引擎`.
- Replace `<Your Name>` in `LICENSE`.
- Review `.gitignore` and confirm build files remain ignored.
- Check that no binaries, build products, private paths, or secrets are included.
- Initialize and commit from this directory.

```sh
cd Kernel-Engine
git init
git add .
git commit -m "Initial Kernel engine"
```

## Implementation notes

The included backend is a safe no-op stub. Consumer examples are integration sketches and do not bundle Lua, IPC, HTTP, or an agent protocol. Dedicated event subscription APIs and a Windows `DllMain` detach shim are not implemented. Port invocation does dispatch matching registrations by priority. A real platform adapter must honor disable and batch atomicity guarantees documented in the public backend contract.
