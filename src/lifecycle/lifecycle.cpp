#include "lifecycle_detail.hpp"
namespace knl::lifecycle {
void wait_until_idle(std::condition_variable& cv,std::unique_lock<std::mutex>& lock,const std::atomic<std::uint64_t>& active){
 cv.wait(lock,[&active]{return active.load(std::memory_order_acquire)==0;});
}
}
