#include "kernel/kernel.hpp"
#include "../core/invocation_context.hpp"
#include <deque>
#include <thread>
namespace knl {
struct Scheduler::Impl {
 std::mutex mutex;std::condition_variable work_ready,drained;std::deque<std::function<void()>> queue;std::thread worker;std::thread::id worker_id;std::size_t active=0;bool stopping=false;LogSink sink;
 explicit Impl(LogSink logger):sink(std::move(logger)){worker=std::thread([this]{{std::lock_guard<std::mutex> lock(mutex);worker_id=std::this_thread::get_id();}for(;;){std::function<void()> task;{std::unique_lock<std::mutex> lock(mutex);work_ready.wait(lock,[this]{return stopping||!queue.empty();});if(stopping&&queue.empty())return;task=std::move(queue.front());queue.pop_front();++active;}try{task();}catch(const std::exception& error){if(sink)try{sink(LogLevel::error,std::string("scheduler task failed: ")+error.what());}catch(...){}}catch(...){if(sink)try{sink(LogLevel::error,"scheduler task failed with an unknown exception");}catch(...){}} {std::lock_guard<std::mutex> lock(mutex);--active;if(queue.empty()&&active==0)drained.notify_all();}}});}
 ~Impl(){{std::lock_guard<std::mutex> lock(mutex);stopping=true;}work_ready.notify_all();if(worker.joinable())worker.join();}
};
Scheduler::Scheduler(LogSink sink):impl_(new Impl(std::move(sink))){}
Scheduler::~Scheduler()=default;
void Scheduler::post(std::function<void()> task){if(!task)return;{std::lock_guard<std::mutex> lock(impl_->mutex);if(impl_->stopping)return;impl_->queue.push_back(std::move(task));}impl_->work_ready.notify_one();}
void Scheduler::drain(){std::unique_lock<std::mutex> lock(impl_->mutex);if(detail::invocation_depth!=0||std::this_thread::get_id()==impl_->worker_id)return;impl_->drained.wait(lock,[this]{return impl_->queue.empty()&&impl_->active==0;});}
}
