#include "../../Engine/Presentation/Hud/GameHud.h"
#include "../../Engine/Presentation/Hud/StatsHud.h"
#include "../../Engine/Presentation/Hud/StatsHudConfig.h"
#include "../../Engine/Presentation/Hud/TextMeasureCallback.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

struct DrawnText
{
    ScreenRect bounds;
    std::string text;
    SDL_Color color;
    PresentationTextStyle style = PresentationTextStyle::Regular;
};

void testGameHudUsesTextDrawerAndPreservesUtf8()
{
    std::vector<DrawnText> drawn;
    const PresentationTextDrawer drawer =
        [&drawn](const ScreenRect& bounds, std::string_view text, SDL_Color color, PresentationTextStyle style)
        {
            drawn.push_back({bounds, std::string(text), color, style});
        };

    GameHudViewData data;
    data.dayNumber = 12;
    data.minuteOfDay = 9 * 60 + 5;
    data.location = "Квартира";

    GameHud::render({0, 0, 220, 90}, data, drawer);

    require(drawn.size() == 2, "GameHud draws day/time and location through the text callback");
    require(drawn[0].text == "Day 12  09:05", "GameHud formats day and time");
    require(drawn[0].style == PresentationTextStyle::Medium,
            "GameHud uses the medium font for its primary line");
    require(drawn[1].text == "Location: Квартира",
            "GameHud preserves UTF-8 location text");
    require(drawn[0].bounds.x == 10 && drawn[1].bounds.y == 32,
            "GameHud supplies panel-relative text bounds");
}

void testStatsHudUsesTextDrawerAndPreservesUtf8()
{
    std::vector<DrawnText> drawn;
    const PresentationTextDrawer drawer =
        [&drawn](const ScreenRect& bounds, std::string_view text, SDL_Color color, PresentationTextStyle style)
        {
            drawn.push_back({bounds, std::string(text), color, style});
        };

    StatsHudViewData data;
    data.characterName = "Александра";
    data.primarySectionTitle = "Потребности";
    data.primaryMetrics.push_back({"food", "Сытость", 75, 10, true});

    StatsHud::render({0, 0, 200, 150}, data, drawer);

    require(drawn.size() == 3, "StatsHud draws heading, section and metric");
    require(drawn[0].text == "Александра",
            "StatsHud preserves UTF-8 character names");
    require(drawn[0].style == PresentationTextStyle::Bold,
            "StatsHud uses the bold font for the character heading");
    require(drawn[1].style == PresentationTextStyle::Medium,
            "StatsHud uses the medium font for section headings");
    require(drawn[1].text == "Потребности"
                && drawn[2].text == "Сытость: 75",
            "StatsHud preserves UTF-8 labels and metric text");
    require(drawn[2].bounds.height >= 20,
            "StatsHud allocates a readable text row");
}

void testPresentationTextMeasurerForwardsStyleAndClampsResult()
{
    PresentationTextStyle receivedStyle = PresentationTextStyle::Regular;
    int receivedWidth = 0;
    const PresentationTextMeasurer measurer =
        [&receivedStyle, &receivedWidth](
            std::string_view text, int maxWidth, PresentationTextStyle style)
        {
            require(text == "Длинная реплика",
                    "text measurer forwards the original UTF-8 text");
            receivedStyle = style;
            receivedWidth = maxWidth;
            return PresentationTextSize{maxWidth + 20, 64};
        };

    const auto measured = measurer.measureWrapped(
        "Длинная реплика", 180, PresentationTextStyle::MediumItalic);
    require(receivedStyle == PresentationTextStyle::MediumItalic,
            "text measurer forwards the semantic font style");
    require(receivedWidth == 180,
            "text measurer forwards the available width");
    require(measured.width == 180 && measured.height == 64,
            "text measurement is clamped to its available width");

    const auto empty = measurer.measureWrapped("", 180);
    const auto invalidWidth = measurer.measureWrapped("text", 0);
    require(empty.width == 0 && empty.height == 0
                && invalidWidth.width == 0 && invalidWidth.height == 0,
            "empty text and non-positive widths produce an empty measurement");
}

void testMetricValueFormatting()
{
    require(StatsHud::formatMetricValue(42) == "42",
            "plain numeric metric is formatted as a number");
    require(StatsHud::formatMetricValue(std::string("Resting")) == "Resting",
            "text metric is formatted without numeric conversion");
    require(StatsHud::formatMetricValue(StatsHudProgressValue{35, 0, 100}) == "35 / 100",
            "progress metric displays its value and maximum");
    require(StatsHud::formatMetricValue(StatsHudProgressValue{7, 5, 5}) == "7",
            "invalid progress range falls back to its current value");
}

void testMetricVisibilityAndOrdering()
{
    const std::vector<StatsHudMetric> metrics = {
        {"late", "Late", 3, 20, true},
        {"hidden", "Hidden", 9, 10, false},
        {"first", "First", 1, 0, true},
        {"middle", "Middle", 2, 10, true},
        {"same-order", "Same order", 4, 10, true}
    };

    const auto visible = StatsHud::visibleMetrics(metrics);
    require(visible.size() == 4, "hidden metrics are excluded");
    require(visible[0]->id == "first", "metrics are ordered by metadata");
    require(visible[1]->id == "middle" && visible[2]->id == "same-order",
            "metrics with equal order preserve their source order");
    require(visible[3]->id == "late", "later metrics remain last");
}

void testPrimaryAndAdditionalMetricsAreIndependent()
{
    StatsHudViewData data;
    data.primaryMetrics.push_back({
        "health", "Health", StatsHudProgressValue{80, 0, 100}, 0, true});
    data.additionalMetrics.push_back({
        "charisma", "Charisma", 12, 0, true});

    require(data.primaryMetrics.size() == 1,
            "primary metrics have their own collection");
    require(data.additionalMetrics.size() == 1,
            "additional attributes have their own collection");
    require(std::holds_alternative<StatsHudProgressValue>(data.primaryMetrics.front().value),
            "primary metrics can use progress values");
    require(std::holds_alternative<int>(data.additionalMetrics.front().value),
            "additional attributes can use plain numeric values");
}

void testDefaultConfigurationAndFallbackLabels()
{
    const StatsHudConfig config;
    const auto food = config.primaryMetric("food", 75);
    const auto unknown = config.additionalMetric("social_skill", 14);

    require(food.label == "Food" && food.order == 10 && food.visible,
            "default primary metric metadata is configured");
    require(unknown.label == "Social Skill" && unknown.visible,
            "unknown attributes receive a readable fallback label");
    require(unknown.order == 1000,
            "unknown attributes are placed after configured attributes");
}

void testConfigurationOverridesAndSectionTitles()
{
    StatsHudConfig config;
    config.definePrimary("health", {"Vitality", 5, false});
    config.defineAdditional("charisma", {"Charisma", 15, true});
    config.setSectionTitles("Core", "Traits");

    const auto health = config.primaryMetric("health", 90);
    const auto charisma = config.additionalMetric("charisma", 22);

    require(health.label == "Vitality" && health.order == 5 && !health.visible,
            "primary metadata can be overridden");
    require(charisma.label == "Charisma" && charisma.order == 15,
            "additional metadata can be configured");
    require(config.primarySectionTitle() == "Core"
                && config.additionalSectionTitle() == "Traits",
            "section titles are configurable");
}

}

int main()
{
    testGameHudUsesTextDrawerAndPreservesUtf8();
    testStatsHudUsesTextDrawerAndPreservesUtf8();
    testPresentationTextMeasurerForwardsStyleAndClampsResult();
    testMetricValueFormatting();
    testMetricVisibilityAndOrdering();
    testPrimaryAndAdditionalMetricsAreIndependent();
    testDefaultConfigurationAndFallbackLabels();
    testConfigurationOverridesAndSectionTitles();
    std::cout << "All StatsHud tests passed\n";
    return 0;
}
