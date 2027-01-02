#include "Engine/Gameplay/Events/EventRegistry.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string_view>

namespace
{
void check(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

class TestEvent final : public Event
{
public:
    explicit TestEvent(std::string_view eventId) : m_id(eventId) {}
    std::string_view id() const noexcept override { return m_id; }
    void execute(GameContext&) override { ++executions; }

    int executions = 0;

private:
    std::string m_id;
};
}

int main()
{
    EventRegistry registry;
    check(registry.empty(), "new registry is empty");
    check(registry.find("missing") == nullptr, "missing event returns null");
    check(!registry.add(nullptr), "null event is rejected");
    check(!registry.add(std::make_unique<TestEvent>("")), "empty id is rejected");

    auto event = std::make_unique<TestEvent>("events.test");
    TestEvent* eventPtr = event.get();
    check(registry.add(std::move(event)), "valid event is registered");
    check(registry.size() == 1, "registry contains one event");
    check(registry.contains("events.test"), "registered event is found");
    check(registry.find("events.test") == eventPtr, "find returns owned event");
    check(!registry.add(std::make_unique<TestEvent>("events.test")),
          "duplicate id is rejected");
    check(registry.size() == 1, "duplicate does not change registry");

    const EventRegistry& constRegistry = registry;
    check(constRegistry.find("events.test") == eventPtr,
          "const lookup returns registered event");

    std::cout << "All EventRegistry tests passed\n";
    return EXIT_SUCCESS;
}
