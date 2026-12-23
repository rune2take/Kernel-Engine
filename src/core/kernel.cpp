#include "kernel/kernel.hpp"
#include "registry_detail.hpp"
#include "invocation_context.hpp"
#include "../lifecycle/lifecycle_detail.hpp"
#include <algorithm>
#include <set>
#include <stdexcept>
namespace knl {
std::shared_ptr<HookBackend> make_null_backend();
namespace {
thread_local std::vector<const Kernel*> invocation_stack;
bool inside_invocation(const Kernel* kernel){return std::find(invocation_stack.begin(),invocation_stack.end(),kernel)!=invocation_stack.end();}
struct InvocationScope {const Kernel* kernel;explicit InvocationScope(const Kernel* value):kernel(value){invocation_stack.push_back(kernel);++detail::invocation_depth;}~InvocationScope(){--detail::invocation_depth;invocation_stack.pop_back();}};
bool safe_batch(const std::shared_ptr<HookBackend>& backend,const std::vector<std::uint64_t>& ids,bool enable){try{return backend->apply_batch(ids,enable);}catch(...){return false;}}
bool safe_disable(const std::shared_ptr<HookBackend>& backend,std::uint64_t id){try{return backend->disable(id);}catch(...){return false;}}
bool safe_remove(const std::shared_ptr<HookBackend>& backend,std::uint64_t id){try{return backend->remove(id);}catch(...){return false;}}
}
struct Kernel::HandleOwner { std::mutex mutex; Kernel* kernel=nullptr; };
Kernel::Kernel(std::shared_ptr<HookBackend> backend,LogSink sink)
 :handle_owner_(std::make_shared<HandleOwner>()),backend_(backend?std::move(backend):make_null_backend()),sink_(std::move(sink)),scheduler_(sink_){handle_owner_->kernel=this;}
std::unique_ptr<Kernel> Kernel::create(std::shared_ptr<HookBackend> backend,LogSink sink){return std::unique_ptr<Kernel>(new Kernel(std::move(backend),std::move(sink)));}
Kernel::~Kernel(){shutdown();std::lock_guard<std::mutex> lock(handle_owner_->mutex);handle_owner_->kernel=nullptr;}
void Kernel::log(LogLevel level,const std::string& message)const{if(sink_)try{sink_(level,message);}catch(...){}}
 void Kernel::retain_failed_entry(const std::shared_ptr<Entry>& entry){static auto* retained_mutex=new std::mutex;static auto* retained=new std::vector<std::pair<std::shared_ptr<HookBackend>,std::shared_ptr<Entry>>>;std::lock_guard<std::mutex> lock(*retained_mutex);retained->emplace_back(backend_,entry);log(LogLevel::error,"retaining backend and hook resources for process lifetime after unsafe teardown failure");}
State Kernel::state()const{return state_.load();}
bool Kernel::declare_port(PortSpec spec){if(spec.name.empty())return false;std::lock_guard<std::mutex> lock(mutex_);if(ports_.count(spec.name))return false;ports_.emplace(spec.name,std::move(spec));return true;}
std::vector<PortSpec> Kernel::ports()const{std::lock_guard<std::mutex> lock(mutex_);std::vector<PortSpec> result;for(auto& item:ports_)result.push_back(item.second);std::sort(result.begin(),result.end(),[](auto& a,auto& b){return a.name<b.name;});return result;}
PortView Kernel::port_view(const std::string& name,std::uint64_t permissions,bool enabled)const{std::lock_guard<std::mutex> lock(mutex_);auto it=ports_.find(name);if(it==ports_.end())return {};return {name,permissions,enabled&&it->second.enabled};}
bool Kernel::port_invoke(const PortView& view,const std::string& hook,const std::vector<Value>& args,Value& out){return view.enabled&&port_invoke(view.name,hook,args,out,view.permissions);}
HookHandle Kernel::register_hook(HookSpec spec,Callback detour){
 std::unique_lock<std::mutex> lock(mutex_);if(state_!=State::initializing||spec.name.empty()||!detour)return {};
 for(auto& item:entries_)if(item.second->info.spec.name==spec.name&&item.second->info.spec.target==spec.target){lock.unlock();log(LogLevel::warning,"duplicate hook registration: "+spec.name);return {};}
 auto entry=std::make_shared<Entry>();entry->info.id=next_id_++;entry->info.spec=std::move(spec);entry->info.created=std::chrono::system_clock::now();entry->detour=std::move(detour);entries_.emplace(entry->info.id,entry);
 auto name=entry->info.spec.name;auto id=entry->info.id;lock.unlock();log(LogLevel::info,"registered hook: "+name);std::weak_ptr<HandleOwner> weak=handle_owner_;
 return HookHandle(id,[weak](std::uint64_t hook_id){if(auto owner=weak.lock()){std::lock_guard<std::mutex> guard(owner->mutex);if(owner->kernel)owner->kernel->release(hook_id);}});
}
bool Kernel::boot(){
 std::lock_guard<std::recursive_mutex> serial(teardown_mutex_);State expected=State::initializing;if(!state_.compare_exchange_strong(expected,State::booting))return state_==State::running;
 std::vector<std::shared_ptr<Entry>> all;{std::lock_guard<std::mutex> lock(mutex_);for(auto& item:entries_)all.push_back(item.second);}
 std::sort(all.begin(),all.end(),[](auto& a,auto& b){return detail::hook_order_less(a->info,b->info);});
 std::vector<std::shared_ptr<Entry>> ordered;std::set<std::uint64_t> done;
 while(ordered.size()<all.size()){bool progressed=false;for(auto& entry:all){if(done.count(entry->info.id))continue;bool ready=true;for(auto& dependency:entry->info.spec.depends_on){auto found=std::find_if(all.begin(),all.end(),[&](auto& candidate){return candidate->info.spec.name==dependency;});if(found==all.end()){log(LogLevel::error,"missing hook dependency: "+dependency);state_=State::stopped;std::lock_guard<std::mutex> lock(mutex_);entries_.clear();return false;}if(!done.count((*found)->info.id))ready=false;}if(ready){ordered.push_back(entry);done.insert(entry->info.id);progressed=true;}}if(!progressed){log(LogLevel::error,"hook dependency cycle detected");state_=State::stopped;std::lock_guard<std::mutex> lock(mutex_);entries_.clear();return false;}}
 std::vector<std::shared_ptr<Entry>> created;bool batch_enabled=false;
 try{
  std::vector<std::uint64_t> ids;
  for(auto& entry:ordered){if(!backend_->create(entry->info,entry->detour))throw std::runtime_error("backend create failed: "+entry->info.spec.name);entry->backend_created=true;created.push_back(entry);entry->original=backend_->original(entry->info.id);if(entry->info.spec.initialize){entry->initialized=true;entry->info.spec.initialize();}ids.push_back(entry->info.id);}
  if(!backend_->apply_batch(ids,true))throw std::runtime_error("batch enable failed");batch_enabled=true;
  for(auto& entry:ordered){entry->state=HookState::enabled;entry->info.state=HookState::enabled;}
  for(auto& entry:ordered)if(entry->info.spec.start){entry->started=true;entry->info.spec.start();}
 }catch(...){
  try{throw;}catch(const std::exception& error){log(LogLevel::error,error.what());}catch(...){log(LogLevel::error,"unknown boot failure");}for(auto& entry:created){std::lock_guard<std::mutex> lock(entry->gate);entry->accepting=false;}
  std::set<std::uint64_t> unsafe_to_remove;if(batch_enabled){std::vector<std::uint64_t> ids;for(auto& entry:created)ids.push_back(entry->info.id);if(!safe_batch(backend_,ids,false))for(auto id:ids)if(!safe_disable(backend_,id)){auto found=std::find_if(created.begin(),created.end(),[&](auto& entry){return entry->info.id==id;});if(found!=created.end()){retain_failed_entry(*found);unsafe_to_remove.insert(id);}}}
  for(auto it=created.rbegin();it!=created.rend();++it){auto& entry=*it;if(unsafe_to_remove.count(entry->info.id))continue;if(entry->started&&entry->info.spec.stop)try{entry->info.spec.stop();}catch(...){log(LogLevel::error,"stop rollback failed");}{std::unique_lock<std::mutex> lock(entry->gate);lifecycle::wait_until_idle(entry->cv,lock,entry->active);}if(!safe_remove(backend_,entry->info.id)){retain_failed_entry(entry);continue;}if(entry->initialized&&entry->info.spec.uninitialize)try{entry->info.spec.uninitialize();}catch(...){log(LogLevel::error,"uninitialize rollback failed");}entry->state=HookState::removed;entry->info.state=HookState::removed;}
  state_=State::stopped;{std::lock_guard<std::mutex> lock(mutex_);entries_.clear();boot_order_.clear();}return false;
 }
 {std::lock_guard<std::mutex> lock(mutex_);boot_order_.clear();for(auto& entry:ordered)boot_order_.push_back(entry->info.id);}state_=State::running;log(LogLevel::info,"kernel running");return true;
}
bool Kernel::set_hook_enabled(std::uint64_t id,bool enabled){
 if(inside_invocation(this)){log(LogLevel::warning,"hook enable state cannot change synchronously inside a detour");return false;}
 std::lock_guard<std::recursive_mutex> serial(teardown_mutex_);if(state_.load()!=State::running)return false;std::shared_ptr<Entry> entry;{std::lock_guard<std::mutex> lock(mutex_);auto it=entries_.find(id);if(it==entries_.end())return false;entry=it->second;}
 if(enabled){if(entry->state.load()==HookState::enabled)return true;if(!safe_batch(backend_,{id},true)){log(LogLevel::error,"hook enable failed");return false;}{std::lock_guard<std::mutex> lock(entry->gate);entry->accepting=false;entry->state=HookState::enabled;entry->info.state=HookState::enabled;}if(entry->info.spec.start){entry->started=true;try{entry->info.spec.start();}catch(...){entry->started=false;if(safe_batch(backend_,{id},false)){entry->state=HookState::disabled;entry->info.state=HookState::disabled;std::unique_lock<std::mutex> lock(entry->gate);lifecycle::wait_until_idle(entry->cv,lock,entry->active);}else retain_failed_entry(entry);log(LogLevel::error,"hook start callback failed");return false;}}{std::lock_guard<std::mutex> lock(entry->gate);entry->accepting=true;}return true;}
 if(entry->state.load()!=HookState::enabled)return true;{std::lock_guard<std::mutex> lock(entry->gate);entry->accepting=false;}if(entry->started&&entry->info.spec.stop){entry->started=false;try{entry->info.spec.stop();}catch(...){log(LogLevel::error,"hook stop callback failed");}}if(!safe_batch(backend_,{id},false)){if(entry->info.spec.start){entry->started=true;try{entry->info.spec.start();{std::lock_guard<std::mutex> lock(entry->gate);entry->accepting=true;}}catch(...){entry->started=false;log(LogLevel::error,"hook restart callback failed");}}else{std::lock_guard<std::mutex> lock(entry->gate);entry->accepting=true;}log(LogLevel::error,"hook disable failed");return false;}entry->state=HookState::disabled;entry->info.state=HookState::disabled;{std::unique_lock<std::mutex> lock(entry->gate);lifecycle::wait_until_idle(entry->cv,lock,entry->active);}return true;
}
bool Kernel::invoke(std::uint64_t id,const std::vector<Value>& args,Value& out){
 if(state_.load()!=State::running)return false;
 std::shared_ptr<Entry> entry;{std::lock_guard<std::mutex> lock(mutex_);auto it=entries_.find(id);if(it==entries_.end())return false;entry=it->second;}
 {std::lock_guard<std::mutex> lock(entry->gate);if(!entry->accepting||entry->state.load()!=HookState::enabled)return false;entry->active.fetch_add(1);}
 struct Guard{std::shared_ptr<Entry> entry;~Guard(){if(entry->active.fetch_sub(1)==1){std::lock_guard<std::mutex> lock(entry->gate);entry->cv.notify_all();}}} guard{entry};InvocationScope call_scope(this);
 try{out=entry->detour(args);return true;}catch(...){log(LogLevel::error,"detour threw: "+entry->info.spec.name);return false;}
}
bool Kernel::invoke_original(std::uint64_t id,const std::vector<Value>& args,Value& out){
 if(state_.load()!=State::running)return false;
 std::shared_ptr<Entry> entry;{std::lock_guard<std::mutex> lock(mutex_);auto it=entries_.find(id);if(it==entries_.end())return false;entry=it->second;}
 {std::lock_guard<std::mutex> lock(entry->gate);if(!entry->accepting||entry->state.load()!=HookState::enabled)return false;entry->active.fetch_add(1);}
 struct Guard{std::shared_ptr<Entry> entry;~Guard(){if(entry->active.fetch_sub(1)==1){std::lock_guard<std::mutex> lock(entry->gate);entry->cv.notify_all();}}} guard{entry};InvocationScope call_scope(this);
 if(!entry->original)return false;try{out=entry->original(args);return true;}catch(...){log(LogLevel::error,"original callback threw");return false;}
}
void Kernel::release(std::uint64_t id){
 if(inside_invocation(this)){std::weak_ptr<HandleOwner> weak=handle_owner_;scheduler_.post([weak,id]{if(auto owner=weak.lock()){std::lock_guard<std::mutex> lock(owner->mutex);if(owner->kernel)owner->kernel->release(id);}});return;}
 if(state_.load()==State::booting)return;
 std::lock_guard<std::recursive_mutex> serial(teardown_mutex_);if(state_.load()==State::stopping)return;std::shared_ptr<Entry> entry;{std::lock_guard<std::mutex> lock(mutex_);auto it=entries_.find(id);if(it==entries_.end())return;entry=it->second;}if(entry->teardown_started)return;entry->teardown_started=true;
 {std::lock_guard<std::mutex> lock(entry->gate);entry->accepting=false;}if(entry->started&&entry->info.spec.stop)try{entry->started=false;entry->info.spec.stop();}catch(...){log(LogLevel::error,"stop callback failed");}
 if(entry->state.load()==HookState::enabled){if(!safe_disable(backend_,id)){log(LogLevel::error,"backend disable failed");retain_failed_entry(entry);return;}entry->state=HookState::disabled;entry->info.state=HookState::disabled;}
 {std::unique_lock<std::mutex> lock(entry->gate);lifecycle::wait_until_idle(entry->cv,lock,entry->active);}if(entry->backend_created&&!safe_remove(backend_,id)){log(LogLevel::error,"backend remove failed");retain_failed_entry(entry);return;}
 if(entry->initialized&&entry->info.spec.uninitialize)try{entry->info.spec.uninitialize();}catch(...){log(LogLevel::error,"uninitialize callback failed");}{std::lock_guard<std::mutex> lock(mutex_);entries_.erase(id);boot_order_.erase(std::remove(boot_order_.begin(),boot_order_.end(),id),boot_order_.end());}entry->state=HookState::removed;entry->info.state=HookState::removed;log(LogLevel::info,"removed hook: "+entry->info.spec.name);
}
void Kernel::shutdown(){
 if(inside_invocation(this)){std::weak_ptr<HandleOwner> weak=handle_owner_;scheduler_.post([weak]{if(auto owner=weak.lock()){std::lock_guard<std::mutex> lock(owner->mutex);if(owner->kernel)owner->kernel->shutdown();}});return;}
 std::unique_lock<std::recursive_mutex> serial(teardown_mutex_);auto current=state_.load();if(current==State::booting||current==State::stopped||current==State::stopping)return;state_=State::stopping;std::vector<std::shared_ptr<Entry>> all;{std::lock_guard<std::mutex> lock(mutex_);for(auto id=boot_order_.rbegin();id!=boot_order_.rend();++id){auto found=entries_.find(*id);if(found!=entries_.end())all.push_back(found->second);}for(auto& item:entries_)if(std::find(boot_order_.begin(),boot_order_.end(),item.first)==boot_order_.end())all.push_back(item.second);}if(boot_order_.empty())std::sort(all.begin(),all.end(),[](auto& a,auto& b){if(a->info.spec.order!=b->info.spec.order)return a->info.spec.order>b->info.spec.order;if(a->info.spec.priority!=b->info.spec.priority)return a->info.spec.priority<b->info.spec.priority;return a->info.id>b->info.id;});
 for(auto& entry:all){entry->teardown_started=true;std::lock_guard<std::mutex> lock(entry->gate);entry->accepting=false;}
 for(auto& entry:all)if(entry->started&&entry->info.spec.stop){entry->started=false;try{entry->info.spec.stop();}catch(...){log(LogLevel::error,"stop callback failed");}}
 std::vector<std::uint64_t> enabled;for(auto& entry:all)if(entry->state.load()==HookState::enabled)enabled.push_back(entry->info.id);bool batch_ok=enabled.empty()||safe_batch(backend_,enabled,false);
 for(auto& entry:all){if(entry->state.load()==HookState::enabled){bool disabled=batch_ok||safe_disable(backend_,entry->info.id);if(!disabled){log(LogLevel::error,"backend disable failed, retaining hook resources");retain_failed_entry(entry);continue;}entry->state=HookState::disabled;entry->info.state=HookState::disabled;}
  {std::unique_lock<std::mutex> lock(entry->gate);lifecycle::wait_until_idle(entry->cv,lock,entry->active);}if(entry->backend_created&&!safe_remove(backend_,entry->info.id)){log(LogLevel::error,"backend remove failed");retain_failed_entry(entry);continue;}if(entry->initialized&&entry->info.spec.uninitialize)try{entry->info.spec.uninitialize();}catch(...){log(LogLevel::error,"uninitialize callback failed");}entry->state=HookState::removed;entry->info.state=HookState::removed;log(LogLevel::info,"removed hook: "+entry->info.spec.name);}
 {std::lock_guard<std::mutex> lock(mutex_);for(auto it=entries_.begin();it!=entries_.end();)if(it->second->state.load()==HookState::removed)it=entries_.erase(it);else ++it;boot_order_.clear();}state_=State::stopped;serial.unlock();scheduler_.drain();log(LogLevel::info,"kernel stopped");
}
Scheduler& Kernel::scheduler(){return scheduler_;}
}
