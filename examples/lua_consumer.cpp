#include "kernel/kernel.hpp"
#include <iostream>
// Consumer-facing function uses only the event Port contract. A host supplies the provider.
static bool consume_event_port(knl::Kernel& kernel){auto view=kernel.port_view("event",0);knl::Value result;return kernel.port_invoke(view,"Bar",{},result);}
int main(){auto kernel=knl::Kernel::create();for(auto spec:knl::standard_ports()){if(spec.name=="event")spec.schema=R"({"events":[{"name":"Bar"}],"version":"1.0.0"})";kernel->declare_port(std::move(spec));}auto provider=kernel->register_hook({"Bar","ExampleModule!Bar","platform-default","Value()","event"},[](auto const&){return knl::Value{"event delivered"};});if(!provider||!kernel->boot())return 1;const bool delivered=consume_event_port(*kernel);kernel->shutdown();return delivered?0:1;}
