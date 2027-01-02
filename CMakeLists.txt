cmake_minimum_required(VERSION 3.25)

project(ProvinceEngine
    VERSION 0.1.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SDL3 CONFIG REQUIRED)
find_package(SDL3_image CONFIG REQUIRED)
find_package(SDL3_ttf CONFIG REQUIRED)
find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavformat libavcodec libavutil libswscale)

include(FetchContent)

# Save data is represented by nlohmann::json. Keep the dependency pinned
# so builds use a reproducible JSON implementation.
set(JSON_BuildTests OFF CACHE INTERNAL "")
set(JSON_Install OFF CACHE INTERNAL "")

FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(nlohmann_json)

include(CTest)

add_executable(ProvinceEngine
    Engine/Core/GameLoop/GameLoop.cpp
    Engine/Gameplay/Scenarios/ScenarioRuntime.cpp
    Engine/Gameplay/Scenarios/ScenarioRunner.cpp
    Engine/Gameplay/Scenarios/ScenarioRegistry.cpp
    Engine/Gameplay/Scenarios/ScenarioDefinitionJsonLoader.cpp
    Engine/Gameplay/Scenarios/ScenarioGraphAnalyzer.cpp
    Engine/Gameplay/Scenarios/ScenarioTraceAnalyzer.cpp
    Engine/Gameplay/Scenarios/ScenarioValidationRunner.cpp
    Engine/Gameplay/Scenarios/ScenarioGraphPathGenerator.cpp
    Engine/Gameplay/Scenarios/ScenarioTestReadinessAnalyzer.cpp
    Engine/Gameplay/Scenarios/ScenarioCoverageAnalyzer.cpp
    Engine/Gameplay/Scenarios/ScenarioCoverageJsonExporter.cpp
    Engine/Gameplay/Scenarios/ScenarioCoverageReportFileStorage.cpp
    Engine/Gameplay/Scenarios/ScenarioValidationSuiteJsonExporter.cpp
    Engine/Gameplay/Scenarios/ScenarioValidationSuiteJsonLoader.cpp
    Engine/Gameplay/Scenarios/ScenarioValidationSuiteReportFileStorage.cpp
    Engine/Gameplay/Scenarios/ScenarioValidationRegressionAnalyzer.cpp
    Engine/Gameplay/Scenarios/ScenarioValidationRegressionJsonExporter.cpp
    Engine/Gameplay/Scenarios/ScenarioValidationRegressionReportFileStorage.cpp
    Engine/Gameplay/Scenarios/ScenarioValidationHistory.cpp
    Engine/Gameplay/Scenarios/ScenarioValidationHistoryJsonExporter.cpp
    Engine/Gameplay/Scenarios/ScenarioValidationHistoryJsonLoader.cpp
    Engine/Gameplay/Scenarios/ScenarioValidationHistoryFileStorage.cpp
    Engine/Gameplay/Scenarios/ScenarioValidationCiSummary.cpp
    Engine/Gameplay/Scenarios/ScenarioValidationCiSummaryJsonExporter.cpp
    Engine/Gameplay/Scenarios/ScenarioValidationCiSummaryFileStorage.cpp
    Engine/Gameplay/Scenarios/ScenarioScheduler.cpp
    Engine/Gameplay/Scenarios/ScenarioWaitResolver.cpp
    Engine/Gameplay/Scenarios/ScenarioWakeupCoordinator.cpp
    Engine/Gameplay/Scenarios/ScenarioExecutionCoordinator.cpp
    Engine/Gameplay/Actions/ChoiceRegistry.cpp
    Engine/Gameplay/Actions/ChoiceSetJsonLoader.cpp
    Engine/Gameplay/Actions/ChoiceAvailabilityService.cpp
    Engine/Gameplay/Actions/ChoiceCondition.cpp
    Engine/Gameplay/Actions/ChoiceConditionEvaluator.cpp
    Engine/Gameplay/Actions/GameContextChoiceConditionValueProvider.cpp
    Engine/Gameplay/Characters/CharacterRepository.cpp
    Engine/Gameplay/Characters/CharacterRelationshipsRepository.cpp
    Engine/Gameplay/Characters/CharacterCoordinator.cpp
    Engine/Gameplay/Characters/CharacterRelationshipsSystem.cpp
    Engine/Gameplay/Characters/CharacterStateIntegrityValidator.cpp
    Engine/Persistence/GameState/GameStateIntegrityValidator.cpp
    Engine/Persistence/SaveManager.cpp
    Engine/Persistence/SaveDocumentMigrationRegistry.cpp
    Engine/Persistence/SaveDocumentCodec.cpp
    Engine/Persistence/SaveFileStorage.cpp
    Engine/Persistence/SaveSystem.cpp
    Engine/Persistence/SaveSlotManager.cpp
    Engine/Persistence/WorldSaveSerializer.cpp
    Engine/Persistence/TimeSaveSerializer.cpp
    Engine/Persistence/CharactersSaveSerializer.cpp
    Engine/Persistence/CharacterRelationshipsSaveSerializer.cpp
    Engine/Persistence/ScenarioSaveSerializer.cpp
    Engine/Gameplay/Characters/CharacterNeedsSystem.cpp
    Engine/Gameplay/Characters/CharacterStatusProvider.cpp
    Engine/Gameplay/Characters/CharacterStatusContentLoader.cpp
    Engine/Gameplay/Characters/CharacterClothingStatusProvider.cpp
    Engine/Gameplay/Characters/CharacterStatusCoordinator.cpp
    Engine/Gameplay/Characters/NeedsTimeProcessor.cpp
    Engine/Gameplay/Characters/ProvinceNeedsRules.cpp
    Engine/Gameplay/Characters/ProvinceRestSystem.cpp
    Engine/Gameplay/Time/GameTimeCoordinator.cpp
    Engine/Gameplay/World/WorldService.cpp
    Engine/Gameplay/Events/EventRegistry.cpp
    Engine/Gameplay/Events/EventManager.cpp
    Engine/Gameplay/Events/EventTextCatalog.cpp
    Engine/Gameplay/Services/GameServiceRegistry.cpp
    Engine/Gameplay/Services/GameServiceManager.cpp
    Engine/Gameplay/Services/GameServiceTextCatalog.cpp
    Engine/Gameplay/World/Location.cpp
    Engine/Gameplay/World/LocationRegistry.cpp
    Engine/Gameplay/World/LocationTextCatalog.cpp
    Engine/Resources/Media/MediaCatalog.cpp
    Engine/Resources/Media/MediaManager.cpp
    Engine/Gameplay/Time/TimeSystem.cpp
    Game/main.cpp
    Game/GameApplication.cpp
    Game/Scenarios/IntroScenario.cpp

    Engine/Platform/SDL/SdlApplication.cpp
    Engine/Platform/SDL/SdlTextureCatalog.cpp
    Engine/Platform/SDL/SdlMediaBackend.cpp
    Engine/Platform/SDL/SdlVideoDecoder.cpp
    Engine/Platform/SDL/SdlTextRenderer.cpp
)

# Ship the game's UI font with the build so runtime rendering does not
# depend on fonts installed by the operating system.
set(PROVINCE_UI_FONT_DIRECTORY
    "${CMAKE_CURRENT_SOURCE_DIR}/lorenzo-sans"
)
set(PROVINCE_UI_FONT_FILE
    "${CMAKE_CURRENT_BINARY_DIR}/lorenzo-sans/Lorenzo Sans Regular.ttf"
)
set(PROVINCE_UI_FONT_FILES
    "Lorenzo Sans Regular.ttf"
    "Lorenzo Sans Medium.ttf"
    "Lorenzo Sans Bold.ttf"
    "Lorenzo Sans Italic.ttf"
    "Lorenzo Sans Medium Italic.ttf"
    "Lorenzo Sans Bold Italic.ttf"
)
foreach(font_file IN LISTS PROVINCE_UI_FONT_FILES)
    if(NOT EXISTS "${PROVINCE_UI_FONT_DIRECTORY}/${font_file}")
        message(FATAL_ERROR
            "Required UI font is missing: ${PROVINCE_UI_FONT_DIRECTORY}/${font_file}"
        )
    endif()
endforeach()
file(COPY "${PROVINCE_UI_FONT_DIRECTORY}"
    DESTINATION "${CMAKE_CURRENT_BINARY_DIR}"
)

target_compile_definitions(ProvinceEngine
    PRIVATE
        PROVINCE_GAME_VERSION="${PROJECT_VERSION}"
        PROVINCE_SCENARIO_DEFINITION_FILE="${CMAKE_CURRENT_SOURCE_DIR}/Game/Content/Scenarios/scenarios.json"
        PROVINCE_LOCATION_DEFINITION_FILE="${CMAKE_CURRENT_SOURCE_DIR}/Game/Content/World/locations.json"
        PROVINCE_EVENT_DEFINITION_FILE="${CMAKE_CURRENT_SOURCE_DIR}/Game/Content/Events/events.json"
            PROVINCE_GAME_SERVICE_DEFINITION_FILE="${CMAKE_CURRENT_SOURCE_DIR}/Game/Content/Services/services.json"
        PROVINCE_CHARACTER_STATUS_DEFINITION_FILE="${CMAKE_CURRENT_SOURCE_DIR}/Game/Content/Characters/character_statuses.json"
        PROVINCE_CHARACTER_STATUS_ICON_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/Game/Content/Images/CharacterStatuses"
        PROVINCE_MEDIA_DEFINITION_FILE="${CMAKE_CURRENT_SOURCE_DIR}/Game/Content/Media/media.json"
        PROVINCE_MEDIA_ASSET_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/Game/Content"
        PROVINCE_UI_FONT_FILE="${PROVINCE_UI_FONT_FILE}"
)

target_include_directories(ProvinceEngine
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(ProvinceEngine
    PRIVATE
        SDL3::SDL3
        SDL3_image::SDL3_image
        SDL3_ttf::SDL3_ttf
        PkgConfig::FFMPEG
        Threads::Threads
        nlohmann_json::nlohmann_json
)

if(BUILD_TESTING)
    add_executable(ProvinceEngineMediaCatalogTests
        Tests/Resources/MediaCatalogTests.cpp
        Engine/Resources/Media/MediaCatalog.cpp
    )

    add_executable(ProvinceEngineMediaManagerTests
        Tests/Resources/MediaManagerTests.cpp
        Engine/Resources/Media/MediaCatalog.cpp
        Engine/Resources/Media/MediaManager.cpp
    )

    target_include_directories(ProvinceEngineMediaManagerTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineMediaManagerTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineMediaManagerTests
        COMMAND ProvinceEngineMediaManagerTests
    )

    target_include_directories(ProvinceEngineMediaCatalogTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineMediaCatalogTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineMediaCatalogTests
        COMMAND ProvinceEngineMediaCatalogTests
    )

    add_executable(ProvinceEngineLocationTextCatalogTests
        Tests/Gameplay/World/LocationTextCatalogTests.cpp
        Engine/Gameplay/World/Location.cpp
        Engine/Gameplay/World/LocationRegistry.cpp
        Engine/Gameplay/World/LocationTextCatalog.cpp
        Engine/Gameplay/World/WorldService.cpp
    )

    target_include_directories(ProvinceEngineLocationTextCatalogTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineLocationTextCatalogTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineLocationTextCatalogTests
        COMMAND ProvinceEngineLocationTextCatalogTests
    )

    add_executable(ProvinceEngineGameServiceRegistryTests
        Tests/Gameplay/Services/GameServiceRegistryTests.cpp
        Engine/Gameplay/Services/GameServiceRegistry.cpp
    )

    target_include_directories(ProvinceEngineGameServiceRegistryTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineGameServiceRegistryTests
        COMMAND ProvinceEngineGameServiceRegistryTests
    )

    add_executable(ProvinceEngineGameServiceTextCatalogTests
        Tests/Gameplay/Services/GameServiceTextCatalogTests.cpp
        Engine/Gameplay/Services/GameServiceTextCatalog.cpp
        Engine/Gameplay/Services/GameServiceRegistry.cpp
    )

    target_include_directories(ProvinceEngineGameServiceTextCatalogTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineGameServiceTextCatalogTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineGameServiceTextCatalogTests
        COMMAND ProvinceEngineGameServiceTextCatalogTests
    )

    add_executable(ProvinceEngineGameServiceManagerTests
        Tests/Gameplay/Services/GameServiceManagerTests.cpp
        Engine/Gameplay/Services/GameServiceManager.cpp
        Engine/Gameplay/Services/GameServiceRegistry.cpp
    )

    target_include_directories(ProvinceEngineGameServiceManagerTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineGameServiceManagerTests
        COMMAND ProvinceEngineGameServiceManagerTests
    )

    add_executable(ProvinceEngineEventRegistryTests
        Tests/Gameplay/Events/EventRegistryTests.cpp
        Engine/Gameplay/Events/EventRegistry.cpp
        Engine/Gameplay/Services/GameServiceRegistry.cpp
        Engine/Gameplay/Services/GameServiceManager.cpp
    )

    target_include_directories(ProvinceEngineEventRegistryTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineEventRegistryTests
        COMMAND ProvinceEngineEventRegistryTests
    )

    add_executable(ProvinceEngineEventManagerTests
        Tests/Gameplay/Events/EventManagerTests.cpp
        Engine/Gameplay/Events/EventManager.cpp
        Engine/Gameplay/Events/EventRegistry.cpp
    )

    target_include_directories(ProvinceEngineEventManagerTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineEventManagerTests
        COMMAND ProvinceEngineEventManagerTests
    )

    add_executable(ProvinceEngineEventTextCatalogTests
        Tests/Gameplay/Events/EventTextCatalogTests.cpp
        Engine/Gameplay/Events/EventTextCatalog.cpp
        Engine/Gameplay/Events/EventRegistry.cpp
    )

    target_include_directories(ProvinceEngineEventTextCatalogTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineEventTextCatalogTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineEventTextCatalogTests
        COMMAND ProvinceEngineEventTextCatalogTests
    )

    add_executable(ProvinceEngineSdlTextureCatalogTests
        Tests/Platform/SdlTextureCatalogTests.cpp
        Engine/Platform/SDL/SdlTextureCatalog.cpp
    )

    add_executable(ProvinceEngineSdlMediaBackendTests
        Tests/Platform/SdlMediaBackendTests.cpp
        Engine/Platform/SDL/SdlMediaBackend.cpp
        Engine/Platform/SDL/SdlVideoDecoder.cpp
    )

    target_include_directories(ProvinceEngineSdlMediaBackendTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineSdlMediaBackendTests
        PRIVATE
            SDL3::SDL3
            SDL3_image::SDL3_image
            PkgConfig::FFMPEG
            Threads::Threads
    )

    target_compile_definitions(ProvinceEngineSdlMediaBackendTests
        PRIVATE
            PROVINCE_MEDIA_TEST_IMAGE_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/Game/Content/Images/CharacterStatuses"
    )

    add_test(
        NAME ProvinceEngineSdlMediaBackendTests
        COMMAND ProvinceEngineSdlMediaBackendTests
    )

    target_include_directories(ProvinceEngineSdlTextureCatalogTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineSdlTextureCatalogTests
        PRIVATE
            SDL3::SDL3
            SDL3_image::SDL3_image
    )

    target_compile_definitions(ProvinceEngineSdlTextureCatalogTests
        PRIVATE
            PROVINCE_CHARACTER_STATUS_ICON_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/Game/Content/Images/CharacterStatuses"
    )

    add_test(
        NAME ProvinceEngineSdlTextureCatalogTests
        COMMAND ProvinceEngineSdlTextureCatalogTests
    )

    add_executable(ProvinceEngineGameScreenLayoutTests
        Tests/Presentation/GameScreenLayoutTests.cpp
    )

    target_include_directories(ProvinceEngineGameScreenLayoutTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineGameScreenLayoutTests
        COMMAND ProvinceEngineGameScreenLayoutTests
    )

    add_executable(ProvinceEngineStatsHudTests
        Tests/Presentation/StatsHudTests.cpp
    )

    target_include_directories(ProvinceEngineStatsHudTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineStatsHudTests
        PRIVATE
            SDL3::SDL3
    )

    add_test(
        NAME ProvinceEngineStatsHudTests
        COMMAND ProvinceEngineStatsHudTests
    )

    add_executable(ProvinceEngineCharacterStatusTests
        Tests/Presentation/CharacterStatusTests.cpp
    )

    target_include_directories(ProvinceEngineCharacterStatusTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineCharacterStatusTests
        COMMAND ProvinceEngineCharacterStatusTests
    )

    add_executable(ProvinceEngineCharacterStatusProviderTests
        Tests/Gameplay/Characters/CharacterStatusProviderTests.cpp
        Engine/Gameplay/Characters/CharacterStatusProvider.cpp
    )

    target_include_directories(ProvinceEngineCharacterStatusProviderTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineCharacterStatusProviderTests
        COMMAND ProvinceEngineCharacterStatusProviderTests
    )

    add_executable(ProvinceEngineCharacterStatusContentLoaderTests
        Tests/Gameplay/Characters/CharacterStatusContentLoaderTests.cpp
        Engine/Gameplay/Characters/CharacterStatusContentLoader.cpp
    )

    target_include_directories(ProvinceEngineCharacterStatusContentLoaderTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineCharacterStatusContentLoaderTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineCharacterStatusContentLoaderTests
        COMMAND ProvinceEngineCharacterStatusContentLoaderTests
    )

    add_executable(ProvinceEngineCharacterClothingStatusProviderTests
        Tests/Gameplay/Characters/CharacterClothingStatusProviderTests.cpp
        Engine/Gameplay/Characters/CharacterClothingStatusProvider.cpp
    )

    add_executable(ProvinceEngineCharacterStatusCoordinatorTests
        Tests/Gameplay/Characters/CharacterStatusCoordinatorTests.cpp
        Engine/Gameplay/Characters/CharacterStatusCoordinator.cpp
        Engine/Gameplay/Characters/CharacterStatusProvider.cpp
        Engine/Gameplay/Characters/CharacterClothingStatusProvider.cpp
    )

    target_include_directories(ProvinceEngineCharacterStatusCoordinatorTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineCharacterStatusCoordinatorTests
        COMMAND ProvinceEngineCharacterStatusCoordinatorTests
    )

    target_include_directories(ProvinceEngineCharacterClothingStatusProviderTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineCharacterClothingStatusProviderTests
        COMMAND ProvinceEngineCharacterClothingStatusProviderTests
    )

    add_executable(ProvinceEngineCharacterStatusOverlayTests
        Tests/Presentation/CharacterStatusOverlayTests.cpp
    )

    target_include_directories(ProvinceEngineCharacterStatusOverlayTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineCharacterStatusOverlayTests
        PRIVATE
            SDL3::SDL3
    )

    add_test(
        NAME ProvinceEngineCharacterStatusOverlayTests
        COMMAND ProvinceEngineCharacterStatusOverlayTests
    )

    add_executable(ProvinceEngineChoiceAvailabilityTests
        Tests/Gameplay/Actions/ChoiceAvailabilityTests.cpp
        Engine/Gameplay/Actions/ChoiceAvailabilityService.cpp
        Engine/Gameplay/Actions/ChoiceCondition.cpp
        Engine/Gameplay/Actions/ChoiceConditionEvaluator.cpp
        Engine/Gameplay/Actions/ChoiceRegistry.cpp
    )

    target_include_directories(ProvinceEngineChoiceAvailabilityTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineChoiceAvailabilityTests
        COMMAND ProvinceEngineChoiceAvailabilityTests
    )

    add_executable(ProvinceEngineGameContextChoiceConditionValueProviderTests
        Tests/Gameplay/Actions/GameContextChoiceConditionValueProviderTests.cpp
        Engine/Gameplay/Actions/GameContextChoiceConditionValueProvider.cpp
    )

    target_include_directories(ProvinceEngineGameContextChoiceConditionValueProviderTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineGameContextChoiceConditionValueProviderTests
        COMMAND ProvinceEngineGameContextChoiceConditionValueProviderTests
    )

    add_executable(ProvinceEngineChoiceRegistryTests
        Tests/Gameplay/Actions/ChoiceRegistryTests.cpp
        Engine/Gameplay/Actions/ChoiceRegistry.cpp
        Engine/Gameplay/Actions/ChoiceCondition.cpp
    )

    add_executable(ProvinceEngineChoiceSetJsonLoaderTests
        Tests/Gameplay/Actions/ChoiceSetJsonLoaderTests.cpp
        Engine/Gameplay/Actions/ChoiceSetJsonLoader.cpp
        Engine/Gameplay/Actions/ChoiceRegistry.cpp
        Engine/Gameplay/Actions/ChoiceCondition.cpp
    )

    target_include_directories(ProvinceEngineChoiceSetJsonLoaderTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineChoiceSetJsonLoaderTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineChoiceSetJsonLoaderTests
        COMMAND ProvinceEngineChoiceSetJsonLoaderTests
    )

    target_include_directories(ProvinceEngineChoiceRegistryTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineChoiceRegistryTests
        COMMAND ProvinceEngineChoiceRegistryTests
    )

    add_executable(ProvinceEngineScenarioSaveSerializerTests
        Tests/Persistence/ScenarioSaveSerializerTests.cpp
        Engine/Persistence/ScenarioSaveSerializer.cpp
    )

    target_include_directories(ProvinceEngineScenarioSaveSerializerTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineScenarioSaveSerializerTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineScenarioSaveSerializerTests
        COMMAND ProvinceEngineScenarioSaveSerializerTests
    )

    add_executable(ProvinceEngineScenarioRuntimeTests
        Tests/Gameplay/Scenarios/ScenarioRuntimeTests.cpp
        Engine/Gameplay/Scenarios/ScenarioRuntime.cpp
    )

    target_include_directories(ProvinceEngineScenarioRuntimeTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineScenarioRuntimeTests
        COMMAND ProvinceEngineScenarioRuntimeTests
    )

    add_executable(ProvinceEngineScenarioWaitResolverTests
        Tests/Gameplay/Scenarios/ScenarioWaitResolverTests.cpp
        Engine/Gameplay/Scenarios/ScenarioWaitResolver.cpp
    )

    add_executable(ProvinceEngineScenarioSchedulerTests
        Tests/Gameplay/Scenarios/ScenarioSchedulerTests.cpp
        Engine/Gameplay/Scenarios/ScenarioScheduler.cpp
        Engine/Gameplay/Scenarios/ScenarioRuntime.cpp
    )
    add_executable(ProvinceEngineScenarioExecutionCoordinatorTests
        Tests/Gameplay/Scenarios/ScenarioExecutionCoordinatorTests.cpp
        Engine/Gameplay/Actions/ChoiceRegistry.cpp
        Engine/Gameplay/Actions/ChoiceCondition.cpp
        Engine/Gameplay/Scenarios/ScenarioExecutionCoordinator.cpp
        Engine/Gameplay/Scenarios/ScenarioRunner.cpp
        Engine/Gameplay/Scenarios/ScenarioWaitResolver.cpp
        Engine/Gameplay/Scenarios/ScenarioScheduler.cpp
        Engine/Gameplay/Scenarios/ScenarioRuntime.cpp
        Engine/Gameplay/Scenarios/ScenarioRegistry.cpp
    )

    target_include_directories(ProvinceEngineScenarioExecutionCoordinatorTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineScenarioExecutionCoordinatorTests
        COMMAND ProvinceEngineScenarioExecutionCoordinatorTests
    )

    add_executable(ProvinceEngineScenarioWakeupCoordinatorTests
        Tests/Gameplay/Scenarios/ScenarioWakeupCoordinatorTests.cpp
        Engine/Gameplay/Scenarios/ScenarioWakeupCoordinator.cpp
        Engine/Gameplay/Scenarios/ScenarioWaitResolver.cpp
        Engine/Gameplay/Scenarios/ScenarioScheduler.cpp
        Engine/Gameplay/Scenarios/ScenarioRuntime.cpp
    )

    target_include_directories(ProvinceEngineScenarioWakeupCoordinatorTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineScenarioWakeupCoordinatorTests
        COMMAND ProvinceEngineScenarioWakeupCoordinatorTests
    )

    add_executable(ProvinceEngineScenarioRegistryTests
        Tests/Gameplay/Scenarios/ScenarioRegistryTests.cpp
        Engine/Gameplay/Scenarios/ScenarioRegistry.cpp
    )

    add_executable(ProvinceEngineScenarioDefinitionJsonLoaderTests
        Tests/Gameplay/Scenarios/ScenarioDefinitionJsonLoaderTests.cpp
        Engine/Gameplay/Scenarios/ScenarioDefinitionJsonLoader.cpp
        Engine/Gameplay/Scenarios/ScenarioGraphAnalyzer.cpp
        Engine/Gameplay/Scenarios/ScenarioRegistry.cpp
    )

    target_include_directories(ProvinceEngineScenarioDefinitionJsonLoaderTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineScenarioDefinitionJsonLoaderTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineScenarioDefinitionJsonLoaderTests
        COMMAND ProvinceEngineScenarioDefinitionJsonLoaderTests
    )


    add_executable(ProvinceEngineScenarioTraceAnalyzerTests
        Tests/Gameplay/Scenarios/ScenarioTraceAnalyzerTests.cpp
        Engine/Gameplay/Scenarios/ScenarioTraceAnalyzer.cpp
    )

    target_include_directories(ProvinceEngineScenarioTraceAnalyzerTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineScenarioTraceAnalyzerTests
        COMMAND ProvinceEngineScenarioTraceAnalyzerTests
    )

    add_executable(ProvinceEngineScenarioValidationRunnerTests
        Tests/Gameplay/Scenarios/ScenarioValidationRunnerTests.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationRunner.cpp
        Engine/Gameplay/Scenarios/ScenarioGraphPathGenerator.cpp
        Engine/Gameplay/Scenarios/ScenarioExecutionCoordinator.cpp
        Engine/Gameplay/Scenarios/ScenarioRunner.cpp
        Engine/Gameplay/Scenarios/ScenarioWaitResolver.cpp
        Engine/Gameplay/Scenarios/ScenarioScheduler.cpp
        Engine/Gameplay/Scenarios/ScenarioRuntime.cpp
        Engine/Gameplay/Scenarios/ScenarioRegistry.cpp
        Engine/Gameplay/Scenarios/ScenarioGraphAnalyzer.cpp
        Engine/Gameplay/Scenarios/ScenarioTraceAnalyzer.cpp
        Engine/Gameplay/Scenarios/ScenarioCoverageAnalyzer.cpp
        Engine/Gameplay/Scenarios/ScenarioGraphPathGenerator.cpp
        Engine/Gameplay/Scenarios/ScenarioTestReadinessAnalyzer.cpp
    )

    target_include_directories(ProvinceEngineScenarioValidationRunnerTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineScenarioValidationRunnerTests
        COMMAND ProvinceEngineScenarioValidationRunnerTests
    )

    add_executable(ProvinceEngineScenarioGraphPathGeneratorTests
        Tests/Gameplay/Scenarios/ScenarioGraphPathGeneratorTests.cpp
        Engine/Gameplay/Scenarios/ScenarioGraphPathGenerator.cpp
    )

    target_include_directories(ProvinceEngineScenarioGraphPathGeneratorTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineScenarioGraphPathGeneratorTests
        COMMAND ProvinceEngineScenarioGraphPathGeneratorTests
    )

    add_executable(ProvinceEngineScenarioValidationHistoryTests
        Tests/Gameplay/Scenarios/ScenarioValidationHistoryTests.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationHistory.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationHistoryJsonExporter.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationHistoryJsonLoader.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationHistoryFileStorage.cpp
        Engine/Persistence/SaveFileStorage.cpp
    )

    target_include_directories(ProvinceEngineScenarioValidationHistoryTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineScenarioValidationHistoryTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineScenarioValidationHistoryTests
        COMMAND ProvinceEngineScenarioValidationHistoryTests
    )

    add_executable(ProvinceEngineScenarioValidationCiSummaryTests
        Tests/Gameplay/Scenarios/ScenarioValidationCiSummaryTests.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationCiSummary.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationCiSummaryJsonExporter.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationCiSummaryFileStorage.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationHistory.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationHistoryJsonExporter.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationHistoryJsonLoader.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationHistoryFileStorage.cpp
        Engine/Persistence/SaveFileStorage.cpp
    )

    target_include_directories(ProvinceEngineScenarioValidationCiSummaryTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineScenarioValidationCiSummaryTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineScenarioValidationCiSummaryTests
        COMMAND ProvinceEngineScenarioValidationCiSummaryTests
    )

    add_executable(ProvinceEngineScenarioTestReadinessAnalyzerTests
        Tests/Gameplay/Scenarios/ScenarioTestReadinessAnalyzerTests.cpp
        Engine/Gameplay/Scenarios/ScenarioTestReadinessAnalyzer.cpp
        Engine/Gameplay/Scenarios/ScenarioGraphPathGenerator.cpp
        Engine/Gameplay/Scenarios/ScenarioGraphAnalyzer.cpp
        Engine/Gameplay/Scenarios/ScenarioRegistry.cpp
    )

    target_include_directories(ProvinceEngineScenarioTestReadinessAnalyzerTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineScenarioTestReadinessAnalyzerTests
        COMMAND ProvinceEngineScenarioTestReadinessAnalyzerTests
    )

    add_executable(ProvinceEngineScenarioCoverageAnalyzerTests
        Tests/Gameplay/Scenarios/ScenarioCoverageAnalyzerTests.cpp
        Engine/Gameplay/Scenarios/ScenarioCoverageAnalyzer.cpp
        Engine/Gameplay/Scenarios/ScenarioRegistry.cpp
    )

    target_include_directories(ProvinceEngineScenarioCoverageAnalyzerTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineScenarioCoverageAnalyzerTests
        COMMAND ProvinceEngineScenarioCoverageAnalyzerTests
    )

    add_executable(ProvinceEngineScenarioCoverageJsonExporterTests
        Tests/Gameplay/Scenarios/ScenarioCoverageJsonExporterTests.cpp
        Engine/Gameplay/Scenarios/ScenarioCoverageJsonExporter.cpp
    )

    add_executable(ProvinceEngineScenarioCoverageReportFileStorageTests
        Tests/Gameplay/Scenarios/ScenarioCoverageReportFileStorageTests.cpp
        Engine/Gameplay/Scenarios/ScenarioCoverageReportFileStorage.cpp
        Engine/Gameplay/Scenarios/ScenarioCoverageJsonExporter.cpp
        Engine/Persistence/SaveFileStorage.cpp
    )

    target_include_directories(ProvinceEngineScenarioCoverageReportFileStorageTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineScenarioCoverageReportFileStorageTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineScenarioCoverageReportFileStorageTests
        COMMAND ProvinceEngineScenarioCoverageReportFileStorageTests
    )

    target_include_directories(ProvinceEngineScenarioCoverageJsonExporterTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineScenarioCoverageJsonExporterTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineScenarioCoverageJsonExporterTests
        COMMAND ProvinceEngineScenarioCoverageJsonExporterTests
    )

    add_executable(ProvinceEngineScenarioGraphAnalyzerTests
        Tests/Gameplay/Scenarios/ScenarioGraphAnalyzerTests.cpp
        Engine/Gameplay/Scenarios/ScenarioGraphAnalyzer.cpp
        Engine/Gameplay/Scenarios/ScenarioRegistry.cpp
    )

    target_include_directories(ProvinceEngineScenarioGraphAnalyzerTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineScenarioGraphAnalyzerTests
        COMMAND ProvinceEngineScenarioGraphAnalyzerTests
    )

    add_executable(ProvinceEngineScenarioTaskTests
        Tests/Gameplay/Scenarios/ScenarioTaskTests.cpp
    )

    add_executable(ProvinceEngineScenarioRunnerTests
        Tests/Gameplay/Scenarios/ScenarioRunnerTests.cpp
        Engine/Gameplay/Scenarios/ScenarioRunner.cpp
        Engine/Gameplay/Scenarios/ScenarioRuntime.cpp
        Engine/Gameplay/Scenarios/ScenarioRegistry.cpp
    )

    target_include_directories(ProvinceEngineScenarioRunnerTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineScenarioRunnerTests
        COMMAND ProvinceEngineScenarioRunnerTests
    )

    target_include_directories(ProvinceEngineScenarioTaskTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineScenarioTaskTests
        COMMAND ProvinceEngineScenarioTaskTests
    )

    target_include_directories(ProvinceEngineScenarioRegistryTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineScenarioRegistryTests
        COMMAND ProvinceEngineScenarioRegistryTests
    )

    add_executable(ProvinceEngineScenarioInstructionTests
        Tests/Gameplay/Scenarios/ScenarioInstructionTests.cpp
    )

    target_include_directories(ProvinceEngineScenarioInstructionTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineScenarioInstructionTests
        COMMAND ProvinceEngineScenarioInstructionTests
    )

    target_include_directories(ProvinceEngineScenarioSchedulerTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineScenarioSchedulerTests
        COMMAND ProvinceEngineScenarioSchedulerTests
    )

    target_include_directories(ProvinceEngineScenarioWaitResolverTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineScenarioWaitResolverTests
        COMMAND ProvinceEngineScenarioWaitResolverTests
    )

    add_executable(ProvinceEngineScriptExecutionStackTests
        Tests/Gameplay/Scenarios/ScriptExecutionStackTests.cpp
    )

    target_include_directories(ProvinceEngineScriptExecutionStackTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineScriptExecutionStackTests
        COMMAND ProvinceEngineScriptExecutionStackTests
    )

    add_executable(ProvinceEngineScriptExecutionContextTests
        Tests/Gameplay/Scenarios/ScriptExecutionContextTests.cpp
    )

    target_include_directories(ProvinceEngineScriptExecutionContextTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineScriptExecutionContextTests
        COMMAND ProvinceEngineScriptExecutionContextTests
    )

    add_executable(ProvinceEngineNeedsTests
        Tests/Gameplay/Characters/NeedsRulesTests.cpp
        Engine/Gameplay/Characters/NeedsTimeProcessor.cpp
        Engine/Gameplay/Characters/CharacterRepository.cpp
        Engine/Gameplay/Characters/ProvinceNeedsRules.cpp
        Engine/Gameplay/Characters/ProvinceRestSystem.cpp
        Engine/Gameplay/Time/GameTimeCoordinator.cpp
        Engine/Gameplay/Time/TimeSystem.cpp
    )

    target_include_directories(ProvinceEngineNeedsTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineNeedsTests
        COMMAND ProvinceEngineNeedsTests
    )

    add_executable(ProvinceEngineCharacterCoordinatorTests
        Tests/Gameplay/Characters/CharacterCoordinatorTests.cpp
        Engine/Gameplay/Characters/CharacterRepository.cpp
        Engine/Gameplay/Characters/CharacterRelationshipsRepository.cpp
        Engine/Gameplay/Characters/CharacterCoordinator.cpp
    )

    target_include_directories(ProvinceEngineCharacterCoordinatorTests        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineCharacterCoordinatorTests
        COMMAND ProvinceEngineCharacterCoordinatorTests
    )

    add_executable(ProvinceEngineCharacterRelationshipsTests
        Tests/Gameplay/Characters/CharacterRelationshipsTests.cpp
        Engine/Gameplay/Characters/CharacterRepository.cpp
        Engine/Gameplay/Characters/CharacterRelationshipsRepository.cpp
        Engine/Gameplay/Characters/CharacterRelationshipsSystem.cpp
    )

    target_include_directories(ProvinceEngineCharacterRelationshipsTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineCharacterRelationshipsTests
        COMMAND ProvinceEngineCharacterRelationshipsTests
    )



    add_executable(ProvinceEngineCharacterStateIntegrityTests
        Tests/Gameplay/Characters/CharacterStateIntegrityTests.cpp
        Engine/Gameplay/Characters/CharacterStateIntegrityValidator.cpp
    )

    target_include_directories(ProvinceEngineCharacterStateIntegrityTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineCharacterStateIntegrityTests
        COMMAND ProvinceEngineCharacterStateIntegrityTests
    )

    add_executable(ProvinceEngineGameStateIntegrityTests
        Tests/Persistence/GameStateIntegrityTests.cpp
        Engine/Persistence/GameState/GameStateIntegrityValidator.cpp
        Engine/Gameplay/Characters/CharacterStateIntegrityValidator.cpp
    )

    target_include_directories(ProvinceEngineGameStateIntegrityTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineGameStateIntegrityTests
        COMMAND ProvinceEngineGameStateIntegrityTests
    )

    add_executable(ProvinceEngineSaveValueTests
        Tests/Persistence/SaveValueTests.cpp
    )

    target_include_directories(ProvinceEngineSaveValueTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineSaveValueTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineSaveValueTests
        COMMAND ProvinceEngineSaveValueTests
    )

    add_executable(ProvinceEngineSaveResultTests
        Tests/Persistence/SaveResultTests.cpp
    )

    target_include_directories(ProvinceEngineSaveResultTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineSaveResultTests
        COMMAND ProvinceEngineSaveResultTests
    )

    add_executable(ProvinceEngineSaveSectionSerializerTests
        Tests/Persistence/SaveSectionSerializerTests.cpp
    )

    target_include_directories(ProvinceEngineSaveSectionSerializerTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineSaveSectionSerializerTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineSaveSectionSerializerTests
        COMMAND ProvinceEngineSaveSectionSerializerTests
    )

    add_executable(ProvinceEngineSaveDocumentCodecTests
        Tests/Persistence/SaveDocumentCodecTests.cpp
        Engine/Persistence/SaveDocumentCodec.cpp
    )

    target_include_directories(ProvinceEngineSaveDocumentCodecTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineSaveDocumentCodecTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineSaveDocumentCodecTests
        COMMAND ProvinceEngineSaveDocumentCodecTests
    )

    add_executable(ProvinceEngineSaveDocumentMigrationRegistryTests
        Tests/Persistence/SaveDocumentMigrationRegistryTests.cpp
        Engine/Persistence/SaveDocumentMigrationRegistry.cpp
    )

    target_include_directories(ProvinceEngineSaveDocumentMigrationRegistryTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineSaveDocumentMigrationRegistryTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineSaveDocumentMigrationRegistryTests
        COMMAND ProvinceEngineSaveDocumentMigrationRegistryTests
    )

    add_executable(ProvinceEngineSaveFileStorageTests
        Tests/Persistence/SaveFileStorageTests.cpp
        Engine/Persistence/SaveFileStorage.cpp
    )

    target_include_directories(ProvinceEngineSaveFileStorageTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_test(
        NAME ProvinceEngineSaveFileStorageTests
        COMMAND ProvinceEngineSaveFileStorageTests
    )

    add_executable(ProvinceEngineSaveSystemTests
        Tests/Persistence/SaveSystemTests.cpp
        Engine/Persistence/SaveSystem.cpp
        Engine/Persistence/SaveManager.cpp
    Engine/Persistence/SaveDocumentMigrationRegistry.cpp
        Engine/Persistence/SaveDocumentCodec.cpp
        Engine/Persistence/SaveFileStorage.cpp
        Engine/Persistence/WorldSaveSerializer.cpp
        Engine/Persistence/TimeSaveSerializer.cpp
        Engine/Persistence/CharactersSaveSerializer.cpp
        Engine/Persistence/CharacterRelationshipsSaveSerializer.cpp
        Engine/Persistence/ScenarioSaveSerializer.cpp
        Engine/Persistence/GameState/GameStateIntegrityValidator.cpp
        Engine/Gameplay/Characters/CharacterStateIntegrityValidator.cpp
    )

    target_include_directories(ProvinceEngineSaveSystemTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineSaveSystemTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineSaveSystemTests
        COMMAND ProvinceEngineSaveSystemTests
    )

    add_executable(ProvinceEngineGameStateSectionSerializersTests
        Tests/Persistence/GameStateSectionSerializersTests.cpp
        Engine/Persistence/WorldSaveSerializer.cpp
        Engine/Persistence/TimeSaveSerializer.cpp
    )

    target_include_directories(ProvinceEngineGameStateSectionSerializersTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineGameStateSectionSerializersTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineGameStateSectionSerializersTests
        COMMAND ProvinceEngineGameStateSectionSerializersTests
    )

    add_executable(ProvinceEngineCharactersSaveSerializerTests
        Tests/Persistence/CharactersSaveSerializerTests.cpp
        Engine/Persistence/CharactersSaveSerializer.cpp
    )

    target_include_directories(ProvinceEngineCharactersSaveSerializerTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineCharactersSaveSerializerTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineCharactersSaveSerializerTests
        COMMAND ProvinceEngineCharactersSaveSerializerTests
    )

    add_executable(ProvinceEngineCharacterRelationshipsSaveSerializerTests
        Tests/Persistence/CharacterRelationshipsSaveSerializerTests.cpp
        Engine/Persistence/CharacterRelationshipsSaveSerializer.cpp
    )

    target_include_directories(ProvinceEngineCharacterRelationshipsSaveSerializerTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineCharacterRelationshipsSaveSerializerTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineCharacterRelationshipsSaveSerializerTests
        COMMAND ProvinceEngineCharacterRelationshipsSaveSerializerTests
    )

    add_executable(ProvinceEngineSaveSlotManagerTests
        Tests/Persistence/SaveSlotManagerTests.cpp
        Engine/Persistence/SaveSlotManager.cpp
        Engine/Persistence/SaveSystem.cpp
        Engine/Persistence/SaveManager.cpp
    Engine/Persistence/SaveDocumentMigrationRegistry.cpp
        Engine/Persistence/SaveDocumentCodec.cpp
        Engine/Persistence/SaveFileStorage.cpp
        Engine/Persistence/WorldSaveSerializer.cpp
        Engine/Persistence/TimeSaveSerializer.cpp
        Engine/Persistence/CharactersSaveSerializer.cpp
        Engine/Persistence/CharacterRelationshipsSaveSerializer.cpp
        Engine/Persistence/ScenarioSaveSerializer.cpp
        Engine/Persistence/GameState/GameStateIntegrityValidator.cpp
        Engine/Gameplay/Characters/CharacterStateIntegrityValidator.cpp
    )

    target_include_directories(ProvinceEngineSaveSlotManagerTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineSaveSlotManagerTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineSaveSlotManagerTests
        COMMAND ProvinceEngineSaveSlotManagerTests
    )

    add_executable(ProvinceEngineSaveManagerTests
        Tests/Persistence/SaveManagerTests.cpp
        Engine/Persistence/ScenarioSaveSerializer.cpp
        Engine/Persistence/SaveManager.cpp
    Engine/Persistence/SaveDocumentMigrationRegistry.cpp
        Engine/Persistence/GameState/GameStateIntegrityValidator.cpp
        Engine/Gameplay/Characters/CharacterStateIntegrityValidator.cpp
    )

    target_include_directories(ProvinceEngineSaveManagerTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(ProvinceEngineSaveManagerTests
        PRIVATE
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineSaveManagerTests
        COMMAND ProvinceEngineSaveManagerTests
    )

    add_executable(ProvinceEngineGameApplicationPersistenceTests
        Tests/Game/GameApplicationPersistenceTests.cpp
        Engine/Gameplay/Actions/GameContextChoiceConditionValueProvider.cpp
        Engine/Gameplay/Actions/ChoiceRegistry.cpp
        Engine/Gameplay/Actions/ChoiceAvailabilityService.cpp
        Engine/Gameplay/Actions/ChoiceCondition.cpp
        Engine/Gameplay/Actions/ChoiceConditionEvaluator.cpp
        Game/GameApplication.cpp
        Engine/Gameplay/Scenarios/ScenarioExecutionCoordinator.cpp
        Engine/Gameplay/Scenarios/ScenarioRunner.cpp
        Engine/Gameplay/Scenarios/ScenarioWaitResolver.cpp
        Engine/Gameplay/Scenarios/ScenarioScheduler.cpp
        Engine/Gameplay/Scenarios/ScenarioRuntime.cpp
        Engine/Gameplay/Scenarios/ScenarioRegistry.cpp
        Engine/Gameplay/Scenarios/ScenarioDefinitionJsonLoader.cpp
        Engine/Gameplay/Scenarios/ScenarioGraphAnalyzer.cpp
        Engine/Gameplay/Scenarios/ScenarioCoverageAnalyzer.cpp
        Engine/Gameplay/Scenarios/ScenarioGraphPathGenerator.cpp
        Engine/Gameplay/Scenarios/ScenarioTestReadinessAnalyzer.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationRunner.cpp
        Engine/Gameplay/Scenarios/ScenarioTraceAnalyzer.cpp
        Engine/Gameplay/Scenarios/ScenarioCoverageJsonExporter.cpp
        Engine/Gameplay/Scenarios/ScenarioCoverageReportFileStorage.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationSuiteJsonExporter.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationSuiteJsonLoader.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationSuiteReportFileStorage.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationRegressionAnalyzer.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationRegressionJsonExporter.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationRegressionReportFileStorage.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationHistory.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationHistoryJsonExporter.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationHistoryJsonLoader.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationHistoryFileStorage.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationCiSummary.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationCiSummaryJsonExporter.cpp
        Engine/Gameplay/Scenarios/ScenarioValidationCiSummaryFileStorage.cpp
        Engine/Core/GameLoop/GameLoop.cpp
        Engine/Gameplay/Characters/CharacterRepository.cpp
        Engine/Gameplay/Characters/CharacterRelationshipsRepository.cpp
        Engine/Gameplay/Characters/CharacterCoordinator.cpp
        Engine/Gameplay/Characters/CharacterRelationshipsSystem.cpp
        Engine/Gameplay/Characters/CharacterNeedsSystem.cpp
        Engine/Gameplay/Characters/CharacterStatusProvider.cpp
        Engine/Gameplay/Characters/CharacterStatusContentLoader.cpp
        Engine/Gameplay/Characters/CharacterClothingStatusProvider.cpp
        Engine/Gameplay/Characters/CharacterStatusCoordinator.cpp
        Engine/Gameplay/Characters/CharacterStateIntegrityValidator.cpp
        Engine/Gameplay/Characters/NeedsTimeProcessor.cpp
        Engine/Gameplay/Characters/ProvinceNeedsRules.cpp
        Engine/Gameplay/Characters/ProvinceRestSystem.cpp
        Engine/Gameplay/Time/GameTimeCoordinator.cpp
        Engine/Gameplay/Time/TimeSystem.cpp
        Engine/Gameplay/World/WorldService.cpp
        Engine/Gameplay/Events/EventRegistry.cpp
        Engine/Gameplay/Events/EventManager.cpp
        Engine/Gameplay/Events/EventTextCatalog.cpp
        Engine/Gameplay/Services/GameServiceRegistry.cpp
        Engine/Gameplay/Services/GameServiceManager.cpp
        Engine/Gameplay/Services/GameServiceTextCatalog.cpp
        Engine/Gameplay/World/Location.cpp
        Engine/Gameplay/World/LocationRegistry.cpp
        Engine/Gameplay/World/LocationTextCatalog.cpp
        Engine/Persistence/GameState/GameStateIntegrityValidator.cpp
        Engine/Persistence/SaveManager.cpp
    Engine/Persistence/SaveDocumentMigrationRegistry.cpp
        Engine/Persistence/SaveDocumentCodec.cpp
        Engine/Persistence/SaveFileStorage.cpp
        Engine/Persistence/SaveSystem.cpp
        Engine/Persistence/SaveSlotManager.cpp
        Engine/Persistence/WorldSaveSerializer.cpp
        Engine/Persistence/TimeSaveSerializer.cpp
        Engine/Persistence/CharactersSaveSerializer.cpp
        Engine/Persistence/CharacterRelationshipsSaveSerializer.cpp
        Engine/Persistence/ScenarioSaveSerializer.cpp
        Engine/Platform/SDL/SdlApplication.cpp
        Engine/Platform/SDL/SdlTextureCatalog.cpp
        Engine/Platform/SDL/SdlTextRenderer.cpp
        Engine/Resources/Media/MediaCatalog.cpp
        Engine/Resources/Media/MediaManager.cpp
        Engine/Platform/SDL/SdlMediaBackend.cpp
        Engine/Platform/SDL/SdlVideoDecoder.cpp
    )

    target_include_directories(ProvinceEngineGameApplicationPersistenceTests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_compile_definitions(ProvinceEngineGameApplicationPersistenceTests
        PRIVATE
            PROVINCE_GAME_VERSION="${PROJECT_VERSION}"
            PROVINCE_LOCATION_DEFINITION_FILE="${CMAKE_CURRENT_SOURCE_DIR}/Game/Content/World/locations.json"
            PROVINCE_EVENT_DEFINITION_FILE="${CMAKE_CURRENT_SOURCE_DIR}/Game/Content/Events/events.json"
            PROVINCE_GAME_SERVICE_DEFINITION_FILE="${CMAKE_CURRENT_SOURCE_DIR}/Game/Content/Services/services.json"
            PROVINCE_CHARACTER_STATUS_DEFINITION_FILE="${CMAKE_CURRENT_SOURCE_DIR}/Game/Content/Characters/character_statuses.json"
            PROVINCE_CHARACTER_STATUS_ICON_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/Game/Content/Images/CharacterStatuses"
            PROVINCE_MEDIA_DEFINITION_FILE="${CMAKE_CURRENT_SOURCE_DIR}/Game/Content/Media/media.json"
            PROVINCE_MEDIA_ASSET_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/Game/Content/Images"
            PROVINCE_UI_FONT_FILE="${PROVINCE_UI_FONT_FILE}"
    )

    target_link_libraries(ProvinceEngineGameApplicationPersistenceTests
        PRIVATE
            SDL3::SDL3
            SDL3_image::SDL3_image
            SDL3_ttf::SDL3_ttf
            PkgConfig::FFMPEG
            Threads::Threads
            nlohmann_json::nlohmann_json
    )

    add_test(
        NAME ProvinceEngineGameApplicationPersistenceTests
        COMMAND ProvinceEngineGameApplicationPersistenceTests
    )
endif()