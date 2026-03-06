#include "thread_pool.h"

namespace scsp {

ThreadPool::ThreadPool(int threads){
  if(threads < 1) threads = 1;
  workers_.reserve(threads);
  for(int i=0;i<threads;i++){
    workers_.emplace_back([this]{ worker_loop(); });
  }
}

ThreadPool::~ThreadPool(){
  stop_ = true;
  cv_.notify_all();
  for(auto& t : workers_) if(t.joinable()) t.join();
}

void ThreadPool::enqueue(std::function<void()> job){
  {
    std::lock_guard<std::mutex> lk(m_);
    q_.push(std::move(job));
  }
  cv_.notify_one();
}

void ThreadPool::wait_idle(){
  std::unique_lock<std::mutex> lk(m_);
  cv_idle_.wait(lk, [this]{
    return q_.empty() && active_.load() == 0;
  });
}

void ThreadPool::worker_loop(){
  while(true){
    std::function<void()> job;
    {
      std::unique_lock<std::mutex> lk(m_);
      cv_.wait(lk, [this]{ return stop_.load() || !q_.empty(); });
      if(stop_.load() && q_.empty()) return;
      job = std::move(q_.front());
      q_.pop();
      active_++;
    }

    try {
      job();
    } catch (...) {
      // 捕获任务执行时的所有异常，防止线程崩溃
    }

    {
      std::lock_guard<std::mutex> lk(m_);
      active_--;
      if(q_.empty() && active_.load()==0) cv_idle_.notify_all();
    }
  }
}

} // namespace scsp
