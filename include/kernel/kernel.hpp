#pragma once
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace knl {
enum class State { initializing, booting, running, stopping, stopped };
enum class HookState { created, enabled, disabled, removed };
enum class LogLevel { debug, info, warning, error };
struct HookSpec { std::string name, target, calling_convention, prototype, port; int order=0, priority=0; std::vector<std::string> depends_on; std::function<void()> initialize, start, stop, uninitialize; };
struct HookInfo { std::uint64_t id=0; HookSpec spec; HookState state=HookState::created; std::uint64_t active_calls=0; std::chrono::system_clock::time_point created; };
struct PortSpec { std::string name, version="1.0.0", schema; std::uint64_t permissions=0; bool enabled=true; };
struct PortView { std::string name; std::uint64_t permissions=0; bool enabled=false; };
std::vector<PortSpec> standard_ports();
struct Value { std::string text; };
using Callback = std::function<Value(const std::vector<Value>&)>;
using LogSink = std::function<void(LogLevel,const std::string&)>;

class HookBackend {
public:
 virtual ~HookBackend()=default;
 // A failed create leaves no resource. A successful disable prevents new entries before returning. Batch calls are atomic.
 virtual bool create(const HookInfo&, Callback)=0;
 virtual bool enable(std::uint64_t)=0; virtual bool disable(std::uint64_t)=0;
 virtual bool remove(std::uint64_t)=0; virtual Callback original(std::uint64_t)=0;
 // Batch apply must be all-or-nothing. Failure leaves every listed hook in its prior state.
 virtual bool apply_batch(const std::vector<std::uint64_t>&, bool enable)=0;
};
class Scheduler {
public:
 explicit Scheduler(LogSink sink={}); ~Scheduler(); Scheduler(const Scheduler&)=delete; Scheduler& operator=(const Scheduler&)=delete;
 void post(std::function<void()> task); void drain();
private: struct Impl; std::unique_ptr<Impl> impl_;
};
class HookHandle {
public:
 HookHandle()=default; HookHandle(std::uint64_t id,std::function<void(std::uint64_t)> release):id_(id),release_(std::move(release)){}
 ~HookHandle(){reset();} HookHandle(HookHandle&& o) noexcept : id_(o.id_),release_(std::move(o.release_)){o.id_=0;}
 HookHandle& operator=(HookHandle&& o) noexcept {if(this!=&o){reset();id_=o.id_;release_=std::move(o.release_);o.id_=0;}return *this;}
 HookHandle(const HookHandle&)=delete; HookHandle& operator=(const HookHandle&)=delete;
 void reset()noexcept{if(id_&&release_)try{release_(id_);}catch(...){}id_=0;} std::uint64_t id()const{return id_;} explicit operator bool()const noexcept{return id_!=0;}
private: std::uint64_t id_=0; std::function<void(std::uint64_t)> release_;
};
class HookScope {
public:
 HookScope()=default; ~HookScope(){clear();} HookScope(HookScope&& other)noexcept:handles_(std::move(other.handles_)){}
 HookScope& operator=(HookScope&& other)noexcept{if(this!=&other){clear();handles_=std::move(other.handles_);}return *this;}
 HookScope(const HookScope&)=delete; HookScope& operator=(const HookScope&)=delete;
 void own(HookHandle handle){handles_.push_back(std::move(handle));}
 void clear()noexcept{for(auto it=handles_.rbegin();it!=handles_.rend();++it)it->reset();handles_.clear();}
 std::size_t size()const{return handles_.size();}
private: std::vector<HookHandle> handles_;
};
class Kernel {
public:
 static std::unique_ptr<Kernel> create(std::shared_ptr<HookBackend> backend={},LogSink log={});
 ~Kernel(); bool boot(); void shutdown(); State state()const;
 HookHandle register_hook(HookSpec spec,Callback detour);
 bool set_hook_enabled(std::uint64_t id,bool enabled);
 bool invoke(std::uint64_t id,const std::vector<Value>& args,Value& out);
 bool invoke_original(std::uint64_t id,const std::vector<Value>& args,Value& out);
 bool declare_port(PortSpec spec); std::vector<PortSpec> ports()const;
 PortView port_view(const std::string& name,std::uint64_t permissions,bool enabled=true)const;
 bool port_invoke(const std::string& port,const std::string& hook,const std::vector<Value>& args,Value& out,std::uint64_t permissions=0);
 bool port_invoke(const PortView& view,const std::string& hook,const std::vector<Value>& args,Value& out);
 std::vector<HookInfo> dump_registry()const; std::uint64_t active_calls(std::uint64_t id)const;
 Scheduler& scheduler();
private:
 struct HandleOwner;
 struct Entry {HookInfo info;Callback detour,original;std::atomic<HookState> state{HookState::created};std::atomic<std::uint64_t> active{0};std::mutex gate;std::condition_variable cv;bool accepting=true,backend_created=false,initialized=false,started=false,teardown_started=false;};
 Kernel(std::shared_ptr<HookBackend>,LogSink); void release(std::uint64_t); void retain_failed_entry(const std::shared_ptr<Entry>&); void log(LogLevel,const std::string&)const;
 mutable std::mutex mutex_; std::recursive_mutex teardown_mutex_; std::shared_ptr<HandleOwner> handle_owner_; std::atomic<State> state_{State::initializing}; std::uint64_t next_id_=1; std::vector<std::uint64_t> boot_order_;
 std::unordered_map<std::uint64_t,std::shared_ptr<Entry>> entries_; std::unordered_map<std::string,PortSpec> ports_;
 std::shared_ptr<HookBackend> backend_; LogSink sink_; Scheduler scheduler_;
};
}
