#include "kernel/kernel.hpp"
namespace knl {
std::vector<PortSpec> standard_ports(){
 return {{"native","1.0.0",R"({"functions":[],"version":"1.0.0"})",0,true},
         {"event","1.0.0",R"({"events":[],"version":"1.0.0"})",0,true},
         {"menu","1.0.0",R"({"commands":[],"version":"1.0.0"})",0,true}};
}
bool Kernel::port_invoke(const std::string& port,const std::string& hook,const std::vector<Value>& args,Value& out,std::uint64_t permissions){
 std::vector<std::pair<int,std::uint64_t>> selected;
 {std::lock_guard<std::mutex> lock(mutex_);auto declared=ports_.find(port);if(declared==ports_.end()||!declared->second.enabled||(permissions&declared->second.permissions)!=declared->second.permissions)return false;
  for(auto& item:entries_){auto& entry=item.second;if(entry->info.spec.port==port&&entry->info.spec.name==hook&&entry->state.load()==HookState::enabled)selected.emplace_back(entry->info.spec.priority,item.first);}}
 std::sort(selected.begin(),selected.end(),[](auto& a,auto& b){if(a.first!=b.first)return a.first>b.first;return a.second<b.second;});bool invoked=false;
 for(auto& consumer:selected){Value value;if(invoke(consumer.second,args,value)){if(!invoked)out=std::move(value);invoked=true;}}return invoked;
}
}
