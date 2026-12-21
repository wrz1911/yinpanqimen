// 探针：客户端装饰 + 阴影边距下，公开 API 的实际行为。
//   - 帧回调里的 Canvas::size() 是不含边距的内容尺寸，还是含边距的 surface 尺寸？
//   - 画布是否透明（不画的地方 alpha = 0）？
//   - 指针坐标是内容坐标还是 surface 坐标？
//   - draw_shadow 画在内容盒之外是否可见？

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <span>
#include <thread>

#include "libliui/core/application.hpp"
#include "libliui/core/canvas.hpp"
#include "libliui/core/window.hpp"

#include "png.hpp"

namespace {
using libliui::core::Application;
using libliui::core::Backend;
using libliui::core::Canvas;
using libliui::core::Window;
} // namespace

int main(int argc, char **argv) {
    const bool csd = argc > 1 && std::string_view(argv[1]) == "csd";
    const std::string shot = argc > 2 ? argv[2] : "/tmp/ypq-frame-probe.png";

    auto application = Application::create(Backend::Wayland);
    if (!application) {
        return 1;
    }
    unsigned frames = 0;
    Window::Callbacks callbacks;
    callbacks.frame = [&](Canvas &canvas) {
        ++frames;
        const auto size = canvas.size();
        if (!size) {
            return;
        }
        if (frames <= 2) {
            std::fprintf(stderr, "frame %u: canvas %.0fx%.0f scale=%.2f\n", frames,
                         size->width, size->height, size->scale);
        }
        if (argc > 3 && std::string_view(argv[3]) == "xform") {
            // 平移 100,50 后，同一逻辑位置画矩形与文字，看各自落在哪。
            (void)canvas.fill_rect({0.0f, 0.0f, 2000.0f, 2000.0f},
                                   libliui::core::Color{1, 1, 1, 1}, 0.0f);
            (void)canvas.save();
            (void)canvas.translate(100.0f, 50.0f);
            (void)canvas.fill_rect({10.0f, 10.0f, 40.0f, 40.0f},
                                   libliui::core::Color{1, 0, 0, 1}, 0.0f);
            libliui_text_style style{};
            style.struct_size = sizeof(style);
            style.size = 30.0f;
            style.color = libliui_color{0, 0, 1, 1};
            (void)libliui_core_canvas_draw_text(canvas.native_handle(), 10.0f,
                                                90.0f, "HH", 2, &style);
            (void)canvas.restore();
            return;
        }
        // 不清屏：看画布是否透明。画一个带阴影的圆角矩形。
        if (argc > 3) {
            // 整幅半透明黑：检验 alpha 能否到达捕获缓冲。
            (void)libliui_core_canvas_fill_rect(
                canvas.native_handle(),
                libliui_rect{0.0f, 0.0f, 2000.0f, 2000.0f},
                libliui_color{0.0f, 0.0f, 0.0f, 0.5f}, 0.0f);
        }
        // 内容盒 (0,0,w,h)；阴影应出现在负坐标的边距区里。
        const libliui_rect rect{0.0f, 0.0f, size->width, size->height};
        (void)libliui_core_canvas_draw_shadow(
            canvas.native_handle(), rect,
            libliui_color{0.0f, 0.0f, 0.0f, 0.6f}, 14.0f, 22.0f);
        (void)libliui_core_canvas_fill_rect(
            canvas.native_handle(), rect,
            libliui_color{0.98f, 0.98f, 0.99f, 1.0f}, 14.0f);
        // 左上角外侧 6px 处的像素：看阴影有没有画到边距里。
        (void)libliui_core_canvas_fill_rect(
            canvas.native_handle(), libliui_rect{-6.0f, -6.0f, 4.0f, 4.0f},
            libliui_color{1.0f, 0.0f, 0.0f, 1.0f}, 0.0f);
    };
    callbacks.pointer = [](const libliui::core::PointerEvent &event) {
        std::fprintf(stderr, "pointer type=%u at (%.0f, %.0f)\n",
                     static_cast<unsigned>(event.type), event.x, event.y);
    };
    callbacks.state = [](const libliui::core::WindowState &state) {
        std::fprintf(stderr, "state: %ux%u scale=%.2f fullscreen=%d\n",
                     state.width, state.height, state.scale,
                     state.fullscreen ? 1 : 0);
    };

    auto window = Window::create(
        *application,
        Window::Options{.width = 400, .height = 300, .title = "frame probe"},
        std::move(callbacks));
    if (!window) {
        return 1;
    }
    if (csd) {
        const auto mode = window->set_decoration_mode(
            libliui::core::DecorationMode::client_side);
        const auto shadow = window->set_shadow(28, 8);
        const auto transparent = window->set_transparent(true);
        std::fprintf(stderr, "csd=%d shadow=%d transparent=%d\n", mode ? 1 : 0,
                     shadow ? 1 : 0, transparent ? 1 : 0);
    }
    (void)window->request_frame();
    if (shot == "none") {
        // 不捕获：让窗口留在屏幕上，等外部截图。
        const auto run = application->run();
        return run ? 0 : 1;
    }
    const auto requested = window->capture_next(
        [&application, &shot](std::uint32_t width, std::uint32_t height,
                              std::span<const std::uint8_t> pixels) {
            const bool ok =
                yinpanqimen::write_png_bgra(shot, width, height, pixels);
            std::fprintf(stderr, "capture %s %ux%u\n", ok ? "ok" : "FAILED",
                         width, height);
            (void)application->stop();
        });
    if (!requested) {
        return 1;
    }
    std::jthread quit([&application](std::stop_token stop) {
        const auto deadline =
            std::chrono::steady_clock::now() + std::chrono::seconds(6);
        while (!stop.stop_requested() &&
               std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        if (!stop.stop_requested()) {
            (void)application->stop();
        }
    });
    const auto run = application->run();
    return run ? 0 : 1;
}
