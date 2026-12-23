#include "kernel/kernel.hpp"
// Transport-agnostic bridge consumer sketch. A production transport must keep its permission gate closed by default.
int main(){auto k=knl::Kernel::create();k->declare_port({"bridge","1.0.0","{\"operations\":[]}",1,false});return k->ports().size()==1?0:1;}
