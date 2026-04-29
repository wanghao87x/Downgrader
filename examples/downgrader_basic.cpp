#include <iostream>

#include "downgrader.h"
#include "example_common.h"

namespace
{

  int ok_rpc()
  {
    return 42;
  }

  void init_breaker(downgrader::Downgrader &breaker)
  {
    breaker.init(example::build_setting());
  }

  void check_initial_state(downgrader::Downgrader &breaker)
  {
    if (breaker.get_state() != downgrader::OK)
    {
      throw std::logic_error("breaker should start from OK");
    }
  }

  void check_normal_call(downgrader::Downgrader &breaker)
  {
    int result = breaker.call_func<int>(ok_rpc);
    if (result != 42)
    {
      throw std::logic_error("rpc result should be 42");
    }

    if (breaker.get_state() != downgrader::OK)
    {
      throw std::logic_error("breaker should stay OK after one success");
    }
  }

} // namespace

int main()
{
  downgrader::Downgrader breaker;
  init_breaker(breaker);

  // Initialize one breaker and verify the normal success path.
  check_initial_state(breaker);
  check_normal_call(breaker);

  std::cout << "downgrader_basic passed\n";
  return 0;
}
