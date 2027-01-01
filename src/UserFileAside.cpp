#include "UserFileAside.h"

#include "CardFile.h"

#include <cerrno>
#include <cstdio>
#include <ctime>
#include <sys/stat.h>
#include <utility>
#include <wiiucompat.h>

namespace BiscottiWeb {

bool UserFileAside::read(const std::string& path, std::string& text, size_t maxBytes)
{
    // Finish a save that left a .new file before reading.
    wiiu_recover_file(path.c_str());
    bool ok = Present::readFile(path, text, maxBytes);
    m_unread->store(!ok && errno != ENOENT);
    return ok;
}

bool UserFileAside::setAside(const std::string& path) const
{
    if (!unread())
        return true;
    struct stat info;
    if (stat(path.c_str(), &info)) {
        if (errno != ENOENT)
            return false;
        m_unread->store(false);
        return true;
    }

    time_t now = time(nullptr);
    struct tm utc { };
    gmtime_r(&now, &utc);
    char stamp[32] { };
    strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", &utc);
    std::string base = path.substr(0, path.rfind('.')) + "-unread-" + stamp;
    std::string aside = base + ".txt";
    for (size_t count = 2; !stat(aside.c_str(), &info); ++count)
        aside = base + "-" + std::to_string(count) + ".txt";
    if (errno != ENOENT || rename(path.c_str(), aside.c_str()))
        return false;

    m_unread->store(false);
    size_t name = path.rfind('/') + 1;
    if (m_log)
        m_log("%s: %s couldn't be read and was set aside as %s", m_topic, path.c_str() + name,
            aside.c_str() + name);
    return true;
}

bool UserFileAside::write(const std::string& path, const std::string& contents) const
{
    size_t slash = path.rfind('/');
    if (slash != std::string::npos)
        mkdir(path.substr(0, slash).c_str(), 0777);
    if (!setAside(path))
        return false;
    return !wiiu_save_file(path.c_str(), contents.data(), contents.size())
        || !wiiu_save_file(path.c_str(), contents.data(), contents.size());
}

void UserFileAside::save(std::string path, std::string contents) const
{
    struct Save {
        UserFileAside file;
        std::string path;
        std::string contents;
    };
    wiiu_writer_call([](void* context) {
        std::unique_ptr<Save> job(static_cast<Save*>(context));
        if (!job->file.write(job->path, job->contents) && job->file.m_log) {
            size_t name = job->path.rfind('/') + 1;
            job->file.m_log("%s: %s not written on the SD card", job->file.m_topic,
                job->path.c_str() + name);
        }
    }, new Save { *this, std::move(path), std::move(contents) });
}

} // namespace BiscottiWeb
