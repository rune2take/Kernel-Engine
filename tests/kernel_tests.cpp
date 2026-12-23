#include "kernel/kernel.hpp"
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <atomic>
#include <vector>
using namespace std::chrono_literals;
class MockBackend final:public knl::HookBackend{
public:
 bool create(const knl::HookInfo&,knl::Callback)override{return true;}
 bool enable(std::uint64_t)override{return true;}
 bool disable(std::uint64_t)override{return true;}
 bool remove(std::uint64_t id)override{if(id==protected_id.load())removed=true;return true;}
 knl::Callback original(std::uint64_t)override{return [](auto const&){return knl::Value{"original"};};}
 bool apply_batch(const std::vector<std::uint64_t>&,bool)override{return true;}
 std::atomic<std::uint64_t>protected_id{0};std::atomic<bool>removed{false};
};
int main(){
 using namespace knl;auto backend=std::make_shared<MockBackend>();auto k=Kernel::create(backend);
 assert(k->state()==State::initializing);assert(standard_ports().size()==3);assert(k->declare_port({"p","1.0","{}",2,true}));assert(!k->declare_port({"p","1.0","{}",0,true}));
 int init=0,start=0,stop=0,uninit=0;std::vector<std::string> init_order,start_order,stop_order,uninit_order;std::mutex m;std::condition_variable cv;bool entered=false,proceed=false;std::atomic<bool>should_block{false};
 HookSpec a;a.name="A";a.target="Module!A";a.port="p";a.priority=10;a.initialize=[&]{++init;init_order.push_back("A");};a.start=[&]{++start;start_order.push_back("A");};a.stop=[&]{++stop;stop_order.push_back("A");};a.uninitialize=[&]{++uninit;uninit_order.push_back("A");};
 auto h=k->register_hook(a,[&](auto const&){if(should_block){std::unique_lock<std::mutex>g(m);entered=true;cv.notify_all();cv.wait(g,[&]{return proceed;});}return Value{"ok"};});assert(h);backend->protected_id=h.id();
 std::atomic<int> lower_calls{0};HookSpec lower=a;lower.target="Module!A-Low";lower.priority=1;lower.initialize={};lower.start={};lower.stop={};lower.uninitialize={};auto lower_handle=k->register_hook(lower,[&](auto const&){++lower_calls;return Value{"lower priority"};});assert(lower_handle);
 auto duplicate=k->register_hook(a,[](auto const&){return Value{};});assert(!duplicate);
 HookSpec b;b.name="B";b.target="Module!B";b.port="p";b.depends_on={"A"};b.initialize=[&]{++init;init_order.push_back("B");};b.start=[&]{++start;start_order.push_back("B");};b.stop=[&]{++stop;stop_order.push_back("B");};b.uninitialize=[&]{++uninit;uninit_order.push_back("B");};auto h2=k->register_hook(b,[](auto const&){return Value{"B"};});assert(h2);
 assert(k->boot()&&k->state()==State::running);assert(init==2&&start==2);assert((init_order==std::vector<std::string>{"A","B"}));assert((start_order==std::vector<std::string>{"A","B"}));Value result;
 assert(!k->port_invoke("p","A",{},result,0));auto view=k->port_view("p",2);auto denied=k->port_view("p",2,false);assert(view.enabled&&!denied.enabled);assert(!k->port_invoke(denied,"A",{},result));assert(k->port_invoke(view,"A",{},result));assert(result.text=="ok"&&lower_calls==1);assert(k->invoke_original(h.id(),{},result));assert(result.text=="original");
 assert(k->set_hook_enabled(h.id(),false));assert(k->port_invoke(view,"A",{},result));assert(result.text=="lower priority"&&lower_calls==2);assert(k->set_hook_enabled(h.id(),true));assert(k->port_invoke(view,"A",{},result));assert(result.text=="ok"&&lower_calls==3);
 should_block=true;std::thread active([&]{Value v;k->invoke(h.id(),{},v);});{std::unique_lock<std::mutex>g(m);cv.wait(g,[&]{return entered;});}
 std::thread shutdown([&]{k->shutdown();});std::this_thread::sleep_for(30ms);assert(!backend->removed.load());
 {std::lock_guard<std::mutex>g(m);proceed=true;}cv.notify_all();active.join();shutdown.join();
 assert(backend->removed.load());assert(k->state()==State::stopped);assert(k->dump_registry().empty());assert(k->active_calls(h.id())==0);assert(stop==3&&uninit==2&&start==3);assert((std::vector<std::string>(stop_order.end()-2,stop_order.end())==std::vector<std::string>{"B","A"}));assert((uninit_order==std::vector<std::string>{"B","A"}));
 auto scoped=Kernel::create();HookScope scope;auto owned=scoped->register_hook({"ScopeHook","Module!ScopeHook","","",""},[](auto const&){return Value{};});assert(owned);scope.own(std::move(owned));assert(scope.size()==1&&scoped->dump_registry().size()==1);scope.clear();assert(scoped->dump_registry().empty());
 std::atomic<int> posted{0};k->scheduler().post([&]{++posted;});k->scheduler().drain();assert(posted.load()==1);
 auto deferred=Kernel::create();auto deferred_hook=deferred->register_hook({"DeferredStop","Module!DeferredStop","","",""},[&](auto const&){deferred->shutdown();return Value{"scheduled"};});assert(deferred_hook&&deferred->boot());Value deferred_result;assert(deferred->invoke(deferred_hook.id(),{},deferred_result));deferred->scheduler().drain();assert(deferred->state()==State::stopped);assert(deferred->dump_registry().empty());
 auto self_release_kernel=Kernel::create();HookHandle self_release;self_release=self_release_kernel->register_hook({"SelfRelease","Module!SelfRelease","","",""},[&](auto const&){self_release.reset();return Value{"scheduled"};});assert(self_release&&self_release_kernel->boot());const auto self_id=self_release.id();Value self_result;assert(self_release_kernel->invoke(self_id,{},self_result));self_release_kernel->scheduler().drain();assert(self_release_kernel->dump_registry().empty());
}
