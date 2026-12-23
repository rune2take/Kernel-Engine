#include "kernel/kernel.hpp"
#include <iostream>

int main() {
    using namespace knl;
    auto kernel = Kernel::create({}, [](LogLevel, const std::string& message) {
        std::cout << message << '\n';
    });
    kernel->declare_port({"native", "1.0.0",
        R"({"functions":[{"name":"Foo","args":["text"]}]})", 0, true});

    HookSpec spec;
    spec.name = "Foo";
    spec.target = "ExampleModule!Foo";
    spec.calling_convention = "platform-default";
    spec.prototype = "Value(const Value&)";
    spec.port = "native";
    auto handle = kernel->register_hook(spec, [](const std::vector<Value>& args) {
        return Value{args.empty() ? "empty" : "detour: " + args.front().text};
    });
    if (!handle || !kernel->boot()) return 1;

    std::cout << "registered hooks = " << kernel->dump_registry().size() << '\n';
    Value result;
    if (kernel->port_invoke("native", "Foo", {{"hello"}}, result))
        std::cout << result.text << '\n';
    if (kernel->invoke_original(handle.id(), {}, result))
        std::cout << result.text << '\n';

    const auto id = handle.id();
    kernel->shutdown();
    std::cout << "registry entries after shutdown = " << kernel->dump_registry().size()
              << ", active calls = " << kernel->active_calls(id) << '\n';
}
