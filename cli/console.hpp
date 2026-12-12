#pragma once

#include "simulation.hpp"

#include <cstdint>
#include <iosfwd>
#include <memory>
#include <string>

namespace delivery {

// Menu loop over a simulation. Reads one answer per line so a test can
// feed a script, and so names with spaces stay intact.
class Console {
public:
    Console(std::istream& in, std::ostream& out);

    // Returns when the user quits or the input ends.
    void run();

private:
    enum class Read { Ok, Bad, End };

    void print_menu();
    Read read_line(const char* prompt, std::string& line);
    Read read_int(const char* prompt, int& value);
    Read read_u32(const char* prompt, std::uint32_t& value);

    void load_map();
    void add_truck();
    void add_order();
    void load_orders();
    void dispatch();
    void step_once();
    void run_until_idle();
    void show_trucks();
    void show_orders();
    void search_order();
    void show_log();
    void save_log();
    void generate();
    void choose_method();
    void set_road(bool open);
    void print_comparison();

    bool ready();
    void count_states(int& pending, int& transit, int& delivered, int& delayed) const;
    void print_order(const Order& order, bool with_times);

    std::istream& in_;
    std::ostream& out_;
    std::unique_ptr<Simulation> sim_;
    bool eof_ = false;
};

}  // namespace delivery
