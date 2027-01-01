// Downloads the Block Ads lists on a thread of its own and puts adblock.txt together from them.
// Over the media layer's CurlFetcher, so the same libcurl and CA bundle as the rest of the app. The
// old list stays on the card until a new one has come down whole and been checked.

#pragma once

#include "AdListUpdate.h"

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace BiscottiWeb {

struct AdListFetchOptions {
    // PEM roots; empty for libcurl's own.
    std::string caFile;
    // For the Mac tests' proxy; empty on the console.
    std::string proxy;
    // Called on the download thread before each list to set the request's proxy and whether it
    // takes the console's, so a list follows the proxy chosen at the time. Null keeps proxy above.
    std::function<void(std::string& proxy, bool& consoleProxy)> pickProxy;
    std::string userAgent;
    long connectSeconds { kAdListConnectSeconds };
    long stallSeconds { kAdListStallSeconds };
    long totalSeconds { kAdListTotalSeconds };
    uint64_t maxBytes { kAdListDownloadMaxBytes };
    // Saves data as path whole or not at all, keeping the old file when it fails. wiiu_save_file on
    // the console.
    std::function<bool(const std::string& path, const std::string& data)> save;
};

struct AdListOutcome {
    std::string name;
    std::string url;
    AdListResult result { AdListResult::Unreachable };
    // What curl or the check said, for the log.
    std::string detail;
    int status { 0 };
    uint64_t bytes { 0 };
    unsigned dropped { 0 };
    double seconds { 0 };
    AdListMeta meta;
};

// Fetches one list from url into folder/<name>.txt, network rules only. previous has what the last
// fetch kept, for If-None-Match and If-Modified-Since, null for an unconditional fetch. received
// and total follow the body as it comes in. now is the time to stamp meta with.
AdListOutcome fetchAdList(const AdListFetchOptions&, const AdListSource&, const std::string& url, const std::string& folder,
    const AdListMeta* previous, int64_t now, const std::atomic<bool>& stop, std::atomic<uint64_t>& received, std::atomic<uint64_t>& total);

// The lists named, in order, from folder/<name>.txt, one after the other. False when one can't be
// read.
bool joinAdLists(const std::string& folder, const std::vector<std::string>& names, std::string& out);

// One run of the updater: the lists to fetch, then which go into adblock.txt.
struct AdListPlan {
    struct Fetch {
        AdListSource source;
        std::string url;
        // Ask with If-None-Match and If-Modified-Since. Off for Update List with no list file there.
        bool conditional { true };
    };
    std::vector<Fetch> fetch;
    std::vector<std::string> join;
    // lists.txt as it stands.
    std::vector<AdListMeta> meta;
    int64_t now { 0 };
};

struct AdListReport {
    std::vector<AdListOutcome> outcomes;
    // lists.txt after the run. error says so when it couldn't be saved.
    std::vector<AdListMeta> meta;
    // adblock.txt was saved again, so the engine has to read it again.
    bool joined { false };
    // The first failure's line for Settings, empty when everything worked.
    std::string error;
    double seconds { 0 };
};

class AdListUpdater {
public:
    // dataDir is Biscotti Web's folder, the one adblock.txt goes in.
    AdListUpdater(AdListFetchOptions, std::string dataDir);
    ~AdListUpdater();

    // False when a run is still going or its thread won't start.
    bool start(AdListPlan);
    void cancel();
    bool running() const { return m_running; }
    // The list coming down and how far along it is.
    void progress(std::string& title, uint64_t& received, uint64_t& total) const;
    // A finished run's report, once.
    bool take(AdListReport&);

private:
    void run(AdListPlan);

    AdListFetchOptions m_options;
    std::string m_dataDir;
    std::thread m_thread;
    std::atomic<bool> m_stop { false };
    std::atomic<bool> m_running { false };
    std::atomic<uint64_t> m_received { 0 };
    std::atomic<uint64_t> m_total { 0 };
    mutable std::mutex m_lock;
    std::string m_title;
    bool m_done { false };
    AdListReport m_report;
};

} // namespace BiscottiWeb
