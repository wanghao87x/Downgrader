#include "rpc_agent.h"

#include <memory>
#include <utility>

namespace downgrader
{

  RpcAgent::RpcAgent(Setting default_config)
      : default_config(std::move(default_config))
  {
  }

  std::shared_ptr<Downgrader> RpcAgent::get(const std::string &key)
  {
    return get(key, default_config);
  }

  std::shared_ptr<Downgrader> RpcAgent::get(const std::string &key,
                                            const Setting &config)
  {
    std::lock_guard<std::mutex> lock(mu);
    std::unordered_map<std::string, std::shared_ptr<Downgrader>>::iterator iter =
        breakers.find(key);
    if (iter != breakers.end())
    {
      return iter->second;
    }
    std::shared_ptr<Downgrader> breaker = std::make_shared<Downgrader>();
    breaker->init(config);
    breakers.emplace(key, breaker);
    return breaker;
  }

  bool RpcAgent::contains(const std::string &key) const
  {
    std::lock_guard<std::mutex> lock(mu);
    return breakers.find(key) != breakers.end();
  }

  State RpcAgent::get_state(const std::string &key) const
  {
    std::lock_guard<std::mutex> lock(mu);
    std::unordered_map<std::string, std::shared_ptr<Downgrader>>::const_iterator iter =
        breakers.find(key);
    if (iter == breakers.end())
    {
      throw std::out_of_range("rpc agent key not found");
    }
    return iter->second->get_state();
  }

  std::size_t RpcAgent::size() const
  {
    std::lock_guard<std::mutex> lock(mu);
    return breakers.size();
  }

} // namespace downgrader
