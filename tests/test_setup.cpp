// doctest's main lives in this file only.
// other test files include doctest.h and must not define doctest_config_implement_with_main.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "version.hpp"


using namespace std;
// checks that the test target can see the core headers.
TEST_CASE("core include path is wired to the test target") {
    CHECK(delivery::kVersionMajor == 0);
    CHECK(delivery::kVersionMinor == 1);
    CHECK(delivery::kVersionPatch == 0);
}
