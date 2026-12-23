# Optional consumers

The CMake targets in this directory compile examples from `examples/`. They are consumers of the public Kernel API and ports. They do not add dependencies to the core. A production language binding or external transport can be added here while keeping hook backend access behind `knl::Kernel`.
