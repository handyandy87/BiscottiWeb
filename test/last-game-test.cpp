#include "../src/LastGameFile.h"

#include <cassert>
#include <fstream>
#include <unistd.h>

using namespace BiscottiWeb;

int main()
{
    constexpr uint64_t game = 0x000500001010EC00ULL;
    constexpr uint64_t self = 0x000500101004E100ULL;
    const std::string header = "1\n000500001010EC00\n1000\n";
    const std::string name = "マリオカート 8";
    const std::string good = header + name + "\n";
    char record[LastGame::kMaxFile + 1];
    size_t size = LastGame::format(record, game, 1000, name);
    assert(std::string_view(record, size) == good);
    assert(LastGame::parse(good, 1000, self).name == name);
    assert(LastGame::parse(good, 1599, self).name == name);
    assert(LastGame::parse(good, 1600, self).name.empty());
    assert(LastGame::parse(good, 999, self).name.empty());
    assert(LastGame::parse(good, 1000, game).name.empty());
    assert(!LastGame::format(record, self, 1000, name));

    auto reject = [](std::string_view text) {
        assert(LastGame::parse(text, 1000, self).name.empty());
    };
    for (size_t n = 0; n < good.size(); ++n)
        reject(std::string_view(good).substr(0, n));
    reject("2" + good.substr(1));
    reject("1\n0005001010040100\n1000\nMenu\n");
    reject("1\n000500101004E100\n1000\nHealth and Safety\n");
    reject("1\n000500301001210A\n1000\nBrowser\n");
    reject("1\n0005000F12345678\n1000\nHomebrew\n");
    reject("1\n0005000013374842\n1000\nHomebrew Launcher\n");
    reject("1\n000500001010EC0z\n1000\nBad ID\n");
    reject("1\n000500001010EC00\n1000x\nBad time\n");
    reject("1\n000500001010EC00\n18446744073709551616\nOverflow\n");
    reject(good + "extra\n");
    reject(header + std::string("a\0b\n", 4));
    for (auto bad : { "", "   ", "a\nb", "a\rb", "a\tb", "a\u2028b", "\x80", "\xc0\xaf",
             "\xc3", "\xe0\x80\x80", "\xed\xa0\x80", "\xf4\x90\x80\x80", "\xf0\x90\x80x" }) {
        reject(header + bad + "\n");
        assert(!LastGame::format(record, game, 1000, bad));
    }
    std::string longest(LastGame::kMaxName, 'a');
    assert(LastGame::parse(header + longest + "\n", 1000, self).name == longest);
    reject(header + longest + "x\n");
    assert(!LastGame::format(record, game, 1000, longest + "x"));

    // A disabled read leaves the file alone. An override still consumes it.
    char path[] = "build/last-game-XXXXXX";
    int fd = mkstemp(path);
    assert(fd >= 0);
    close(fd);
    auto save = [&](const std::string& text) {
        std::ofstream out(path, std::ios::binary);
        out << text;
        out.close();
        assert(out.good());
    };
    save(good);
    assert(balloonTitle(path, 1000, self, "0", nullptr).name.empty());
    assert(balloonTitle(path, 1000, self, "0", "Override").name == "Override");
    assert(balloonTitle(path, 1000, self, nullptr, nullptr).name == name);
    assert(access(path, F_OK) != 0);
    assert(takeLastGame(path, 1000, self).name.empty());
    save(good);
    assert(balloonTitle(path, 1000, self, "1", "Override").name == "Override");
    assert(access(path, F_OK) != 0);
    for (auto text : { good, header, good + std::string(4096, 'x') }) {
        save(text);
        assert(takeLastGame(path, text == good ? 1600 : 1000, self).name.empty());
        assert(access(path, F_OK) != 0);
    }
    std::puts("last-game-test: all passed");
}
