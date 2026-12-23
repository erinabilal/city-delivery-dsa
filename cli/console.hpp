#pragma once

#include "simulation.hpp"

#include <cstdint>
#include <iosfwd>
#include <memory>
#include <string>


using namespace std;
namespace delivery {

// menu loop over a simulation. reads one answer per line so a test can
// feed a script, and so names with spaces stay intact.
class Console {
public:
    // read commands from in and print answers to out.
    Console(istream& in, ostream& out);

    // keep showing the menu until the user quits or the input ends.
    void run();

private:
    enum class Read { Ok, Bad, End };

    // print the numbered menu.
    void print_menu();
    // read one line. bad input and end-of-file are separate results.
    Read read_line(const char* prompt, string& line);
    // read a whole integer, or report that the line was junk.
    Read read_int(const char* prompt, int& value);
    // read an unsigned integer, used for the generator seed.
    Read read_u32(const char* prompt, uint32_t& value);

    // ask for a map path and start a simulation.
    void load_map();
    // ask for a capacity and add a truck.
    void add_truck();
    // ask for one order and accept it.
    void add_order();
    // ask for an order file and load the batch.
    void load_orders();
    // send trucks out and print the route comparison.
    void dispatch();
    // advance the simulation by one minute.
    void step_once();
    // keep stepping until every truck is done.
    void run_until_idle();
    // print each truck, its stops, and its cargo.
    void show_trucks();
    // print every order and its state.
    void show_orders();
    // look up one tracking id.
    void search_order();
    // print the delivery log.
    void show_log();
    // write the log to a csv file.
    void save_log();
    // ask for a seed and write a generated city.
    void generate();
    // switch between nearest neighbour and 2-opt.
    void choose_method();
    // close or reopen one road.
    void set_road(bool open);
    // print nearest neighbour next to 2-opt.
    void print_comparison();

    // true once a map has been loaded.
    bool ready();
    // count orders in each package state.
    void count_states(int& pending, int& transit, int& delivered, int& delayed) const;
    // print one order, optionally with its times.
    void print_order(const Order& order, bool with_times);

    istream& in_;
    ostream& out_;
    unique_ptr<Simulation> sim_;
    bool eof_ = false;
};

}  // namespace delivery
