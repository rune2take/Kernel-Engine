#pragma once
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
namespace knl::lifecycle {
void wait_until_idle(std::condition_variable& cv,std::unique_lock<std::mutex>& lock,const std::atomic<std::uint64_t>& active);
}
