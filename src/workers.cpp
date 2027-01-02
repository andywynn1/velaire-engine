#include "velaire/workers.hpp"

namespace velaire {

Workers::Workers(int count) {
  for (int worker = 1; worker < count; ++worker) {
    threads_.emplace_back([this, worker] { wait_for_work(worker); });
  }
}

Workers::~Workers() {
  {
    const std::lock_guard lock(mutex_);
    closing_ = true;
  }
  new_list_.notify_all();
  for (std::thread& thread : threads_) thread.join();
}

void Workers::for_each(int jobs, const std::function<void(int, int)>& work) {
  if (threads_.empty() || jobs <= 1) {
    for (int job = 0; job < jobs; ++job) work(0, job);
    return;
  }
  {
    const std::lock_guard lock(mutex_);
    jobs_ = jobs;
    work_ = &work;
    next_job_ = 0;
    still_busy_ = static_cast<int>(threads_.size());
    ++list_number_;
  }
  new_list_.notify_all();
  take_jobs(0);
  // No job is left, but others may still be on their last one.
  std::unique_lock lock(mutex_);
  list_done_.wait(lock, [this] { return still_busy_ == 0; });
}

void Workers::wait_for_work(int worker) {
  int last_list = 0;
  while (true) {
    {
      std::unique_lock lock(mutex_);
      new_list_.wait(lock, [&] { return closing_ || list_number_ != last_list; });
      if (closing_) return;
      last_list = list_number_;
    }
    take_jobs(worker);
    const std::lock_guard lock(mutex_);
    if (--still_busy_ == 0) list_done_.notify_one();
  }
}

void Workers::take_jobs(int worker) {
  // fetch_add hands out every number once. It doesn't have to order anything else, because the
  // mutex already makes the list visible before the work, and the results visible after it.
  while (true) {
    const int job = next_job_.fetch_add(1, std::memory_order_relaxed);
    if (job >= jobs_) return;
    (*work_)(worker, job);
  }
}

}  // namespace velaire
