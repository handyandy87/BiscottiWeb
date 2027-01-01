#pragma once

#include <atomic>
#include <cstddef>
#include <memory>
#include <string>

namespace BiscottiWeb {

class UserFileAside {
public:
    using Log = void (*)(const char*, ...);

    UserFileAside(const char* topic, Log log)
        : m_topic(topic)
        , m_log(log)
    {
    }

    bool read(const std::string& path, std::string& text, size_t maxBytes);
    bool unread() const { return m_unread->load(); }
    // Writes on the writer thread, setting aside an unread .txt file first.
    bool write(const std::string& path, const std::string& contents) const;
    // Runs write on the writer thread and logs a failed save.
    void save(std::string path, std::string contents) const;

private:
    bool setAside(const std::string& path) const;

    const char* m_topic;
    Log m_log;
    std::shared_ptr<std::atomic<bool>> m_unread { std::make_shared<std::atomic<bool>>(false) };
};

} // namespace BiscottiWeb
