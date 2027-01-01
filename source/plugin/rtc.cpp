// RTC, Real Time Clock: shows the computer's time at the top right of the map screen, in the look of the title's own clock at the top left.
//
// The title's clock is a text widget that draws itself into a Flash object for texts. This plugin adds a second one beside it. Each time
// the title has drawn its clock, the widget is lent our object, text and place for a moment and the title's own functions draw it again,
// so font, size, colour and fading are the title's. Nothing of the widget stays changed.
#ifdef _WIN32
#include <windows.h>
#include "vise.h"
#define TITLE_CALL
#define RTC_VERSION "0.1.0"
#else
#include "mod_entry.hpp" // also gives the few Windows calls used here
PENGVIN_VISE_MOD("rtc")
#define RTC_VERSION "0.1.0-pengvin.1"
#endif
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

const vise_host_api_v1* g_host = nullptr;
vise_handle_t g_hooks[3]{};
std::atomic<bool> g_ready{false};
uintptr_t g_base = 0;

vise_str_view_t view(const char* text) { return {text, strlen(text)}; }
void log(vise_log_level_t level, const char* text) { g_host->log(g_host->ctx, level, view(text)); }

// ---- The title, build 1.0.2.1
constexpr uint32_t CLOCK = 0x35147FA6, MAP = 0x8646B488; // names of the widget and of its screen. The HUD has a clock of the same name
constexpr uint64_t TEXT_CLASS = 0x61A2C90;
enum : size_t { PARENT = 0x70, SCREEN = 0x80, KIND = 0x148, FIELD = 0xC8, SIZE = 0x118, PLACE = 0x120, NAME = 0x134, RENEW = 0x14C, SHOWN = 0x155,
                PICTURES = 0x168, TEXT = 0x190, OWN_TEXT = 0x1B0 };
constexpr uint32_t RENEW_TEXT = 0x600, RENEW_PLACE = 0x4F; // the second one: place, size and whether it is shown

struct Value { uint64_t type, object; }; // the title's reference to a Flash object
struct Pair { float x, y; };

using Draw = TITLE_CALL void(uint8_t* widget, Value* field, uint32_t* flags);
using Release = TITLE_CALL void(uint8_t* widget);
Draw* g_draw = nullptr;
using Update = TITLE_CALL uint64_t(uint8_t* screen, float seconds, uint32_t what, uint8_t running);
Release* g_release = nullptr;
Update* g_update = nullptr;

template <class F> F* title(uint64_t rva) { return reinterpret_cast<F*>(g_base + rva); }
bool valid(const Value* v) { return title<TITLE_CALL bool(const Value*)>(0x530D6F0)(v); }
void construct(Value* v) { title<TITLE_CALL Value*(Value*)>(0x52FCF0)(v); }
void let_go(Value* v) { title<TITLE_CALL void(Value*)>(0x52F3130)(v); }
void show(Value* v, bool on) { title<TITLE_CALL void(Value*, uint8_t)>(0x5915B0)(v, on); }
uint8_t* drawn_parent(uint8_t* widget) { return title<TITLE_CALL uint8_t*(uint8_t*)>(0x59D8F0)(widget); } // the nearest one with a Flash object
bool make_field(Value* parent, Value* out)
{
    return title<TITLE_CALL uint8_t(Value*, Value*, uint32_t, const char*, uint32_t)>(0xD1A020)(parent, out, 5, "rtc", 2); // 5: the title's own kind of text, 2: shown
}
void apply_text(uint8_t* widget, Pair* size) { title<TITLE_CALL void(uint8_t*, void*, Pair*)>(0x7BED20)(widget, nullptr, size); }
void mark(uint8_t* widget, uint32_t flags) { title<TITLE_CALL void(uint8_t*, uint32_t)>(0x76C100)(widget, flags); }

template <class T> T& at(uint8_t* widget, size_t offset) { return *reinterpret_cast<T*>(widget + offset); }
bool is_map_clock(uint8_t* w)
{
    return at<uint32_t>(w, NAME) == CLOCK && at<uint32_t>(w, SCREEN) == MAP && at<uint64_t>(w, 0) == g_base + TEXT_CLASS &&
           !(at<uint32_t>(w, KIND) & 0x80); // with 0x80 the title draws a text with a plain Flash text field
}

// ---- Ours
std::atomic<uint8_t*> g_widget{nullptr}; // the clock that our field stands beside
Value g_field{};                         // ours. Only used on the thread that draws the interface
std::atomic<DWORD> g_thread{0};
int g_minute = -1;                       // the minute our field shows, or was asked to show
bool g_told = false;

// The time in the form that the title's own clock has: "18:02", or "6:02 pm" with its spacing and letters
void write_time(const char* like, const SYSTEMTIME& now, char* out, size_t size)
{
    bool half = false, capital = false, space = false, zero = false;
    if (like) {
        char text[24]{};
        for (size_t i = 0; i + 1 < sizeof(text) && like[i]; ++i) text[i] = like[i];
        for (const char* c = text; *c; ++c) {
            if ((*c | 32) == 'm' && c > text && ((c[-1] | 32) == 'a' || (c[-1] | 32) == 'p')) half = true, capital = *c == 'M';
            space |= *c == ' ';
        }
        zero = text[0] == '0';
    }
    if (!half) { snprintf(out, size, "%02d:%02d", now.wHour, now.wMinute); return; }
    const int hour = now.wHour % 12 ? now.wHour % 12 : 12;
    const char* const part = now.wHour < 12 ? (capital ? "AM" : "am") : (capital ? "PM" : "pm");
    snprintf(out, size, zero ? "%02d:%02d%s%s" : "%d:%02d%s%s", hour, now.wMinute, space ? " " : "", part);
}

// Lends the widget our field, text and place, and puts everything back at the end
class Loan {
    uint8_t* w;
    Value field;
    Pair size, place;
    uint32_t renew;
    uint64_t pictures, own_text;
public:
    explicit Loan(uint8_t* widget) : w(widget), field(at<Value>(w, FIELD)), size(at<Pair>(w, SIZE)), place(at<Pair>(w, PLACE)),
        renew(at<uint32_t>(w, RENEW)), pictures(at<uint64_t>(w, PICTURES)), own_text(at<uint64_t>(w, OWN_TEXT)) {}
    ~Loan()
    {
        g_field = at<Value>(w, FIELD);
        at<Value>(w, FIELD) = field;
        at<Pair>(w, SIZE) = size;
        at<Pair>(w, PLACE) = place;
        at<uint32_t>(w, RENEW) = renew;
        at<uint64_t>(w, PICTURES) = pictures;
        at<uint64_t>(w, OWN_TEXT) = own_text;
    }
    Loan(const Loan&) = delete;
    Loan& operator=(const Loan&) = delete;
};

void drop() // our field, while the title is still about to give its own back
{
    if (valid(&g_field)) show(&g_field, false);
    let_go(&g_field);
    g_widget = nullptr;
    g_minute = -1;
}

void draw_ours(uint8_t* w, uint32_t flags)
{
    const uint8_t* const before = g_widget;
    if (before && before != w) drop();
    bool fresh = false;
    if (!g_widget || !valid(&g_field)) {
        uint8_t* const parent = drawn_parent(at<uint8_t*>(w, PARENT));
        if (!parent || !valid(&at<Value>(parent, FIELD))) return;
        if (!g_field.type) construct(&g_field);
        if (!make_field(&at<Value>(parent, FIELD), &g_field) || !valid(&g_field)) {
            if (!g_told) log(VISE_LOG_WARN, "[rtc] the title did not make the text: no clock");
            g_told = true;
            return;
        }
        g_widget = w;
        fresh = true;
    }
    uint8_t* root = w;
    for (int i = 0; i < 64 && at<uint8_t*>(root, PARENT); ++i) root = at<uint8_t*>(root, PARENT);
    const float width = at<Pair>(root, SIZE).x;

    SYSTEMTIME now;
    GetLocalTime(&now);
    char text[24];
    write_time(at<const char*>(w, TEXT), now, text, sizeof(text));
    {
        Loan loan(w);
        at<Value>(w, FIELD) = g_field;
        at<const char*>(w, OWN_TEXT) = text;
        at<uint64_t>(w, PICTURES) = 0;
        at<uint32_t>(w, RENEW) = fresh ? 0xFFFFFFFF : flags | RENEW_TEXT | RENEW_PLACE;
        Pair size{0, 0};
        apply_text(w, &size);
        if (!(size.x > 0)) size = at<Pair>(w, SIZE);
        if (!(size.y > 0)) size.y = at<Pair>(w, SIZE).y;
        at<Pair>(w, SIZE) = size;
        at<Pair>(w, PLACE).x = width - at<Pair>(w, PLACE).x - size.x;
        uint32_t done = fresh ? 0xFFFFFFFF : flags | RENEW_TEXT | RENEW_PLACE;
        g_draw(w, &at<Value>(w, FIELD), &done);
        if (!g_told) {
            char line[160];
            snprintf(line, sizeof(line), "[rtc] \"%s\" drawn at %.0f, %.0f, %.0f x %.0f, in a layout %.0f wide", text, at<Pair>(w, PLACE).x, at<Pair>(w, PLACE).y, size.x, size.y, width);
            log(VISE_LOG_INFO, line);
            g_told = true;
        }
    }
    g_minute = now.wHour * 60 + now.wMinute;
}

TITLE_CALL void draw(uint8_t* widget, Value* field, uint32_t* flags)
{
    const bool clock = g_ready && is_map_clock(widget) && field == &at<Value>(widget, FIELD);
    const uint32_t before = clock ? at<uint32_t>(widget, RENEW) : 0;
    g_draw(widget, field, flags);
    if (!clock || !valid(field)) return;
    g_thread = GetCurrentThreadId();
    draw_ours(widget, before);
}

TITLE_CALL void release(uint8_t* widget)
{
    if (widget == g_widget.load()) drop();
    g_release(widget);
}

// Every frame, for each screen of the interface. The title's time stands still while the map is open, so its clock is not drawn again by
// itself: ask for it when the minute changes
TITLE_CALL uint64_t update(uint8_t* screen, float seconds, uint32_t what, uint8_t running)
{
    if (uint8_t* const w = g_widget; w && g_ready && GetCurrentThreadId() == g_thread.load()) { // widgets belong to the thread that draws them
        SYSTEMTIME now;
        GetLocalTime(&now);
        const int minute = now.wHour * 60 + now.wMinute;
        if (minute != g_minute) {
            g_minute = minute; // ask once, not every frame
            if (is_map_clock(w)) mark(w, RENEW_TEXT);
        }
    }
    return g_update(screen, seconds, what, running);
}

} // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info)
{
    if (!host || !info || host->abi_major != VISE_ABI_MAJOR || host->abi_minor < 6 ||
        host->size < offsetof(vise_host_api_v1, unregister_hook) + sizeof(host->unregister_hook))
        return VISE_ERR_ABI_MISMATCH;
    if (g_ready) return VISE_ERR_ALREADY_REGISTERED;
    info->size = sizeof(*info);
    info->abi_major = VISE_ABI_MAJOR;
    info->abi_minor = 6;
    info->name = view("rtc");
    info->version = view(RTC_VERSION);
    info->author = view("Vinxai");
    g_host = host;
    vise_target_image_info_v1 image{};
    image.size = sizeof(image);
    if (host->target_image(host->ctx, &image) != VISE_OK || image.coff_timestamp != 0x6AF783D4) {
        log(VISE_LOG_WARN, "[rtc] not title build 1.0.2.1: off");
        return VISE_ERR_UNAVAILABLE;
    }
    g_base = static_cast<uintptr_t>(image.base_address);
    static const uint8_t draw_starts[] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x80, 0xB9, 0xDF, 0x01, 0, 0, 0, 0x8B, 0x81, 0x4C, 0x01, 0, 0};
    static const uint8_t release_starts[] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xCE, 0xE8, 0xC1, 0xEA, 0xF4, 0xFE};
    static const uint8_t update_starts[] = {0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x38, 0xC5, 0xF8, 0x29, 0x74, 0x24, 0x20, 0x44, 0x89, 0xC3};
    // PengVIn moves all the bytes that a hook names, and cannot move a call or some newer instructions. So the hooks name only the
    // first ones, which the loader compares, and the rest is compared here
    // The release first: without it, drawing would be a danger
    const struct { uint64_t rva; void* ours; void** original; const uint8_t* starts; uint32_t length, moved; } wanted[] = {
        {0x19E9E60, reinterpret_cast<void*>(&release), reinterpret_cast<void**>(&g_release), release_starts, sizeof(release_starts), 7},
        {0x1727B20, reinterpret_cast<void*>(&draw), reinterpret_cast<void**>(&g_draw), draw_starts, sizeof(draw_starts), 7},
        {0x530D380, reinterpret_cast<void*>(&update), reinterpret_cast<void**>(&g_update), update_starts, sizeof(update_starts), 8},
    };
    for (const auto& one : wanted)
        if (memcmp(reinterpret_cast<const uint8_t*>(g_base + one.rva) + one.moved, one.starts + one.moved, one.length - one.moved)) {
            log(VISE_LOG_WARN, "[rtc] a function of the title is not as expected: off");
            return VISE_ERR_UNAVAILABLE;
        }
    for (int i = 0; i < 3; ++i) {
        vise_hook_desc_v1 hook{};
        hook.size = sizeof(hook);
        hook.target_rva = wanted[i].rva;
        hook.detour = wanted[i].ours;
        hook.original = wanted[i].original;
        hook.expected = wanted[i].starts;
        hook.expected_len = wanted[i].moved;
        if (const vise_status_t status = host->register_hook(host->ctx, &hook, &g_hooks[i]); status != VISE_OK) {
            log(VISE_LOG_WARN, "[rtc] a hook was refused: off");
            while (i--) host->unregister_hook(host->ctx, g_hooks[i]);
            return status;
        }
    }
    g_widget = nullptr; // after a restart of the plugin: an old one may be gone, so it is only forgotten
    g_field.object = 0;
    g_minute = -1;
    g_ready = true;
    log(VISE_LOG_INFO, "[rtc] plugin " RTC_VERSION " started");
    return VISE_OK;
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*)
{
    // VISE removes the hooks and keeps the plugin loaded
    g_ready = false;
}
