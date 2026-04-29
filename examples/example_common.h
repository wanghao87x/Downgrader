#pragma once

#include <chrono>
#include <thread>

#include "downgrader.h"

namespace example
{

  inline downgrader::Setting build_setting()
  {
    downgrader::Setting setting;
    setting.request_time_interval = std::chrono::milliseconds(60);
    setting.minimum_request_count = 5;
    setting.failure_threshold = 0.40;
    setting.break_time_interval = std::chrono::milliseconds(50);
    setting.minimum_retry_request_count = 2;
    setting.random_retry_request_ratio = 1.0;
    return setting;
  }

  inline void wait_request_time()
  {
    std::this_thread::sleep_for(std::chrono::milliseconds(70));
  }

  inline void wait_break_time()
  {
    std::this_thread::sleep_for(std::chrono::milliseconds(60));
  }

} // namespace example
