#include "GameApplication.h"

#include "../Engine/Presentation/Layout/GameScreenLayout.h"
#include "../Engine/Presentation/Layout/VerticalScrollRange.h"
#include "../Engine/Presentation/Hud/GameHud.h"
#include "../Engine/Presentation/Hud/StatsHud.h"
#include "../Engine/Presentation/Hud/TextMeasureCallback.h"
#include "../Engine/Presentation/Hud/StatsHudConfig.h"
#include "../Engine/Presentation/Overlay/CharacterStatusOverlay.h"
#include "../Engine/Gameplay/Characters/CharacterStatusCoordinator.h"
#include "../Engine/Gameplay/Characters/CharacterStatusContentLoader.h"

#include "../Engine/Persistence/WorldSaveSerializer.h"
#include "../Engine/Persistence/TimeSaveSerializer.h"
#include "../Engine/Persistence/CharactersSaveSerializer.h"
#include "../Engine/Persistence/CharacterRelationshipsSaveSerializer.h"
#include "../Engine/Persistence/ScenarioSaveSerializer.h"
#include "../Engine/Gameplay/Scenarios/ScenarioDefinitionJsonLoader.h"
#include "../Engine/Gameplay/World/LocationTextCatalog.h"
#include "../Engine/Gameplay/Events/EventTextCatalog.h"
#include "../Engine/Gameplay/Scenarios/ScenarioCoverageReportFileStorage.h"
#include "../Engine/Gameplay/Scenarios/ScenarioGraphPathGenerator.h"
#include "../Engine/Gameplay/Scenarios/ScenarioTestReadinessAnalyzer.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <iostream>
#include <fstream>
#include <exception>
#include <sstream>
#include <system_error>
#include <memory>
#include <utility>
#include <variant>
#include <type_traits>
#include <string_view>

namespace
{
std::string toDebugAscii(std::string_view text)
{
    std::string result;
    result.reserve(text.size());

    const auto appendCyrillic = [&result](std::uint32_t codepoint)
    {
        switch (codepoint)
        {
        case 0x0410: case 0x0430: result += "a"; break;
        case 0x0411: case 0x0431: result += "b"; break;
        case 0x0412: case 0x0432: result += "v"; break;
        case 0x0413: case 0x0433: result += "g"; break;
        case 0x0414: case 0x0434: result += "d"; break;
        case 0x0415: case 0x0435: result += "e"; break;
        case 0x0401: case 0x0451: result += "yo"; break;
        case 0x0416: case 0x0436: result += "zh"; break;
        case 0x0417: case 0x0437: result += "z"; break;
        case 0x0418: case 0x0438: result += "i"; break;
        case 0x0419: case 0x0439: result += "y"; break;
        case 0x041A: case 0x043A: result += "k"; break;
        case 0x041B: case 0x043B: result += "l"; break;
        case 0x041C: case 0x043C: result += "m"; break;
        case 0x041D: case 0x043D: result += "n"; break;
        case 0x041E: case 0x043E: result += "o"; break;
        case 0x041F: case 0x043F: result += "p"; break;
        case 0x0420: case 0x0440: result += "r"; break;
        case 0x0421: case 0x0441: result += "s"; break;
        case 0x0422: case 0x0442: result += "t"; break;
        case 0x0423: case 0x0443: result += "u"; break;
        case 0x0424: case 0x0444: result += "f"; break;
        case 0x0425: case 0x0445: result += "kh"; break;
        case 0x0426: case 0x0446: result += "ts"; break;
        case 0x0427: case 0x0447: result += "ch"; break;
        case 0x0428: case 0x0448: result += "sh"; break;
        case 0x0429: case 0x0449: result += "shch"; break;
        case 0x042B: case 0x044B: result += "y"; break;
        case 0x042D: case 0x044D: result += "e"; break;
        case 0x042E: case 0x044E: result += "yu"; break;
        case 0x042F: case 0x044F: result += "ya"; break;
        case 0x042C: case 0x044C: case 0x042A: case 0x044A: break;
        default: result += "?"; break;
        }
    };

    for (std::size_t i = 0; i < text.size();)
    {
        const auto first = static_cast<unsigned char>(text[i]);
        if (first < 0x80)
        {
            result.push_back(static_cast<char>(first));
            ++i;
            continue;
        }

        std::uint32_t codepoint = 0;
        std::size_t length = 0;
        if ((first & 0xE0) == 0xC0 && i + 1 < text.size())
        {
            codepoint = first & 0x1F;
            length = 2;
        }
        else if ((first & 0xF0) == 0xE0 && i + 2 < text.size())
        {
            codepoint = first & 0x0F;
            length = 3;
        }
        else
        {
            result += "?";
            ++i;
            continue;
        }

        bool valid = true;
        for (std::size_t j = 1; j < length; ++j)
        {
            const auto next = static_cast<unsigned char>(text[i + j]);
            if ((next & 0xC0) != 0x80)
            {
                valid = false;
                break;
            }
            codepoint = (codepoint << 6) | (next & 0x3F);
        }

        if (valid)
            appendCyrillic(codepoint);
        else
            result += "?";
        i += valid ? length : 1;
    }

    return result;
}
}


GameApplication::GameApplication(std::filesystem::path saveDirectory)
    : m_mediaManager(m_mediaCatalog, m_mediaBackend)
    , m_worldService(m_gameState.world)
    , m_timeSystem(m_gameState.time)
    , m_needsTimeProcessor(m_provinceNeedsRules)
    , m_characters(m_gameState.characters)
    , m_characterStatusProvider({})
    , m_characterClothingStatusProvider()
    , m_characterStatusCoordinator(m_characterStatusProvider, m_characterClothingStatusProvider)
    , m_gameTime(m_timeSystem, m_needsTimeProcessor)
    , m_characterRestSystem(m_gameTime)
    , m_characterRelationships(m_gameState.characterRelationships)
    , m_characterCoordinator(m_characters, m_characters, m_characterRelationships)
    , m_characterNeedsSystem(m_characters)
    , m_characterRelationshipsSystem(m_characters, m_characterRelationships)
    , m_gameContext(
        m_worldService,
        m_gameTime,
        m_characters,
        m_characterCoordinator,
        m_characterNeedsSystem,
        m_characterRelationshipsSystem,
        m_characterRestSystem)
    , m_choiceConditionValues(m_gameContext)
    , m_choiceAvailabilityEvaluator(
          std::make_shared<ChoiceConditionEvaluator>(m_choiceConditionValues))
    , m_eventManager(m_eventRegistry)
    , m_gameServiceManager(m_gameServiceRegistry)
    , m_scenarioExecution(m_scenarioRegistry)
    , m_saveSystem(m_saveManager, m_saveCodec, m_saveStorage)
    , m_saveDirectory(std::move(saveDirectory))
    , m_saveSlots(m_saveSystem, m_saveDirectory, PROVINCE_GAME_VERSION)
{
    m_gameContext.setMediaLoader(&m_mediaManager);
}

GameApplication::~GameApplication()
{
    shutdown();
}

const EventText* GameApplication::eventText(std::string_view eventId) const
{
    return m_eventTextCatalog.find(eventId);
}

const GameServiceText* GameApplication::gameServiceText(std::string_view serviceId) const
{
    return m_gameServiceTextCatalog.find(serviceId);
}

std::vector<GameServicePresentation> GameApplication::availableGameServices() const
{
    std::vector<GameServicePresentation> result;
    const auto serviceIds = m_gameServiceRegistry.ids();
    result.reserve(serviceIds.size());

    for (const auto& id : serviceIds)
    {
        GameServicePresentation item;
        item.id = id;
        if (const auto* text = m_gameServiceTextCatalog.find(id))
        {
            item.displayName = text->displayName;
            item.description = text->description;
        }
        else
        {
            item.displayName = id;
        }
        result.push_back(std::move(item));
    }

    return result;
}

EventExecutionStatus GameApplication::executeEvent(std::string_view eventId)
{
    return m_eventManager.execute(eventId, m_gameContext);
}

GameServiceExecutionStatus GameApplication::executeGameService(std::string_view serviceId)
{
    return m_gameServiceManager.execute(serviceId, m_gameContext);
}

bool GameApplication::configurePersistence()
{
    if (m_persistenceReady)
        return true;

    const auto registerResult = [this](
        std::unique_ptr<ISaveSectionSerializer> serializer)
    {
        const auto result = m_saveManager.registerSerializer(std::move(serializer));
        if (!result.succeeded())
        {
            for (const auto& error : result.errors())
                std::cerr << "Save serializer registration failed: "
                          << error.message << '\n';
            return false;
        }
        return true;
    };

    if (!registerResult(std::make_unique<WorldSaveSerializer>())
        || !registerResult(std::make_unique<TimeSaveSerializer>())
        || !registerResult(std::make_unique<CharactersSaveSerializer>())
        || !registerResult(
            std::make_unique<CharacterRelationshipsSaveSerializer>())
        || !registerResult(std::make_unique<ScenarioSaveSerializer>()))
        return false;

    const auto finalizeResult = m_saveManager.finalizeRegistration();
    if (!finalizeResult.succeeded())
    {
        for (const auto& error : finalizeResult.errors())
            std::cerr << "Save registry finalization failed: "
                      << error.message << '\n';
        return false;
    }

    m_persistenceReady = true;
    return true;
}

bool GameApplication::initializePersistence()
{
    if (m_saveDirectory.empty())
    {
        std::cerr << "Save directory is not configured\n";
        return false;
    }

    return configurePersistence();
}

bool GameApplication::initialize()
{
    m_shutdown = false;
    if (!initializePersistence() || !initializeScenarioContent())
        return false;

    std::ifstream locationInput(PROVINCE_LOCATION_DEFINITION_FILE, std::ios::binary);
    if (!locationInput)
    {
        std::cerr << "Cannot open location definitions: "
                  << PROVINCE_LOCATION_DEFINITION_FILE << '\n';
        return false;
    }
    std::ostringstream locationBuffer;
    locationBuffer << locationInput.rdbuf();
    if (!locationInput.good() && !locationInput.eof())
    {
        std::cerr << "Cannot read location definitions: "
                  << PROVINCE_LOCATION_DEFINITION_FILE << '\n';
        return false;
    }
    const auto locationResult = m_locationTextCatalog.load(locationBuffer.str(), m_locationRegistry);
    if (!locationResult.succeeded())
    {
        std::cerr << "Location definitions failed at " << locationResult.errorPath
                  << ": " << locationResult.message << '\n';
        return false;
    }

    std::ifstream eventInput(PROVINCE_EVENT_DEFINITION_FILE, std::ios::binary);
    if (!eventInput)
    {
        std::cerr << "Cannot open event definitions: "
                  << PROVINCE_EVENT_DEFINITION_FILE << '\n';
        return false;
    }
    std::ostringstream eventBuffer;
    eventBuffer << eventInput.rdbuf();
    if (!eventInput.good() && !eventInput.eof())
    {
        std::cerr << "Cannot read event definitions: "
                  << PROVINCE_EVENT_DEFINITION_FILE << '\n';
        return false;
    }
    const auto eventResult = m_eventTextCatalog.load(eventBuffer.str(), m_eventRegistry);
    if (!eventResult.succeeded())
    {
        std::cerr << "Event definitions failed at " << eventResult.errorPath
                  << ": " << eventResult.message << '\n';
        return false;
    }

    std::ifstream serviceInput(PROVINCE_GAME_SERVICE_DEFINITION_FILE, std::ios::binary);
    if (!serviceInput)
    {
        std::cerr << "Cannot open game service definitions: "
                  << PROVINCE_GAME_SERVICE_DEFINITION_FILE << '\n';
        return false;
    }
    std::ostringstream serviceBuffer;
    serviceBuffer << serviceInput.rdbuf();
    if (!serviceInput.good() && !serviceInput.eof())
    {
        std::cerr << "Cannot read game service definitions: "
                  << PROVINCE_GAME_SERVICE_DEFINITION_FILE << '\n';
        return false;
    }
    const auto serviceResult = m_gameServiceTextCatalog.load(
        serviceBuffer.str(), m_gameServiceRegistry);
    if (!serviceResult.succeeded())
    {
        std::cerr << "Game service definitions failed at " << serviceResult.errorPath
                  << ": " << serviceResult.message << '\n';
        return false;
    }

    std::ifstream mediaInput(PROVINCE_MEDIA_DEFINITION_FILE, std::ios::binary);
    if (!mediaInput)
    {
        std::cerr << "Cannot open media definitions: "
                  << PROVINCE_MEDIA_DEFINITION_FILE << '\n';
        return false;
    }
    std::ostringstream mediaBuffer;
    mediaBuffer << mediaInput.rdbuf();
    if (!mediaInput.good() && !mediaInput.eof())
    {
        std::cerr << "Cannot read media definitions: "
                  << PROVINCE_MEDIA_DEFINITION_FILE << '\n';
        return false;
    }
    const auto mediaResult = m_mediaCatalog.load(mediaBuffer.str());
    if (!mediaResult.succeeded())
    {
        std::cerr << "Media definitions failed at " << mediaResult.errorPath
                  << ": " << mediaResult.message << '\n';
        return false;
    }


    std::ifstream statusInput(
        PROVINCE_CHARACTER_STATUS_DEFINITION_FILE, std::ios::binary);
    if (!statusInput)
    {
        std::cerr << "Cannot open character status definitions: "
                  << PROVINCE_CHARACTER_STATUS_DEFINITION_FILE << '\n';
        return false;
    }

    std::ostringstream statusBuffer;
    statusBuffer << statusInput.rdbuf();
    if (!statusInput.good() && !statusInput.eof())
    {
        std::cerr << "Cannot read character status definitions: "
                  << PROVINCE_CHARACTER_STATUS_DEFINITION_FILE << '\n';
        return false;
    }

    const auto statusContent = CharacterStatusContentLoader{}.load(
        statusBuffer.str(), "ru");
    if (!statusContent.succeeded)
    {
        std::cerr << "Character status content load failed at "
                  << statusContent.errorPath << ": "
                  << statusContent.message << '\n';
        return false;
    }
    m_characterClothingStatusProvider.setConfig(statusContent.config);

    if (!m_platform.initialize(
        "Province Engine",
        1280,
        720))
    {
        std::cerr << "SDL initialization failed: "
                  << SDL_GetError() << '\n';

        return false;
    }

    m_mediaBackend.setAssetRoot(PROVINCE_MEDIA_ASSET_DIRECTORY);
    m_mediaBackend.setRenderer(m_platform.renderer());

    // Activate a saved location only after the media catalog and SDL backend
    // are ready, so its onEnter() media requests can be fulfilled.
    if (!m_worldService.setLocationRuntime(&m_locationRegistry, &m_gameContext))
    {
        std::cerr << "Saved current location is not registered: "
                  << m_gameState.world.currentLocationId << '\n';
        return false;
    }
    synchronizeLocationDescription();

    m_textureCatalog.setRenderer(m_platform.renderer());
    m_textureCatalog.setRoot(PROVINCE_CHARACTER_STATUS_ICON_DIRECTORY);
#ifndef PROVINCE_UI_FONT_FILE
#ifdef _WIN32
#define PROVINCE_UI_FONT_FILE "C:/Windows/Fonts/arial.ttf"
#else
#define PROVINCE_UI_FONT_FILE "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
#endif
#endif

    if (!m_textRenderer.initialize(PROVINCE_UI_FONT_FILE, 16))
        std::cerr << "SDL_ttf font initialization failed: " << SDL_GetError() << '\n';

    return true;
}

bool GameApplication::configureScenarioContent(
    std::filesystem::path definitionFile,
    ScenarioFactoryRegistrar registerFactories)
{
    if (m_scenarioContentConfigured || definitionFile.empty() || !registerFactories)
        return false;

    m_scenarioDefinitionFile = std::move(definitionFile);
    m_registerScenarioFactories = std::move(registerFactories);
    m_scenarioContentConfigured = true;
    return true;
}

bool GameApplication::initializeScenarioContent()
{
    if (!m_scenarioContentConfigured)
        return true;
    if (m_scenarioContentReady)
        return true;

    std::ifstream input(m_scenarioDefinitionFile, std::ios::binary);
    if (!input)
    {
        std::cerr << "Cannot open scenario definitions: "
                  << m_scenarioDefinitionFile << '\n';
        return false;
    }

    std::ostringstream buffer;
    buffer << input.rdbuf();
    if (!input.good() && !input.eof())
    {
        std::cerr << "Cannot read scenario definitions: "
                  << m_scenarioDefinitionFile << '\n';
        return false;
    }

    ScenarioRegistry stagedRegistry;
    const auto loadResult = ScenarioDefinitionJsonLoader{}.load(
        buffer.str(), stagedRegistry);
    if (!loadResult.succeeded())
    {
        std::cerr << "Scenario definition load failed at "
                  << loadResult.errorPath << ": " << loadResult.message << '\n';
        return false;
    }

    try
    {
        m_registerScenarioFactories(stagedRegistry);
    }
    catch (const std::exception& exception)
    {
        std::cerr << "Scenario factory registration failed: "
                  << exception.what() << '\n';
        return false;
    }
    catch (...)
    {
        std::cerr << "Scenario factory registration failed with an unknown error\\n";
        return false;
    }

    if (!stagedRegistry.hasCompleteFactoryCoverage())
    {
        std::cerr << "Scenario content is incomplete: at least one fragment has no C++ factory\\n";
        return false;
    }

    auto graphDiagnostics = ScenarioGraphAnalyzer{}.analyzeAll(stagedRegistry);
    for (const auto& analysis : graphDiagnostics)
    {
        for (const auto& diagnostic : analysis.diagnostics)
        {
            std::cerr << "Scenario graph [" << analysis.scenarioId << " v"
                      << analysis.version << "]: " << diagnostic.message << '\n';
        }
        if (analysis.hasErrors())
            return false;
    }

    m_scenarioRegistry = std::move(stagedRegistry);
    m_scenarioGraphDiagnostics = std::move(graphDiagnostics);
    m_scenarioContentReady = true;
    return true;
}

ScenarioStartResult GameApplication::startScenario(
    std::string instanceId,
    std::string scenarioId,
    std::uint32_t scenarioVersion,
    std::string fragmentId,
    VariableStore arguments)
{
    if (instanceId.empty() || scenarioId.empty() || fragmentId.empty()
        || scenarioVersion == 0)
        return {ScenarioStartStatus::InvalidRequest, std::move(instanceId)};

    if (m_scenarioContentConfigured && !m_scenarioContentReady)
        return {ScenarioStartStatus::ScenarioContentNotReady, std::move(instanceId)};

    if (std::any_of(
            m_gameState.scenarios.instances.begin(),
            m_gameState.scenarios.instances.end(),
            [&](const ScenarioInstanceState& instance)
            {
                return instance.instanceId == instanceId;
            }))
        return {ScenarioStartStatus::InstanceAlreadyExists, std::move(instanceId)};

    if (!m_scenarioRegistry.find(scenarioId, scenarioVersion)
        || !m_scenarioRegistry.containsFragment(
            scenarioId, scenarioVersion, fragmentId))
        return {ScenarioStartStatus::ScenarioNotFound, std::move(instanceId)};

    if (!m_scenarioRegistry.hasFactory(scenarioId, scenarioVersion, fragmentId))
        return {ScenarioStartStatus::FragmentFactoryNotFound, std::move(instanceId)};

    ScenarioInstanceState instance;
    instance.instanceId = instanceId;
    instance.scenarioId = scenarioId;
    instance.scenarioVersion = scenarioVersion;
    if (!instance.execution.push(ScriptFrame(
            std::move(scenarioId), std::move(fragmentId), {},
            std::move(arguments), {}, scenarioVersion)))
        return {ScenarioStartStatus::InvalidRequest, std::move(instanceId)};

    m_gameState.scenarios.instances.push_back(std::move(instance));
    m_pendingScenarioRunnableInstanceIds.push_back(instanceId);
    return {ScenarioStartStatus::Started, std::move(instanceId)};
}

void GameApplication::setChoiceAvailabilityEvaluator(
    std::shared_ptr<const IChoiceAvailabilityEvaluator> evaluator)
{
    if (evaluator)
        m_choiceAvailabilityEvaluator = std::move(evaluator);
    else
        m_choiceAvailabilityEvaluator =
            std::make_shared<ChoiceConditionEvaluator>(m_choiceConditionValues);
}

ChoiceAvailabilityResult GameApplication::availableChoiceOptions(
    std::string_view instanceId,
    std::string_view choiceSetId) const
{
    const auto instance = std::find_if(
        m_gameState.scenarios.instances.begin(),
        m_gameState.scenarios.instances.end(),
        [&](const ScenarioInstanceState& candidate)
        {
            return candidate.instanceId == instanceId;
        });

    if (instance == m_gameState.scenarios.instances.end())
        return {ChoiceAvailabilityStatus::InvalidRequest, {}};

    return m_choiceAvailabilityService.availableOptions(
        m_choiceRegistry,
        *instance,
        choiceSetId,
        *m_choiceAvailabilityEvaluator);
}

std::optional<ScenarioTextPresentation> GameApplication::currentScenarioText() const
{
    for (const auto& instance : m_gameState.scenarios.instances)
    {
        const auto* wait = std::get_if<ContinueWait>(&instance.waitState);
        if (!wait)
            continue;
        const auto* line = wait->currentLine();
        if (!line)
            continue;
        return ScenarioTextPresentation{
            instance.instanceId, line->kind, line->speaker, line->text,
            wait->currentLineIndex, wait->lines.size()
        };
    }
    return std::nullopt;
}

std::optional<ScenarioChoicePresentation> GameApplication::currentScenarioChoice() const
{
    for (const auto& instance : m_gameState.scenarios.instances)
    {
        const auto* wait = std::get_if<PlayerChoiceWait>(&instance.waitState);
        if (!wait)
            continue;

        ScenarioChoicePresentation presentation;
        presentation.instanceId = instance.instanceId;
        presentation.scenarioId = instance.scenarioId;
        presentation.choiceSetId = wait->choiceSetId;
        presentation.resumePointId = wait->resumePointId;
        if (const auto* choiceSet = m_choiceRegistry.find(wait->choiceSetId))
            presentation.prompt = choiceSet->prompt;

        const auto available = availableChoiceOptions(
            instance.instanceId, wait->choiceSetId);
        if (available.succeeded())
            presentation.options = available.options;

        return presentation;
    }

    return std::nullopt;
}

bool GameApplication::queueScenarioEvent(std::string eventId)
{
    if (eventId.empty())
        return false;

    if (std::find(
            m_pendingScenarioEvents.begin(),
            m_pendingScenarioEvents.end(),
            eventId) == m_pendingScenarioEvents.end())
        m_pendingScenarioEvents.push_back(std::move(eventId));

    return true;
}

PlayerActionResult GameApplication::dispatchPlayerAction(
    const PlayerAction& action)
{
    return std::visit(
        [this](const auto& value) -> PlayerActionResult
        {
            using T = std::decay_t<decltype(value)>;

            if constexpr (std::is_same_v<T, SelectScenarioOptionAction>)
            {
                if (value.instanceId.empty()
                    || value.choiceSetId.empty()
                    || value.optionId.empty())
                    return {PlayerActionStatus::InvalidAction};

                const auto instance = std::find_if(
                    m_gameState.scenarios.instances.begin(),
                    m_gameState.scenarios.instances.end(),
                    [&](const ScenarioInstanceState& candidate)
                    {
                        return candidate.instanceId == value.instanceId;
                    });

                if (instance == m_gameState.scenarios.instances.end())
                    return {PlayerActionStatus::ScenarioNotWaiting};

                if (const auto* wait =
                        std::get_if<PlayerChoiceWait>(&instance->waitState))
                {
                    if (wait->choiceSetId != value.choiceSetId)
                        return {PlayerActionStatus::ChoiceSetMismatch};
                }
                else
                {
                    return {PlayerActionStatus::ScenarioNotWaiting};
                }

                const auto availability = m_choiceAvailabilityService.availableOptions(
                    m_choiceRegistry,
                    *instance,
                    value.choiceSetId,
                    *m_choiceAvailabilityEvaluator);
                const bool optionAvailable = std::any_of(
                    availability.options.begin(),
                    availability.options.end(),
                    [&](const ChoiceOption& option)
                    {
                        return option.optionId == value.optionId;
                    });
                if (!availability.succeeded() || !optionAvailable)
                    return {PlayerActionStatus::InvalidOption};

                const auto existing = std::find_if(
                    m_pendingScenarioChoices.begin(),
                    m_pendingScenarioChoices.end(),
                    [&](const ScenarioChoiceSelection& choice)
                    {
                        return choice.instanceId == value.instanceId
                            && choice.choiceSetId == value.choiceSetId;
                    });

                ScenarioChoiceSelection selection{
                    value.instanceId, value.choiceSetId, value.optionId};

                if (existing == m_pendingScenarioChoices.end())
                    m_pendingScenarioChoices.push_back(std::move(selection));
                else
                    *existing = std::move(selection);

                return {PlayerActionStatus::Accepted};
            }
            else if constexpr (std::is_same_v<T, ContinueScenarioAction>)
            {
                if (value.instanceId.empty())
                    return {PlayerActionStatus::InvalidAction};

                const auto instance = std::find_if(
                    m_gameState.scenarios.instances.begin(),
                    m_gameState.scenarios.instances.end(),
                    [&](const ScenarioInstanceState& candidate)
                    {
                        return candidate.instanceId == value.instanceId;
                    });
                if (instance == m_gameState.scenarios.instances.end()
                    || !std::holds_alternative<ContinueWait>(instance->waitState))
                    return {PlayerActionStatus::ScenarioNotWaiting};

                if (std::find(m_pendingScenarioContinues.begin(),
                              m_pendingScenarioContinues.end(), value.instanceId)
                    == m_pendingScenarioContinues.end())
                    m_pendingScenarioContinues.push_back(value.instanceId);
                return {PlayerActionStatus::Accepted};
            }
            else if constexpr (std::is_same_v<T, ExecuteGameServiceAction>)
            {
                if (value.serviceId.empty())
                    return {PlayerActionStatus::InvalidAction};

                const auto status = m_gameServiceManager.execute(
                    value.serviceId, m_gameContext);
                if (status == GameServiceExecutionStatus::NotFound)
                    return {PlayerActionStatus::GameServiceNotFound};

                return {PlayerActionStatus::Accepted};
            }
            else
            {
                return {PlayerActionStatus::InvalidAction};
            }
        },
        action);
}

bool GameApplication::submitScenarioChoice(
    std::string instanceId,
    std::string choiceSetId,
    std::string optionId)
{
    return dispatchPlayerAction(SelectScenarioOptionAction{
        std::move(instanceId), std::move(choiceSetId), std::move(optionId)})
        .accepted();
}

ScenarioExecutionResult GameApplication::processScenarios(
    const ScenarioExecutionInput& input,
    std::size_t dispatchBudget,
    std::size_t instructionBudget)
{
    ScenarioExecutionInput combined = input;

    combined.signals.choices.insert(
        combined.signals.choices.end(),
        m_pendingScenarioChoices.begin(),
        m_pendingScenarioChoices.end());
    combined.signals.events.insert(
        combined.signals.events.end(),
        m_pendingScenarioEvents.begin(),
        m_pendingScenarioEvents.end());
    combined.signals.continueInstanceIds.insert(
        combined.signals.continueInstanceIds.end(),
        m_pendingScenarioContinues.begin(),
        m_pendingScenarioContinues.end());

    combined.deferredResumeRequests.insert(
        combined.deferredResumeRequests.end(),
        m_deferredScenarioResumeRequests.begin(),
        m_deferredScenarioResumeRequests.end());

    combined.runnableInstanceIds.insert(
        combined.runnableInstanceIds.end(),
        m_pendingScenarioRunnableInstanceIds.begin(),
        m_pendingScenarioRunnableInstanceIds.end());
    combined.runnableInstanceIds.insert(
        combined.runnableInstanceIds.end(),
        m_deferredScenarioRunnableInstanceIds.begin(),
        m_deferredScenarioRunnableInstanceIds.end());

    m_pendingScenarioChoices.clear();
    m_pendingScenarioContinues.clear();
    m_pendingScenarioEvents.clear();
    m_pendingScenarioRunnableInstanceIds.clear();

    auto result = m_scenarioExecution.process(
        m_gameState, combined, dispatchBudget, instructionBudget);

    m_deferredScenarioResumeRequests = result.scheduling.deferred;
    m_deferredScenarioRunnableInstanceIds =
        result.deferredRunnableInstanceIds;
    m_scenarioExecutionTrace.insert(
        m_scenarioExecutionTrace.end(), result.trace.begin(), result.trace.end());

    return result;
}

bool GameApplication::configureScenarioTestSignals(
    std::string_view scenarioId,
    std::uint32_t scenarioVersion,
    std::vector<ScenarioTransitionSignal> signals)
{
    const auto* definition = m_scenarioRegistry.find(scenarioId, scenarioVersion);
    if (!definition || !definition->graph)
        return false;

    for (const auto& binding : signals)
    {
        if (binding.fromFragmentId.empty() || binding.toFragmentId.empty()
            || (binding.signal.choices.empty()
                && binding.signal.continueInstanceIds.empty()
                && binding.signal.events.empty()))
            return false;

        const auto edge = std::find_if(
            definition->graph->transitions.begin(),
            definition->graph->transitions.end(),
            [&](const ScenarioTransition& transition)
            {
                return transition.fromFragmentId == binding.fromFragmentId
                    && transition.toFragmentId == binding.toFragmentId
                    && transition.requiresSignal;
            });
        if (edge == definition->graph->transitions.end())
            return false;
    }

    m_scenarioTestSignals.insert_or_assign(
        {std::string(scenarioId), scenarioVersion}, std::move(signals));
    return true;
}

std::vector<ScenarioTestReadinessReport>
GameApplication::scenarioTestReadinessReports(std::size_t maxPathsPerScenario) const
{
    std::vector<ScenarioTestReadinessReport> reports;
    if (maxPathsPerScenario == 0)
        return reports;

    const ScenarioGraphPathGenerator generator;
    const ScenarioTestReadinessAnalyzer analyzer;
    reports.reserve(m_scenarioRegistry.size());

    for (const auto& [key, definition] : m_scenarioRegistry.definitions())
    {
        if (!definition.graph)
        {
            ScenarioTestReadinessReport report;
            report.status = ScenarioTestReadinessStatus::Incomplete;
            report.scenarioId = definition.scenarioId;
            report.version = definition.version;
            report.declaredFragmentCount = definition.fragmentIds.size();
            report.issues.push_back({
                ScenarioTestReadinessIssueCode::GraphDiagnostic,
                {},
                "Scenario has no graph metadata; test paths cannot be generated",
                true});
            reports.push_back(std::move(report));
            continue;
        }

        const auto configured = m_scenarioTestSignals.find(key);
        const std::vector<ScenarioTransitionSignal> emptySignals;
        const auto& signals = configured == m_scenarioTestSignals.end()
            ? emptySignals : configured->second;
        const auto generation = generator.generate(
            definition, signals, maxPathsPerScenario);
        reports.push_back(analyzer.analyze(
            definition, m_scenarioRegistry, signals, generation));
    }
    return reports;
}

ScenarioValidationSuiteReport GameApplication::validateRegisteredScenarios(
    std::size_t instructionBudgetPerEntry,
    std::size_t maxPathsPerScenario,
    bool requireCompleteCoverage) const
{
    ScenarioValidationSuiteReport suite;
    if (instructionBudgetPerEntry == 0 || maxPathsPerScenario == 0)
        return suite;

    const ScenarioGraphPathGenerator generator;
    const ScenarioValidationRunner runner;
    const GameState initialState = m_gameState;

    suite.scenarios.reserve(m_scenarioRegistry.size());
    for (const auto& [key, definition] : m_scenarioRegistry.definitions())
    {
        const auto configured = m_scenarioTestSignals.find(key);
        const std::vector<ScenarioTransitionSignal> emptySignals;
        const auto& signals = configured == m_scenarioTestSignals.end()
            ? emptySignals : configured->second;

        const auto generated = generator.generate(
            definition, signals, maxPathsPerScenario);
        ScenarioValidationOptions options;
        options.instructionBudgetPerEntry = instructionBudgetPerEntry;
        options.requireCompleteCoverage = requireCompleteCoverage;
        if (generated.succeeded())
            options.paths = generated.paths;

        auto validation = runner.validate(
            definition, m_scenarioRegistry, initialState, std::move(options));

        switch (validation.status)
        {
        case ScenarioValidationStatus::Passed:
            ++suite.passedCount;
            break;
        case ScenarioValidationStatus::PartialWaiting:
            ++suite.partialWaitingCount;
            break;
        case ScenarioValidationStatus::InvalidDefinition:
            ++suite.invalidDefinitionCount;
            break;
        case ScenarioValidationStatus::GraphMismatch:
            ++suite.graphMismatchCount;
            break;
        case ScenarioValidationStatus::InstructionBudgetExceeded:
            ++suite.instructionBudgetExceededCount;
            break;
        case ScenarioValidationStatus::RuntimeFailed:
            ++suite.runtimeFailedCount;
            break;
        case ScenarioValidationStatus::IncompleteCoverage:
            ++suite.incompleteCoverageCount;
            break;
        }

        suite.scenarios.push_back({
            definition.scenarioId, definition.version, std::move(validation)});
    }
    return suite;
}

ScenarioCoverageFileResult GameApplication::exportScenarioCoverageReport(
    const std::filesystem::path& path) const
{
    const auto& reports = scenarioCoverageReports();
    return ScenarioCoverageReportFileStorage{}.write(path, reports);
}

ScenarioValidationSuiteFileResult
GameApplication::exportScenarioValidationSuiteReport(
    const std::filesystem::path& path,
    std::size_t instructionBudgetPerEntry,
    std::size_t maxPathsPerScenario,
    bool requireCompleteCoverage) const
{
    const auto report = validateRegisteredScenarios(
        instructionBudgetPerEntry, maxPathsPerScenario, requireCompleteCoverage);
    return ScenarioValidationSuiteReportFileStorage{}.write(path, report);
}

ScenarioValidationSuiteFileResult GameApplication::loadScenarioValidationSuiteReport(
    const std::filesystem::path& path,
    ScenarioValidationSuiteReport& output) const
{
    return ScenarioValidationSuiteReportFileStorage{}.read(path, output);
}

ScenarioValidationCiSummaryFileResult
GameApplication::exportScenarioValidationCiSummary(
    const std::filesystem::path& path,
    std::size_t instructionBudgetPerEntry,
    std::size_t maxPathsPerScenario,
    bool requireCompleteCoverage) const
{
    const auto current = validateRegisteredScenarios(
        instructionBudgetPerEntry, maxPathsPerScenario, requireCompleteCoverage);
    const auto summary = ScenarioValidationCiSummaryAnalyzer{}.analyze(
        m_scenarioValidationHistory, current);
    return ScenarioValidationCiSummaryFileStorage{}.write(path, summary);
}

ScenarioValidationRegressionFileResult
GameApplication::exportScenarioValidationRegressionAgainstBaseline(
    const std::filesystem::path& regressionPath,
    const std::filesystem::path& baselinePath,
    std::size_t instructionBudgetPerEntry,
    std::size_t maxPathsPerScenario,
    bool requireCompleteCoverage) const
{
    ScenarioValidationSuiteReport baseline;
    const auto loaded = loadScenarioValidationSuiteReport(baselinePath, baseline);
    if (!loaded.succeeded())
    {
        return {
            loaded.status == ScenarioValidationSuiteFileStatus::InvalidPath
                ? ScenarioValidationRegressionFileStatus::InvalidPath
                : ScenarioValidationRegressionFileStatus::InvalidDocument,
            "Baseline report could not be loaded: " + loaded.message};
    }

    const auto current = validateRegisteredScenarios(
        instructionBudgetPerEntry, maxPathsPerScenario, requireCompleteCoverage);
    return exportScenarioValidationRegressionReport(
        regressionPath, baseline, current);
}

bool GameApplication::recordScenarioValidationRegressionRevision(
    std::string revision,
    const ScenarioValidationSuiteReport& baseline,
    const ScenarioValidationSuiteReport& current)
{
    const auto comparison = compareScenarioValidationReports(baseline, current);
    return m_scenarioValidationHistory.record(
        std::move(revision), comparison);
}


ScenarioValidationCiRunResult GameApplication::runScenarioValidationCi(
    std::string revision,
    const std::filesystem::path& baselineReportPath,
    const std::filesystem::path& historyPath,
    const std::filesystem::path& summaryPath,
    std::size_t instructionBudgetPerEntry,
    std::size_t maxPathsPerScenario,
    bool requireCompleteCoverage)
{
    ScenarioValidationCiRunResult result;
    if (revision.empty() || baselineReportPath.empty() || historyPath.empty()
        || summaryPath.empty() || instructionBudgetPerEntry == 0
        || maxPathsPerScenario == 0
        || baselineReportPath.lexically_normal() == historyPath.lexically_normal()
        || baselineReportPath.lexically_normal() == summaryPath.lexically_normal()
        || historyPath.lexically_normal() == summaryPath.lexically_normal())
    {
        result.status = ScenarioValidationCiRunStatus::InvalidRequest;
        result.message = "Revision, distinct report paths, and positive validation budgets are required.";
        return result;
    }

    ScenarioValidationSuiteReport baseline;
    const auto baselineResult =
        ScenarioValidationSuiteReportFileStorage{}.read(baselineReportPath, baseline);
    if (!baselineResult.succeeded())
    {
        result.status = ScenarioValidationCiRunStatus::BaselineLoadFailed;
        result.message = baselineResult.message;
        return result;
    }

    ScenarioValidationHistory stagedHistory;
    std::error_code fileError;
    const bool historyExists = std::filesystem::exists(historyPath, fileError);
    if (fileError)
    {
        result.status = ScenarioValidationCiRunStatus::HistoryLoadFailed;
        result.message = fileError.message();
        return result;
    }
    if (historyExists)
    {
        result.historyFile =
            ScenarioValidationHistoryFileStorage{}.read(historyPath, stagedHistory);
        if (!result.historyFile.succeeded())
        {
            result.status = ScenarioValidationCiRunStatus::HistoryLoadFailed;
            result.message = result.historyFile.message;
            return result;
        }
    }

    result.validation = validateRegisteredScenarios(
        instructionBudgetPerEntry, maxPathsPerScenario, requireCompleteCoverage);
    result.regression = ScenarioValidationRegressionAnalyzer{}.compare(
        baseline, result.validation);
    if (!stagedHistory.record(std::move(revision), result.regression))
    {
        result.status = ScenarioValidationCiRunStatus::HistoryUpdateFailed;
        result.message = "The revision is empty or duplicates the latest recorded revision.";
        return result;
    }

    result.summary = ScenarioValidationCiSummaryAnalyzer{}.analyze(
        stagedHistory, result.validation);

    result.historyFile =
        ScenarioValidationHistoryFileStorage{}.write(historyPath, stagedHistory);
    if (!result.historyFile.succeeded())
    {
        result.status = ScenarioValidationCiRunStatus::HistoryWriteFailed;
        result.message = result.historyFile.message;
        return result;
    }

    // The history is now durable. Keep in-memory state aligned even if the
    // separate summary artifact cannot be written.
    m_scenarioValidationHistory = std::move(stagedHistory);

    result.summaryFile =
        ScenarioValidationCiSummaryFileStorage{}.write(summaryPath, result.summary);
    if (!result.summaryFile.succeeded())
    {
        result.status = ScenarioValidationCiRunStatus::SummaryWriteFailed;
        result.message = result.summaryFile.message;
        return result;
    }

    result.status = ScenarioValidationCiRunStatus::Completed;
    return result;
}

bool GameApplication::updateScenarioValidationHistoryForRevision(
    std::string revision,
    const std::filesystem::path& baselineReportPath,
    const std::filesystem::path& historyPath,
    std::size_t instructionBudgetPerEntry,
    std::size_t maxPathsPerScenario,
    bool requireCompleteCoverage)
{
    if (revision.empty() || baselineReportPath.empty() || historyPath.empty())
        return false;

    ScenarioValidationSuiteReport baseline;
    if (!loadScenarioValidationSuiteReport(baselineReportPath, baseline).succeeded())
        return false;

    std::error_code fileError;
    const bool historyExists = std::filesystem::exists(historyPath, fileError);
    if (fileError)
        return false;
    if (historyExists && !loadScenarioValidationHistory(historyPath).succeeded())
        return false;

    const auto previousHistory = m_scenarioValidationHistory;
    const auto current = validateRegisteredScenarios(
        instructionBudgetPerEntry, maxPathsPerScenario, requireCompleteCoverage);
    if (!recordScenarioValidationRegressionRevision(
            std::move(revision), baseline, current))
        return false;

    if (!saveScenarioValidationHistory(historyPath).succeeded())
    {
        m_scenarioValidationHistory = previousHistory;
        return false;
    }
    return true;
}

ScenarioValidationHistoryFileResult GameApplication::saveScenarioValidationHistory(
    const std::filesystem::path& path) const
{
    return ScenarioValidationHistoryFileStorage{}.write(path, m_scenarioValidationHistory);
}

ScenarioValidationHistoryFileResult GameApplication::loadScenarioValidationHistory(
    const std::filesystem::path& path)
{
    ScenarioValidationHistory loaded;
    const auto result = ScenarioValidationHistoryFileStorage{}.read(path, loaded);
    if (result.succeeded())
        m_scenarioValidationHistory = std::move(loaded);
    return result;
}

ScenarioValidationRegressionReport GameApplication::compareScenarioValidationReports(
    const ScenarioValidationSuiteReport& baseline,
    const ScenarioValidationSuiteReport& current) const
{
    return ScenarioValidationRegressionAnalyzer{}.compare(baseline, current);
}

ScenarioValidationRegressionFileResult
GameApplication::exportScenarioValidationRegressionReport(
    const std::filesystem::path& path,
    const ScenarioValidationSuiteReport& baseline,
    const ScenarioValidationSuiteReport& current) const
{
    const auto report = compareScenarioValidationReports(baseline, current);
    return ScenarioValidationRegressionReportFileStorage{}.write(path, report);
}

SaveOperationResult GameApplication::saveGame(
    const std::filesystem::path& path)
{
    if (!m_persistenceReady)
    {
        return SaveOperationResult({
            SaveError{
                SaveErrorCode::InvalidArgument, {}, {},
                "Persistence has not been initialized"
            }
        });
    }

    return m_saveSystem.save(path, m_gameState);
}

SaveOperationResult GameApplication::loadGame(
    const std::filesystem::path& path)
{
    if (!m_persistenceReady)
    {
        return SaveOperationResult({
            SaveError{
                SaveErrorCode::InvalidArgument, {}, {},
                "Persistence has not been initialized"
            }
        });
    }

    auto result = m_saveSystem.load(path, m_gameState);
    if (result.succeeded())
        resetScenarioDispatchStateAfterLoad();
    return result;
}


SaveOperationResult GameApplication::createSaveSlot(
    std::string_view slotId,
    std::string_view title)
{
    if (!m_persistenceReady)
    {
        return SaveOperationResult({
            SaveError{
                SaveErrorCode::InvalidArgument, {}, {},
                "Persistence has not been initialized"
            }
        });
    }

    return m_saveSlots.create(slotId, title, m_gameState);
}

SaveOperationResult GameApplication::saveSlot(std::string_view slotId)
{
    if (!m_persistenceReady)
    {
        return SaveOperationResult({
            SaveError{
                SaveErrorCode::InvalidArgument, {}, {},
                "Persistence has not been initialized"
            }
        });
    }

    return m_saveSlots.save(slotId, m_gameState);
}

SaveOperationResult GameApplication::loadSlot(std::string_view slotId)
{
    if (!m_persistenceReady)
    {
        return SaveOperationResult({
            SaveError{
                SaveErrorCode::InvalidArgument, {}, {},
                "Persistence has not been initialized"
            }
        });
    }

    auto result = m_saveSlots.load(slotId, m_gameState);
    if (result.succeeded())
        resetScenarioDispatchStateAfterLoad();
    return result;
}

bool GameApplication::saveSlotExists(std::string_view slotId) const
{
    return m_persistenceReady && m_saveSlots.exists(slotId);
}

SaveOperationResult GameApplication::getSaveSlotInfo(
    std::string_view slotId,
    SaveSlotInfo& info) const
{
    if (!m_persistenceReady)
    {
        return SaveOperationResult({
            SaveError{
                SaveErrorCode::InvalidArgument, {}, {},
                "Persistence has not been initialized"
            }
        });
    }

    return m_saveSlots.getInfo(slotId, info);
}

SaveSlotListResult GameApplication::listSaveSlots(
    SaveSlotSortOrder order) const
{
    if (!m_persistenceReady)
    {
        return SaveSlotListResult(SaveOperationResult({
            SaveError{
                SaveErrorCode::InvalidArgument, {}, {},
                "Persistence has not been initialized"
            }
        }));
    }

    return m_saveSlots.list(order);
}

SaveOperationResult GameApplication::removeSaveSlot(std::string_view slotId)
{
    if (!m_persistenceReady)
    {
        return SaveOperationResult({
            SaveError{
                SaveErrorCode::InvalidArgument, {}, {},
                "Persistence has not been initialized"
            }
        });
    }

    return m_saveSlots.remove(slotId);
}

SaveOperationResult GameApplication::renameSaveSlot(
    std::string_view slotId,
    std::string_view newTitle)
{
    if (!m_persistenceReady)
    {
        return SaveOperationResult({
            SaveError{
                SaveErrorCode::InvalidArgument, {}, {},
                "Persistence has not been initialized"
            }
        });
    }

    return m_saveSlots.rename(slotId, newTitle);
}

void GameApplication::run()
{
    m_gameLoop.run({
        [this]() { processEvents(); },
        [this](double deltaTime) { update(deltaTime); },
        [this]() { render(); }
    });
}

void GameApplication::processEvents()
{
    SDL_Event event;

    while (SDL_PollEvent(&event))
    {
        if (event.type == SDL_EVENT_QUIT)
        {
            m_gameLoop.stop();
        }
        else if (event.type == SDL_EVENT_MOUSE_MOTION)
        {
            m_mouseX = static_cast<int>(event.motion.x);
            m_mouseY = static_cast<int>(event.motion.y);
        }
        else if (event.type == SDL_EVENT_MOUSE_WHEEL)
        {
            m_mouseX = static_cast<int>(event.wheel.mouse_x);
            m_mouseY = static_cast<int>(event.wheel.mouse_y);
            const float direction = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED
                ? -1.0f : 1.0f;
            const int delta = static_cast<int>(-event.wheel.y * direction * 40.0f);
            const auto description = descriptionPanelBounds();
            if (m_mouseX >= description.x && m_mouseX < description.right()
                && m_mouseY >= description.y && m_mouseY < description.bottom())
            {
                scrollDescriptionBy(delta);
            }
            else
            {
                const auto viewport = viewportBounds();
                if (m_mouseX >= viewport.x && m_mouseX < viewport.right()
                    && m_mouseY >= viewport.y && m_mouseY < viewport.bottom())
                    scrollDialogueBy(delta);
            }
        }
        else if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat)
        {
            const auto description = descriptionPanelBounds();
            const bool pointerOverDescription =
                m_mouseX >= description.x && m_mouseX < description.right()
                && m_mouseY >= description.y && m_mouseY < description.bottom();
            if (pointerOverDescription
                && (event.key.key == SDLK_PAGEUP || event.key.key == SDLK_PAGEDOWN
                    || event.key.key == SDLK_HOME || event.key.key == SDLK_END))
            {
                if (event.key.key == SDLK_PAGEUP)
                    scrollDescriptionBy(-120);
                else if (event.key.key == SDLK_PAGEDOWN)
                    scrollDescriptionBy(120);
                else if (event.key.key == SDLK_HOME)
                    m_descriptionScrollOffset = 0;
                else
                {
                    const int width = std::max(0, description.width - 20);
                    const int height = std::max(0, description.height - 44);
                    const auto measured = m_textRenderer.measureWrapped(
                        m_descriptionText.empty() ? m_choiceStatusMessage : m_descriptionText,
                        width);
                    m_descriptionScrollOffset = VerticalScrollRange::maximumOffset(
                        measured.height, height);
                }
            }
            else if (const auto dialogue = currentScenarioText())
            {
                if (event.key.key == SDLK_PAGEUP)
                {
                    scrollDialogueBy(-120);
                }
                else if (event.key.key == SDLK_PAGEDOWN)
                {
                    scrollDialogueBy(120);
                }
                else if (event.key.key == SDLK_HOME)
                {
                    m_dialogueScrollOffset = 0;
                }
                else if (event.key.key == SDLK_END)
                {
                    const auto viewport = viewportBounds();
                    const auto measured = m_textRenderer.measureWrapped(
                        dialogue->text, std::max(0, viewport.width - 28));
                    m_dialogueScrollOffset = VerticalScrollRange::maximumOffset(
                        measured.height, std::max(0, viewport.height - 132));
                }
                else if (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER)
                {
                    const auto result = dispatchPlayerAction(
                        ContinueScenarioAction{dialogue->instanceId});
                    if (result.accepted())
                    {
                        m_choiceStatusMessage = "Continue submitted";
                        m_dialogueScrollOffset = 0;
                    }
                }
            }
            else
            {
                m_dialogueScrollOffset = 0;
                handleChoiceKey(event.key.key);
            }
        }
    }
}

void GameApplication::synchronizeChoiceSelection(
    const ScenarioChoicePresentation& presentation)
{
    if (m_choiceSelectionInstanceId != presentation.instanceId
        || m_choiceSelectionSetId != presentation.choiceSetId
        || m_choiceSelectionResumePointId != presentation.resumePointId)
    {
        m_choiceSelectionInstanceId = presentation.instanceId;
        m_choiceSelectionSetId = presentation.choiceSetId;
        m_choiceSelectionResumePointId = presentation.resumePointId;
        m_selectedChoiceIndex = 0;
        m_choiceInputPending = false;
    }

    if (presentation.options.empty())
        m_selectedChoiceIndex = 0;
    else if (m_selectedChoiceIndex >= presentation.options.size())
        m_selectedChoiceIndex = presentation.options.size() - 1;

    if (m_choiceInputPending
        && (m_choiceInputPendingInstanceId != presentation.instanceId
            || m_choiceInputPendingSetId != presentation.choiceSetId
            || m_choiceInputPendingResumePointId != presentation.resumePointId))
        m_choiceInputPending = false;
}

ScreenRect GameApplication::descriptionPanelBounds() const
{
    auto* window = m_platform.window();
    if (!window)
        return {};

    int width = 0;
    int height = 0;
    SDL_GetWindowSize(window, &width, &height);

    GameScreenLayoutMetrics metrics;
    metrics.windowWidth = width;
    metrics.windowHeight = height;
    metrics.sidebarWidth = 200;
    metrics.gameHudHeight = 72;
    metrics.statsHudHeight = 220;
    metrics.buttonsPanelHeight = 112;
    metrics.descriptionPanelHeight = 160;
    metrics.descriptionVisible = true;
    return GameScreenLayout::calculate(metrics).descriptionPanel;
}

ScreenRect GameApplication::viewportBounds() const
{
    auto* window = m_platform.window();
    if (!window)
        return {};

    int width = 0;
    int height = 0;
    SDL_GetWindowSize(window, &width, &height);

    GameScreenLayoutMetrics metrics;
    metrics.windowWidth = width;
    metrics.windowHeight = height;
    metrics.sidebarWidth = 200;
    metrics.gameHudHeight = 72;
    metrics.statsHudHeight = 220;
    metrics.buttonsPanelHeight = 112;
    metrics.descriptionPanelHeight = 160;
    metrics.descriptionVisible = true;
    return GameScreenLayout::calculate(metrics).viewport;
}

void GameApplication::scrollDialogueBy(int deltaPixels)
{
    const auto dialogue = currentScenarioText();
    if (!dialogue || deltaPixels == 0)
        return;

    const auto viewport = viewportBounds();
    const int textWidth = std::max(0, viewport.width - 28);
    const int textHeight = std::max(0, viewport.height - 132);
    const auto measured = m_textRenderer.measureWrapped(
        dialogue->text, textWidth);
    m_dialogueScrollOffset = VerticalScrollRange::scroll(
        m_dialogueScrollOffset, deltaPixels, measured.height, textHeight);
}

void GameApplication::scrollDescriptionBy(int deltaPixels)
{
    if (deltaPixels == 0)
        return;

    const auto panel = descriptionPanelBounds();
    const int textWidth = std::max(0, panel.width - 20);
    const int textHeight = std::max(0, panel.height - 44);
    const auto* location = m_locationTextCatalog.find(m_gameState.world.currentLocationId);
    const std::string& locationDescription = location
        ? location->description : m_choiceStatusMessage;
    const auto& text = !m_descriptionText.empty()
        ? m_descriptionText
        : (!locationDescription.empty() ? locationDescription : m_choiceStatusMessage);
    const auto measured = m_textRenderer.measureWrapped(text, textWidth);
    m_descriptionScrollOffset = VerticalScrollRange::scroll(
        m_descriptionScrollOffset, deltaPixels, measured.height, textHeight);
}

void GameApplication::setViewportMedia(MediaHandle handle) noexcept
{
    if (m_viewportMedia == handle)
        return;
    if (m_viewportMedia && m_gameContext.media())
        m_gameContext.media()->release(m_viewportMedia);
    m_viewportMedia = handle;
}

MediaHandle GameApplication::requestImage(std::string_view mediaId)
{
    return m_gameContext.media()
        ? m_gameContext.media()->request(mediaId, MediaType::Image)
        : MediaHandle{};
}

void GameApplication::setDescriptionText(std::string text)
{
    if (m_descriptionText == text)
        return;
    m_descriptionText = std::move(text);
    m_descriptionScrollContent = m_descriptionText;
    m_descriptionScrollOffset = 0;
}

void GameApplication::synchronizeLocationDescription()
{
    const std::string locationId(m_worldService.currentLocationId());
    if (m_descriptionLocationId == locationId)
        return;

    m_descriptionLocationId = locationId;
    const auto* location = m_locationTextCatalog.find(locationId);
    setDescriptionText(location ? location->description : std::string{});
}

void GameApplication::handleChoiceKey(SDL_Keycode key)
{
    const auto presentation = currentScenarioChoice();
    if (!presentation)
        return;

    synchronizeChoiceSelection(*presentation);
    if (presentation->options.empty() || m_choiceInputPending)
        return;

    if (key == SDLK_UP)
    {
        m_selectedChoiceIndex = m_selectedChoiceIndex == 0
            ? presentation->options.size() - 1
            : m_selectedChoiceIndex - 1;
        m_choiceStatusMessage.clear();
        return;
    }

    if (key == SDLK_DOWN)
    {
        m_selectedChoiceIndex =
            (m_selectedChoiceIndex + 1) % presentation->options.size();
        m_choiceStatusMessage.clear();
        return;
    }

    if (key != SDLK_RETURN && key != SDLK_KP_ENTER)
        return;

    const auto& selected = presentation->options[m_selectedChoiceIndex];
    const auto result = dispatchPlayerAction(SelectScenarioOptionAction{
        presentation->instanceId,
        presentation->choiceSetId,
        selected.optionId});

    if (result.accepted())
    {
        m_choiceInputPending = true;
        m_choiceInputPendingInstanceId = presentation->instanceId;
        m_choiceInputPendingSetId = presentation->choiceSetId;
        m_choiceInputPendingResumePointId = presentation->resumePointId;
        m_choiceStatusMessage = "Choice submitted";
    }
    else
    {
        m_choiceStatusMessage = "Choice rejected; refresh and try again";
    }
}

void GameApplication::update(double deltaTime)
{
    // Real-time frame duration is deliberately not converted into game time.
    // Time waits are resolved against GameState after gameplay advances time.
    (void)deltaTime;
    m_mediaBackend.updateVideos();
    processScenarios();
    synchronizeLocationDescription();

    const auto dialogue = currentScenarioText();
    if (!dialogue)
    {
        m_dialogueScrollOffset = 0;
        m_dialogueScrollInstanceId.clear();
        m_dialogueScrollLineIndex = 0;
    }
    else if (m_dialogueScrollInstanceId != dialogue->instanceId
        || m_dialogueScrollLineIndex != dialogue->lineIndex)
    {
        m_dialogueScrollInstanceId = dialogue->instanceId;
        m_dialogueScrollLineIndex = dialogue->lineIndex;
        m_dialogueScrollOffset = 0;
    }

    const auto presentation = currentScenarioChoice();
    if (!presentation)
    {
        m_choiceInputPending = false;
        m_choiceInputPendingInstanceId.clear();
        m_choiceInputPendingSetId.clear();
        m_choiceInputPendingResumePointId.clear();
        m_choiceSelectionInstanceId.clear();
        m_choiceSelectionSetId.clear();
        m_choiceSelectionResumePointId.clear();
        m_selectedChoiceIndex = 0;
    }
    else
    {
        synchronizeChoiceSelection(*presentation);
    }
}

void GameApplication::resetScenarioDispatchStateAfterLoad()
{
    m_scenarioExecutionTrace.clear();
    m_pendingScenarioChoices.clear();
    m_pendingScenarioContinues.clear();
    m_pendingScenarioEvents.clear();
    m_deferredScenarioResumeRequests.clear();
    m_pendingScenarioRunnableInstanceIds.clear();
    m_deferredScenarioRunnableInstanceIds.clear();

    for (const auto& instance : m_gameState.scenarios.instances)
    {
        if (std::holds_alternative<NoScenarioWait>(instance.waitState))
            m_pendingScenarioRunnableInstanceIds.push_back(instance.instanceId);
    }
}

bool GameApplication::setActiveCharacterId(std::string_view characterId)
{
    if (characterId.empty())
    {
        m_gameState.activeCharacterId.clear();
        return true;
    }

    if (!m_gameContext.characters().find(characterId))
        return false;

    m_gameState.activeCharacterId.assign(characterId);
    return true;
}

CharacterStatusList GameApplication::activeCharacterStatuses() const
{
    if (m_gameState.activeCharacterId.empty())
        return {};

    const auto* character = m_characters.find(m_gameState.activeCharacterId);
    if (!character)
        return {};

    return m_characterStatusCoordinator.collect(*character);
}

void GameApplication::render()
{
    auto* renderer = m_platform.renderer();
    auto* window = m_platform.window();
    if (!renderer || !window)
        return;

    int windowWidth = 0;
    int windowHeight = 0;
    SDL_GetWindowSize(window, &windowWidth, &windowHeight);

    GameScreenLayoutMetrics metrics;
    metrics.windowWidth = windowWidth;
    metrics.windowHeight = windowHeight;
    metrics.sidebarWidth = 200;
    metrics.gameHudHeight = 72;
    metrics.statsHudHeight = 220;
    metrics.buttonsPanelHeight = 112;
    metrics.descriptionPanelHeight = 160;
    metrics.descriptionVisible = true;

    const auto layout = GameScreenLayout::calculate(metrics);

    SDL_SetRenderDrawColor(renderer, 18, 22, 30, 255);
    SDL_RenderClear(renderer);

    const auto fillPanel = [renderer](
        const ScreenRect& rect,
        Uint8 red,
        Uint8 green,
        Uint8 blue)
    {
        if (rect.width <= 0 || rect.height <= 0)
            return;

        const SDL_FRect bounds{
            static_cast<float>(rect.x),
            static_cast<float>(rect.y),
            static_cast<float>(rect.width),
            static_cast<float>(rect.height)
        };

        SDL_SetRenderDrawColor(renderer, red, green, blue, 255);
        SDL_RenderFillRect(renderer, &bounds);
    };

    fillPanel(layout.viewport, 27, 34, 45);

    const auto& locationMedia = m_worldService.currentLocationMedia();
    std::vector<MediaHandle> viewportMedia;
    if (!locationMedia.empty())
        viewportMedia.assign(locationMedia.begin(), locationMedia.end());
    else if (m_viewportMedia)
        viewportMedia.push_back(m_viewportMedia);

    if (!viewportMedia.empty() && layout.viewport.width > 0
        && layout.viewport.height > 0)
    {
        const auto mediaLayout = locationMedia.empty()
            ? LocationMediaLayout::Grid
            : m_worldService.currentLocationMediaLayout();
        std::size_t columns = 1;
        std::size_t rows = 1;
        if (mediaLayout == LocationMediaLayout::Horizontal)
            columns = viewportMedia.size();
        else if (mediaLayout == LocationMediaLayout::Vertical)
            rows = viewportMedia.size();
        else
        {
            while (columns * columns < viewportMedia.size())
                ++columns;
            rows = (viewportMedia.size() + columns - 1) / columns;
        }
        constexpr int cellGap = 8;
        const int totalGapX = static_cast<int>(columns - 1) * cellGap;
        const int totalGapY = static_cast<int>(rows - 1) * cellGap;
        const int cellWidth = std::max(
            1, (layout.viewport.width - totalGapX) / static_cast<int>(columns));
        const int cellHeight = std::max(
            1, (layout.viewport.height - totalGapY) / static_cast<int>(rows));

        for (std::size_t index = 0; index < viewportMedia.size(); ++index)
        {
            const auto handle = viewportMedia[index];
            if (!handle || m_mediaManager.state(handle) != MediaLoadState::Ready)
                continue;

            const auto backendHandle = m_mediaManager.backendHandle(handle);
            auto* texture = m_mediaBackend.texture(backendHandle);
            if (!texture)
                continue;

            float textureWidth = 0.0F;
            float textureHeight = 0.0F;
            if (!SDL_GetTextureSize(texture, &textureWidth, &textureHeight)
                || textureWidth <= 0.0F || textureHeight <= 0.0F)
                continue;

            const auto column = index % columns;
            const auto row = index / columns;
            const ScreenRect cell{
                layout.viewport.x + static_cast<int>(column) * (cellWidth + cellGap),
                layout.viewport.y + static_cast<int>(row) * (cellHeight + cellGap),
                cellWidth,
                cellHeight
            };
            const auto fitted = fitMediaToViewport(cell, textureWidth, textureHeight);
            if (fitted.width <= 0.0F || fitted.height <= 0.0F)
                continue;

            const SDL_FRect destination{
                fitted.x, fitted.y, fitted.width, fitted.height};
            SDL_RenderTexture(renderer, texture, nullptr, &destination);
        }
    }
    fillPanel(layout.descriptionPanel, 35, 42, 54);
    fillPanel(layout.gameHud, 43, 55, 72);
    fillPanel(layout.statsHud, 37, 48, 64);
    fillPanel(layout.buttonsPanel, 43, 55, 72);
    fillPanel(layout.actionsPanel, 31, 41, 56);

    const PresentationTextDrawer drawText =
        [this, renderer](const ScreenRect& bounds, std::string_view text, SDL_Color color, PresentationTextStyle style)
        {
            if (bounds.width <= 0 || bounds.height <= 0 || text.empty())
                return;
            const SDL_FRect textBounds{
                static_cast<float>(bounds.x),
                static_cast<float>(bounds.y),
                static_cast<float>(bounds.width),
                static_cast<float>(bounds.height)
            };
            m_textRenderer.drawWrapped(renderer, text, textBounds, color, style);
        };

    const PresentationTextMeasurer measureText =
        [this](std::string_view text, int maxWidth, PresentationTextStyle style)
        {
            return m_textRenderer.measureWrapped(text, maxWidth, style);
        };

    const auto drawLabel = [&drawText](
        const ScreenRect& rect,
        std::string_view label,
        PresentationTextStyle style = PresentationTextStyle::Bold)
    {
        if (rect.width < 8 || rect.height < 8)
            return;
        drawText(
            {rect.x + 10, rect.y + 8, rect.width - 20, 22},
            label,
            {225, 230, 238, 255},
            style);
    };

    GameHudViewData gameHudData;
    gameHudData.dayNumber = m_gameState.time.dayNumber;
    gameHudData.minuteOfDay = m_gameState.time.minuteOfDay;
    gameHudData.location = m_gameState.world.currentLocationId;
    const auto* currentLocation = m_locationTextCatalog.find(m_gameState.world.currentLocationId);
    if (currentLocation)
        gameHudData.location = currentLocation->displayName;
    GameHud::render(layout.gameHud, gameHudData, drawText);

    StatsHudViewData statsHudData;
    static const StatsHudConfig statsHudConfig;
    statsHudData.primarySectionTitle = statsHudConfig.primarySectionTitle();
    statsHudData.additionalSectionTitle = statsHudConfig.additionalSectionTitle();
    if (!m_gameState.activeCharacterId.empty())
    {
        if (const auto* character = m_gameContext.characters().find(m_gameState.activeCharacterId))
        {
            statsHudData.characterName = character->identity.displayName;

            statsHudData.primaryMetrics = {
                statsHudConfig.primaryMetric("food", character->needs.food),
                statsHudConfig.primaryMetric("water", character->needs.water),
                statsHudConfig.primaryMetric("energy", character->needs.energy),
                statsHudConfig.primaryMetric("health", character->condition.health),
                statsHudConfig.primaryMetric("mood", character->condition.mood)
            };

            std::vector<std::pair<std::string, int>> attributes(
                character->attributes.values.begin(),
                character->attributes.values.end());
            std::sort(
                attributes.begin(),
                attributes.end(),
                [](const auto& lhs, const auto& rhs)
                {
                    return lhs.first < rhs.first;
                });

            for (const auto& [id, value] : attributes)
                statsHudData.additionalMetrics.push_back(
                    statsHudConfig.additionalMetric(id, value));
        }
    }
    StatsHud::render(layout.statsHud, statsHudData, drawText);
    drawLabel(layout.buttonsPanel, "ButtonsPanel");
    drawLabel(layout.actionsPanel, "ActionsPanel");
    if (layout.descriptionPanel.width > 0 && layout.descriptionPanel.height > 0)
        drawLabel(layout.descriptionPanel, "DescriptionPanel");

    const auto presentation = currentScenarioChoice();
    drawText(
        {layout.viewport.x + 14, layout.viewport.y + 12,
         std::max(0, layout.viewport.width - 28), 26},
        "PROVINCE ENGINE",
        {225, 230, 238, 255});

    if (!presentation)
    {
        if (const auto dialogue = currentScenarioText())
        {
            const auto heading = dialogue->kind == ScenarioTextKind::Narration
                ? std::string("Narration")
                : dialogue->speaker;
            const auto progress = std::to_string(dialogue->lineIndex + 1)
                + "/" + std::to_string(dialogue->lineCount);

            drawText(
                {layout.viewport.x + 14, layout.viewport.y + 46,
                 std::max(0, layout.viewport.width - 28), 26},
                heading,
                {225, 230, 238, 255},
                PresentationTextStyle::Bold);
            const int dialogueTextHeight =
                std::max(0, layout.viewport.height - 132);
            const auto measuredDialogue = measureText.measureWrapped(
                dialogue->text,
                std::max(0, layout.viewport.width - 28));
            m_dialogueScrollOffset = VerticalScrollRange::clampOffset(
                m_dialogueScrollOffset, measuredDialogue.height, dialogueTextHeight);
            const SDL_FRect dialogueBounds{
                static_cast<float>(layout.viewport.x + 14),
                static_cast<float>(layout.viewport.y + 74 - m_dialogueScrollOffset),
                static_cast<float>(std::max(0, layout.viewport.width - 28)),
                static_cast<float>(std::max(dialogueTextHeight, measuredDialogue.height))
            };
            const SDL_FRect dialogueClip{
                static_cast<float>(layout.viewport.x + 14),
                static_cast<float>(layout.viewport.y + 74),
                static_cast<float>(std::max(0, layout.viewport.width - 28)),
                static_cast<float>(dialogueTextHeight)
            };
            m_textRenderer.drawWrappedClipped(
                renderer,
                dialogue->text,
                dialogueBounds,
                dialogueClip,
                {225, 230, 238, 255});
            drawText(
                {layout.viewport.x + 14, layout.viewport.bottom() - 54,
                 std::max(0, layout.viewport.width - 28), 22},
                progress + "    Press ENTER to continue.",
                {185, 195, 208, 255},
                PresentationTextStyle::Italic);
        }
        else
        {
            drawText(
                {layout.viewport.x + 14, layout.viewport.y + 48,
                 std::max(0, layout.viewport.width - 28), 26},
                "Waiting for scenario...",
                {225, 230, 238, 255});
        }
    }
    else
    {
        synchronizeChoiceSelection(*presentation);
        const auto heading = "Choice: " + presentation->choiceSetId;
        drawText(
            {layout.viewport.x + 14, layout.viewport.y + 46,
             std::max(0, layout.viewport.width - 28), 26},
            heading,
            {225, 230, 238, 255},
            PresentationTextStyle::Bold);

        const int contentX = layout.viewport.x + 14;
        const int contentWidth = std::max(0, layout.viewport.width - 28);
        const int contentBottom = layout.viewport.bottom() - 10;
        int optionY = layout.viewport.y + 80;

        if (!presentation->prompt.empty())
        {
            const auto measured = measureText.measureWrapped(
                presentation->prompt, contentWidth, PresentationTextStyle::Medium);
            const int naturalHeight = std::max(28, measured.height + 8);
            const int availableHeight = std::max(0, contentBottom - optionY);
            const int promptHeight = std::min(naturalHeight, availableHeight);
            drawText(
                {contentX, optionY, contentWidth, promptHeight},
                presentation->prompt,
                {225, 230, 238, 255},
                PresentationTextStyle::Medium);
            optionY += promptHeight + 10;
        }

        if (presentation->options.empty())
        {
            if (optionY + 28 <= contentBottom)
            {
                drawText(
                    {contentX, optionY, contentWidth, 28},
                    "No options are currently available.",
                    {225, 230, 238, 255});
            }
        }
        else
        {
            for (std::size_t i = 0; i < presentation->options.size(); ++i)
            {
                const auto style = i == m_selectedChoiceIndex
                    ? PresentationTextStyle::Bold
                    : PresentationTextStyle::Regular;
                const auto line = std::to_string(i + 1) + ". "
                    + presentation->options[i].text;
                const auto measured = measureText.measureWrapped(
                    line, contentWidth, style);
                const int rowHeight = std::max(28, measured.height + 8);
                if (optionY + rowHeight > contentBottom)
                    break;

                if (i == m_selectedChoiceIndex)
                {
                    const SDL_FRect highlight{
                        static_cast<float>(layout.viewport.x + 8),
                        static_cast<float>(optionY - 2),
                        static_cast<float>(std::max(0, layout.viewport.width - 16)),
                        static_cast<float>(rowHeight)
                    };
                    SDL_SetRenderDrawColor(renderer, 48, 66, 92, 255);
                    SDL_RenderFillRect(renderer, &highlight);
                }

                drawText(
                    {contentX, optionY, contentWidth, rowHeight},
                    line,
                    i == m_selectedChoiceIndex
                        ? SDL_Color{255, 255, 255, 255}
                        : SDL_Color{185, 195, 208, 255},
                    style);
                optionY += rowHeight + 4;
            }
        }
    }

    if (layout.descriptionPanel.width > 0 && layout.descriptionPanel.height > 0)
    {
        const auto* location = m_locationTextCatalog.find(m_gameState.world.currentLocationId);
        const std::string& locationDescription = location
            ? location->description : m_choiceStatusMessage;
        const auto& panelText = !m_descriptionText.empty()
            ? m_descriptionText
            : (!locationDescription.empty() ? locationDescription : m_choiceStatusMessage);
        if (m_descriptionScrollContent != panelText)
        {
            m_descriptionScrollContent = panelText;
            m_descriptionScrollOffset = 0;
        }

        const int textWidth = std::max(0, layout.descriptionPanel.width - 20);
        const int textHeight = std::max(0, layout.descriptionPanel.height - 44);
        const auto measured = measureText.measureWrapped(panelText, textWidth);
        m_descriptionScrollOffset = VerticalScrollRange::clampOffset(
            m_descriptionScrollOffset, measured.height, textHeight);
        const SDL_FRect textBounds{
            static_cast<float>(layout.descriptionPanel.x + 10),
            static_cast<float>(layout.descriptionPanel.y + 32 - m_descriptionScrollOffset),
            static_cast<float>(textWidth),
            static_cast<float>(std::max(textHeight, measured.height))
        };
        const SDL_FRect clipBounds{
            static_cast<float>(layout.descriptionPanel.x + 10),
            static_cast<float>(layout.descriptionPanel.y + 32),
            static_cast<float>(textWidth),
            static_cast<float>(textHeight)
        };
        m_textRenderer.drawWrappedClipped(
            renderer, panelText, textBounds, clipBounds,
            {180, 205, 230, 255});
    }

    const auto statusItems = CharacterStatusOverlay::buildItems(
        activeCharacterStatuses());
    const auto hoveredStatus = CharacterStatusOverlay::hitTest(
        layout.viewport,
        statusItems,
        m_mouseX,
        m_mouseY,
        m_characterStatusOverlayVisible);
    CharacterStatusOverlay::render(
        renderer,
        layout.viewport,
        statusItems,
        m_characterStatusOverlayVisible,
        hoveredStatus,
        [this](std::string_view iconId)
        {
            return m_textureCatalog.find(iconId);
        },
        [this, renderer](const ScreenRect& bounds, std::string_view text)
        {
            const SDL_FRect textRect{
                static_cast<float>(bounds.x),
                static_cast<float>(bounds.y),
                static_cast<float>(bounds.width),
                static_cast<float>(bounds.height)
            };
            m_textRenderer.drawWrapped(renderer, text, textRect);
        });

    SDL_RenderPresent(renderer);
}

void GameApplication::shutdown()
{
    if (m_shutdown)
        return;

    m_gameLoop.stop();

    // Locations release their own references before the shared manager is cleared.
    m_worldService.shutdown();

    if (m_viewportMedia)
        m_mediaManager.release(m_viewportMedia);
    m_viewportMedia = {};

    // Also releases resources acquired by clients that did not release explicitly.
    m_mediaManager.clear();
    m_mediaBackend.clear();

    m_textRenderer.shutdown();
    m_textureCatalog.clear();
    m_platform.shutdown();
    m_shutdown = true;
}
