#include "console.hpp"

#include <iostream>

int main() {
    delivery::Console console(std::cin, std::cout);
    console.run();
    return 0;
}
