#include "kernel/kernel.hpp"
#include <algorithm>
namespace knl {
std::vector<HookInfo> Kernel::dump_registry()const{std::lock_guard<std::mutex> lock(mutex_);std::vector<HookInfo> result;for(auto& item:entries_){HookInfo info;info.id=item.second->info.id;info.spec=item.second->info.spec;info.created=item.second->info.created;info.state=item.second->state.load();info.active_calls=item.second->active.load();result.push_back(std::move(info));}std::sort(result.begin(),result.end(),[](auto& a,auto& b){return a.id<b.id;});return result;}
std::uint64_t Kernel::active_calls(std::uint64_t id)const{std::lock_guard<std::mutex> lock(mutex_);auto it=entries_.find(id);return it==entries_.end()?0:it->second->active.load();}
}
