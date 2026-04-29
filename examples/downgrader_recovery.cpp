#include <chrono>
#include <iostream>
#include <stdexcept>

#include "downgrader.h"
#include "example_common.h"

namespace
{

  int ok_rpc()
  {
    return 42;
  }

  int fail_rpc()
  {
    throw std::runtime_error("rpc failed");
  }

  void init_breaker(downgrader::Downgrader &breaker)
  {
    breaker.init(example::build_setting());
  }

  void drive_breaker_to_break(downgrader::Downgrader &breaker)
  {
    breaker.call_func<int>(ok_rpc);
    breaker.call_func<int>(ok_rpc);
    breaker.call_func<int>(ok_rpc);

    try
    {
      breaker.call_func<int>(fail_rpc);
    }
    catch (const std::runtime_error &)
    {
    }

    try
    {
      breaker.call_func<int>(fail_rpc);
    }
    catch (const std::runtime_error &)
    {
    }

    example::wait_request_time();

    try
    {
      breaker.call_func<int>(ok_rpc);
    }
    catch (const downgrader::DowngradeException &)
    {
    }
  }

  void check_break_state(downgrader::Downgrader &breaker)
  {
    if (breaker.get_state() != downgrader::BREAK)
    {
      throw std::logic_error("breaker should be BREAK before recovery");
    }
  }

  void check_recovery_to_ok(downgrader::Downgrader &breaker)
  {
    example::wait_break_time();

    int result = breaker.call_func<int>(ok_rpc);
    if (result != 42)
    {
      throw std::logic_error("first retry result should be 42");
    }

    if (breaker.get_state() != downgrader::RECOVERING)
    {
      throw std::logic_error("breaker should enter RECOVERING");
    }

    result = breaker.call_func<int>(ok_rpc);
    if (result != 42)
    {
      throw std::logic_error("second retry result should be 42");
    }

    if (breaker.get_state() != downgrader::OK)
    {
      throw std::logic_error("breaker should return to OK");
    }
  }

} // namespace

int main()
{
  downgrader::Downgrader breaker;
  init_breaker(breaker);

  // First drive the breaker into BREAK with enough failures.
  drive_breaker_to_break(breaker);

  // Confirm the breaker is open before waiting for recovery.
  check_break_state(breaker);

  // After the break interval passes, successful retry requests bring it back to OK.
  check_recovery_to_ok(breaker);

  std::cout << "downgrader_recovery passed\n";
  return 0;
}
