#include "Engine/Gameplay/Scenarios/ScenarioCoverageReportFileStorage.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\\n';
        std::exit(1);
    }
}

class TemporaryDirectory final
{
public:
    TemporaryDirectory()
    {
        static std::atomic_uint64_t counter{0};
        const auto timestamp = std::chrono::steady_clock::now()
                                   .time_since_epoch()
                                   .count();
        m_path = std::filesystem::temp_directory_path()
            / ("province-engine-coverage-"
               + std::to_string(timestamp) + "-"
               + std::to_string(counter.fetch_add(1)));
        std::filesystem::create_directories(m_path);
    }

    ~TemporaryDirectory()
    {
        std::error_code ignored;
        std::filesystem::remove_all(m_path, ignored);
    }

    const std::filesystem::path& path() const noexcept { return m_path; }

private:
    std::filesystem::path m_path;
};

ScenarioCoverageReport makeReport(
    std::string scenarioId,
    std::size_t executions)
{
    ScenarioCoverageReport report;
    report.scenarioId = std::move(scenarioId);
    report.version = 1;
    report.fragments = {{"start", executions}, {"finish", 0}};
    report.transitions = {{"start", "finish", executions}};
    report.observedFragmentCount = executions > 0 ? 1 : 0;
    report.totalFragmentCount = 2;
    report.observedTransitionCount = executions > 0 ? 1 : 0;
    report.totalTransitionCount = 1;
    report.fragmentCoveragePercent = executions > 0 ? 50.0 : 0.0;
    report.transitionCoveragePercent = executions > 0 ? 100.0 : 0.0;
    return report;
}

std::string readRaw(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input),
            std::istreambuf_iterator<char>()};
}

void writeRaw(const std::filesystem::path& path, const std::string& value)
{
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output << value;
}

void testWriteAndReadMultipleReports()
{
    TemporaryDirectory directory;
    const ScenarioCoverageReportFileStorage storage;
    const auto path = directory.path() / "reports" / "coverage.json";
    const std::vector<ScenarioCoverageReport> expected{
        makeReport("intro", 3), makeReport("ending", 0)};

    const auto written = storage.write(path, expected);
    require(written.succeeded(), "reports are written");
    const auto restored = storage.read(path);
    require(restored.succeeded(), "reports are read");
    require(restored.reports.size() == 2, "all reports are restored");
    require(restored.reports[0].scenarioId == "intro"
                && restored.reports[0].fragments[0].executionCount == 3,
            "first report data is preserved");
    require(restored.reports[1].scenarioId == "ending"
                && restored.reports[1].fragmentCoveragePercent == 0.0,
            "second report data is preserved");
}

void testExistingReportIsAtomicallyReplaced()
{
    TemporaryDirectory directory;
    const ScenarioCoverageReportFileStorage storage;
    const auto path = directory.path() / "coverage.json";

    require(storage.write(path, {makeReport("old", 1)}).succeeded(),
            "initial report is written");
    require(storage.write(path, {makeReport("new", 4)}).succeeded(),
            "replacement report is written");

    const auto restored = storage.read(path);
    require(restored.succeeded() && restored.reports.size() == 1
                && restored.reports[0].scenarioId == "new",
            "target contains the complete replacement document");
}

void testMissingFileIsReported()
{
    TemporaryDirectory directory;
    const auto result = ScenarioCoverageReportFileStorage{}.read(
        directory.path() / "missing.json");
    require(result.status == ScenarioCoverageFileStatus::FileReadFailed,
            "missing file has a read error status");
    require(result.reports.empty(), "failed read returns no reports");
}

void testMalformedJsonAndInvalidDocumentAreDistinguished()
{
    TemporaryDirectory directory;
    const ScenarioCoverageReportFileStorage storage;
    const auto path = directory.path() / "coverage.json";

    writeRaw(path, "{broken");
    const auto malformed = storage.read(path);
    require(malformed.status == ScenarioCoverageFileStatus::InvalidJson,
            "malformed JSON is distinguished");

    writeRaw(path, R"({"formatVersion":99,"reports":[]})");
    const auto invalid = storage.read(path);
    require(invalid.status == ScenarioCoverageFileStatus::InvalidDocument,
            "invalid report schema is distinguished");
}

void testInvalidPathsAreRejected()
{
    const ScenarioCoverageReportFileStorage storage;
    const auto written = storage.write({}, {});
    const auto read = storage.read({});
    require(written.status == ScenarioCoverageFileStatus::InvalidPath,
            "empty write path is rejected");
    require(read.status == ScenarioCoverageFileStatus::InvalidPath,
            "empty read path is rejected");
}

void testFailedWritePreservesExistingDirectory()
{
    TemporaryDirectory directory;
    const auto target = directory.path() / "existing-directory";
    std::filesystem::create_directories(target);

    const auto result = ScenarioCoverageReportFileStorage{}.write(
        target, {makeReport("scenario", 1)});
    require(result.status == ScenarioCoverageFileStatus::FileWriteFailed,
            "writing over a directory fails");
    require(std::filesystem::is_directory(target),
            "existing directory remains intact");
}
}

int main()
{
    testWriteAndReadMultipleReports();
    testExistingReportIsAtomicallyReplaced();
    testMissingFileIsReported();
    testMalformedJsonAndInvalidDocumentAreDistinguished();
    testInvalidPathsAreRejected();
    testFailedWritePreservesExistingDirectory();
    std::cout << "All ScenarioCoverageReportFileStorage tests passed.\\n";
    return 0;
}
