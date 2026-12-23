#include "console.hpp"

#include <iostream>


using namespace std;
// start the console menu on stdin and stdout.
int main() {
    delivery::Console console(cin, cout);
    console.run();
    return 0;
}
