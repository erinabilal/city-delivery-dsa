#include "generator.hpp"
#include "samples.hpp"
#include "simulation.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace {

enum class Act {
    Demo,
    Dispatch,
    Step,
    Play,
    Reset,
    Nearest,
    TwoOpt,
    Speed,
    Order,
    Truck,
    Generate,
    Find,
    Packages,
    Trucks,
    Log,
};

enum class Recipe { Empty, Demo, Generated };

struct Rect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;

    bool contains(int px, int py) const {
        return px >= x && py >= y && px < x + w && py < y + h;
    }
};

struct Point {
    double x = 0;
    double y = 0;
};

struct Button {
    Act act;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

struct FieldBox {
    std::string* value = nullptr;
    const char* label = "";
    bool numeric = false;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

const char* kind_name(delivery::LogKind kind) {
    switch (kind) {
    case delivery::LogKind::Accepted:
        return "Accepted";
    case delivery::LogKind::Selected:
        return "Selected";
    case delivery::LogKind::InTransit:
        return "InTransit";
    case delivery::LogKind::Delivered:
        return "Delivered";
    case delivery::LogKind::Delayed:
        return "Delayed";
    case delivery::LogKind::Rerouted:
        return "Rerouted";
    }
    return "";
}

double segment_distance(double px, double py, double ax, double ay, double bx, double by) {
    const double dx = bx - ax;
    const double dy = by - ay;
    const double len2 = dx * dx + dy * dy;
    double t = 0;
    if (len2 > 0) {
        t = ((px - ax) * dx + (py - ay) * dy) / len2;
    }
    if (t < 0) {
        t = 0;
    }
    if (t > 1) {
        t = 1;
    }
    const double qx = ax + t * dx;
    const double qy = ay + t * dy;
    return std::hypot(px - qx, py - qy);
}

std::string join_ids(const std::vector<int>& ids) {
    std::string text;
    for (std::size_t i = 0; i < ids.size(); ++i) {
        if (i != 0) {
            text.push_back(' ');
        }
        text += std::to_string(ids[i]);
    }
    return text;
}

class Desk {
public:
    Desk() {
        bg = RGB(228, 228, 228);
        panel = RGB(242, 242, 242);
        paper = RGB(255, 255, 255);
        ink = RGB(28, 28, 28);
        muted = RGB(92, 92, 92);
        line = RGB(180, 180, 180);
        button_face = RGB(243, 243, 243);
        route = RGB(44, 82, 116);
        closed = RGB(141, 59, 59);
        truck_color = RGB(138, 90, 18);
        white = RGB(255, 255, 255);
        status_bg = RGB(44, 82, 116);
        select_bg = RGB(214, 226, 236);
        status = "Load the demo, or generate a city.";
    }

    void resize(int next_width, int next_height) {
        if (next_width < 640) {
            next_width = 640;
        }
        if (next_height < 480) {
            next_height = 480;
        }
        width = next_width;
        height = next_height;
    }

    void paint(HDC window_dc) {
        HDC mem = CreateCompatibleDC(window_dc);
        HBITMAP bitmap = CreateCompatibleBitmap(window_dc, width, height);
        HGDIOBJ old_bitmap = SelectObject(mem, bitmap);
        HFONT font = CreateFontA(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                 CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
        HGDIOBJ old_font = SelectObject(mem, font);
        dc = mem;

        place();
        fit();
        fill(0, 0, width, height, bg);
        fill(0, 40, width, 24, status_bg);
        draw_text(10, 56, status, white);
        fill(0, 64, 248, std::max(0, table_top - 64), panel);
        fill(map.x, map.y, map.w, map.h, paper);
        stroke(map.x, map.y, map.w, map.h, line);
        fill(truck_panel.x, truck_panel.y, truck_panel.w, truck_panel.h, panel);
        stroke(truck_panel.x, truck_panel.y, truck_panel.w, truck_panel.h, line);
        fill(0, table_top, width, height - table_top, panel);

        for (const Button& button : buttons) {
            draw_button(button);
        }
        for (std::size_t i = 0; i < fields.size(); ++i) {
            draw_field(fields[i], static_cast<int>(i) == focus);
        }
        draw_map();
        draw_truck_panel();
        draw_table();

        BitBlt(window_dc, 0, 0, width, height, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old_font);
        SelectObject(mem, old_bitmap);
        DeleteObject(font);
        DeleteObject(bitmap);
        DeleteDC(mem);
        dc = nullptr;
    }

    void on_button(int px, int py, int button) {
        place();
        fit();
        if (button == 4 || button == 5) {
            if (table.contains(px, py)) {
                scroll += button == 4 ? -1 : 1;
            }
            return;
        }
        if (button != 1) {
            return;
        }
        focus = -1;
        for (std::size_t i = 0; i < fields.size(); ++i) {
            const FieldBox& box = fields[i];
            if (px >= box.x && py >= box.y && px < box.x + box.w && py < box.y + box.h) {
                focus = static_cast<int>(i);
                return;
            }
        }
        for (const Button& item : buttons) {
            if (px >= item.x && py >= item.y && px < item.x + item.w && py < item.y + item.h) {
                run(item.act);
                return;
            }
        }
        if (map.contains(px, py)) {
            click_map(px, py);
            return;
        }
        if (table.contains(px, py)) {
            click_table(py);
        }
    }

    void on_char(char typed) {
        if (focus < 0 || focus >= static_cast<int>(fields.size())) {
            return;
        }
        FieldBox& box = fields[static_cast<std::size_t>(focus)];
        if (typed == '\b') {
            if (!box.value->empty()) {
                box.value->pop_back();
            }
        } else if (typed == 27 || typed == '\r') {
            focus = -1;
        } else if (typed >= 32 && typed < 127) {
            const bool digit = typed >= '0' && typed <= '9';
            if ((!box.numeric || digit) && box.value->size() < 24) {
                box.value->push_back(typed);
            }
        }
    }

    void tick() {
        if (!playing || sim == nullptr) {
            playing = false;
            return;
        }
        const Motion before = motion();
        if (before.driving == 0) {
            playing = false;
            if (before.waiting) {
                status = "A truck is waiting for a road to reopen.";
            } else {
                describe("Idle");
            }
            return;
        }
        try {
            sim->step();
        } catch (const std::exception& ex) {
            playing = false;
            status = ex.what();
            return;
        }
        const Motion after = motion();
        if (after.driving == 0 && after.waiting) {
            playing = false;
            status = "A truck is waiting for a road to reopen.";
            return;
        }
        describe(after.driving > 0 ? "Driving" : "Idle");
    }

    bool playing = false;

    int frame_wait_ms() const {
        if (!playing) {
            return 200;
        }
        const int slice = 420 / std::max(1, speed);
        return std::max(40, slice);
    }

private:
    struct Motion {
        int driving = 0;
        bool waiting = false;
    };

    struct View {
        double minx = 0;
        double miny = 0;
        double scale = 1;
        int origin_x = 0;
        int bottom = 0;
        bool ready = false;
    };

    void fill(int x, int y, int w, int h, COLORREF pixel) {
        if (w <= 0 || h <= 0 || dc == nullptr) {
            return;
        }
        RECT rect{x, y, x + w, y + h};
        HBRUSH brush = CreateSolidBrush(pixel);
        FillRect(dc, &rect, brush);
        DeleteObject(brush);
    }

    void stroke(int x, int y, int w, int h, COLORREF pixel) {
        if (w <= 0 || h <= 0 || dc == nullptr) {
            return;
        }
        HPEN pen = CreatePen(PS_SOLID, 1, pixel);
        HGDIOBJ old_pen = SelectObject(dc, pen);
        HGDIOBJ old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
        ::Rectangle(dc, x, y, x + w, y + h);
        SelectObject(dc, old_brush);
        SelectObject(dc, old_pen);
        DeleteObject(pen);
    }

    void draw_text(int x, int y, const std::string& text, COLORREF pixel) {
        if (text.empty() || dc == nullptr) {
            return;
        }
        SetTextColor(dc, pixel);
        SetBkMode(dc, TRANSPARENT);
        TextOutA(dc, x, y - 13, text.c_str(), static_cast<int>(text.size()));
    }

    int text_width(const char* text) const {
        if (dc == nullptr) {
            return static_cast<int>(std::strlen(text)) * 7;
        }
        SIZE size{};
        GetTextExtentPoint32A(dc, text, static_cast<int>(std::strlen(text)), &size);
        return size.cx;
    }

    void place() {
        buttons.clear();
        fields.clear();
        table_top = height - 176;
        auto button = [this](Act act, int x, int y, int w) { buttons.push_back(Button{act, x, y, w, 26}); };
        button(Act::Demo, 8, 8, 96);
        button(Act::Dispatch, 110, 8, 88);
        button(Act::Step, 204, 8, 64);
        button(Act::Play, 274, 8, 72);
        button(Act::Reset, 352, 8, 72);
        button(Act::Nearest, 436, 8, 88);
        button(Act::TwoOpt, 530, 8, 72);
        button(Act::Speed, 608, 8, 56);

        int y = 76;
        auto field = [this, &y](std::string* value, const char* label, bool numeric) {
            fields.push_back(FieldBox{value, label, numeric, 108, y, 124, 22});
            y += 28;
        };
        field(&sender, "Sender", false);
        field(&recipient, "Recipient", false);
        field(&weight, "Weight", true);
        field(&priority, "Priority", true);
        field(&destination, "Destination", true);
        y += 6;
        field(&seed, "Seed", true);
        field(&nodes, "Nodes", true);
        field(&orders, "Orders", true);
        field(&capacity, "Capacity", true);
        y += 6;
        field(&find_id, "Find id", true);
        button(Act::Order, 12, y + 8, 108);
        button(Act::Truck, 126, y + 8, 106);
        button(Act::Generate, 12, y + 40, 220);
        button(Act::Find, 12, y + 72, 108);

        button(Act::Packages, 8, table_top + 8, 90);
        button(Act::Trucks, 104, table_top + 8, 80);
        button(Act::Log, 190, table_top + 8, 64);

        map = Rect{248, 72, width - 248 - 268, table_top - 80};
        if (map.w < 20) {
            map.w = 20;
        }
        if (map.h < 20) {
            map.h = 20;
        }
        table = Rect{8, table_top + 42, width - 276, height - table_top - 50};
        if (table.h < 18) {
            table.h = 18;
        }
        truck_panel = Rect{width - 260, 72, 252, table_top - 80};
        if (truck_panel.h < 20) {
            truck_panel.h = 20;
        }
    }

    bool active(Act act) const {
        if (act == Act::Nearest) {
            return method == delivery::RouteMethod::NearestNeighbour;
        }
        if (act == Act::TwoOpt) {
            return method == delivery::RouteMethod::TwoOpt;
        }
        if (act == Act::Play) {
            return playing;
        }
        if (act == Act::Packages) {
            return tab == 0;
        }
        if (act == Act::Trucks) {
            return tab == 1;
        }
        if (act == Act::Log) {
            return tab == 2;
        }
        return false;
    }

    const char* caption(Act act) const {
        switch (act) {
        case Act::Demo:
            return "Load demo";
        case Act::Dispatch:
            return "Dispatch";
        case Act::Step:
            return "Step";
        case Act::Play:
            return playing ? "Pause" : "Play";
        case Act::Reset:
            return "Reset";
        case Act::Nearest:
            return "Nearest";
        case Act::TwoOpt:
            return "2-opt";
        case Act::Speed:
            return speed == 2 ? "x2" : speed == 4 ? "x4" : speed == 8 ? "x8" : "x1";
        case Act::Order:
            return "Add order";
        case Act::Truck:
            return "Add truck";
        case Act::Generate:
            return "Generate";
        case Act::Find:
            return "Find";
        case Act::Packages:
            return "Packages";
        case Act::Trucks:
            return "Trucks";
        case Act::Log:
            return "Log";
        }
        return "";
    }

    void draw_button(const Button& button) {
        const bool on = active(button.act);
        fill(button.x, button.y, button.w, button.h, on ? route : button_face);
        stroke(button.x, button.y, button.w, button.h, on ? route : line);
        const char* label = caption(button.act);
        const int tw = text_width(label);
        draw_text(button.x + std::max(4, (button.w - tw) / 2), button.y + 17, label, on ? white : ink);
    }

    void draw_field(const FieldBox& box, bool focused_box) {
        draw_text(box.x - 92, box.y + 16, box.label, ink);
        fill(box.x, box.y, box.w, box.h, paper);
        stroke(box.x, box.y, box.w, box.h, focused_box ? route : line);
        draw_text(box.x + 4, box.y + 16, *box.value, ink);
    }

    void fit() {
        view.ready = false;
        if (sim == nullptr || sim->city().node_count() == 0 || map.w < 40 || map.h < 40) {
            return;
        }
        const delivery::CityGraph& city = sim->city();
        double minx = city.node(0).x;
        double maxx = minx;
        double miny = city.node(0).y;
        double maxy = miny;
        for (int id = 1; id < city.node_count(); ++id) {
            const delivery::CityNode& node = city.node(id);
            minx = std::min(minx, node.x);
            maxx = std::max(maxx, node.x);
            miny = std::min(miny, node.y);
            maxy = std::max(maxy, node.y);
        }
        const double spanx = std::max(1.0, maxx - minx);
        const double spany = std::max(1.0, maxy - miny);
        const double pad = 28;
        view.scale = std::min((map.w - pad * 2) / spanx, (map.h - pad * 2) / spany);
        if (view.scale <= 0) {
            view.scale = 1;
        }
        view.minx = minx;
        view.miny = miny;
        const double used_w = spanx * view.scale;
        const double used_h = spany * view.scale;
        view.origin_x = map.x + static_cast<int>((map.w - used_w) / 2);
        const int origin_y = map.y + static_cast<int>((map.h - used_h) / 2);
        view.bottom = origin_y + static_cast<int>(used_h);
        view.ready = true;
    }

    Point project_xy(double x, double y) const {
        Point point;
        point.x = view.origin_x + (x - view.minx) * view.scale;
        point.y = view.bottom - (y - view.miny) * view.scale;
        return point;
    }

    void line_between(Point from, Point to, int width_px, COLORREF pixel) {
        HPEN pen = CreatePen(PS_SOLID, width_px, pixel);
        HGDIOBJ old = SelectObject(dc, pen);
        MoveToEx(dc, static_cast<int>(from.x), static_cast<int>(from.y), nullptr);
        LineTo(dc, static_cast<int>(to.x), static_cast<int>(to.y));
        SelectObject(dc, old);
        DeleteObject(pen);
    }

    void fill_circle(int cx, int cy, int radius, COLORREF pixel) {
        HBRUSH brush = CreateSolidBrush(pixel);
        HPEN pen = CreatePen(PS_SOLID, 1, pixel);
        HGDIOBJ old_brush = SelectObject(dc, brush);
        HGDIOBJ old_pen = SelectObject(dc, pen);
        Ellipse(dc, cx - radius, cy - radius, cx + radius, cy + radius);
        SelectObject(dc, old_brush);
        SelectObject(dc, old_pen);
        DeleteObject(brush);
        DeleteObject(pen);
    }

    void draw_path(const std::vector<int>& path, int width_px, COLORREF pixel) {
        if (!view.ready || path.size() < 2) {
            return;
        }
        for (std::size_t i = 1; i < path.size(); ++i) {
            const delivery::CityNode& from = sim->city().node(path[i - 1]);
            const delivery::CityNode& to = sim->city().node(path[i]);
            line_between(project_xy(from.x, from.y), project_xy(to.x, to.y), width_px, pixel);
        }
    }

    void draw_map() {
        if (!view.ready || sim == nullptr) {
            draw_text(map.x + 16, map.y + 28, "No city loaded.", muted);
            return;
        }
        const int saved = SaveDC(dc);
        IntersectClipRect(dc, map.x, map.y, map.x + map.w, map.y + map.h);
        const delivery::CityGraph& city = sim->city();
        const int count = city.node_count();
        for (int from = 0; from < count; ++from) {
            const delivery::CityNode& start = city.node(from);
            const Point a = project_xy(start.x, start.y);
            for (const delivery::Road& road : city.roads_from(from)) {
                if (road.to < from) {
                    continue;
                }
                const delivery::CityNode& end = city.node(road.to);
                line_between(a, project_xy(end.x, end.y), 2, road.open ? muted : closed);
            }
        }
        const delivery::RouteComparison& comparison = sim->comparison();
        if (comparison.ready) {
            const delivery::RouteQuote& other =
                method == delivery::RouteMethod::TwoOpt ? comparison.nearest : comparison.two_opt;
            draw_path(other.path, 1, truck_color);
        }
        for (const delivery::TruckReport& truck : sim->reports()) {
            if (!truck.path.empty()) {
                draw_path(truck.path, 3, route);
            }
        }
        for (int id = 0; id < count; ++id) {
            const delivery::CityNode& node = city.node(id);
            const Point point = project_xy(node.x, node.y);
            const int radius = id == sim->depot_id() ? 7 : 4;
            fill_circle(static_cast<int>(point.x), static_cast<int>(point.y), radius,
                        id == sim->depot_id() ? route : ink);
            if (count <= 30) {
                draw_text(static_cast<int>(point.x) + 8, static_cast<int>(point.y) - 6, node.name, ink);
            }
        }
        for (const delivery::TruckReport& truck : sim->reports()) {
            const delivery::CityNode& left = city.node(truck.location);
            double x = left.x;
            double y = left.y;
            if (truck.toward >= 0 && truck.edge_time > 0) {
                const delivery::CityNode& right = city.node(truck.toward);
                const double along = static_cast<double>(truck.edge_time - truck.edge_left) / truck.edge_time;
                x = left.x + (right.x - left.x) * along;
                y = left.y + (right.y - left.y) * along;
            }
            const Point point = project_xy(x, y);
            const int radius = truck.id == selected_truck ? 8 : 6;
            fill_circle(static_cast<int>(point.x), static_cast<int>(point.y), radius, truck_color);
        }
        RestoreDC(dc, saved);
    }

    void draw_truck_panel() {
        int y = truck_panel.y + 22;
        auto line = [this, &y](const std::string& text) {
            if (y < truck_panel.y + truck_panel.h - 8) {
                draw_text(truck_panel.x + 12, y, text, ink);
            }
            y += 18;
        };
        if (sim == nullptr || sim->truck_count() == 0) {
            line("No truck yet.");
            return;
        }
        const std::vector<delivery::TruckReport> reports = sim->reports();
        const delivery::TruckReport* chosen = nullptr;
        for (const delivery::TruckReport& truck : reports) {
            if (truck.id == selected_truck) {
                chosen = &truck;
            }
        }
        if (chosen == nullptr && !reports.empty()) {
            chosen = &reports.front();
        }
        if (chosen == nullptr) {
            line("No truck yet.");
            return;
        }
        line("Truck " + std::to_string(chosen->id));
        line("Capacity " + std::to_string(chosen->capacity) + "  load " + std::to_string(chosen->load_weight));
        std::string where = corner(chosen->location);
        if (chosen->waiting) {
            where += "  waiting";
        } else if (chosen->on_road) {
            where += "  driving";
        } else {
            where += "  idle";
        }
        line(where);
        line("Cost " + std::to_string(chosen->cost) + " min");
        line("Stops " + join_ids(chosen->stops));
        line("Stack " + join_ids(chosen->packages_top_to_bottom));
        const delivery::RouteComparison& comparison = sim->comparison();
        if (comparison.ready) {
            line("Nearest " + std::to_string(comparison.nearest.cost) + " min");
            std::ostringstream saved;
            saved.setf(std::ios::fixed);
            saved.precision(1);
            if (comparison.nearest.cost > 0) {
                const double percent = (comparison.nearest.cost - comparison.two_opt.cost) * 100.0 /
                                       static_cast<double>(comparison.nearest.cost);
                saved << percent;
            } else {
                saved << "0.0";
            }
            line("2-opt " + std::to_string(comparison.two_opt.cost) + " min, saved " + saved.str() + "%");
        }
        line(method == delivery::RouteMethod::TwoOpt ? "Method 2-opt" : "Method nearest");
    }

    void collect_rows(std::vector<std::string>& rows, std::vector<int>& ids) const {
        rows.clear();
        ids.clear();
        if (sim == nullptr) {
            return;
        }
        if (tab == 0) {
            const int count = sim->orders().order_count();
            for (int id = 1; id <= count; ++id) {
                const delivery::Order* order = sim->orders().find(id);
                if (order == nullptr) {
                    continue;
                }
                std::ostringstream line;
                line << order->tracking_id << "  " << order->sender << " -> " << order->recipient << "  w"
                     << order->weight << "  p" << order->priority << "  " << corner(order->destination) << "  "
                     << delivery::state_name(order->state);
                rows.push_back(line.str());
                ids.push_back(order->tracking_id);
            }
            return;
        }
        if (tab == 1) {
            for (const delivery::TruckReport& truck : sim->reports()) {
                std::ostringstream line;
                line << "Truck " << truck.id << "  cap " << truck.capacity << "  load " << truck.load_weight << "  "
                     << corner(truck.location);
                if (truck.waiting) {
                    line << "  waiting";
                } else if (truck.on_road) {
                    line << "  driving";
                } else {
                    line << "  idle";
                }
                rows.push_back(line.str());
                ids.push_back(truck.id);
            }
            return;
        }
        for (const delivery::LogEntry& entry : sim->orders().log()) {
            std::ostringstream line;
            line << entry.time << "  " << entry.tracking_id << "  " << kind_name(entry.kind) << "  " << entry.note;
            rows.push_back(line.str());
            ids.push_back(entry.tracking_id);
        }
    }

    void draw_table() {
        std::vector<std::string> rows;
        std::vector<int> ids;
        collect_rows(rows, ids);
        const int visible = std::max(1, table.h / 18);
        const int max_scroll = std::max(0, static_cast<int>(rows.size()) - visible);
        if (scroll < 0) {
            scroll = 0;
        }
        if (scroll > max_scroll) {
            scroll = max_scroll;
        }
        const int saved = SaveDC(dc);
        IntersectClipRect(dc, table.x, table.y, table.x + table.w, table.y + table.h);
        for (int i = 0; i < visible; ++i) {
            const int index = scroll + i;
            if (index >= static_cast<int>(rows.size())) {
                break;
            }
            const int y = table.y + i * 18;
            const bool marked = (tab == 0 && ids[static_cast<std::size_t>(index)] == selected_order) ||
                                (tab == 1 && ids[static_cast<std::size_t>(index)] == selected_truck);
            if (marked) {
                fill(table.x, y, table.w, 18, select_bg);
            }
            draw_text(table.x + 6, y + 14, rows[static_cast<std::size_t>(index)], ink);
        }
        RestoreDC(dc, saved);
    }

    void click_table(int py) {
        std::vector<std::string> rows;
        std::vector<int> ids;
        collect_rows(rows, ids);
        const int index = scroll + (py - table.y) / 18;
        if (index < 0 || index >= static_cast<int>(ids.size())) {
            return;
        }
        if (tab == 0) {
            selected_order = ids[static_cast<std::size_t>(index)];
        } else if (tab == 1) {
            selected_truck = ids[static_cast<std::size_t>(index)];
        }
    }

    void click_map(int px, int py) {
        if (!view.ready || sim == nullptr) {
            return;
        }
        const delivery::CityGraph& city = sim->city();
        const int count = city.node_count();
        int best_node = -1;
        double best_node_distance = 14;
        for (int id = 0; id < count; ++id) {
            const delivery::CityNode& node = city.node(id);
            const Point point = project_xy(node.x, node.y);
            const double distance = std::hypot(px - point.x, py - point.y);
            if (distance < best_node_distance) {
                best_node_distance = distance;
                best_node = id;
            }
        }
        int road_from = -1;
        int road_to = -1;
        double best_road = 8;
        for (int from = 0; from < count; ++from) {
            const delivery::CityNode& start = city.node(from);
            const Point a = project_xy(start.x, start.y);
            for (const delivery::Road& road : city.roads_from(from)) {
                if (road.to < from) {
                    continue;
                }
                const delivery::CityNode& end = city.node(road.to);
                const Point b = project_xy(end.x, end.y);
                const double distance = segment_distance(px, py, a.x, a.y, b.x, b.y);
                if (distance < best_road) {
                    best_road = distance;
                    road_from = from;
                    road_to = road.to;
                }
            }
        }
        if (best_node >= 0 && (road_from < 0 || best_node_distance <= best_road)) {
            picked = best_node;
            destination = std::to_string(best_node);
            status = "Destination is " + corner(best_node) + ".";
            return;
        }
        if (road_from >= 0) {
            toggle_road(road_from, road_to);
        }
    }

    void toggle_road(int from, int to) {
        bool open = true;
        for (const delivery::Road& road : sim->city().roads_from(from)) {
            if (road.to == to) {
                open = road.open;
            }
        }
        try {
            sim->set_road_open(from, to, !open);
        } catch (const std::exception& ex) {
            status = ex.what();
            return;
        }
        status = std::string(open ? "Closed" : "Opened") + " the road from " + corner(from) + " to " + corner(to) +
                 ".";
    }

    std::string corner(int id) const {
        if (sim == nullptr) {
            return std::to_string(id);
        }
        try {
            return sim->city().node(id).name;
        } catch (const std::exception&) {
            return std::to_string(id);
        }
    }

    int number_of(const std::string& text, int fallback) const {
        if (text.empty()) {
            return fallback;
        }
        try {
            return std::stoi(text);
        } catch (const std::exception&) {
            return fallback;
        }
    }

    Motion motion() const {
        Motion result;
        if (sim == nullptr) {
            return result;
        }
        for (const delivery::TruckReport& truck : sim->reports()) {
            if (truck.waiting) {
                result.waiting = true;
            }
            if (truck.on_road && !truck.waiting) {
                ++result.driving;
            }
        }
        return result;
    }

    void describe(const char* word) {
        if (sim == nullptr) {
            status = "Load a map first.";
            return;
        }
        int delivered = 0;
        int transit = 0;
        int pending = 0;
        int delayed = 0;
        const int count = sim->orders().order_count();
        for (int id = 1; id <= count; ++id) {
            const delivery::Order* order = sim->orders().find(id);
            if (order == nullptr) {
                continue;
            }
            switch (order->state) {
            case delivery::PackageState::Pending:
                ++pending;
                break;
            case delivery::PackageState::InTransit:
                ++transit;
                break;
            case delivery::PackageState::Delivered:
                ++delivered;
                break;
            case delivery::PackageState::Delayed:
                ++delayed;
                break;
            }
        }
        const Motion now = motion();
        std::ostringstream out;
        out << "Time " << sim->time() << " | " << word << " " << now.driving << " | Delivered " << delivered
            << ", in transit " << transit << ", pending " << pending;
        if (delayed > 0) {
            out << ", delayed " << delayed;
        }
        status = out.str();
    }

    void load_demo() {
        playing = false;
        const int truck_capacity = std::max(1, number_of(capacity, 10));
        auto next = std::make_unique<delivery::Simulation>(delivery::CityGraph::from_text(delivery::kDemoMap), 0);
        next->set_route_method(method);
        next->add_truck(truck_capacity);
        next->load_orders_text(delivery::kDemoOrders);
        sim = std::move(next);
        recipe = Recipe::Demo;
        selected_truck = 1;
        selected_order = 0;
        scroll = 0;
        status = "Loaded the demo. 10 corners, 5 orders, one truck.";
    }

    void generate() {
        playing = false;
        const auto city = delivery::generate_city(static_cast<std::uint32_t>(std::max(0, number_of(seed, 7))),
                                                  number_of(nodes, 50), number_of(orders, 20));
        auto next = std::make_unique<delivery::Simulation>(delivery::CityGraph::from_text(city.map_text), 0);
        next->set_route_method(method);
        next->add_truck(std::max(1, number_of(capacity, 10)));
        if (!city.orders_text.empty()) {
            next->load_orders_text(city.orders_text);
        }
        sim = std::move(next);
        recipe = Recipe::Generated;
        selected_truck = 1;
        selected_order = 0;
        scroll = 0;
        status = "Generated " + std::to_string(city.nodes) + " corners and " + std::to_string(city.orders) +
                 " orders.";
    }

    void run(Act act) {
        try {
            switch (act) {
            case Act::Demo:
                load_demo();
                break;
            case Act::Generate:
                generate();
                break;
            case Act::Truck:
                if (sim == nullptr) {
                    status = "Load a map first.";
                } else {
                    const int truck_capacity = std::max(1, number_of(capacity, 10));
                    sim->add_truck(truck_capacity);
                    status = "Added a truck of capacity " + std::to_string(truck_capacity) + ".";
                }
                break;
            case Act::Order:
                if (sim == nullptr) {
                    status = "Load a map first.";
                } else {
                    const int dest = destination.empty() ? picked : number_of(destination, picked);
                    const int id = sim->accept_order(sender, recipient, std::max(1, number_of(weight, 1)),
                                                     std::max(0, number_of(priority, 0)), dest);
                    selected_order = id;
                    tab = 0;
                    status = "Accepted order " + std::to_string(id) + ".";
                }
                break;
            case Act::Dispatch:
                if (sim == nullptr) {
                    status = "Load a map first.";
                } else {
                    sim->set_route_method(method);
                    sim->dispatch();
                    const Motion now = motion();
                    describe(now.driving > 0 ? "Driving" : "Idle");
                }
                break;
            case Act::Step:
                if (sim == nullptr) {
                    status = "Load a map first.";
                } else {
                    sim->step();
                    const Motion now = motion();
                    describe(now.driving > 0 ? "Driving" : "Idle");
                }
                break;
            case Act::Play:
                if (playing) {
                    playing = false;
                    if (sim != nullptr) {
                        const Motion now = motion();
                        describe(now.driving > 0 ? "Driving" : "Idle");
                    }
                } else if (sim == nullptr) {
                    status = "Load a map first.";
                } else {
                    playing = true;
                }
                break;
            case Act::Reset:
                if (recipe == Recipe::Demo) {
                    load_demo();
                } else if (recipe == Recipe::Generated) {
                    generate();
                } else {
                    status = "Load a map first.";
                }
                break;
            case Act::Nearest:
                method = delivery::RouteMethod::NearestNeighbour;
                if (sim != nullptr) {
                    sim->set_route_method(method);
                }
                status = "Next dispatch uses nearest neighbour.";
                break;
            case Act::TwoOpt:
                method = delivery::RouteMethod::TwoOpt;
                if (sim != nullptr) {
                    sim->set_route_method(method);
                }
                status = "Next dispatch uses 2-opt.";
                break;
            case Act::Speed:
                speed = speed == 1 ? 2 : speed == 2 ? 4 : speed == 4 ? 8 : 1;
                break;
            case Act::Find:
                if (sim == nullptr) {
                    status = "Load a map first.";
                } else {
                    const delivery::Order* order = sim->orders().find(number_of(find_id, -1));
                    if (order == nullptr) {
                        status = "No order with that id.";
                    } else {
                        selected_order = order->tracking_id;
                        tab = 0;
                        scroll = 0;
                        status = std::string(delivery::state_name(order->state)) + " package " +
                                 std::to_string(order->tracking_id) + " from " + order->sender + " to " +
                                 order->recipient + ".";
                    }
                }
                break;
            case Act::Packages:
                tab = 0;
                scroll = 0;
                break;
            case Act::Trucks:
                tab = 1;
                scroll = 0;
                break;
            case Act::Log:
                tab = 2;
                scroll = 0;
                break;
            }
        } catch (const std::exception& ex) {
            playing = false;
            status = ex.what();
        }
    }

    HDC dc = nullptr;
    int width = 1180;
    int height = 760;
    int table_top = 0;
    int focus = -1;
    int tab = 0;
    int scroll = 0;
    int speed = 1;
    int picked = -1;
    int selected_truck = 1;
    int selected_order = 0;
    Recipe recipe = Recipe::Empty;
    delivery::RouteMethod method = delivery::RouteMethod::NearestNeighbour;
    std::unique_ptr<delivery::Simulation> sim;
    std::string status;
    std::string sender = "Ada";
    std::string recipient = "Bob";
    std::string weight = "2";
    std::string priority = "0";
    std::string destination;
    std::string seed = "7";
    std::string nodes = "50";
    std::string orders = "20";
    std::string capacity = "10";
    std::string find_id;
    std::vector<Button> buttons;
    std::vector<FieldBox> fields;
    Rect map;
    Rect table;
    Rect truck_panel;
    View view;
    COLORREF bg = 0;
    COLORREF panel = 0;
    COLORREF paper = 0;
    COLORREF ink = 0;
    COLORREF muted = 0;
    COLORREF line = 0;
    COLORREF button_face = 0;
    COLORREF route = 0;
    COLORREF closed = 0;
    COLORREF truck_color = 0;
    COLORREF white = 0;
    COLORREF status_bg = 0;
    COLORREF select_bg = 0;
};

Desk* active_desk = nullptr;

void sync_timer(HWND hwnd) {
    KillTimer(hwnd, 1);
    if (active_desk != nullptr && active_desk->playing) {
        SetTimer(hwnd, 1, static_cast<UINT>(active_desk->frame_wait_ms()), nullptr);
    }
}

LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_CREATE: {
        auto* created = reinterpret_cast<CREATESTRUCTA*>(lparam);
        active_desk = static_cast<Desk*>(created->lpCreateParams);
        return 0;
    }
    case WM_SIZE:
        if (active_desk != nullptr && wparam != SIZE_MINIMIZED) {
            active_desk->resize(LOWORD(lparam), HIWORD(lparam));
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC hdc = BeginPaint(hwnd, &paint);
        if (active_desk != nullptr) {
            active_desk->paint(hdc);
        }
        EndPaint(hwnd, &paint);
        return 0;
    }
    case WM_LBUTTONDOWN:
        if (active_desk != nullptr) {
            active_desk->on_button(static_cast<short>(LOWORD(lparam)), static_cast<short>(HIWORD(lparam)), 1);
            sync_timer(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_MOUSEWHEEL:
        if (active_desk != nullptr) {
            POINT point{static_cast<LONG>(static_cast<short>(LOWORD(lparam))),
                        static_cast<LONG>(static_cast<short>(HIWORD(lparam)))};
            ScreenToClient(hwnd, &point);
            const int steps = GET_WHEEL_DELTA_WPARAM(wparam);
            active_desk->on_button(point.x, point.y, steps > 0 ? 4 : 5);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_CHAR:
        if (active_desk != nullptr) {
            active_desk->on_char(static_cast<char>(wparam));
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_TIMER:
        if (active_desk != nullptr && active_desk->playing) {
            active_desk->tick();
            sync_timer(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, 1);
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcA(hwnd, message, wparam, lparam);
    }
}

}  // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int show) {
    SetProcessDPIAware();
    Desk desk;
    WNDCLASSA window_class{};
    window_class.lpfnWndProc = window_proc;
    window_class.hInstance = instance;
    window_class.lpszClassName = "CityDeliveryWindow";
    window_class.hCursor = LoadCursor(nullptr, IDC_ARROW);
    window_class.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    RegisterClassA(&window_class);

    HWND hwnd = CreateWindowExA(0, window_class.lpszClassName, "City delivery", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                                CW_USEDEFAULT, 1200, 800, nullptr, nullptr, instance, &desk);
    if (hwnd == nullptr) {
        MessageBoxA(nullptr, "The window could not be opened.", "City delivery", MB_OK | MB_ICONERROR);
        return 1;
    }
    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);

    MSG message;
    while (GetMessageA(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return 0;
}
