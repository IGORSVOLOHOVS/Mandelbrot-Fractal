#pragma once

// Консольный режим `--screenshot out.png [--frames N]`.
//
// Считает кадр тем же MandelbrotRenderer, что и интерактивный режим, но без
// sf::RenderWindow: sf::Image живёт целиком в памяти и пишет PNG сам, так что
// не нужны ни рабочий стол, ни OpenGL, ни клавиатура. Этим режимом можно
// показать работу программы по ssh, в CI или на машине без видеодрайвера.

#include <charconv>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>

#include <SFML/Graphics/Image.hpp>
#include <stdexec/execution.hpp>

#include "mandelbrot_renderer.hpp"
#include "types.hpp"

struct ScreenshotOptions {
    std::string output_path;
    std::uint32_t frames{1};
};

// Разбирает argv. Возвращает std::nullopt, если `--screenshot` не передан, —
// тогда программа работает как раньше, с окном. Бросает std::invalid_argument
// на неполные или кривые ключи, чтобы опечатка не открывала окно молча.
inline std::optional<ScreenshotOptions> ParseScreenshotOptions(int argc, const char *const *argv) {
    const std::span<const char *const> args{argv, static_cast<std::size_t>(argc)};
    std::optional<ScreenshotOptions> options;
    std::optional<std::uint32_t> frames;

    for (std::size_t i = 1; i < args.size(); ++i) {
        const std::string_view arg{args[i]};
        const bool has_value = i + 1 < args.size();

        if (arg == "--screenshot") {
            if (!has_value) {
                throw std::invalid_argument("--screenshot needs an output file, e.g. --screenshot out.png");
            }
            options.emplace().output_path = args[++i];
        } else if (arg == "--frames") {
            if (!has_value) {
                throw std::invalid_argument("--frames needs a positive number");
            }
            const std::string_view value{args[++i]};
            std::uint32_t parsed{};
            auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), parsed);
            if (error != std::errc{} || end != value.data() + value.size() || parsed == 0) {
                throw std::invalid_argument("--frames needs a positive number, got '" + std::string{value} + "'");
            }
            frames = parsed;
        } else {
            throw std::invalid_argument("unknown argument '" + std::string{arg} +
                                        "'; usage: MandelbrotFractal [--screenshot out.png [--frames N]]");
        }
    }

    if (frames && !options) {
        throw std::invalid_argument("--frames only makes sense together with --screenshot");
    }
    if (options && frames) {
        options->frames = *frames;
    }
    return options;
}

// Каждый следующий кадр приближает картинку в 1.5 раза к точке на границе
// множества («долина морских коньков»), как если бы пользователь крутил колесо.
// Кадр 1 — полный вид, тот же, что открывается в окне при запуске.
inline mandelbrot::ViewPort ViewPortForFrame(std::uint32_t frame) {
    constexpr double kCenterX = -0.743643887;
    constexpr double kCenterY = 0.131825904;
    constexpr double kZoomPerFrame = 1.5;

    mandelbrot::ViewPort viewport{};
    for (std::uint32_t i = 1; i < frame; ++i) {
        const double half_w = viewport.width() / (2.0 * kZoomPerFrame);
        const double half_h = viewport.height() / (2.0 * kZoomPerFrame);
        viewport = {.x_min = kCenterX - half_w, .x_max = kCenterX + half_w,
                    .y_min = kCenterY - half_h, .y_max = kCenterY + half_h};
    }
    return viewport;
}

inline sf::Image ColorMatrixToImage(const ColorMatrix &colors) {
    sf::Image image;
    const auto height = static_cast<unsigned>(colors.size());
    const auto width = height ? static_cast<unsigned>(colors[0].size()) : 0u;
    image.create(width, height);
    for (unsigned y = 0; y < height; ++y) {
        for (unsigned x = 0; x < width; ++x) {
            const auto &color = colors[y][x];
            image.setPixel(x, y, sf::Color(color.r, color.g, color.b));
        }
    }
    return image;
}

// Считает кадр `frame` через пул потоков и возвращает готовую картинку.
inline sf::Image RenderFrameToImage(MandelbrotRenderer &renderer, const RenderSettings &settings,
                                    std::uint32_t frame) {
    auto result = stdexec::sync_wait(renderer.RenderAsync<THREAD_POOL_SIZE>(ViewPortForFrame(frame), settings));
    if (!result) {
        throw std::runtime_error("rendering was stopped before the frame was ready");
    }
    auto [data] = std::move(*result);
    return ColorMatrixToImage(data.color_data);
}
