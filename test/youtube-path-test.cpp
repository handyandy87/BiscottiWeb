// Mac checks of YouTubePath.h: watch and short links give the embed page, everything else gives none.
#include "../src/YouTubePath.h"

#include <cstdio>

using namespace BiscottiWeb;

static int failures;

static void check(bool ok, const char* what)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        ++failures;
    }
}

static bool embeds(const char* url, const char* embed)
{
    return youTubeEmbedAddress(url) == embed;
}

static bool none(const char* url)
{
    return youTubeEmbedAddress(url).empty() && youTubeWatchId(url).empty();
}

int main()
{
    const char* embed = "https://www.youtube.com/embed/dQw4w9WgXcQ";
    check(embeds("https://www.youtube.com/watch?v=dQw4w9WgXcQ", embed), "a desktop watch address");
    check(embeds("https://m.youtube.com/watch?v=dQw4w9WgXcQ", embed), "a mobile watch address");
    check(embeds("https://youtube.com/watch?v=dQw4w9WgXcQ", embed), "a bare host watch address");
    check(embeds("http://www.youtube.com/watch?v=dQw4w9WgXcQ", embed), "plain http");
    check(embeds("HTTPS://WWW.YouTube.com/watch?v=dQw4w9WgXcQ", embed), "scheme and host in any case");
    check(embeds("https://youtu.be/dQw4w9WgXcQ", embed), "a short link");
    check(embeds("https://youtu.be/dQw4w9WgXcQ?t=42&si=abcdef", embed), "a short link's query goes");
    check(embeds("https://www.youtube.com/shorts/dQw4w9WgXcQ", embed), "a Shorts address");
    check(embeds("https://www.youtube.com/watch?v=dQw4w9WgXcQ&list=PL0123456789&index=3&t=10s", embed), "the watch query goes");
    check(embeds("https://www.youtube.com/watch?feature=share&v=dQw4w9WgXcQ", embed), "v anywhere in the query");
    check(embeds("https://www.youtube.com/watch?v=dQw4w9WgXcQ#t=30", embed), "a fragment goes");
    check(embeds("https://www.youtube.com/watch?v=a_b-C1d2E3f", "https://www.youtube.com/embed/a_b-C1d2E3f"), "- and _ are id characters");

    check(none("https://www.youtube.com/watch?v=dQw4w9WgXc"), "a 10 character id");
    check(none("https://www.youtube.com/watch?v=dQw4w9WgXcQQ"), "a 12 character id");
    check(none("https://www.youtube.com/watch?v=dQw4w9Wg%58cQ"), "an escaped character in the id");
    check(none("https://www.youtube.com/watch?v=dQw4w9Wg.cQ"), "a dot in the id");
    check(none("https://www.youtube.com/watch?vv=dQw4w9WgXcQ"), "a parameter that only ends in v");
    check(none("https://www.youtube.com/watch"), "no query");
    check(none("https://www.youtube.com/watch?v="), "an empty id");
    check(none("https://youtu.be/"), "a short link with no id");
    check(none("https://www.youtube.com/embed/dQw4w9WgXcQ"), "the embed page itself");
    check(none("https://www.youtube.com/"), "the home page");
    check(none("https://www.youtube.com/results?search_query=dQw4w9WgXcQ"), "a search");
    check(none("https://www.youtube.com/channel/dQw4w9WgXcQ"), "a channel");

    check(none("https://evil.example/watch?v=dQw4w9WgXcQ"), "an unrelated host");
    check(none("https://www.youtube.com.evil.example/watch?v=dQw4w9WgXcQ"), "a host that only starts like YouTube's");
    check(none("https://notyoutube.com/watch?v=dQw4w9WgXcQ"), "a host that only ends like YouTube's");
    check(none("https://www.youtube.com@evil.example/watch?v=dQw4w9WgXcQ"), "a user name in front of another host");
    check(none("https://www.youtube.com:8080/watch?v=dQw4w9WgXcQ"), "a port");
    check(none("https://evil.example/?u=https://www.youtube.com/watch?v=dQw4w9WgXcQ"), "a watch address inside another's query");
    check(none("ftp://www.youtube.com/watch?v=dQw4w9WgXcQ"), "another scheme");
    check(none("javascript:alert(1)//www.youtube.com/watch?v=dQw4w9WgXcQ"), "a script address");
    check(none("www.youtube.com/watch?v=dQw4w9WgXcQ"), "no scheme");
    check(none(""), "an empty address");

    if (failures)
        return 1;
    printf("youtube-path-test ok\n");
    return 0;
}
