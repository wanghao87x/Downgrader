#include "downgrader.h"

#include <chrono>
#include <stdexcept>
#include <utility>

namespace downgrader
{

  const char *to_string(State state) noexcept
  {
    switch (state)
    {
    case OK:
      return "OK";
    case BREAK:
      return "BREAK";
    case RECOVERING:
      return "RECOVERING";
    }
    return "UNKNOWN";
  }

  DowngradeException::DowngradeException(State current_state)
      : std::runtime_error("downgrader rejected request"),
        current_state(current_state)
  {
  }

  DowngradeException::DowngradeException(State current_state,
                                         const std::string &message)
      : std::runtime_error(message),
        current_state(current_state)
  {
  }

  State DowngradeException::get_state() const noexcept
  {
    return current_state;
  }

  Setting::Setting()
      : request_time_interval(10000),
        minimum_request_count(10),
        failure_threshold(0.50),
        break_time_interval(10000),
        minimum_retry_request_count(5),
        random_retry_request_ratio(0.30)
  {
  }

  Downgrader::Downgrader()
      : setting(),
        inited(false),
        state(OK),
        time_since_start(),
        state_since(),
        total_count(0),
        fail_count(0),
        retry_total(0),
        retry_success(0),
        random_engine(std::random_device()()),
        recovery_picker(0.0, 1.0)
  {
  }

  void Downgrader::init(const Setting &setting)
  {
    std::lock_guard<std::mutex> lock(mtx);
    this->setting = check_setting(setting);
    inited = true;
    reset();
  }

  State Downgrader::get_state() const
  {
    std::lock_guard<std::mutex> lock(mtx);
    return state;
  }

  const Setting &Downgrader::get_setting() const noexcept
  {
    return setting;
  }

  std::uint64_t Downgrader::get_total_count() const
  {
    std::lock_guard<std::mutex> lock(mtx);
    return total_count;
  }

  std::uint64_t Downgrader::get_fail_count() const
  {
    std::lock_guard<std::mutex> lock(mtx);
    return fail_count;
  }

  std::uint64_t Downgrader::get_retry_total() const
  {
    std::lock_guard<std::mutex> lock(mtx);
    return retry_total;
  }

  std::uint64_t Downgrader::get_retry_success() const
  {
    std::lock_guard<std::mutex> lock(mtx);
    return retry_success;
  }

  Setting Downgrader::check_setting(Setting setting)
  {
    if (setting.request_time_interval <= std::chrono::milliseconds::zero())
    {
      throw std::invalid_argument("request_time_interval must be positive");
    }
    if (setting.break_time_interval <= std::chrono::milliseconds::zero())
    {
      throw std::invalid_argument("break_time_interval must be positive");
    }
    if (setting.minimum_request_count == 0)
    {
      throw std::invalid_argument("minimum_request_count must be positive");
    }
    if (setting.minimum_retry_request_count == 0)
    {
      throw std::invalid_argument("minimum_retry_request_count must be positive");
    }
    if (setting.failure_threshold < 0.0 || setting.failure_threshold > 1.0)
    {
      throw std::invalid_argument("failure_threshold must be in [0, 1]");
    }
    if (setting.random_retry_request_ratio <= 0.0 ||
        setting.random_retry_request_ratio > 1.0)
    {
      throw std::invalid_argument("random_retry_request_ratio must be in (0, 1]");
    }
    return setting;
  }

  void Downgrader::reset()
  {
    state = OK;
    time_since_start = TimePoint();
    state_since = TimePoint();
    total_count = 0;
    fail_count = 0;
    retry_total = 0;
    retry_success = 0;
  }

  void Downgrader::check_request(TimePoint now, State *current_state)
  {
    std::lock_guard<std::mutex> lock(mtx);
    if (!inited)
    {
      throw std::logic_error("downgrader not initialized");
    }
    update_state(now);
    if (state == BREAK)
    {
      throw DowngradeException(state);
    }
    if (state == RECOVERING && !can_pass_recovery())
    {
      throw DowngradeException(state);
    }
    *current_state = state;
  }

  void Downgrader::handle_result(State current_state, bool success)
  {
    std::lock_guard<std::mutex> lock(mtx);
    if (success)
    {
      on_success(current_state, std::chrono::steady_clock::now());
      return;
    }
    on_fail(current_state, std::chrono::steady_clock::now());
  }

  void Downgrader::update_state(TimePoint now)
  {
    if (state == OK)
    {
      check(now);
      return;
    }
    if (state == BREAK)
    {
      if (state_since != TimePoint() &&
          now - state_since >= setting.break_time_interval)
      {
        on_recovering_state(now);
      }
      return;
    }
    try_recovery(now);
  }

  void Downgrader::check(TimePoint now)
  {
    if (time_since_start == TimePoint())
    {
      return;
    }
    if (now - time_since_start < setting.request_time_interval)
    {
      return;
    }

    const bool enough_requests = total_count >= setting.minimum_request_count;
    const double failure_rate = total_count == 0
                                    ? 0.0
                                    : static_cast<double>(fail_count) /
                                          static_cast<double>(total_count);
    const bool should_break =
        enough_requests && failure_rate >= setting.failure_threshold;

    reset_count();
    if (should_break)
    {
      on_break_state(now);
    }
  }

  void Downgrader::on_success(State current_state, TimePoint now)
  {
    if (current_state == OK)
    {
      record_count(true, now);
      return;
    }
    if (current_state == RECOVERING && state == RECOVERING)
    {
      ++retry_total;
      ++retry_success;
      try_recovery(now);
    }
  }

  void Downgrader::on_fail(State current_state, TimePoint now)
  {
    if (current_state == OK)
    {
      record_count(false, now);
      return;
    }
    if (current_state == RECOVERING && state == RECOVERING)
    {
      ++retry_total;
      on_break_state(now);
    }
  }

  void Downgrader::record_count(bool success, TimePoint now)
  {
    if (state != OK)
    {
      return;
    }
    if (time_since_start == TimePoint())
    {
      time_since_start = now;
    }
    ++total_count;
    if (!success)
    {
      ++fail_count;
    }
  }

  bool Downgrader::can_pass_recovery()
  {
    return recovery_picker(random_engine) <= setting.random_retry_request_ratio;
  }

  void Downgrader::try_recovery(TimePoint now)
  {
    if (state != RECOVERING ||
        state_since == TimePoint())
    {
      return;
    }
    if (retry_total < setting.minimum_retry_request_count)
    {
      return;
    }
    if (retry_total == retry_success)
    {
      on_ok_state(now);
      return;
    }
    on_break_state(now);
  }

  void Downgrader::on_ok_state(TimePoint now)
  {
    state = OK;
    state_since = now;
    retry_total = 0;
    retry_success = 0;
    reset_count();
  }

  void Downgrader::on_break_state(TimePoint now)
  {
    state = BREAK;
    state_since = now;
    retry_total = 0;
    retry_success = 0;
    reset_count();
  }

  void Downgrader::on_recovering_state(TimePoint now)
  {
    state = RECOVERING;
    state_since = now;
    retry_total = 0;
    retry_success = 0;
  }

  void Downgrader::reset_count()
  {
    time_since_start = TimePoint();
    total_count = 0;
    fail_count = 0;
  }

} // namespace downgrader
