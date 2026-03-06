#pragma once
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <stdexcept>

namespace scsp {

// Simple service locator / registry (can be replaced by gRPC/DI later)
class ServiceRegistry {
public:
  template<typename T>
  void add(std::shared_ptr<T> svc){
    services_[typeid(T).name()] = svc;
  }

  template<typename T>
  std::shared_ptr<T> get() const {
    auto it = services_.find(typeid(T).name());
    if(it == services_.end()) throw std::runtime_error("Service not found");
    return std::static_pointer_cast<T>(it->second);
  }

private:
  std::unordered_map<std::string, std::shared_ptr<void>> services_;
};

} // namespace scsp
