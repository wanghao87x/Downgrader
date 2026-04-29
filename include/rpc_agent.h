#pragma once

#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>

#include "downgrader.h"

namespace downgrader
{

  class RpcAgent
  {
  public:
    explicit RpcAgent(Setting default_config = Setting());

    std::shared_ptr<Downgrader> get(const std::string &key);

    template <typename T, typename Func, typename... Args>
    T call(const std::string &key, Func &&func, Args &&...args)
    {
      return get(key)->call_func<T>(std::forward<Func>(func),
                                    std::forward<Args>(args)...);
    }

    template <typename Func, typename... Args>
    void call(const std::string &key, Func &&func, Args &&...args)
    {
      get(key)->call_func(std::forward<Func>(func),
                          std::forward<Args>(args)...);
    }

    template <typename T, typename Func, typename Fallback, typename... Args>
    T call_with_fallback(const std::string &key,
                         Func &&func,
                         Fallback &&fallback,
                         Args &&...args)
    {
      try
      {
        return get(key)->call_func<T>(std::forward<Func>(func),
                                      std::forward<Args>(args)...);
      }
      catch (const DowngradeException &)
      {
        return std::forward<Fallback>(fallback)(std::forward<Args>(args)...);
      }
    }

    template <typename Func, typename Fallback, typename... Args>
    void call_with_fallback(const std::string &key,
                            Func &&func,
                            Fallback &&fallback,
                            Args &&...args)
    {
      try
      {
        get(key)->call_func(std::forward<Func>(func),
                            std::forward<Args>(args)...);
      }
      catch (const DowngradeException &)
      {
        std::forward<Fallback>(fallback)(std::forward<Args>(args)...);
      }
    }

    bool contains(const std::string &key) const;
    State get_state(const std::string &key) const;
    std::size_t size() const;

  private:
    std::shared_ptr<Downgrader> get(const std::string &key,
                                    const Setting &config);

    Setting default_config;

    mutable std::mutex mu;
    std::unordered_map<std::string, std::shared_ptr<Downgrader> > breakers;
  };

} // namespace downgrader
