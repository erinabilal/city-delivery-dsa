// doctest's main lives in this file only.
// Other test files include doctest.h and must not define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "version.hpp"

TEST_CASE("core include path is wired to the test target") {
    CHECK(delivery::kVersionMajor == 0);
    CHECK(delivery::kVersionMinor == 1);
    CHECK(delivery::kVersionPatch == 0);
}
