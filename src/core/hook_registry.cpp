#include "registry_detail.hpp"
namespace knl::detail {
bool hook_order_less(const HookInfo& a,const HookInfo& b){
 if(a.spec.order!=b.spec.order)return a.spec.order<b.spec.order;
 if(a.spec.priority!=b.spec.priority)return a.spec.priority>b.spec.priority;
 if(a.spec.name!=b.spec.name)return a.spec.name<b.spec.name;
 return a.id<b.id;
}
}
