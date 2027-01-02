#pragma once

#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace velaire {

// A team of threads that splits up a list of jobs. Starting a thread takes longer than some of
// the jobs, so the team starts once and then sleeps between lists.
//
// Nobody gets a fixed share. Everyone takes the next job when they are done with the last one,
// because a Mac has fast and slow cores, and equal shares would make the fast ones wait.
class Workers {
 public:
  // `count` counts the calling thread too, which works along. So 1 starts no threads at all.
  explicit Workers(int count);
  ~Workers();
  Workers(const Workers&) = delete;
  Workers& operator=(const Workers&) = delete;

  int count() const { return static_cast<int>(threads_.size()) + 1; }

  // Calls work(worker, job) once for every job from 0 up to `jobs`, and returns when all of them
  // are done. They run in any order, so each job must write only to its own place. `worker` goes
  // from 0 up to count(), and no two threads have the same one, so it can pick a thread's own
  // scratch space. Jobs must not throw, and must not call for_each themselves.
  void for_each(int jobs, const std::function<void(int worker, int job)>& work);

 private:
  void wait_for_work(int worker);
  void take_jobs(int worker);

  std::atomic<int> next_job_ = 0;

  // The mutex protects everything down to closing_. The two below it are only written while the
  // threads sleep, so reading them during a list needs no lock.
  std::mutex mutex_;
  std::condition_variable new_list_;
  std::condition_variable list_done_;
  int list_number_ = 0;  // goes up with every list, so a thread knows if it is a new one
  int still_busy_ = 0;   // how many threads have not finished this list
  bool closing_ = false;
  int jobs_ = 0;
  const std::function<void(int, int)>* work_ = nullptr;

  std::vector<std::thread> threads_;  // last, so the rest exists before a thread starts
};

}  // namespace velaire
