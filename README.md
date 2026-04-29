# downgrader

一个用 C++11 实现的轻量级熔断器，在 RPC 调用链路前做请求降级。

项目分两层：

- `Downgrader`
  核心熔断器，内部是一个状态机。
- `RpcAgent`
  应用层封装，按业务 `key` 管理多个 `Downgrader`，并在熔断时执行 fallback。

## 状态机

`Downgrader` 有 3 个状态：

- `OK`
  正常放量，统计一个请求时间段内的总请求数和失败数。
- `BREAK`
  直接熔断，不再放行业务调用。
- `RECOVERING`
  恢复阶段，按随机比例放一部分请求做探测。

状态流转逻辑：

1. 初始状态为 `OK`。
2. 第一次请求进来后开始计时，在一个 `request_time_interval` 内统计请求总数和失败数。
3. 当这个时间段结束时，如果请求数达到 `minimum_request_count`，且失败率达到 `failure_threshold`，则进入 `BREAK`。
4. `BREAK` 持续 `break_time_interval` 后，转入 `RECOVERING`。
5. `RECOVERING` 阶段按 `random_retry_request_ratio` 随机放一部分请求。
6. 如果放行的重试请求数达到 `minimum_retry_request_count`，并且全部成功，则回到 `OK`。
7. 如果 `RECOVERING` 阶段任意一个放行请求失败，则立即回到 `BREAK`。

## 配置项

`Setting` 一共有 6 个配置：

```cpp
struct Setting
{
  std::chrono::milliseconds request_time_interval;
  std::uint64_t minimum_request_count;
  double failure_threshold;
  std::chrono::milliseconds break_time_interval;
  std::uint64_t minimum_retry_request_count;
  double random_retry_request_ratio;
};
```

默认值：

```cpp
request_time_interval = 10000ms
minimum_request_count = 10
failure_threshold = 0.50
break_time_interval = 10000ms
minimum_retry_request_count = 5
random_retry_request_ratio = 0.30
```

含义说明：

- `request_time_interval`
  一个请求统计时间段的长度。
- `minimum_request_count`
  一个时间段内，至少达到多少请求才参与熔断判断。
- `failure_threshold`
  失败率阈值，范围是 `[0, 1]`。
- `break_time_interval`
  熔断持续时间。
- `minimum_retry_request_count`
  恢复阶段最少需要放行多少个重试请求后，才判断是否恢复成功。
- `random_retry_request_ratio`
  恢复阶段随机放量比例，范围是 `(0, 1]`。

## 接口设计

### Downgrader

`Downgrader` 是核心状态机，熔断时直接抛异常。

```cpp
downgrader::Downgrader breaker;
downgrader::Setting setting;

breaker.init(setting);
```

有返回值的调用：

```cpp
int result = breaker.call_func<int>(rpc_func, req, resp);
```

无返回值的调用：

```cpp
breaker.call_func(report_func, req);
```

如果当前请求被熔断，`call_func` 会抛出 `DowngradeException`。

```cpp
try
{
  int result = breaker.call_func<int>(rpc_func, req, resp);
}
catch (const downgrader::DowngradeException &e)
{
  // 当前调用被熔断拒绝
}
```

### RpcAgent

`RpcAgent` 负责按业务 `key` 管理多个 `Downgrader`。

```cpp
downgrader::RpcAgent agent(setting);
```

普通调用：

```cpp
int result = agent.call<int>("user_profile", rpc_func, req, resp);
```

带 fallback 的调用：

```cpp
int result = agent.call_with_fallback<int>("user_profile",
                                           rpc_func,
                                           fallback_func,
                                           req,
                                           resp);
```

说明：

- `Downgrader` 熔断时是 `throw`
- `RpcAgent` 在捕获到 `DowngradeException` 后执行 fallback
- 业务函数自己抛出的其他异常不会被 fallback 吞掉，仍然会继续往外抛
- 配置在创建 `Downgrader` 时读取一次，运行中不支持直接 reload
- 如果业务配置发生变化，应该由 `RpcAgent` 重新创建一个新的 `Downgrader` 来替换旧实例

## 代码结构

```text
include/
  downgrader.h
  rpc_agent.h
src/
  downgrader.cpp
  rpc_agent.cpp
examples/
  downgrader_basic.cpp
  downgrader_break.cpp
  downgrader_recovery.cpp
  rpc_agent_fallback.cpp
  example_common.h
```

## 构建

要求：

- C++11
- CMake 3.16+

构建命令：

```bash
cmake -S . -B build
cmake --build build
```

## 示例

项目里有 4 个独立 example：

- `downgrader_basic`
  最基本的成功调用。
- `downgrader_break`
  在一个请求时间段内累计失败，触发 `BREAK`。
- `downgrader_recovery`
  从 `BREAK` 进入 `RECOVERING`，再恢复到 `OK`。
- `rpc_agent_fallback`
  `RpcAgent` 在熔断时走 fallback。

运行方式：

```bash
./build/downgrader_basic
./build/downgrader_break
./build/downgrader_recovery
./build/rpc_agent_fallback
```

## 一个最小示例

```cpp
#include <chrono>
#include <iostream>

#include "downgrader.h"

int rpc_call()
{
  return 42;
}

int main()
{
  downgrader::Setting setting;
  setting.request_time_interval = std::chrono::milliseconds(10000);
  setting.minimum_request_count = 10;
  setting.failure_threshold = 0.50;
  setting.break_time_interval = std::chrono::milliseconds(10000);
  setting.minimum_retry_request_count = 5;
  setting.random_retry_request_ratio = 0.30;

  downgrader::Downgrader breaker;
  breaker.init(setting);

  try
  {
    int result = breaker.call_func<int>(rpc_call);
    std::cout << result << std::endl;
  }
  catch (const downgrader::DowngradeException &)
  {
    std::cout << "request rejected by downgrader" << std::endl;
  }

  return 0;
}
```

## 其他

- `Downgrader` 的调用和状态是线程安全的，内部状态由互斥锁保护。
- `init()` 只用于初始化，应该在并发调用前完成，通常只做一次初始化。
- 不建议对运行中的 `Downgrader` 再次调用 `init()`；如果要改配置，应该新建一个 `Downgrader` 再替换旧实例。
- `RpcAgent` 只在第一次访问某个 `key` 时创建对应的 `Downgrader`，并读取一份初始化配置。
