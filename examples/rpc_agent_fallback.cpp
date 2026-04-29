#include <chrono>
#include <iostream>
#include <stdexcept>

#include "downgrader.h"
#include "example_common.h"
#include "rpc_agent.h"

namespace
{

  int ok_rpc()
  {
    return 7;
  }

  int fail_rpc()
  {
    throw std::runtime_error("rpc failed");
  }

  int fallback_rpc()
  {
    return -1;
  }

  void drive_feed_breaker_to_break(downgrader::RpcAgent &agent)
  {
    int result = agent.call<int>("feed", ok_rpc);
    if (result != 7)
    {
      throw std::logic_error("first rpc result should be 7");
    }

    result = agent.call<int>("feed", ok_rpc);
    if (result != 7)
    {
      throw std::logic_error("second rpc result should be 7");
    }

    result = agent.call<int>("feed", ok_rpc);
    if (result != 7)
    {
      throw std::logic_error("third rpc result should be 7");
    }

    try
    {
      agent.call<int>("feed", fail_rpc);
    }
    catch (const std::runtime_error &)
    {
    }

    try
    {
      agent.call<int>("feed", fail_rpc);
    }
    catch (const std::runtime_error &)
    {
    }
  }

  void check_fallback(downgrader::RpcAgent &agent)
  {
    example::wait_request_time();

    int result = agent.call_with_fallback<int>("feed", ok_rpc, fallback_rpc);
    if (result != -1)
    {
      throw std::logic_error("agent should return fallback result");
    }

    if (agent.get_state("feed") != downgrader::BREAK)
    {
      throw std::logic_error("feed breaker should stay BREAK");
    }
  }

} // namespace

int main()
{
  downgrader::RpcAgent agent(example::build_setting());

  // Drive the breaker for key "feed" into BREAK.
  drive_feed_breaker_to_break(agent);

  // When Downgrader rejects the call, RpcAgent returns the fallback result.
  check_fallback(agent);

  std::cout << "rpc_agent_fallback passed\n";
  return 0;
}
