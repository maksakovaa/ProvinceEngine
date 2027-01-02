#pragma once

#include "../Engine/Core/GameLoop/GameLoop.h"
#include "../Engine/Core/GameState/GameState.h"
#include "../Engine/Gameplay/Characters/CharacterRepository.h"
#include "../Engine/Gameplay/Characters/CharacterRelationshipsRepository.h"
#include "../Engine/Gameplay/Characters/CharacterCoordinator.h"
#include "../Engine/Gameplay/Characters/CharacterRelationshipsSystem.h"
#include "../Engine/Gameplay/Characters/CharacterNeedsSystem.h"
#include "../Engine/Gameplay/Characters/CharacterStatusCoordinator.h"
#include "../Engine/Gameplay/Characters/NeedsTimeProcessor.h"
#include "../Engine/Gameplay/Characters/ProvinceNeedsRules.h"
#include "../Engine/Gameplay/Characters/ProvinceRestSystem.h"
#include "../Engine/Gameplay/Context/GameContext.h"
#include "../Engine/Gameplay/Events/EventManager.h"
#include "../Engine/Gameplay/Events/EventRegistry.h"
#include "../Engine/Gameplay/Events/EventTextCatalog.h"
#include "../Engine/Gameplay/Services/GameServiceManager.h"
#include "../Engine/Gameplay/Services/GameServiceRegistry.h"
#include "../Engine/Gameplay/Services/GameServiceTextCatalog.h"
#include "../Engine/Gameplay/Actions/PlayerAction.h"
#include "../Engine/Gameplay/Actions/ChoiceRegistry.h"
#include "../Engine/Gameplay/Actions/ChoiceAvailabilityService.h"
#include "../Engine/Gameplay/Actions/GameContextChoiceConditionValueProvider.h"
#include "../Engine/Gameplay/Scenarios/ScenarioExecutionCoordinator.h"
#include "../Engine/Gameplay/Scenarios/ScenarioWaitState.h"
#include "../Engine/Gameplay/Scenarios/ScenarioExecutionTrace.h"
#include "../Engine/Gameplay/Scenarios/ScenarioRegistry.h"
#include "../Engine/Gameplay/Scenarios/ScenarioGraphAnalyzer.h"
#include "../Engine/Gameplay/Scenarios/ScenarioCoverageAnalyzer.h"
#include "../Engine/Gameplay/Scenarios/ScenarioTestReadinessAnalyzer.h"
#include "../Engine/Gameplay/Scenarios/ScenarioValidationRunner.h"
#include "../Engine/Gameplay/Scenarios/ScenarioValidationSuiteReport.h"
#include "../Engine/Gameplay/Scenarios/ScenarioValidationHistory.h"
#include "../Engine/Gameplay/Scenarios/ScenarioValidationHistoryFileStorage.h"
#include "../Engine/Gameplay/Scenarios/ScenarioValidationCiSummaryFileStorage.h"
#include "../Engine/Gameplay/Scenarios/ScenarioValidationCiSummary.h"
#include "../Engine/Gameplay/Scenarios/ScenarioCoverageReportFileStorage.h"
#include "../Engine/Gameplay/Scenarios/ScenarioValidationSuiteReportFileStorage.h"
#include "../Engine/Gameplay/Scenarios/ScenarioValidationRegressionReportFileStorage.h"
#include "../Engine/Gameplay/Time/GameTimeCoordinator.h"
#include "../Engine/Gameplay/Time/TimeSystem.h"
#include "../Engine/Gameplay/World/WorldService.h"
#include "../Engine/Gameplay/World/LocationTextCatalog.h"
#include "../Engine/Gameplay/World/LocationRegistry.h"
#include "../Engine/Persistence/SaveManager.h"
#include "../Engine/Persistence/SaveDocumentCodec.h"
#include "../Engine/Persistence/SaveFileStorage.h"
#include "../Engine/Persistence/SaveSystem.h"
#include "../Engine/Persistence/SaveSlotManager.h"
#include "../Engine/Persistence/SaveSlotSortOrder.h"
#include "../Engine/Platform/SDL/SdlApplication.h"
#include "../Engine/Platform/SDL/SdlTextureCatalog.h"
#include "../Engine/Platform/SDL/SdlTextRenderer.h"
#include "../Engine/Platform/SDL/SdlMediaBackend.h"
#include "../Engine/Resources/Media/MediaCatalog.h"
#include "../Engine/Resources/Media/MediaManager.h"
#include "../Engine/Presentation/Overlay/CharacterStatusOverlay.h"
#include "../Engine/Presentation/Layout/GameScreenLayout.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

enum class ScenarioStartStatus
{
    Started,
    InvalidRequest,
    ScenarioNotFound,
    FragmentFactoryNotFound,
    ScenarioContentNotReady,
    InstanceAlreadyExists
};

struct ScenarioStartResult
{
    ScenarioStartStatus status = ScenarioStartStatus::InvalidRequest;
    std::string instanceId;

    bool succeeded() const noexcept
    {
        return status == ScenarioStartStatus::Started;
    }
};


enum class ScenarioValidationCiRunStatus
{
    Completed,
    InvalidRequest,
    BaselineLoadFailed,
    HistoryLoadFailed,
    HistoryUpdateFailed,
    HistoryWriteFailed,
    SummaryWriteFailed
};

struct ScenarioValidationCiRunResult
{
    ScenarioValidationCiRunStatus status = ScenarioValidationCiRunStatus::InvalidRequest;
    ScenarioValidationSuiteReport validation;
    ScenarioValidationRegressionReport regression;
    ScenarioValidationCiSummary summary;
    ScenarioValidationHistoryFileResult historyFile;
    ScenarioValidationCiSummaryFileResult summaryFile;
    std::string message;

    bool completed() const noexcept
    {
        return status == ScenarioValidationCiRunStatus::Completed;
    }

    bool ciPassed() const noexcept
    {
        return completed() && summary.status == ScenarioValidationCiStatus::Passed;
    }
};

struct ScenarioTextPresentation
{
    std::string instanceId;
    ScenarioTextKind kind = ScenarioTextKind::Narration;
    std::string speaker;
    std::string text;
    std::size_t lineIndex = 0;
    std::size_t lineCount = 0;
};

struct ScenarioChoicePresentation
{
    std::string instanceId;
    std::string scenarioId;
    std::string choiceSetId;
    std::string resumePointId;
    std::string prompt;
    std::vector<ChoiceOption> options;
};

struct GameServicePresentation
{
    std::string id;
    std::string displayName;
    std::string description;
};

class GameApplication
{
public:
    explicit GameApplication(std::filesystem::path saveDirectory);
    ~GameApplication();

    // Initializes persistence without creating an SDL window.
    bool initializePersistence();

    bool initialize();
    bool initializeScenarioContent();

    // Configure before initialize(); JSON metadata and C++ factories are staged
    // and committed together only when every declared fragment is bound.
    using ScenarioFactoryRegistrar = std::function<void(ScenarioRegistry&)>;
    bool configureScenarioContent(
        std::filesystem::path definitionFile,
        ScenarioFactoryRegistrar registerFactories);

    GameContext& context() noexcept { return m_gameContext; }
    // Register C++ Location instances before initialize().
    LocationRegistry& locations() noexcept { return m_locationRegistry; }
    EventRegistry& events() noexcept { return m_eventRegistry; }
    GameServiceRegistry& services() noexcept { return m_gameServiceRegistry; }
    GameServiceExecutionStatus executeGameService(std::string_view serviceId);
    const EventText* eventText(std::string_view eventId) const;
    const GameServiceText* gameServiceText(std::string_view serviceId) const;
    std::vector<GameServicePresentation> availableGameServices() const;
    EventExecutionStatus executeEvent(std::string_view eventId);

    // Selects the character whose current values are shown in StatsHud.
    // An empty ID clears the selection; unknown IDs are rejected.
    bool setActiveCharacterId(std::string_view characterId);

    // Returns derived statuses for the currently selected character.
    CharacterStatusList activeCharacterStatuses() const;

    void setCharacterStatusOverlayVisible(bool visible) noexcept
    {
        m_characterStatusOverlayVisible = visible;
    }
    bool characterStatusOverlayVisible() const noexcept
    {
        return m_characterStatusOverlayVisible;
    }

    // Sets the text shown in the bottom-left DescriptionPanel.
    // Replacing its content resets the panel's independent scroll position.
    void setDescriptionText(std::string text);

    // Requests an image by logical ID; callers never provide physical paths.
    MediaHandle requestImage(std::string_view mediaId);
    // Transfers one acquired reference to the application; the previous image is released.
    void setViewportMedia(MediaHandle handle) noexcept;

    // Scenario definitions and fragment factories are registered during game setup.
    ChoiceRegistry& choiceRegistry() noexcept { return m_choiceRegistry; }
    const ChoiceRegistry& choiceRegistry() const noexcept { return m_choiceRegistry; }

    // The evaluator is shared-owned by the application. Passing nullptr restores
    // the built-in read-only GameContext-backed evaluator.
    void setChoiceAvailabilityEvaluator(
        std::shared_ptr<const IChoiceAvailabilityEvaluator> evaluator);

    ChoiceAvailabilityResult availableChoiceOptions(
        std::string_view instanceId,
        std::string_view choiceSetId) const;
    std::optional<ScenarioChoicePresentation> currentScenarioChoice() const;
    std::optional<ScenarioTextPresentation> currentScenarioText() const;
    PlayerActionResult dispatchPlayerAction(const PlayerAction& action);

    ScenarioRegistry& scenarioRegistry() noexcept { return m_scenarioRegistry; }
    const ScenarioRegistry& scenarioRegistry() const noexcept { return m_scenarioRegistry; }
    const std::vector<ScenarioGraphAnalysis>& scenarioGraphDiagnostics() const noexcept
    {
        return m_scenarioGraphDiagnostics;
    }
    // Test signal bindings are diagnostic configuration; they never affect runtime execution.
    bool configureScenarioTestSignals(
        std::string_view scenarioId,
        std::uint32_t scenarioVersion,
        std::vector<ScenarioTransitionSignal> signals);
    std::vector<ScenarioTestReadinessReport> scenarioTestReadinessReports(
        std::size_t maxPathsPerScenario = 256) const;
    // Runs generated validation paths against isolated snapshots of current state.
    ScenarioValidationSuiteReport validateRegisteredScenarios(
        std::size_t instructionBudgetPerEntry = 256,
        std::size_t maxPathsPerScenario = 256,
        bool requireCompleteCoverage = false) const;

    const ScenarioExecutionTrace& scenarioExecutionTrace() const noexcept
    {
        return m_scenarioExecutionTrace;
    }
    void clearScenarioExecutionTrace() noexcept
    {
        m_scenarioExecutionTrace.clear();
    }
    const std::vector<ScenarioCoverageReport>& scenarioCoverageReports() const
    {
        m_scenarioCoverageReports = ScenarioCoverageAnalyzer{}.analyzeAll(
            m_scenarioRegistry, m_scenarioExecutionTrace);
        return m_scenarioCoverageReports;
    }

    // Exports a fresh snapshot of the current trace; this is diagnostic data,
    // independent from the game's save files and slots.
    ScenarioCoverageFileResult exportScenarioCoverageReport(
        const std::filesystem::path& path) const;

    // Exports the result of an offline validation run, independently of live state.
    ScenarioValidationSuiteFileResult exportScenarioValidationSuiteReport(
        const std::filesystem::path& path,
        std::size_t instructionBudgetPerEntry = 256,
        std::size_t maxPathsPerScenario = 256,
        bool requireCompleteCoverage = false) const;

    ScenarioValidationSuiteFileResult loadScenarioValidationSuiteReport(
        const std::filesystem::path& path,
        ScenarioValidationSuiteReport& output) const;

    // Exports a fresh validation run combined with the latest persisted CI history.
    ScenarioValidationCiSummaryFileResult exportScenarioValidationCiSummary(
        const std::filesystem::path& path,
        std::size_t instructionBudgetPerEntry = 256,
        std::size_t maxPathsPerScenario = 256,
        bool requireCompleteCoverage = false) const;

    ScenarioValidationRegressionFileResult exportScenarioValidationRegressionAgainstBaseline(
        const std::filesystem::path& regressionPath,
        const std::filesystem::path& baselinePath,
        std::size_t instructionBudgetPerEntry = 256,
        std::size_t maxPathsPerScenario = 256,
        bool requireCompleteCoverage = false) const;

    bool recordScenarioValidationRegressionRevision(
        std::string revision,
        const ScenarioValidationSuiteReport& baseline,
        const ScenarioValidationSuiteReport& current);

    bool updateScenarioValidationHistoryForRevision(
        std::string revision,
        const std::filesystem::path& baselineReportPath,
        const std::filesystem::path& historyPath,
        std::size_t instructionBudgetPerEntry = 256,
        std::size_t maxPathsPerScenario = 256,
        bool requireCompleteCoverage = false);

    // Runs validation once, updates persistent regression history, and writes
    // the final CI summary. Operation completion is distinct from CI pass/fail.
    ScenarioValidationCiRunResult runScenarioValidationCi(
        std::string revision,
        const std::filesystem::path& baselineReportPath,
        const std::filesystem::path& historyPath,
        const std::filesystem::path& summaryPath,
        std::size_t instructionBudgetPerEntry = 256,
        std::size_t maxPathsPerScenario = 256,
        bool requireCompleteCoverage = false);

    ScenarioValidationHistoryFileResult saveScenarioValidationHistory(
        const std::filesystem::path& path) const;
    ScenarioValidationHistoryFileResult loadScenarioValidationHistory(
        const std::filesystem::path& path);

    const ScenarioValidationHistory& scenarioValidationHistory() const noexcept
    {
        return m_scenarioValidationHistory;
    }

    ScenarioValidationRegressionReport compareScenarioValidationReports(
        const ScenarioValidationSuiteReport& baseline,
        const ScenarioValidationSuiteReport& current) const;

    ScenarioValidationRegressionFileResult exportScenarioValidationRegressionReport(
        const std::filesystem::path& path,
        const ScenarioValidationSuiteReport& baseline,
        const ScenarioValidationSuiteReport& current) const;

    ScenarioStartResult startScenario(
        std::string instanceId,
        std::string scenarioId,
        std::uint32_t scenarioVersion,
        std::string fragmentId,
        VariableStore arguments = {});

    // Gameplay/system events are queued until the next scenario execution cycle.
    bool queueScenarioEvent(std::string eventId);

    // Presentation submits player intent here; Gameplay validates the target wait.
    bool submitScenarioChoice(
        std::string instanceId,
        std::string choiceSetId,
        std::string optionId);

    // Processes queued signals and work. Deferred requests and runnable
    // instances are retained by GameApplication for subsequent frames.
    ScenarioExecutionResult processScenarios(
        const ScenarioExecutionInput& input = {},
        std::size_t dispatchBudget = 64,
        std::size_t instructionBudget = 256);
    void run();
    void shutdown();

    SaveOperationResult saveGame(const std::filesystem::path& path);
    SaveOperationResult loadGame(const std::filesystem::path& path);

    SaveOperationResult createSaveSlot(
        std::string_view slotId,
        std::string_view title);
    SaveOperationResult saveSlot(std::string_view slotId);
    SaveOperationResult loadSlot(std::string_view slotId);
    bool saveSlotExists(std::string_view slotId) const;
    SaveOperationResult getSaveSlotInfo(
        std::string_view slotId,
        SaveSlotInfo& info) const;
    SaveSlotListResult listSaveSlots(
        SaveSlotSortOrder order = SaveSlotSortOrder::NewestFirst) const;
    SaveOperationResult removeSaveSlot(std::string_view slotId);
    SaveOperationResult renameSaveSlot(
        std::string_view slotId,
        std::string_view newTitle);

private:
    bool configurePersistence();
    void processEvents();
    void update(double deltaTime);
    void render();
    void resetScenarioDispatchStateAfterLoad();
    void handleChoiceKey(SDL_Keycode key);
    ScreenRect viewportBounds() const;
    ScreenRect descriptionPanelBounds() const;
    void scrollDialogueBy(int deltaPixels);
    void scrollDescriptionBy(int deltaPixels);
    void synchronizeChoiceSelection(const ScenarioChoicePresentation& presentation);
    void synchronizeLocationDescription();

    SdlApplication m_platform;
    SdlTextureCatalog m_textureCatalog;
    SdlTextRenderer m_textRenderer;
    MediaCatalog m_mediaCatalog;
    SdlMediaBackend m_mediaBackend;
    MediaManager m_mediaManager;
    MediaHandle m_viewportMedia;
    GameLoop m_gameLoop;

    GameState m_gameState;
    LocationRegistry m_locationRegistry;
    WorldService m_worldService;
    LocationTextCatalog m_locationTextCatalog;
    TimeSystem m_timeSystem;
    ProvinceNeedsRules m_provinceNeedsRules;
    NeedsTimeProcessor m_needsTimeProcessor;
    CharacterRepository m_characters;
    CharacterStatusProvider m_characterStatusProvider;
    CharacterClothingStatusProvider m_characterClothingStatusProvider;
    CharacterStatusCoordinator m_characterStatusCoordinator;
    GameTimeCoordinator m_gameTime;
    ProvinceRestSystem m_characterRestSystem;
    CharacterRelationshipsRepository m_characterRelationships;
    CharacterCoordinator m_characterCoordinator;
    CharacterNeedsSystem m_characterNeedsSystem;
    CharacterRelationshipsSystem m_characterRelationshipsSystem;
    GameContext m_gameContext;
    GameContextChoiceConditionValueProvider m_choiceConditionValues;
    std::shared_ptr<const IChoiceAvailabilityEvaluator> m_choiceAvailabilityEvaluator;

    EventRegistry m_eventRegistry;
    EventManager m_eventManager;
    GameServiceRegistry m_gameServiceRegistry;
    GameServiceManager m_gameServiceManager;
    GameServiceTextCatalog m_gameServiceTextCatalog;
    EventTextCatalog m_eventTextCatalog;
    ChoiceRegistry m_choiceRegistry;
    ChoiceAvailabilityService m_choiceAvailabilityService;
    ScenarioRegistry m_scenarioRegistry;
    ScenarioValidationHistory m_scenarioValidationHistory;
    std::vector<ScenarioGraphAnalysis> m_scenarioGraphDiagnostics;
    std::map<std::pair<std::string, std::uint32_t>,
             std::vector<ScenarioTransitionSignal>> m_scenarioTestSignals;
    ScenarioExecutionTrace m_scenarioExecutionTrace;
    mutable std::vector<ScenarioCoverageReport> m_scenarioCoverageReports;
    std::filesystem::path m_scenarioDefinitionFile;
    ScenarioFactoryRegistrar m_registerScenarioFactories;
    bool m_scenarioContentConfigured = false;
    bool m_scenarioContentReady = false;
    ScenarioExecutionCoordinator m_scenarioExecution;
    std::vector<ScenarioChoiceSelection> m_pendingScenarioChoices;
    std::vector<std::string> m_pendingScenarioContinues;
    std::vector<std::string> m_pendingScenarioEvents;
    std::vector<ScenarioResumeRequest> m_deferredScenarioResumeRequests;
    std::vector<std::string> m_pendingScenarioRunnableInstanceIds;
    std::vector<std::string> m_deferredScenarioRunnableInstanceIds;
    std::string m_choiceSelectionInstanceId;
    std::string m_choiceSelectionSetId;
    std::string m_choiceSelectionResumePointId;
    std::size_t m_selectedChoiceIndex = 0;
    bool m_choiceInputPending = false;
    std::string m_choiceInputPendingInstanceId;
    std::string m_choiceInputPendingSetId;
    std::string m_choiceInputPendingResumePointId;
    std::string m_choiceStatusMessage;
    bool m_characterStatusOverlayVisible = true;
    int m_mouseX = -1;
    int m_mouseY = -1;
    int m_dialogueScrollOffset = 0;
    std::string m_dialogueScrollInstanceId;
    std::size_t m_dialogueScrollLineIndex = 0;
    std::string m_descriptionText;
    std::string m_descriptionLocationId;
    std::string m_descriptionScrollContent;
    int m_descriptionScrollOffset = 0;

    SaveManager m_saveManager;
    SaveDocumentCodec m_saveCodec;
    SaveFileStorage m_saveStorage;
    SaveSystem m_saveSystem;
    std::filesystem::path m_saveDirectory;
    SaveSlotManager m_saveSlots;
    bool m_persistenceReady = false;
    bool m_shutdown = false;
};
