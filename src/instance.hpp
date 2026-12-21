#pragma once

#include <atomic>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace yinpanqimen {

// 单实例服务：首个实例监听 state_dir/instance.sock；后续实例把 activate
// 发给它后立即退出，主实例在事件循环线程里收到后请求窗口激活。
class InstanceService {
public:
    explicit InstanceService(std::filesystem::path socket_path);
    ~InstanceService();
    InstanceService(const InstanceService &) = delete;
    InstanceService &operator=(const InstanceService &) = delete;

    // 返回 true 表示本进程是主实例并已开始监听；
    // false 表示已通知现有实例，本进程应退出。
    std::expected<bool, std::string> start();
    // 主线程取走一次激活请求；token 可选（第二实例的 XDG_ACTIVATION_TOKEN）。
    bool take_activation(std::string *token = nullptr) noexcept;
    // 后台线程收到激活后调用 wake（由宿主投递到主线程）。
    void set_wake(std::function<void()> wake);

private:
    bool activate_existing();

    std::filesystem::path path_;
    int fd_ = -1;
    bool owner_ = false;
    std::jthread thread_;
    std::atomic<bool> activation_{false};
    std::mutex activation_mutex_;
    std::string activation_token_;
    std::mutex wake_mutex_;
    std::function<void()> wake_;
};

} // namespace yinpanqimen
