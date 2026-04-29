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

  void record_requests_in_one_interval(downgrader::Downgrader &breaker)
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
  }

  void check_before_timeout(downgrader::Downgrader &breaker)
  {
    if (breaker.get_state() != downgrader::OK)
    {
      throw std::logic_error("breaker should stay OK before interval expires");
    }
  }

  void check_break_after_timeout(downgrader::Downgrader &breaker)
  {
    example::wait_request_time();

    try
    {
      breaker.call_func<int>(ok_rpc);
      throw std::logic_error("expected breaker to reject traffic");
    }
    catch (const downgrader::DowngradeException &)
    {
    }

    if (breaker.get_state() != downgrader::BREAK)
    {
      throw std::logic_error("breaker should enter BREAK");
    }
  }

} // namespace

int main()
{
  downgrader::Downgrader breaker;
  init_breaker(breaker);

  // Record 5 requests in one interval, including 2 failures.
  record_requests_in_one_interval(breaker);

  // Before the request interval expires, the state is still OK.
  check_before_timeout(breaker);

  // After the interval expires, the breaker evaluates the failure ratio and opens.
  check_break_after_timeout(breaker);

  std::cout << "downgrader_break passed\n";
  return 0;
}
