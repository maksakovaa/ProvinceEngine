#include "Engine/Gameplay/Services/GameServiceRegistry.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string_view>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

class TestService final : public GameService
{
public:
    explicit TestService(std::string_view serviceId) : m_id(serviceId) {}
    std::string_view id() const noexcept override { return m_id; }
    void execute(GameContext&) override {}

private:
    std::string m_id;
};
}

int main()
{
    GameServiceRegistry registry;

    require(registry.empty(), "new registry is empty");
    require(!registry.add(nullptr), "null service is rejected");
    require(!registry.add(std::make_unique<TestService>("")), "empty service ID is rejected");
    require(registry.add(std::make_unique<TestService>("inventory")),
            "valid service is registered");
    require(registry.add(std::make_unique<TestService>("journal")),
            "second service is registered");
    require(!registry.add(std::make_unique<TestService>("inventory")),
            "duplicate service ID is rejected");
    require(registry.size() == 2, "registry contains two services");
    require(registry.contains("inventory"), "registered service is found");
    require(!registry.contains("unknown"), "unknown service is not found");
    require(registry.find("inventory") != nullptr, "find returns registered service");

    const GameServiceRegistry& constRegistry = registry;
    require(constRegistry.find("inventory") != nullptr,
            "const find returns registered service");
    const auto ids = constRegistry.ids();
    require(ids.size() == 2 && ids[0] == "inventory" && ids[1] == "journal",
            "registry exposes IDs in stable sorted order");

    std::cout << "All GameServiceRegistry tests passed\n";
    return EXIT_SUCCESS;
}
