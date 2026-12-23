#include "generator.hpp"
#include "samples.hpp"
#include "simulation.hpp"


using namespace std;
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

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif

namespace {

// tell windows we'll scale ourselves instead of getting a blurry stretch.
void enable_dpi_awareness() {
    HMODULE user32 = GetModuleHandleA("user32.dll");
    if (user32 != nullptr) {
        using AwarenessFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
        auto set_context = reinterpret_cast<AwarenessFn>(GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
        if (set_context != nullptr && set_context(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) {
            return;
        }
    }
    SetProcessDPIAware();
}

// dpi of this window, with a couple of fallbacks.
UINT query_dpi(HWND hwnd) {
    HMODULE user32 = GetModuleHandleA("user32.dll");
    if (user32 != nullptr) {
        using WindowDpiFn = UINT(WINAPI*)(HWND);
        auto window_dpi = reinterpret_cast<WindowDpiFn>(GetProcAddress(user32, "GetDpiForWindow"));
        if (window_dpi != nullptr && hwnd != nullptr) {
            const UINT dpi = window_dpi(hwnd);
            if (dpi != 0) {
                return dpi;
            }
        }
        using SystemDpiFn = UINT(WINAPI*)();
        auto system_dpi = reinterpret_cast<SystemDpiFn>(GetProcAddress(user32, "GetDpiForSystem"));
        if (system_dpi != nullptr) {
            const UINT dpi = system_dpi();
            if (dpi != 0) {
                return dpi;
            }
        }
    }
    HDC screen = GetDC(hwnd);
    const int dpi = screen != nullptr ? GetDeviceCaps(screen, LOGPIXELSX) : 96;
    if (screen != nullptr) {
        ReleaseDC(hwnd, screen);
    }
    return dpi > 0 ? static_cast<UINT>(dpi) : 96;
}

// usable screen area, minus the taskbar.
RECT work_area_for(HWND hwnd) {
    RECT work{};
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    const HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    if (monitor != nullptr && GetMonitorInfoA(monitor, &info)) {
        return info.rcWork;
    }
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
    return work;
}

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

// true for actions that live in the side form.
bool side_action(Act act) {
    return act == Act::Order || act == Act::Truck || act == Act::Generate || act == Act::Find;
}

struct Rect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;

    // true if a click landed inside this rectangle.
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
    string* value = nullptr;
    const char* label = "";
    bool numeric = false;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

struct Section {
    const char* title = "";
    const char* hint = "";
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

struct HitRow {
    int id = 0;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    string label;
};

// label for one log kind.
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

// how far a click is from a road segment.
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
    return hypot(px - qx, py - qy);
}

// turn a list of ids into a space-separated string.
string join_ids(const vector<int>& ids) {
    string text;
    for (size_t i = 0; i < ids.size(); ++i) {
        if (i != 0) {
            text.push_back(' ');
        }
        text += to_string(ids[i]);
    }
    return text;
}

class Desk {
public:
    // set the grey palette used by the window.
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

    // remember the window handle.
    void attach(HWND window) {
        hwnd = window;
        refresh_scale();
    }

    // store the new size and rebuild the layout.
    void resize(int next_width, int next_height) {
        if (next_width < 640) {
            next_width = 640;
        }
        if (next_height < 480) {
            next_height = 480;
        }
        width = next_width;
        height = next_height;
        refresh_scale();
    }

    // scale a design pixel by the current ui scale.
    int scaled(int value) const {
        const int out = static_cast<int>(lround(static_cast<double>(value) * ui_scale));
        return out < 1 ? 1 : out;
    }

    // pick a ui scale from dpi, window size, and screen size.
    void refresh_scale() {
        dpi = static_cast<int>(query_dpi(hwnd));
        const double dpi_scale = static_cast<double>(dpi) / 96.0;
        const RECT work = work_area_for(hwnd);
        const int screen_w = max(1, static_cast<int>(work.right - work.left));
        const int screen_h = max(1, static_cast<int>(work.bottom - work.top));
        const double window_scale = min(static_cast<double>(width) / 1100.0,
                                             static_cast<double>(height) / 700.0);
        const double screen_fit = min(static_cast<double>(screen_w) / 1280.0,
                                           static_cast<double>(screen_h) / 800.0);
        const double monitor_fit = min(static_cast<double>(screen_w) / 1100.0,
                                            static_cast<double>(screen_h) / 700.0);
        ui_scale = dpi_scale;
        if (dpi_scale <= 1.05 && screen_fit > 1.15) {
            ui_scale = min(max(ui_scale, screen_fit), 1.45);
        }
        const double fit_scale = min(max(0.85, window_scale), max(0.85, monitor_fit));
        ui_scale = min(ui_scale, fit_scale);
        if (ui_scale < 0.85) {
            ui_scale = 0.85;
        }
        if (ui_scale > 2.5) {
            ui_scale = 2.5;
        }
        font_px = max(16, scaled(17));
        row_h = max(font_px + scaled(4), scaled(20));
        text_lift = font_px - scaled(3);
    }

    // how many table rows we want visible.
    int wanted_table_rows() const {
        if (height >= 900) {
            return 5;
        }
        if (height >= 700) {
            return 3;
        }
        return 2;
    }

    // shrink the scale a bit if the side panel would clip.
    void fit_scale_to_panel() {
        for (int attempt = 0; attempt < 12; ++attempt) {
            place();
            const int visible = table_top - content_top;
            const int rows = row_h > 0 ? table.h / row_h : 0;
            if ((side_content_h <= visible && rows >= wanted_table_rows()) || ui_scale <= 1.0) {
                return;
            }
            ui_scale *= 0.95;
            if (ui_scale < 1.0) {
                ui_scale = 1.0;
            }
            font_px = max(16, scaled(17));
            row_h = max(font_px + scaled(4), scaled(20));
            text_lift = font_px - scaled(3);
        }
    }

    // draw the whole window into an offscreen buffer, then blit it.
    void paint(HDC window_dc) {
        HDC mem = CreateCompatibleDC(window_dc);
        HBITMAP bitmap = CreateCompatibleBitmap(window_dc, width, height);
        HGDIOBJ old_bitmap = SelectObject(mem, bitmap);
        refresh_scale();
        fit_scale_to_panel();
        HFONT font = CreateFontA(font_px, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                 CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
        HGDIOBJ old_font = SelectObject(mem, font);
        TEXTMETRIC metrics{};
        GetTextMetrics(mem, &metrics);
        text_lift = metrics.tmAscent;
        dc = mem;

        place();
        fit();
        fill(0, 0, width, height, bg);
        fill(0, toolbar_bottom, width, status_bottom - toolbar_bottom, status_bg);
        draw_text(scaled(10), status_bottom - scaled(8), status, white);
        fill(0, content_top, side_width, max(0, table_top - content_top), panel);
        fill(map.x, map.y, map.w, map.h, paper);
        stroke(map.x, map.y, map.w, map.h, line);
        fill(truck_panel.x, truck_panel.y, truck_panel.w, truck_panel.h, panel);
        stroke(truck_panel.x, truck_panel.y, truck_panel.w, truck_panel.h, line);
        fill(0, table_top, width, height - table_top, panel);

        const int saved = SaveDC(mem);
        IntersectClipRect(mem, 0, content_top, side_width, table_top);
        draw_sections();
        for (const Button& button : buttons) {
            if (side_action(button.act)) {
                draw_button(button);
            }
        }
        for (size_t i = 0; i < fields.size(); ++i) {
            draw_field(fields[i], static_cast<int>(i) == focus);
        }
        draw_truck_rows();
        RestoreDC(mem, saved);
        draw_side_scroll();
        for (const Button& button : buttons) {
            if (!side_action(button.act)) {
                draw_button(button);
            }
        }
        draw_map();
        draw_truck_panel();
        draw_table();
        draw_alert();

        BitBlt(window_dc, 0, 0, width, height, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old_font);
        SelectObject(mem, old_bitmap);
        DeleteObject(font);
        DeleteObject(bitmap);
        DeleteDC(mem);
        dc = nullptr;
    }

    // handle a click or wheel over the window.
    void on_button(int px, int py, int button) {
        refresh_scale();
        fit_scale_to_panel();
        place();
        fit();
        if (button == 4 || button == 5) {
            const int step = button == 4 ? -1 : 1;
            if (table.contains(px, py)) {
                scroll += step;
            } else if (px < side_width && py >= content_top && py < table_top) {
                side_scroll += step * row_h;
            }
            return;
        }
        if (button != 1) {
            return;
        }
        focus = -1;
        for (size_t i = 0; i < fields.size(); ++i) {
            const FieldBox& box = fields[i];
            if (box.y + box.h <= content_top || box.y >= table_top) {
                continue;
            }
            if (px >= box.x && py >= box.y && px < box.x + box.w && py < box.y + box.h) {
                focus = static_cast<int>(i);
                return;
            }
        }
        for (const Button& item : buttons) {
            if (side_action(item.act) && (item.y + item.h <= content_top || item.y >= table_top)) {
                continue;
            }
            if (px >= item.x && py >= item.y && px < item.x + item.w && py < item.y + item.h) {
                run(item.act);
                return;
            }
        }
        for (const HitRow& row : truck_rows) {
            if (row.y + row.h <= content_top || row.y >= table_top) {
                continue;
            }
            if (px >= row.x && py >= row.y && px < row.x + row.w && py < row.y + row.h) {
                selected_truck = row.id;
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

    // type into the focused field.
    void on_char(char typed) {
        if (focus < 0 || focus >= static_cast<int>(fields.size())) {
            return;
        }
        FieldBox& box = fields[static_cast<size_t>(focus)];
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

    // advance the simulation while play is on.
    void tick() {
        if (!playing || sim == nullptr) {
            playing = false;
            return;
        }
        const Motion before = motion();
        if (before.driving == 0) {
            playing = false;
            if (before.waiting) {
                notify("A truck is waiting for a road to reopen.");
            } else {
                describe("Idle");
            }
            return;
        }
        try {
            sim->step();
        } catch (const exception& ex) {
            playing = false;
            notify(ex.what());
            return;
        }
        const Motion after = motion();
        if (after.driving == 0 && after.waiting) {
            playing = false;
            notify("A truck is waiting for a road to reopen.");
            return;
        }
        describe(after.driving > 0 ? "Driving" : "Idle");
    }

    bool playing = false;
    int hovered = -1;

    // highlight the button under the mouse.
    int update_hover(int px, int py) {
        place();
        fit();
        return pick_map(px, py).node;
    }

    // notice when a truck starts waiting on a closed road.
    bool refresh_alert() {
        if (alert.empty()) {
            return false;
        }
        if (GetTickCount() > alert_until) {
            alert.clear();
        }
        return true;
    }

    // how long to wait between animation frames.
    int frame_wait_ms() const {
        if (!playing) {
            return 200;
        }
        const int slice = 420 / max(1, speed);
        return max(40, slice);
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

    // fill a rectangle.
    void fill(int x, int y, int w, int h, COLORREF pixel) {
        if (w <= 0 || h <= 0 || dc == nullptr) {
            return;
        }
        RECT rect{x, y, x + w, y + h};
        HBRUSH brush = CreateSolidBrush(pixel);
        FillRect(dc, &rect, brush);
        DeleteObject(brush);
    }

    // outline a rectangle.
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

    // draw one line of text.
    void draw_text(int x, int y, const string& text, COLORREF pixel) {
        if (text.empty() || dc == nullptr) {
            return;
        }
        SetTextColor(dc, pixel);
        SetBkMode(dc, TRANSPARENT);
        TextOutA(dc, x, y - text_lift, text.c_str(), static_cast<int>(text.size()));
    }

    // pixel width of a string in the current font.
    int text_width(const char* text) const {
        if (dc == nullptr) {
            return static_cast<int>(strlen(text)) * max(7, font_px / 2);
        }
        SIZE size{};
        GetTextExtentPoint32A(dc, text, static_cast<int>(strlen(text)), &size);
        return size.cx;
    }

    // lay out buttons, fields, the map, and the table.
    void place() {
        buttons.clear();
        fields.clear();
        sections.clear();
        truck_rows.clear();

        const int pad = scaled(8);
        const int btn_h = max(scaled(28), font_px + scaled(10));
        toolbar_bottom = pad + btn_h + pad;
        status_bottom = toolbar_bottom + max(scaled(26), font_px + scaled(8));
        content_top = status_bottom + scaled(8);
        side_width = min(width * 34 / 100, max(scaled(300), width * 24 / 100));
        right_width = min(width * 34 / 100, max(scaled(320), width * 24 / 100));
        if (side_width + right_width + scaled(220) > width) {
            side_width = max(scaled(240), width * 28 / 100);
            right_width = max(scaled(240), width * 26 / 100);
        }

        auto button = [this, btn_h](Act act, int x, int y, int w) { buttons.push_back(Button{act, x, y, w, btn_h}); };
        const int tool_mins[] = {108, 96, 70, 78, 78, 96, 78, 60};
        int tool_need = pad * 2 + scaled(6) * 7;
        for (int min_w : tool_mins) {
            tool_need += scaled(min_w);
        }
        double tool_fit = 1.0;
        if (tool_need > width && tool_need > 0) {
            tool_fit = static_cast<double>(width) / static_cast<double>(tool_need);
        }
        int tool_x = pad;
        const int tool_y = pad;
        auto tool = [&](Act act, int min_w) {
            const int w = max(scaled(28), static_cast<int>(lround(scaled(min_w) * tool_fit)));
            button(act, tool_x, tool_y, w);
            tool_x += w + max(2, static_cast<int>(lround(scaled(6) * tool_fit)));
        };
        tool(Act::Demo, 108);
        tool(Act::Dispatch, 96);
        tool(Act::Step, 70);
        tool(Act::Play, 78);
        tool(Act::Reset, 78);
        tool(Act::Nearest, 96);
        tool(Act::TwoOpt, 78);
        tool(Act::Speed, 60);

        auto layout_form = [&](bool hints, bool tight) {
            buttons.erase(remove_if(buttons.begin(), buttons.end(),
                                         [](const Button& item) { return side_action(item.act); }),
                          buttons.end());
            fields.clear();
            sections.clear();
            truck_rows.clear();

            const int x = scaled(10);
            const int card_w = side_width - scaled(22);
            const int label_w = scaled(108);
            const int field_h = max(scaled(tight ? 22 : 24), font_px + scaled(tight ? 4 : 6));
            const int field_step = field_h + scaled(tight ? 3 : 6);
            int y = content_top + scaled(tight ? 3 : 6);
            auto begin = [&](const char* title, const char* hint) {
                Section section;
                section.title = title;
                section.hint = hints ? hint : "";
                section.x = x;
                section.y = y;
                section.w = card_w;
                sections.push_back(section);
                y += max(scaled(tight ? 22 : 26), font_px + scaled(tight ? 6 : 8));
                if (hints && hint[0] != '\0') {
                    y += max(scaled(16), font_px + scaled(2));
                }
            };
            auto end = [&]() {
                if (!sections.empty()) {
                    sections.back().h = y - sections.back().y + scaled(tight ? 4 : 8);
                }
                y += scaled(tight ? 6 : 10);
            };
            auto field = [&](string* value, const char* label, bool numeric) {
                fields.push_back(FieldBox{value, label, numeric, x + label_w, y, card_w - label_w - scaled(12), field_h});
                y += field_step;
            };

            begin("Add a package", "Click a corner on the map.");
            field(&sender, "Sender", false);
            field(&recipient, "Recipient", false);
            field(&weight, "Weight", true);
            field(&priority, "Priority", true);
            field(&destination, "Destination", true);
            y += scaled(tight ? 2 : 4);
            button(Act::Order, x + scaled(8), y, card_w - scaled(16));
            y += btn_h + scaled(tight ? 4 : 6);
            end();

            begin("Trucks", "Click a truck to see its packages.");
            field(&capacity, "Capacity", true);
            y += scaled(tight ? 2 : 4);
            button(Act::Truck, x + scaled(8), y, card_w - scaled(16));
            y += btn_h + scaled(tight ? 4 : 8);
            if (sim != nullptr) {
                for (const delivery::TruckReport& truck : sim->reports()) {
                    string label = "Truck " + to_string(truck.id) + "   ";
                    if (truck.waiting) {
                        label += "waiting";
                    } else if (truck.on_road) {
                        label += "driving";
                    } else {
                        label += "idle";
                    }
                    const int carried = static_cast<int>(truck.packages_top_to_bottom.size());
                    label += "   " + to_string(carried);
                    label += carried == 1 ? " package" : " packages";
                    truck_rows.push_back(HitRow{truck.id, x + scaled(8), y, card_w - scaled(16), row_h, label});
                    y += row_h + scaled(2);
                }
            }
            end();

            begin("Make a city", "Load demo uses the sample map.");
            field(&seed, "Seed", true);
            field(&nodes, "Nodes", true);
            field(&orders, "Orders", true);
            y += scaled(tight ? 2 : 4);
            button(Act::Generate, x + scaled(8), y, card_w - scaled(16));
            y += btn_h + scaled(tight ? 4 : 6);
            end();

            begin("Find a package", "");
            field(&find_id, "Number", true);
            y += scaled(tight ? 2 : 4);
            button(Act::Find, x + scaled(8), y, card_w - scaled(16));
            y += btn_h + scaled(tight ? 4 : 6);
            end();

            side_content_h = y - content_top;
        };

        auto table_band = [&](int rows) { return btn_h + pad * 3 + row_h * rows; };
        auto split_panels = [&]() {
            const int room = max(1, height - content_top);
            const int side_need = side_content_h + scaled(4);
            const int min_table = table_band(2);
            const int min_map = scaled(150);
            int table_h = room - side_need;
            if (table_h < min_table) {
                table_h = min_table;
            }
            const int max_table = max(table_band(6), room * 30 / 100);
            if (table_h > max_table) {
                table_h = max_table;
            }
            if (table_h > room - min_map) {
                table_h = max(min_table, room - min_map);
            }
            table_top = height - table_h;
            if (table_top < content_top + scaled(100)) {
                table_top = content_top + scaled(100);
            }
        };

        auto table_rows = [&]() {
            const int band = max(0, height - table_top - btn_h - pad * 3);
            return row_h > 0 ? band / row_h : 0;
        };
        layout_form(true, false);
        split_panels();
        if (side_content_h > table_top - content_top || table_rows() < wanted_table_rows()) {
            layout_form(true, true);
            split_panels();
        }
        if (side_content_h > table_top - content_top) {
            layout_form(false, true);
            split_panels();
        }
        if (side_content_h <= table_top - content_top && table_rows() < wanted_table_rows()) {
            const int room = max(1, height - content_top);
            const int want = table_band(wanted_table_rows());
            if (side_content_h + scaled(4) + want <= room) {
                table_top = height - want;
            }
        }

        const int visible_side = max(1, table_top - content_top);
        const int max_side_scroll = max(0, side_content_h - visible_side);
        if (side_scroll < 0) {
            side_scroll = 0;
        }
        if (side_scroll > max_side_scroll) {
            side_scroll = max_side_scroll;
        }
        for (Button& item : buttons) {
            if (side_action(item.act)) {
                item.y -= side_scroll;
            }
        }
        for (FieldBox& box : fields) {
            box.y -= side_scroll;
        }
        for (Section& section : sections) {
            section.y -= side_scroll;
        }
        for (HitRow& row : truck_rows) {
            row.y -= side_scroll;
        }

        int tab_x = pad;
        const int tab_y = table_top + pad;
        auto tab_button = [&](Act act, int min_w) {
            const int w = scaled(min_w);
            button(act, tab_x, tab_y, w);
            tab_x += w + scaled(6);
        };
        tab_button(Act::Packages, 124);
        tab_button(Act::Trucks, 86);
        tab_button(Act::Log, 70);

        const int map_top = content_top;
        map = Rect{side_width, map_top, width - side_width - right_width, table_top - map_top - scaled(8)};
        if (map.w < 20) {
            map.w = 20;
        }
        if (map.h < 20) {
            map.h = 20;
        }
        table = Rect{pad, table_top + btn_h + pad * 2, width - right_width - pad, height - table_top - btn_h - pad * 3};
        if (table.h < row_h) {
            table.h = row_h;
        }
        truck_panel = Rect{width - right_width + pad, map_top, right_width - pad * 2, table_top - map_top - scaled(8)};
        if (truck_panel.h < 20) {
            truck_panel.h = 20;
        }
    }

    // draw the side-panel scrollbar.
    void draw_side_scroll() {
        const int visible = table_top - content_top;
        if (visible <= 0 || side_content_h <= visible) {
            return;
        }
        const int track_w = max(4, scaled(6));
        const int track_x = side_width - track_w - scaled(3);
        const int track_y = content_top + scaled(4);
        const int track_h = max(scaled(24), visible - scaled(8));
        fill(track_x, track_y, track_w, track_h, RGB(214, 214, 214));
        const int thumb_h = max(scaled(22), track_h * visible / side_content_h);
        const int max_scroll = max(1, side_content_h - visible);
        const int travel = max(0, track_h - thumb_h);
        const int thumb_y = track_y + side_scroll * travel / max_scroll;
        fill(track_x, thumb_y, track_w, thumb_h, route);
    }

    // draw the side-panel section titles.
    void draw_sections() {
        for (const Section& section : sections) {
            if (section.h <= 0) {
                continue;
            }
            fill(section.x, section.y, section.w, section.h, paper);
            stroke(section.x, section.y, section.w, section.h, line);
            fill(section.x + 1, section.y + 1, section.w - 2, max(scaled(22), font_px + scaled(6)), route);
            draw_text(section.x + scaled(8), section.y + font_px, section.title, white);
            if (section.hint != nullptr && section.hint[0] != '\0') {
                draw_text(section.x + scaled(8), section.y + font_px + max(scaled(22), font_px + scaled(6)),
                          section.hint, muted);
            }
        }
    }

    // draw the clickable truck list.
    void draw_truck_rows() {
        for (const HitRow& row : truck_rows) {
            if (row.id == selected_truck) {
                fill(row.x, row.y, row.w, row.h, select_bg);
            }
            fill(row.x + scaled(4), row.y + scaled(4), scaled(12), scaled(12), truck_paint(row.id));
            draw_text(row.x + scaled(22), row.y + font_px, row.label, ink);
        }
    }

    // whether a button should look available.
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

    // button label, including play/pause and speed.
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
            return "Add package";
        case Act::Truck:
            return "Add truck";
        case Act::Generate:
            return "Generate";
        case Act::Find:
            return "Find";
        case Act::Packages:
            return "All packages";
        case Act::Trucks:
            return "Trucks";
        case Act::Log:
            return "Log";
        }
        return "";
    }

    // draw one button.
    void draw_button(const Button& button) {
        const bool on = active(button.act);
        fill(button.x, button.y, button.w, button.h, on ? route : button_face);
        stroke(button.x, button.y, button.w, button.h, on ? route : line);
        const char* label = caption(button.act);
        const int tw = text_width(label);
        draw_text(button.x + max(scaled(4), (button.w - tw) / 2), button.y + (button.h + font_px) / 2, label,
                  on ? white : ink);
    }

    // draw one text field.
    void draw_field(const FieldBox& box, bool focused_box) {
        draw_text(box.x - scaled(100), box.y + (box.h + font_px) / 2, box.label, ink);
        fill(box.x, box.y, box.w, box.h, paper);
        stroke(box.x, box.y, box.w, box.h, focused_box ? route : line);
        draw_text(box.x + scaled(4), box.y + (box.h + font_px) / 2, *box.value, ink);
    }

    // fit the city into the map rectangle.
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
            minx = min(minx, node.x);
            maxx = max(maxx, node.x);
            miny = min(miny, node.y);
            maxy = max(maxy, node.y);
        }
        const double spanx = max(1.0, maxx - minx);
        const double spany = max(1.0, maxy - miny);
        double pad = static_cast<double>(scaled(56));
        pad = min(pad, min(static_cast<double>(map.w), static_cast<double>(map.h)) * 0.16);
        if (map.w - pad * 2 < 24 || map.h - pad * 2 < 24) {
            pad = min(static_cast<double>(map.w), static_cast<double>(map.h)) / 8.0;
        }
        const int notice_band = (!alert.empty() && GetTickCount() <= alert_until) ? scaled(78) : 0;
        const double usable_h = max(24.0, static_cast<double>(map.h) - notice_band);
        view.scale = min((map.w - pad * 2) / spanx, (usable_h - pad * 2) / spany);
        if (view.scale <= 0) {
            view.scale = 1;
        }
        view.minx = minx;
        view.miny = miny;
        const double used_w = spanx * view.scale;
        const double used_h = spany * view.scale;
        view.origin_x = map.x + static_cast<int>((map.w - used_w) / 2);
        const int origin_y = map.y + static_cast<int>((usable_h - used_h) / 2);
        view.bottom = origin_y + static_cast<int>(used_h);
        view.ready = true;
    }

    // map a city coordinate onto the window.
    Point project_xy(double x, double y) const {
        Point point;
        point.x = view.origin_x + (x - view.minx) * view.scale;
        point.y = view.bottom - (y - view.miny) * view.scale;
        return point;
    }

    // draw a road, dotted if it's closed.
    void line_between(Point from, Point to, int width_px, COLORREF pixel, bool dotted) {
        HPEN pen = nullptr;
        if (dotted) {
            LOGBRUSH brush{};
            brush.lbStyle = BS_SOLID;
            brush.lbColor = pixel;
            pen = ExtCreatePen(PS_GEOMETRIC | PS_DOT | PS_ENDCAP_FLAT, static_cast<DWORD>(width_px), &brush, 0,
                               nullptr);
        } else {
            pen = CreatePen(PS_SOLID, width_px, pixel);
        }
        HGDIOBJ old = SelectObject(dc, pen);
        MoveToEx(dc, static_cast<int>(from.x), static_cast<int>(from.y), nullptr);
        LineTo(dc, static_cast<int>(to.x), static_cast<int>(to.y));
        SelectObject(dc, old);
        DeleteObject(pen);
    }

    // draw a circle outline.
    void ring(int cx, int cy, int radius, COLORREF pixel, int width_px) {
        HPEN pen = CreatePen(PS_SOLID, width_px, pixel);
        HGDIOBJ old_pen = SelectObject(dc, pen);
        HGDIOBJ old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
        Ellipse(dc, cx - radius, cy - radius, cx + radius, cy + radius);
        SelectObject(dc, old_brush);
        SelectObject(dc, old_pen);
        DeleteObject(pen);
    }

    // fill a rectangle.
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

    // draw a truck path on the map.
    void draw_path(const vector<int>& path, int width_px, COLORREF pixel) {
        if (!view.ready || path.size() < 2) {
            return;
        }
        for (size_t i = 1; i < path.size(); ++i) {
            const delivery::CityNode& from = sim->city().node(path[i - 1]);
            const delivery::CityNode& to = sim->city().node(path[i]);
            line_between(project_xy(from.x, from.y), project_xy(to.x, to.y), width_px, pixel, false);
        }
    }

    // draw roads, corners, routes, and trucks.
    void draw_map() {
        if (!view.ready || sim == nullptr) {
            draw_text(map.x + scaled(16), map.y + scaled(28), "No city loaded.", muted);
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
                if (!road.open) {
                    continue;
                }
                const delivery::CityNode& end = city.node(road.to);
                line_between(a, project_xy(end.x, end.y), scaled(2), muted, false);
            }
        }
        const delivery::RouteComparison& comparison = sim->comparison();
        if (comparison.ready) {
            const delivery::RouteQuote& other =
                method == delivery::RouteMethod::TwoOpt ? comparison.nearest : comparison.two_opt;
            draw_path(other.path, max(1, scaled(1)), truck_color);
        }
        for (const delivery::TruckReport& truck : sim->reports()) {
            if (!truck.path.empty()) {
                draw_path(truck.path, scaled(3), route);
            }
        }
        for (int from = 0; from < count; ++from) {
            const delivery::CityNode& start = city.node(from);
            const Point a = project_xy(start.x, start.y);
            for (const delivery::Road& road : city.roads_from(from)) {
                if (road.to < from || road.open) {
                    continue;
                }
                const delivery::CityNode& end = city.node(road.to);
                line_between(a, project_xy(end.x, end.y), scaled(4), ink, true);
            }
        }
        for (int id = 0; id < count; ++id) {
            const delivery::CityNode& node = city.node(id);
            const Point point = project_xy(node.x, node.y);
            const int cx = static_cast<int>(point.x);
            const int cy = static_cast<int>(point.y);
            const bool selected = id == picked;
            const bool under_pointer = id == hovered;
            const int radius = id == sim->depot_id() ? scaled(12) : scaled(9);
            if (under_pointer) {
                ring(cx, cy, radius + scaled(4), route, scaled(2));
            }
            if (selected) {
                fill_circle(cx, cy, radius + scaled(8), paper);
                ring(cx, cy, radius + scaled(8), route, scaled(3));
            }
            fill_circle(cx, cy, radius, id == sim->depot_id() || selected ? route : ink);
            if (count <= 30) {
                const int label_w = text_width(node.name.c_str());
                int label_x = cx + radius + scaled(4);
                int label_y = cy - scaled(4);
                if (label_x + label_w > map.x + map.w - scaled(4)) {
                    label_x = cx - radius - scaled(4) - label_w;
                }
                if (label_x < map.x + scaled(4)) {
                    label_x = map.x + scaled(4);
                }
                if (label_y < map.y + font_px) {
                    label_y = cy + radius + font_px;
                }
                if (label_y > map.y + map.h - scaled(4)) {
                    label_y = cy - radius - scaled(4);
                }
                draw_text(label_x, label_y, node.name, selected ? route : ink);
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
            draw_truck_icon(static_cast<int>(point.x), static_cast<int>(point.y), truck_paint(truck.id),
                            truck.id == selected_truck);
        }
        RestoreDC(dc, saved);
    }

    // draw the selected truck's details.
    void draw_truck_panel() {
        fill(truck_panel.x + 1, truck_panel.y + 1, truck_panel.w - 2, max(scaled(22), font_px + scaled(6)), route);
        draw_text(truck_panel.x + scaled(10), truck_panel.y + font_px, "This truck", white);
        int y = truck_panel.y + font_px + scaled(28);
        auto line = [this, &y](const string& text, COLORREF pixel) {
            if (y < truck_panel.y + truck_panel.h - scaled(6)) {
                draw_text(truck_panel.x + scaled(12), y, text, pixel);
            }
            y += row_h;
        };
        if (sim == nullptr || sim->truck_count() == 0) {
            line("No truck yet.", ink);
            line("Load the demo, or add one on the left.", muted);
            return;
        }
        const vector<delivery::TruckReport> reports = sim->reports();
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
            line("No truck yet.", ink);
            return;
        }
        fill(truck_panel.x + scaled(12), y - scaled(12), scaled(14), scaled(14), truck_paint(chosen->id));
        draw_text(truck_panel.x + scaled(32), y, "Truck " + to_string(chosen->id), ink);
        y += row_h;
        if (chosen->waiting) {
            line("Waiting at " + corner(chosen->location) + ".", ink);
            line("A closed road is in the way.", muted);
        } else if (chosen->on_road && chosen->toward >= 0) {
            line("Driving from " + corner(chosen->location) + " toward " + corner(chosen->toward) + ".", ink);
        } else if (chosen->on_road) {
            line("Driving, now at " + corner(chosen->location) + ".", ink);
        } else {
            line("Idle at " + corner(chosen->location) + ".", ink);
        }
        line("Holds " + to_string(chosen->load_weight) + " of " + to_string(chosen->capacity) + ".", ink);
        y += scaled(6);
        line("Packages on this truck", route);
        if (chosen->packages_top_to_bottom.empty()) {
            line("None yet.", muted);
            line("Dispatch loads waiting packages.", muted);
        } else {
            line("Top of the list comes off first.", muted);
            for (const int id : chosen->packages_top_to_bottom) {
                const delivery::Order* order = sim->orders().find(id);
                if (order == nullptr) {
                    line(to_string(id), ink);
                    continue;
                }
                line(to_string(order->tracking_id) + "  " + order->sender + " -> " + order->recipient, ink);
                line("    to " + corner(order->destination), muted);
            }
        }
        y += scaled(6);
        line("Route", route);
        line(method == delivery::RouteMethod::TwoOpt ? "Next dispatch uses 2-opt." : "Next dispatch uses nearest.",
             ink);
        line("Trip cost " + to_string(chosen->cost) + " min.", ink);
        if (!chosen->stops.empty()) {
            line("Stops " + join_ids(chosen->stops), ink);
        }
        const delivery::RouteComparison& comparison = sim->comparison();
        if (comparison.ready) {
            line("Nearest " + to_string(comparison.nearest.cost) + " min", ink);
            ostringstream saved;
            saved.setf(ios::fixed);
            saved.precision(1);
            if (comparison.nearest.cost > 0) {
                const double percent = (comparison.nearest.cost - comparison.two_opt.cost) * 100.0 /
                                       static_cast<double>(comparison.nearest.cost);
                saved << percent;
            } else {
                saved << "0.0";
            }
            line("2-opt " + to_string(comparison.two_opt.cost) + " min, saved " + saved.str() + "%", ink);
        }
    }

    // build the table rows for the current tab.
    void collect_rows(vector<string>& rows, vector<int>& ids) const {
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
                ostringstream line;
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
                ostringstream line;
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
            ostringstream line;
            line << entry.time << "  " << entry.tracking_id << "  " << kind_name(entry.kind) << "  " << entry.note;
            rows.push_back(line.str());
            ids.push_back(entry.tracking_id);
        }
    }

    // draw the order, truck, or log table.
    void draw_table() {
        vector<string> rows;
        vector<int> ids;
        collect_rows(rows, ids);
        const int visible = max(1, table.h / row_h);
        const int max_scroll = max(0, static_cast<int>(rows.size()) - visible);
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
            const int y = table.y + i * row_h;
            const bool marked = (tab == 0 && ids[static_cast<size_t>(index)] == selected_order) ||
                                (tab == 1 && ids[static_cast<size_t>(index)] == selected_truck);
            if (marked) {
                fill(table.x, y, table.w, row_h, select_bg);
            }
            draw_text(table.x + scaled(6), y + font_px, rows[static_cast<size_t>(index)], ink);
        }
        RestoreDC(dc, saved);
    }

    // select the row that was clicked.
    void click_table(int py) {
        vector<string> rows;
        vector<int> ids;
        collect_rows(rows, ids);
        const int index = scroll + (py - table.y) / row_h;
        if (index < 0 || index >= static_cast<int>(ids.size())) {
            return;
        }
        if (tab == 0) {
            selected_order = ids[static_cast<size_t>(index)];
        } else if (tab == 1) {
            selected_truck = ids[static_cast<size_t>(index)];
        }
    }

    struct MapPick {
        int node = -1;
        int road_from = -1;
        int road_to = -1;
    };

    // figure out whether a map click hit a corner, a road, or a truck.
    MapPick pick_map(int px, int py) const {
        MapPick pick;
        if (!view.ready || sim == nullptr || !map.contains(px, py)) {
            return pick;
        }
        const delivery::CityGraph& city = sim->city();
        const int count = city.node_count();
        int best_node = -1;
        double best_node_distance = 1e9;
        for (int id = 0; id < count; ++id) {
            const delivery::CityNode& node = city.node(id);
            const Point point = project_xy(node.x, node.y);
            const double distance = hypot(px - point.x, py - point.y);
            const double reach = id == sim->depot_id() ? static_cast<double>(scaled(12)) : static_cast<double>(scaled(9));
            if (distance <= reach && distance < best_node_distance) {
                best_node_distance = distance;
                best_node = id;
            }
        }
        if (best_node >= 0) {
            pick.node = best_node;
            return pick;
        }
        int road_from = -1;
        int road_to = -1;
        double best_road = static_cast<double>(scaled(8));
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
        pick.road_from = road_from;
        pick.road_to = road_to;
        return pick;
    }

    // select a truck or toggle the clicked road.
    void click_map(int px, int py) {
        const MapPick pick = pick_map(px, py);
        if (pick.node >= 0) {
            picked = pick.node;
            destination = to_string(pick.node);
            notify("Destination is " + corner(pick.node) + ".");
            return;
        }
        if (pick.road_from >= 0) {
            toggle_road(pick.road_from, pick.road_to);
        }
    }

    // a stable color for one truck id.
    COLORREF truck_paint(int id) const {
        static const COLORREF colors[] = {RGB(138, 90, 18), RGB(44, 82, 116), RGB(58, 110, 78),
                                          RGB(166, 84, 58), RGB(98, 72, 130), RGB(42, 108, 118)};
        const int index = id > 0 ? (id - 1) % 6 : 0;
        return colors[index];
    }

    // draw the little truck marker.
    void draw_truck_icon(int cx, int cy, COLORREF color, bool selected) {
        const int extra = selected ? scaled(2) : 0;
        if (selected) {
            ring(cx, cy, scaled(18), color, scaled(2));
        }
        fill(cx - scaled(15) - extra, cy - scaled(8) - extra, scaled(18) + extra, scaled(11) + extra, color);
        fill(cx + scaled(3), cy - scaled(4) - extra, scaled(11) + extra, scaled(8) + extra, color);
        fill(cx + scaled(6), cy - scaled(2), scaled(5), scaled(4), paper);
        fill_circle(cx - scaled(8), cy + scaled(5), scaled(3) + extra / 2, ink);
        fill_circle(cx + scaled(7), cy + scaled(5), scaled(3) + extra / 2, ink);
    }

    // show a short message on the map.
    void notify(const string& text) {
        status = text;
        alert = text;
        alert_until = GetTickCount() + 5200;
    }

    // draw that message box.
    void draw_alert() {
        if (alert.empty() || GetTickCount() > alert_until) {
            return;
        }
        const int box_w = min(max(scaled(268), map.w / 3), max(scaled(180), map.w - scaled(24)));
        vector<string> lines;
        string rest = alert;
        const int wrap_w = max(scaled(80), box_w - scaled(36));
        while (!rest.empty()) {
            if (text_width(rest.c_str()) <= wrap_w) {
                lines.push_back(rest);
                break;
            }
            size_t cut = rest.size();
            while (cut > 1 && text_width(rest.substr(0, cut).c_str()) > wrap_w) {
                --cut;
            }
            const size_t space = rest.rfind(' ', cut);
            if (space != string::npos && space >= 8) {
                cut = space;
            }
            lines.push_back(rest.substr(0, cut));
            rest.erase(0, cut);
            if (!rest.empty() && rest[0] == ' ') {
                rest.erase(rest.begin());
            }
        }
        const int box_h = scaled(36) + row_h * static_cast<int>(lines.size());
        int x = map.x + (map.w - box_w) / 2;
        int y = map.y + map.h - box_h - scaled(10);
        if (x < map.x + scaled(8)) {
            x = map.x + scaled(8);
        }
        if (y < map.y + scaled(8)) {
            y = map.y + scaled(8);
        }
        const COLORREF card = RGB(255, 246, 228);
        const COLORREF stripe = RGB(138, 90, 18);
        fill(x, y, box_w, box_h, card);
        fill(x, y, scaled(7), box_h, stripe);
        stroke(x, y, box_w, box_h, stripe);
        draw_text(x + scaled(18), y + font_px + scaled(4), "Notice", stripe);
        int text_y = y + font_px + scaled(24);
        for (const string& line : lines) {
            draw_text(x + scaled(18), text_y, line, ink);
            text_y += row_h;
        }
    }

    // close or reopen the clicked road and reroute.
    void toggle_road(int from, int to) {
        bool open = true;
        for (const delivery::Road& road : sim->city().roads_from(from)) {
            if (road.to == to) {
                open = road.open;
            }
        }
        try {
            sim->set_road_open(from, to, !open);
        } catch (const exception& ex) {
            notify(ex.what());
            return;
        }
        notify(string(open ? "Closed" : "Opened") + " the road from " + corner(from) + " to " + corner(to) +
               ".");
    }

    // name of a corner, or its id if it has no name.
    string corner(int id) const {
        if (sim == nullptr) {
            return to_string(id);
        }
        try {
            return sim->city().node(id).name;
        } catch (const exception&) {
            return to_string(id);
        }
    }

    // parse a field, or use the fallback.
    int number_of(const string& text, int fallback) const {
        if (text.empty()) {
            return fallback;
        }
        try {
            return stoi(text);
        } catch (const exception&) {
            return fallback;
        }
    }

    // snapshot of where the trucks are, used to know when to redraw.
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

    // update the status line.
    void describe(const char* word) {
        if (sim == nullptr) {
            notify("Load a map first.");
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
        ostringstream out;
        out << "Time " << sim->time() << " | " << word << " " << now.driving << " | Delivered " << delivered
            << ", in transit " << transit << ", pending " << pending;
        if (delayed > 0) {
            out << ", delayed " << delayed;
        }
        status = out.str();
    }

    // load the built-in ten-corner city.
    void load_demo() {
        playing = false;
        const int truck_capacity = max(1, number_of(capacity, 10));
        auto next = make_unique<delivery::Simulation>(delivery::CityGraph::from_text(delivery::kDemoMap), 0);
        next->set_route_method(method);
        next->add_truck(truck_capacity);
        next->load_orders_text(delivery::kDemoOrders);
        sim = move(next);
        recipe = Recipe::Demo;
        selected_truck = 1;
        selected_order = 0;
        scroll = 0;
        notify("Loaded the demo. 10 corners, 5 orders, one truck.");
    }

    // generate a city from the seed fields and load it.
    void generate() {
        playing = false;
        const auto city = delivery::generate_city(static_cast<uint32_t>(max(0, number_of(seed, 7))),
                                                  number_of(nodes, 50), number_of(orders, 20));
        auto next = make_unique<delivery::Simulation>(delivery::CityGraph::from_text(city.map_text), 0);
        next->set_route_method(method);
        next->add_truck(max(1, number_of(capacity, 10)));
        if (!city.orders_text.empty()) {
            next->load_orders_text(city.orders_text);
        }
        sim = move(next);
        recipe = Recipe::Generated;
        selected_truck = 1;
        selected_order = 0;
        scroll = 0;
        notify("Generated " + to_string(city.nodes) + " corners and " + to_string(city.orders) +
               " orders.");
    }

    // perform one gui action.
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
                    notify("Load a map first.");
                } else {
                    const int truck_capacity = max(1, number_of(capacity, 10));
                    sim->add_truck(truck_capacity);
                    notify("Added a truck of capacity " + to_string(truck_capacity) + ".");
                }
                break;
            case Act::Order:
                if (sim == nullptr) {
                    notify("Load a map first.");
                } else {
                    const int dest = destination.empty() ? picked : number_of(destination, picked);
                    const int id = sim->accept_order(sender, recipient, max(1, number_of(weight, 1)),
                                                     max(0, number_of(priority, 0)), dest);
                    selected_order = id;
                    tab = 0;
                    notify("Added package " + to_string(id) + ". It waits until you dispatch.");
                }
                break;
            case Act::Dispatch:
                if (sim == nullptr) {
                    notify("Load a map first.");
                } else {
                    sim->set_route_method(method);
                    sim->dispatch();
                    const Motion now = motion();
                    describe(now.driving > 0 ? "Driving" : "Idle");
                }
                break;
            case Act::Step:
                if (sim == nullptr) {
                    notify("Load a map first.");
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
                    notify("Load a map first.");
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
                    notify("Load a map first.");
                }
                break;
            case Act::Nearest:
                method = delivery::RouteMethod::NearestNeighbour;
                if (sim != nullptr) {
                    sim->set_route_method(method);
                }
                notify("Next dispatch uses nearest neighbour.");
                break;
            case Act::TwoOpt:
                method = delivery::RouteMethod::TwoOpt;
                if (sim != nullptr) {
                    sim->set_route_method(method);
                }
                notify("Next dispatch uses 2-opt.");
                break;
            case Act::Speed:
                speed = speed == 1 ? 2 : speed == 2 ? 4 : speed == 4 ? 8 : 1;
                break;
            case Act::Find:
                if (sim == nullptr) {
                    notify("Load a map first.");
                } else {
                    const delivery::Order* order = sim->orders().find(number_of(find_id, -1));
                    if (order == nullptr) {
                        notify("No order with that id.");
                    } else {
                        selected_order = order->tracking_id;
                        tab = 0;
                        scroll = 0;
                        notify(string(delivery::state_name(order->state)) + " package " +
                               to_string(order->tracking_id) + " from " + order->sender + " to " +
                               order->recipient + ".");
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
        } catch (const exception& ex) {
            playing = false;
            notify(ex.what());
        }
    }

    HDC dc = nullptr;
    HWND hwnd = nullptr;
    int width = 1180;
    int height = 760;
    int dpi = 96;
    double ui_scale = 1.0;
    int font_px = 17;
    int row_h = 20;
    int text_lift = 13;
    int toolbar_bottom = 40;
    int status_bottom = 64;
    int content_top = 72;
    int table_top = 0;
    int side_scroll = 0;
    int side_content_h = 0;
    int focus = -1;
    int tab = 0;
    int scroll = 0;
    int speed = 1;
    int picked = -1;
    int selected_truck = 1;
    int selected_order = 0;
    Recipe recipe = Recipe::Empty;
    delivery::RouteMethod method = delivery::RouteMethod::NearestNeighbour;
    unique_ptr<delivery::Simulation> sim;
    string status;
    string alert;
    DWORD alert_until = 0;
    string sender = "Ada";
    string recipient = "Bob";
    string weight = "2";
    string priority = "0";
    string destination;
    string seed = "7";
    string nodes = "50";
    string orders = "20";
    string capacity = "10";
    string find_id;
    vector<Button> buttons;
    vector<FieldBox> fields;
    vector<Section> sections;
    vector<HitRow> truck_rows;
    int side_width = 304;
    int right_width = 330;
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

// start or stop the animation timer.
void sync_timer(HWND hwnd) {
    KillTimer(hwnd, 1);
    if (active_desk != nullptr && active_desk->playing) {
        SetTimer(hwnd, 1, static_cast<UINT>(active_desk->frame_wait_ms()), nullptr);
    }
}

// windows message handler.
LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_CREATE: {
        auto* created = reinterpret_cast<CREATESTRUCTA*>(lparam);
        active_desk = static_cast<Desk*>(created->lpCreateParams);
        if (active_desk != nullptr) {
            active_desk->attach(hwnd);
        }
        SetTimer(hwnd, 2, 250, nullptr);
        return 0;
    }
    case WM_DPICHANGED:
        if (active_desk != nullptr) {
            const RECT* suggested = reinterpret_cast<const RECT*>(lparam);
            if (suggested != nullptr) {
                SetWindowPos(hwnd, nullptr, suggested->left, suggested->top, suggested->right - suggested->left,
                             suggested->bottom - suggested->top, SWP_NOZORDER | SWP_NOACTIVATE);
            }
            active_desk->attach(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_DISPLAYCHANGE:
        if (active_desk != nullptr) {
            active_desk->attach(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_SIZE:
        if (active_desk != nullptr && wparam != SIZE_MINIMIZED) {
            active_desk->attach(hwnd);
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
    case WM_MOUSEMOVE:
        if (active_desk != nullptr) {
            const int next = active_desk->update_hover(static_cast<short>(LOWORD(lparam)),
                                                       static_cast<short>(HIWORD(lparam)));
            if (next != active_desk->hovered) {
                active_desk->hovered = next;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            TRACKMOUSEEVENT track{};
            track.cbSize = sizeof(track);
            track.dwFlags = TME_LEAVE;
            track.hwndTrack = hwnd;
            TrackMouseEvent(&track);
        }
        return 0;
    case WM_MOUSELEAVE:
        if (active_desk != nullptr && active_desk->hovered != -1) {
            active_desk->hovered = -1;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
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
        if (wparam == 1 && active_desk != nullptr && active_desk->playing) {
            active_desk->tick();
            sync_timer(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        if (wparam == 2 && active_desk != nullptr && active_desk->refresh_alert()) {
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, 1);
        KillTimer(hwnd, 2);
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcA(hwnd, message, wparam, lparam);
    }
}

}  // namespace

// create the window and run the message loop.
int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int show) {
    enable_dpi_awareness();
    Desk desk;
    WNDCLASSA window_class{};
    window_class.lpfnWndProc = window_proc;
    window_class.hInstance = instance;
    window_class.lpszClassName = "CityDeliveryWindow";
    window_class.hCursor = LoadCursor(nullptr, IDC_ARROW);
    window_class.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    RegisterClassA(&window_class);

    const RECT work = work_area_for(nullptr);
    const int work_w = max(800, static_cast<int>(work.right - work.left));
    const int work_h = max(600, static_cast<int>(work.bottom - work.top));
    const int win_w = min(work_w, max(960, work_w * 92 / 100));
    const int win_h = min(work_h, max(640, work_h * 92 / 100));
    const int win_x = work.left + (work_w - win_w) / 2;
    const int win_y = work.top + (work_h - win_h) / 2;

    HWND hwnd = CreateWindowExA(0, window_class.lpszClassName, "City delivery", WS_OVERLAPPEDWINDOW, win_x, win_y, win_w,
                                win_h, nullptr, nullptr, instance, &desk);
    if (hwnd == nullptr) {
        MessageBoxA(nullptr, "The window could not be opened.", "City delivery", MB_OK | MB_ICONERROR);
        return 1;
    }
    if (show == SW_SHOWDEFAULT || show == SW_SHOWNORMAL || show == SW_SHOW) {
        show = SW_SHOWMAXIMIZED;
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
