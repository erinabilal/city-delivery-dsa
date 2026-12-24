#pragma once

using namespace std;

namespace delivery {

// the ten-corner city used by the tests and the load demo button.
inline constexpr const char* kDemoMap = R"(10 15 // 10 nodes and 15 roads
0 0 0 Depot             // id, x, y 
1 2 0 Old Town
2 4 0 Market
3 6 0 Station
4 6 2 Harbor
5 4 2 Hill
6 2 2 Park
7 0 2 West End
8 2 4 Industrial
9 6 4 Airport
0 1 4             //from, to, mins
1 2 3
2 3 2
3 4 5
0 7 6
7 6 2
6 5 3
5 4 5
1 6 5
2 5 1
6 8 5
5 8 4
8 9 3
4 9 8
7 8 9
)";

inline constexpr const char* kDemoOrders = R"(Ada,Bob,2,0,3
Cara,Dan,1,2,9
Eve,Finn,4,0,6            //sender, recepient, weight, priority, destiniation
Gina,Hank,1,5,4
Ivy,Jo,3,2,8
)";

}  // namespace delivery
