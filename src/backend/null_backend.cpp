#include "kernel/kernel.hpp"
namespace knl {
// Safe compile-time stub. Real process patching belongs in an explicitly selected adapter.
class NullBackend final: public HookBackend {
public: bool create(const HookInfo&,Callback)override{return true;} bool enable(std::uint64_t)override{return true;}
 bool disable(std::uint64_t)override{return true;} bool remove(std::uint64_t)override{return true;}
 Callback original(std::uint64_t)override{return [](const std::vector<Value>&){return Value{"stub original"};};}
 bool apply_batch(const std::vector<std::uint64_t>&,bool)override{return true;}
};
std::shared_ptr<HookBackend> make_null_backend(){return std::make_shared<NullBackend>();}
}
