#include "AdListDownload.h"

#include "AdBlock.h"

#include "CardFile.h"
#include "CurlFetcher.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <exception>
#include <strings.h>
#include <sys/stat.h>

namespace BiscottiWeb {

namespace {

double secondsSince(std::chrono::steady_clock::time_point start)
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

// The value of a "Name: value" header line when its name is name, else null.
const char* headerValue(const std::string& line, const char* name)
{
    size_t length = strlen(name);
    if (line.size() <= length || strncasecmp(line.c_str(), name, length) || line[length] != ':')
        return nullptr;
    const char* value = line.c_str() + length + 1;
    while (*value == ' ' || *value == '\t')
        ++value;
    return value;
}

bool exists(const std::string& path)
{
    struct stat info;
    return !stat(path.c_str(), &info) && S_ISREG(info.st_mode) && info.st_size > 0;
}

} // namespace

AdListOutcome fetchAdList(const AdListFetchOptions& options, const AdListSource& source, const std::string& url, const std::string& folder,
    const AdListMeta* previous, int64_t now, const std::atomic<bool>& stop, std::atomic<uint64_t>& received, std::atomic<uint64_t>& total)
{
    auto start = std::chrono::steady_clock::now();
    AdListOutcome outcome;
    outcome.name = source.name;
    outcome.url = url;
    received = 0;
    total = 0;

    std::string body;
    bool tooBig = false;
    bool notAList = false;
    std::string etag;
    std::string lastModified;
    Media::CurlFetcher::Options fetchOptions;
    fetchOptions.caFile = options.caFile;
    fetchOptions.proxy = options.proxy;
    if (options.pickProxy)
        options.pickProxy(fetchOptions.proxy, fetchOptions.consoleProxy);
    fetchOptions.userAgent = options.userAgent;
    fetchOptions.connectSeconds = options.connectSeconds;
    fetchOptions.stallSeconds = options.stallSeconds;
    fetchOptions.totalSeconds = options.totalSeconds;
    std::string path = folder + "/" + source.name + ".txt";
    if (previous && exists(path)) {
        if (!previous->etag.empty())
            fetchOptions.headers.push_back("If-None-Match: " + previous->etag);
        if (!previous->lastModified.empty())
            fetchOptions.headers.push_back("If-Modified-Since: " + previous->lastModified);
    }
    // The headers of a redirect come through too, so each answer's start clears what the last said.
    fetchOptions.onHeader = [&](const std::string& line) {
        if (!line.compare(0, 5, "HTTP/")) {
            etag.clear();
            lastModified.clear();
            total = 0;
        } else if (const char* value = headerValue(line, "ETag")) {
            etag = value;
        } else if (const char* value = headerValue(line, "Last-Modified")) {
            lastModified = value;
        } else if (const char* value = headerValue(line, "Content-Length")) {
            unsigned long long length = strtoull(value, nullptr, 10);
            total = length;
            if (length > options.maxBytes)
                tooBig = true;
        }
    };
    fetchOptions.onBody = [&](const uint8_t* data, size_t size) {
        if (tooBig || stop)
            return false;
        if (body.size() + size > options.maxBytes) {
            tooBig = true;
            return false;
        }
        bool checked = body.size() >= 32;
        body.append(reinterpret_cast<const char*>(data), size);
        received = body.size();
        // The first line says whether it's a list at all, so a page of HTML stops here.
        if (!checked && body.size() >= 32 && !startsLikeAdList(body)) {
            notAList = true;
            return false;
        }
        return true;
    };
    Media::CurlFetcher fetcher(std::move(fetchOptions));
    auto response = fetcher.get(url, stop);
    outcome.status = response.status;
    outcome.bytes = body.size();
    outcome.detail = response.error;
    auto finish = [&](AdListResult result) {
        outcome.result = result;
        outcome.seconds = secondsSince(start);
        return outcome;
    };
    if (stop)
        return finish(AdListResult::Canceled);
    if (tooBig)
        return finish(AdListResult::TooBig);
    if (notAList)
        return finish(AdListResult::NotAList);
    if (response.status == 304 && previous) {
        outcome.meta = *previous;
        outcome.meta.checked = now;
        return finish(AdListResult::Unchanged);
    }
    if (!response.error.empty() || response.status != 200)
        return finish(AdListResult::Unreachable);
    if (!startsLikeAdList(body))
        return finish(AdListResult::NotAList);

    AdListHeader header;
    std::string kept = networkRulesOnly(body, header, outcome.dropped);
    body.clear();
    body.shrink_to_fit();
    if (!header.rules)
        return finish(AdListResult::NotAList);
    if (!options.save || !options.save(path, kept))
        return finish(AdListResult::SaveFailed);
    outcome.meta.name = source.name;
    outcome.meta.etag = etag;
    outcome.meta.lastModified = lastModified;
    outcome.meta.checked = now;
    outcome.meta.expires = header.expires;
    outcome.meta.rules = header.rules;
    outcome.meta.title = header.title.empty() ? source.title : header.title;
    outcome.meta.version = header.version;
    return finish(AdListResult::Updated);
}

bool joinAdLists(const std::string& folder, const std::vector<std::string>& names, std::string& out)
{
    out.clear();
    for (const auto& name : names) {
        std::string text;
        if (!Present::readFile(folder + "/" + name + ".txt", text, SIZE_MAX))
            return false;
        out += text;
        if (!text.empty() && text.back() != '\n')
            out += '\n';
    }
    return true;
}

AdListUpdater::AdListUpdater(AdListFetchOptions options, std::string dataDir)
    : m_options(std::move(options))
    , m_dataDir(std::move(dataDir))
{
}

AdListUpdater::~AdListUpdater()
{
    cancel();
    if (m_thread.joinable())
        m_thread.join();
}

bool AdListUpdater::start(AdListPlan plan)
{
    if (m_running)
        return false;
    if (m_thread.joinable())
        m_thread.join();
    m_stop = false;
    m_running = true;
    {
        std::lock_guard<std::mutex> hold(m_lock);
        m_done = false;
        m_title.clear();
    }
    try {
        m_thread = std::thread([this, plan = std::move(plan)]() mutable { run(std::move(plan)); });
    } catch (const std::exception&) {
        m_running = false;
        return false;
    }
    return true;
}

void AdListUpdater::cancel()
{
    m_stop = true;
}

void AdListUpdater::progress(std::string& title, uint64_t& received, uint64_t& total) const
{
    std::lock_guard<std::mutex> hold(m_lock);
    title = m_title;
    received = m_received;
    total = m_total;
}

bool AdListUpdater::take(AdListReport& report)
{
    std::lock_guard<std::mutex> hold(m_lock);
    if (!m_done)
        return false;
    report = std::move(m_report);
    m_report = { };
    m_done = false;
    return true;
}

void AdListUpdater::run(AdListPlan plan)
{
    auto start = std::chrono::steady_clock::now();
    AdListReport report;
    report.meta = plan.meta;
    std::string folder = m_dataDir + "/" + kAdListFolder;
    mkdir(folder.c_str(), 0777);
    bool changed = false;
    for (const auto& fetch : plan.fetch) {
        {
            std::lock_guard<std::mutex> hold(m_lock);
            m_title = fetch.source.title;
        }
        const AdListMeta* previous = fetch.conditional ? findAdListMeta(report.meta, fetch.source.name) : nullptr;
        AdListMeta last = previous ? *previous : AdListMeta { };
        auto outcome = fetchAdList(m_options, fetch.source, fetch.url, folder, previous ? &last : nullptr, plan.now, m_stop, m_received, m_total);
        if (outcome.result == AdListResult::Updated || outcome.result == AdListResult::Unchanged)
            putAdListMeta(report.meta, outcome.meta);
        if (outcome.result == AdListResult::Updated)
            changed = true;
        else if (outcome.result != AdListResult::Unchanged && report.error.empty())
            report.error = adListError(outcome.result, fetch.url);
        report.outcomes.push_back(outcome);
        if (m_stop)
            break;
    }
    // adblock.txt is put together again when a list in it changed, or when which lists go in did.
    bool wantJoin = !m_stop && (changed || plan.fetch.empty() || !exists(m_dataDir + "/adblock.txt"));
    if (wantJoin && !plan.join.empty()) {
        std::string joined;
        bool everyList = true;
        for (const auto& name : plan.join)
            everyList = everyList && findAdListMeta(report.meta, name.c_str()) && exists(folder + "/" + name + ".txt");
        bool tooBig = false;
        if (everyList && joinAdLists(folder, plan.join, joined)) {
            // One the filter wouldn't read doesn't take the place of the working one.
            tooBig = joined.size() > kAdBlockListMaxBytes;
            report.joined = !tooBig && m_options.save && m_options.save(m_dataDir + "/adblock.txt", joined);
        }
        if (!report.joined && report.error.empty())
            report.error = adListError(tooBig ? AdListResult::TooBig : AdListResult::SaveFailed, { });
    }
    // With a new list that didn't get into adblock.txt, from a failure or a cancel, the lists lose
    // their ETag and date. The next update then fetches them whole and puts adblock.txt together again
    // rather than hearing they're unchanged. After a cancel they keep their last check's time too, so
    // a list that was past its expiry still is.
    if (!report.joined && (wantJoin || changed)) {
        for (auto& meta : report.meta) {
            if (std::find(plan.join.begin(), plan.join.end(), meta.name) != plan.join.end()) {
                meta.etag.clear();
                meta.lastModified.clear();
                const AdListMeta* previous = wantJoin ? nullptr : findAdListMeta(plan.meta, meta.name.c_str());
                if (previous)
                    meta.checked = previous->checked;
            }
        }
    }
    std::string metaText = adListMetaText(report.meta);
    std::string oldMeta;
    Present::readFile(folder + "/" + kAdListMetaName, oldMeta, SIZE_MAX);
    if (metaText != oldMeta && m_options.save && !m_options.save(folder + "/" + kAdListMetaName, metaText) && report.error.empty())
        report.error = adListError(AdListResult::SaveFailed, { });
    report.seconds = secondsSince(start);
    std::lock_guard<std::mutex> hold(m_lock);
    m_report = std::move(report);
    m_done = true;
    m_title.clear();
    m_running = false;
}

} // namespace BiscottiWeb
