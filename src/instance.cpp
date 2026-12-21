#include "instance.hpp"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <utility>

namespace yinpanqimen {
namespace {

bool write_all(int fd, const char *data, std::size_t size) {
    while (size > 0) {
        const ssize_t written = ::send(fd, data, size, MSG_NOSIGNAL);
        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        data += written;
        size -= static_cast<std::size_t>(written);
    }
    return true;
}

} // namespace

InstanceService::InstanceService(std::filesystem::path socket_path)
    : path_(std::move(socket_path)) {}

InstanceService::~InstanceService() {
    if (fd_ >= 0) {
        (void)::shutdown(fd_, SHUT_RDWR);
        (void)::close(fd_);
        fd_ = -1;
    }
    if (thread_.joinable()) {
        thread_.request_stop();
        thread_.join();
    }
    if (owner_) {
        std::error_code error;
        std::filesystem::remove(path_, error);
    }
}

bool InstanceService::activate_existing() {
    const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        return false;
    }
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    const std::string text = path_.string();
    if (text.size() >= sizeof(address.sun_path)) {
        ::close(fd);
        return false;
    }
    std::memcpy(address.sun_path, text.c_str(), text.size() + 1);
    const bool connected =
        ::connect(fd, reinterpret_cast<sockaddr *>(&address),
                  sizeof(address)) == 0;
    if (connected) {
        std::string message = "activate\n";
        if (const char *token = std::getenv("XDG_ACTIVATION_TOKEN");
            token != nullptr && *token != '\0') {
            message += token;
            message.push_back('\n');
        }
        (void)write_all(fd, message.data(), message.size());
    }
    ::close(fd);
    return connected;
}

std::expected<bool, std::string> InstanceService::start() {
    std::error_code error;
    if (!path_.parent_path().empty()) {
        std::filesystem::create_directories(path_.parent_path(), error);
        if (error) {
            return std::unexpected("create instance directory: " +
                                   error.message());
        }
    }
    if (std::filesystem::exists(path_, error) && !error) {
        if (activate_existing()) {
            return false;
        }
        std::filesystem::remove(path_, error);
    }
    if (path_.string().size() >= sizeof(sockaddr_un::sun_path)) {
        return std::unexpected("instance socket path too long");
    }
    const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        return std::unexpected("create instance socket: " +
                               std::string(std::strerror(errno)));
    }
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    const std::string text = path_.string();
    std::memcpy(address.sun_path, text.c_str(), text.size() + 1);
    if (::bind(fd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) !=
        0) {
        const std::string message = std::strerror(errno);
        ::close(fd);
        return std::unexpected("bind instance socket: " + message);
    }
    if (::listen(fd, 4) != 0) {
        const std::string message = std::strerror(errno);
        ::close(fd);
        std::filesystem::remove(path_, error);
        return std::unexpected("listen instance socket: " + message);
    }
    fd_ = fd;
    owner_ = true;
    thread_ = std::jthread([this](std::stop_token stop) {
        while (!stop.stop_requested()) {
            const int client = ::accept(fd_, nullptr, nullptr);
            if (client < 0) {
                if (errno == EINTR) {
                    continue;
                }
                break;
            }
            char input[1024]{};
            const ssize_t size = ::recv(client, input, sizeof(input) - 1, 0);
            (void)::close(client);
            if (size <= 0) {
                continue;
            }
            std::string message(input, static_cast<std::size_t>(size));
            const std::size_t first = message.find('\n');
            const std::size_t token_start =
                first == std::string::npos ? message.size() : first + 1;
            std::string token = message.substr(token_start);
            while (!token.empty() &&
                   (token.back() == '\n' || token.back() == '\r')) {
                token.pop_back();
            }
            {
                std::lock_guard lock(activation_mutex_);
                activation_token_ = std::move(token);
            }
            activation_.store(true, std::memory_order_release);
            std::function<void()> wake;
            {
                std::lock_guard lock(wake_mutex_);
                wake = wake_;
            }
            if (wake) {
                wake();
            }
        }
    });
    return true;
}

bool InstanceService::take_activation(std::string *token) noexcept {
    if (!activation_.exchange(false, std::memory_order_acq_rel)) {
        return false;
    }
    if (token != nullptr) {
        std::lock_guard lock(activation_mutex_);
        *token = activation_token_;
        activation_token_.clear();
    }
    return true;
}

void InstanceService::set_wake(std::function<void()> wake) {
    std::lock_guard lock(wake_mutex_);
    wake_ = std::move(wake);
}

} // namespace yinpanqimen
