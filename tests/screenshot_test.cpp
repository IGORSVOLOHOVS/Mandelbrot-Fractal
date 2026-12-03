#include <gtest/gtest.h>

#include <filesystem>
#include <stdexcept>

#include <SFML/Graphics/Image.hpp>

#include "screenshot.hpp"

// Эти тесты не открывают окон: режим --screenshot и нужен там, где окна нет.

namespace {
std::optional<ScreenshotOptions> Parse(std::initializer_list<const char *> args) {
    return ParseScreenshotOptions(static_cast<int>(args.size()), args.begin());
}
} // namespace

TEST(ScreenshotOptionsTest, NoArgumentsKeepsInteractiveMode) { EXPECT_FALSE(Parse({"app"}).has_value()); }

TEST(ScreenshotOptionsTest, ParsesOutputAndDefaultFrames) {
    auto options = Parse({"app", "--screenshot", "out.png"});
    ASSERT_TRUE(options.has_value());
    EXPECT_EQ(options->output_path, "out.png");
    EXPECT_EQ(options->frames, 1u);
}

TEST(ScreenshotOptionsTest, ParsesFramesInAnyOrder) {
    auto options = Parse({"app", "--frames", "3", "--screenshot", "out.png"});
    ASSERT_TRUE(options.has_value());
    EXPECT_EQ(options->frames, 3u);
}

TEST(ScreenshotOptionsTest, RejectsBadArguments) {
    EXPECT_THROW(Parse({"app", "--screenshot"}), std::invalid_argument);
    EXPECT_THROW(Parse({"app", "--screenshot", "out.png", "--frames", "0"}), std::invalid_argument);
    EXPECT_THROW(Parse({"app", "--screenshot", "out.png", "--frames", "x"}), std::invalid_argument);
    EXPECT_THROW(Parse({"app", "--frames", "2"}), std::invalid_argument);
    EXPECT_THROW(Parse({"app", "--bogus"}), std::invalid_argument);
}

TEST(ScreenshotTest, LaterFramesZoomIn) {
    const auto first = ViewPortForFrame(1);
    const auto third = ViewPortForFrame(3);
    EXPECT_DOUBLE_EQ(first.width(), mandelbrot::ViewPort{}.width());
    EXPECT_NEAR(third.width(), first.width() / 2.25, 1e-9);
}

TEST(ScreenshotTest, RendersColouredFractalAndSavesPng) {
    const RenderSettings settings{.width = 80, .height = 60, .max_iterations = 50, .escape_radius = 2.0};
    MandelbrotRenderer renderer{4};

    const sf::Image image = RenderFrameToImage(renderer, settings, 1);
    ASSERT_EQ(image.getSize().x, 80u);
    ASSERT_EQ(image.getSize().y, 60u);

    // Точка (0, 0) лежит внутри множества, угол (-2.5, -2.0) — далеко снаружи:
    // у них обязаны получиться разные цвета, иначе картинка не фрактал.
    const auto inside = image.getPixel(50, 30);
    const auto outside = image.getPixel(0, 0);
    EXPECT_NE(inside.toInteger(), outside.toInteger());

    const auto path = std::filesystem::temp_directory_path() / "mandelbrot_screenshot_test.png";
    ASSERT_TRUE(image.saveToFile(path.string()));
    sf::Image loaded;
    ASSERT_TRUE(loaded.loadFromFile(path.string()));
    EXPECT_EQ(loaded.getSize(), image.getSize());
    std::filesystem::remove(path);
}
