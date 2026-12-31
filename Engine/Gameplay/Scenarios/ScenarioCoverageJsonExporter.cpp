#include "ScenarioCoverageJsonExporter.h"

#include <nlohmann/json.hpp>

#include <cmath>
#include <cstdint>
#include <limits>
#include <set>
#include <string>
#include <utility>

namespace
{
using Json = nlohmann::json;

bool readSize(const Json& value, std::size_t& result)
{
    if (value.is_number_unsigned())
    {
        const auto number = value.get<std::uint64_t>();
        if (number > std::numeric_limits<std::size_t>::max())
            return false;
        result = static_cast<std::size_t>(number);
        return true;
    }
    if (!value.is_number_integer())
        return false;
    const auto signedNumber = value.get<std::int64_t>();
    if (signedNumber < 0
        || static_cast<std::uint64_t>(signedNumber)
            > std::numeric_limits<std::size_t>::max())
        return false;
    result = static_cast<std::size_t>(signedNumber);
    return true;
}

bool readPercent(const Json& value, double& result)
{
    if (!value.is_number())
        return false;
    result = value.get<double>();
    return std::isfinite(result) && result >= 0.0 && result <= 100.0;
}

bool hasOnlyKeys(const Json& value, std::initializer_list<const char*> keys)
{
    if (!value.is_object())
        return false;
    for (auto it = value.begin(); it != value.end(); ++it)
    {
        bool known = false;
        for (const auto* key : keys)
            known = known || it.key() == key;
        if (!known)
            return false;
    }
    return true;
}

bool required(const Json& value, const char* key)
{
    return value.contains(key);
}

bool readReport(const Json& value, ScenarioCoverageReport& report)
{
    if (!hasOnlyKeys(value, {"scenarioId", "version", "fragments", "transitions",
                             "observedFragmentCount", "totalFragmentCount",
                             "observedTransitionCount", "totalTransitionCount",
                             "fragmentCoveragePercent", "transitionCoveragePercent"}))
        return false;
    for (const auto* key : {"scenarioId", "version", "fragments", "transitions",
                            "observedFragmentCount", "totalFragmentCount",
                            "observedTransitionCount", "totalTransitionCount",
                            "fragmentCoveragePercent", "transitionCoveragePercent"})
        if (!required(value, key))
            return false;

    if (!value["scenarioId"].is_string()
        || value["scenarioId"].get<std::string>().empty()
        || !value["version"].is_number_unsigned()
        || value["version"].get<std::uint64_t>() == 0
        || value["version"].get<std::uint64_t>()
            > std::numeric_limits<std::uint32_t>::max()
        || !value["fragments"].is_array()
        || !value["transitions"].is_array())
        return false;

    report.scenarioId = value["scenarioId"].get<std::string>();
    report.version = value["version"].get<std::uint32_t>();

    std::set<std::string> fragmentIds;
    for (const auto& item : value["fragments"])
    {
        if (!hasOnlyKeys(item, {"id", "executionCount", "observed"})
            || !item.contains("id") || !item.contains("executionCount")
            || !item.contains("observed") || !item["id"].is_string()
            || !item["observed"].is_boolean())
            return false;
        const auto id = item["id"].get<std::string>();
        std::size_t count = 0;
        if (id.empty() || !fragmentIds.insert(id).second
            || !readSize(item["executionCount"], count)
            || item["observed"].get<bool>() != (count > 0))
            return false;
        report.fragments.push_back({id, count});
        if (count > 0)
            ++report.observedFragmentCount;
    }

    std::set<std::pair<std::string, std::string>> edges;
    for (const auto& item : value["transitions"])
    {
        if (!hasOnlyKeys(item, {"from", "to", "executionCount", "observed"})
            || !item.contains("from") || !item.contains("to")
            || !item.contains("executionCount") || !item.contains("observed")
            || !item["from"].is_string() || !item["to"].is_string()
            || !item["observed"].is_boolean())
            return false;
        const auto from = item["from"].get<std::string>();
        const auto to = item["to"].get<std::string>();
        std::size_t count = 0;
        if (from.empty() || to.empty()
            || !edges.emplace(from, to).second
            || !readSize(item["executionCount"], count)
            || item["observed"].get<bool>() != (count > 0))
            return false;
        report.transitions.push_back({from, to, count});
        if (count > 0)
            ++report.observedTransitionCount;
    }

    report.totalFragmentCount = report.fragments.size();
    report.totalTransitionCount = report.transitions.size();
    if (!readSize(value["observedFragmentCount"], report.observedFragmentCount)
        || !readSize(value["totalFragmentCount"], report.totalFragmentCount)
        || !readSize(value["observedTransitionCount"], report.observedTransitionCount)
        || !readSize(value["totalTransitionCount"], report.totalTransitionCount))
        return false;

    double fragmentPercent = 0.0;
    double transitionPercent = 0.0;
    if (!readPercent(value["fragmentCoveragePercent"], fragmentPercent)
        || !readPercent(value["transitionCoveragePercent"], transitionPercent))
        return false;

    std::size_t observedFragments = 0;
    for (const auto& item : report.fragments)
        observedFragments += item.observed() ? 1U : 0U;
    std::size_t observedTransitions = 0;
    for (const auto& item : report.transitions)
        observedTransitions += item.observed() ? 1U : 0U;

    const auto percent = [](std::size_t observed, std::size_t total) {
        return total == 0 ? 0.0
            : 100.0 * static_cast<double>(observed) / static_cast<double>(total);
    };
    if (report.totalFragmentCount != report.fragments.size()
        || report.totalTransitionCount != report.transitions.size()
        || report.observedFragmentCount != observedFragments
        || report.observedTransitionCount != observedTransitions
        || std::abs(fragmentPercent - percent(observedFragments, report.fragments.size())) > 1e-9
        || std::abs(transitionPercent - percent(observedTransitions, report.transitions.size())) > 1e-9)
        return false;

    report.fragmentCoveragePercent = fragmentPercent;
    report.transitionCoveragePercent = transitionPercent;
    return true;
}
}

std::string ScenarioCoverageJsonExporter::exportReports(
    const std::vector<ScenarioCoverageReport>& reports) const
{
    Json document;
    document["formatVersion"] = 1;
    document["reports"] = Json::array();

    for (const auto& report : reports)
    {
        Json item;
        item["scenarioId"] = report.scenarioId;
        item["version"] = report.version;
        item["observedFragmentCount"] = report.observedFragmentCount;
        item["totalFragmentCount"] = report.totalFragmentCount;
        item["fragmentCoveragePercent"] = report.fragmentCoveragePercent;
        item["observedTransitionCount"] = report.observedTransitionCount;
        item["totalTransitionCount"] = report.totalTransitionCount;
        item["transitionCoveragePercent"] = report.transitionCoveragePercent;
        item["fragments"] = Json::array();
        for (const auto& fragment : report.fragments)
            item["fragments"].push_back({
                {"id", fragment.fragmentId},
                {"executionCount", fragment.executionCount},
                {"observed", fragment.observed()}
            });
        item["transitions"] = Json::array();
        for (const auto& transition : report.transitions)
            item["transitions"].push_back({
                {"from", transition.fromFragmentId},
                {"to", transition.toFragmentId},
                {"executionCount", transition.executionCount},
                {"observed", transition.observed()}
            });
        document["reports"].push_back(std::move(item));
    }

    return document.dump(2);
}

ScenarioCoverageJsonResult ScenarioCoverageJsonExporter::readReports(
    std::string_view document) const
{
    ScenarioCoverageJsonResult result;
    Json root;
    try
    {
        root = Json::parse(document.begin(), document.end());
    }
    catch (const Json::exception& error)
    {
        result.status = ScenarioCoverageJsonStatus::InvalidJson;
        result.message = error.what();
        return result;
    }

    if (!hasOnlyKeys(root, {"formatVersion", "reports"})
        || !root.contains("formatVersion") || !root.contains("reports")
        || !root["formatVersion"].is_number_unsigned()
        || root["formatVersion"].get<unsigned>() != 1
        || !root["reports"].is_array())
    {
        result.status = ScenarioCoverageJsonStatus::InvalidDocument;
        result.message = "Unsupported or malformed coverage report document";
        return result;
    }

    std::set<std::pair<std::string, std::uint32_t>> identities;
    for (const auto& item : root["reports"])
    {
        ScenarioCoverageReport report;
        if (!readReport(item, report)
            || !identities.emplace(report.scenarioId, report.version).second)
        {
            result.status = ScenarioCoverageJsonStatus::InvalidDocument;
            result.message = "Malformed or duplicate scenario coverage report";
            result.reports.clear();
            return result;
        }
        result.reports.push_back(std::move(report));
    }

    result.status = ScenarioCoverageJsonStatus::Success;
    return result;
}
