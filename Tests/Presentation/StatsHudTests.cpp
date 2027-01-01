#include "../../Engine/Presentation/Hud/StatsHud.h"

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
}

int main()
{
    testMetricValueFormatting();
    testMetricVisibilityAndOrdering();
    testPrimaryAndAdditionalMetricsAreIndependent();
    std::cout << "All StatsHud tests passed\n";
    return 0;
}
