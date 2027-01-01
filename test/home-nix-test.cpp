#include "HomeNix.h"

#include <cstdio>

using namespace BiscottiWeb;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

int main()
{
    HomeNixTimer nix(78);
    CHECK(!nix.pressed(0));
    CHECK(!nix.visible(10));
    CHECK(nix.refuse(true));
    CHECK(!nix.refuse(true));
    CHECK(nix.refusing());
    CHECK(nix.pressed(1000));
    CHECK(nix.visible(1000) && nix.frame(1000) == 0);
    CHECK(nix.visible(1000 + 1200));
    CHECK(!nix.visible(1000 + 1400));
    CHECK(nix.pressed(3000));
    CHECK(nix.visible(3100));
    CHECK(nix.refuse(false));
    CHECK(!nix.pressed(3500));
    CHECK(HomeNixTimer::loadingRefuses(true, 4999));
    CHECK(!HomeNixTimer::loadingRefuses(true, 5000));
    CHECK(!HomeNixTimer::loadingRefuses(false, 100));
    printf(failures ? "home-nix-test: %d failed\n" : "home-nix-test: all passed\n", failures);
    return failures != 0;
}
