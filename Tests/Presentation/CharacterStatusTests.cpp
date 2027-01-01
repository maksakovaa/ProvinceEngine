#include "../../Engine/Presentation/Overlay/CharacterStatus.h"

#include <cstdlib>
#include <iostream>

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

void testStatusesAreIndependentOfTimedEffects()
{
    CharacterStatusList statuses;
    statuses.add({"clothing", "dress_skirt", "Current outfit", 20, true});
    statuses.add({"illness", "remedy", "Feeling unwell", 10, true});

    const auto visible = statuses.visibleInDisplayOrder();
    require(visible.size() == 2, "both derived statuses are visible");
    require(visible[0].id == "illness" && visible[1].id == "clothing",
            "statuses are sorted by explicit display order");
    require(!statuses.contains("temporary_buff"),
            "status collection does not imply a timed gameplay effect");
}

void testVisibilityAndReplacement()
{
    CharacterStatusList statuses;
    statuses.add({"work", "work", "Work reminder", 30, true});
    statuses.add({"work", "work", "Updated work reminder", 30, false});
    statuses.add({"empty", "?", "", 0, true});

    require(statuses.all().size() == 1,
            "same status id replaces previous data and empty tooltip is ignored");
    require(statuses.visibleInDisplayOrder().empty(),
            "hidden statuses are omitted from presentation");
}

void testEqualOrderPreservesInsertionOrder()
{
    CharacterStatusList statuses;
    statuses.add({"first", "a", "First", 10, true});
    statuses.add({"second", "b", "Second", 10, true});
    const auto visible = statuses.visibleInDisplayOrder();
    require(visible.size() == 2
                && visible[0].id == "first"
                && visible[1].id == "second",
            "equal-order statuses retain insertion order");
}
}

int main()
{
    testStatusesAreIndependentOfTimedEffects();
    testVisibilityAndReplacement();
    testEqualOrderPreservesInsertionOrder();
    std::cout << "All CharacterStatus tests passed\n";
    return 0;
}
