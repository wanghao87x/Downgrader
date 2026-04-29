#pragma once

#include <chrono>
#include <cstdint>
#include <mutex>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>

namespace downgrader
{

  enum State
  {
    OK = 0,
    BREAK = 1,
    RECOVERING = 2,
  };

  const char *to_string(State state) noexcept;

  class DowngradeException : public std::runtime_error
  {
  public:
    explicit DowngradeException(State current_state);
    DowngradeException(State current_state, const std::string &message);

    State get_state() const noexcept;

  private:
    State current_state;
  };

  struct Setting
  {
    Setting();

    std::chrono::milliseconds request_time_interval;
    std::uint64_t minimum_request_count;
    double failure_threshold;
    std::chrono::milliseconds break_time_interval;
    std::uint64_t minimum_retry_request_count;
    double random_retry_request_ratio;
  };

  class Downgrader
  {
  public:
    using TimePoint = std::chrono::steady_clock::time_point;

    Downgrader();

    void init(const Setting &setting);

    template <typename T, typename Func, typename... Args>
    T call_func(Func &&func, Args &&...args)
    {
      State current_state = OK;
      const TimePoint now = std::chrono::steady_clock::now();
      check_request(now, &current_state);

      try
      {
        T result = std::forward<Func>(func)(std::forward<Args>(args)...);
        handle_result(current_state, true);
        return result;
      }
      catch (...)
      {
        handle_result(current_state, false);
        throw;
      }
    }

    template <typename Func, typename... Args>
    void call_func(Func &&func, Args &&...args)
    {
      State current_state = OK;
      const TimePoint now = std::chrono::steady_clock::now();
      check_request(now, &current_state);

      try
      {
        std::forward<Func>(func)(std::forward<Args>(args)...);
        handle_result(current_state, true);
      }
      catch (...)
      {
        handle_result(current_state, false);
        throw;
      }
    }

    State get_state() const;
    const Setting &get_setting() const noexcept;
    std::uint64_t get_total_count() const;
    std::uint64_t get_fail_count() const;
    std::uint64_t get_retry_total() const;
    std::uint64_t get_retry_success() const;

  private:
    static Setting check_setting(Setting setting);
    void reset();

    void check_request(TimePoint now, State *current_state);
    void handle_result(State current_state, bool success);
    void update_state(TimePoint now);
    void check(TimePoint now);
    void on_success(State current_state, TimePoint now);
    void on_fail(State current_state, TimePoint now);
    void record_count(bool success, TimePoint now);
    bool can_pass_recovery();
    void try_recovery(TimePoint now);
    void on_ok_state(TimePoint now);
    void on_break_state(TimePoint now);
    void on_recovering_state(TimePoint now);
    void reset_count();

    Setting setting;
    bool inited;

    mutable std::mutex mtx;
    State state;
    TimePoint time_since_start;
    TimePoint state_since;
    std::uint64_t total_count;
    std::uint64_t fail_count;
    std::uint64_t retry_total;
    std::uint64_t retry_success;
    std::mt19937 random_engine;
    std::uniform_real_distribution<double> recovery_picker;
  };

} // namespace downgrader
