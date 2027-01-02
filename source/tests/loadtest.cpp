// Loads the built library as PengVIn does, with a fake title whose functions only note what they were given.
#include <windows.h>
#include "vise.h"
#include <dlfcn.h>
#include <atomic>
#include <map>
#include <set>
#include <string>
#include <thread>
#include <vector>
#include <sys/mman.h>
static int failed = 0;
static void check(bool good, const char* what) { printf("%s  %s\n", good ? "ok  " : "FAIL", what); failed += !good; }
static uint8_t* title;
static std::map<uint64_t, void*> detours;
static std::string logs, event_text;
struct Value { uint64_t type, object; };
struct Drawn { uint64_t object; std::string text; float x, y, w, h; uint32_t flags; };
static thread_local std::vector<Drawn> drawn; // one thread is busy with one screen, as in the title
static thread_local std::vector<std::string> order;
static thread_local std::set<uint64_t> fields; // the texts made in the screen that this thread is busy with
static thread_local std::string set_text;
static thread_local uint8_t* locked; // the screen that the title locked for this thread
static std::atomic<int> made, marks, passed, trespasses, wrong_kind;
static bool refuse; static const char *morning = "am", *evening = "pm";
template <class T> static T& at(uint8_t* w, size_t o) { return *reinterpret_cast<T*>(w + o); }
static TITLE_CALL void g_draw(uint8_t* w, Value* v, uint32_t* f)
{
    drawn.push_back({v->object, v->object == 100 ? at<const char*>(w, 0x190) : set_text, at<float>(w, 0x120), at<float>(w, 0x124), at<float>(w, 0x118), at<float>(w, 0x11C), at<uint32_t>(w, 0x14C)});
    at<uint32_t>(w, 0x14C) = 0; *f = 0;
}
static TITLE_CALL void g_release(uint8_t* w) { order.push_back("title releases"); at<Value>(w, 0xC8).object = 0; }
static TITLE_CALL void g_update(uint8_t* screen, float s, uint8_t, uint8_t b) { passed += screen == locked && s == .5f && b == 1; }
static TITLE_CALL uint8_t f_valid(const Value* v) { return v->object != 0; }
static TITLE_CALL Value* f_construct(Value* v) { *v = {1, 0}; return v; }
static TITLE_CALL void f_let_go(Value* v) { if (v->object) { order.push_back("ours let go"); trespasses += !fields.erase(v->object); } v->object = 0; }
static TITLE_CALL void f_show(Value*, uint8_t on) { order.push_back(on ? "shown" : "hidden"); }
static TITLE_CALL uint8_t* f_parent(uint8_t* w) { return w; }
static TITLE_CALL uint8_t f_make(Value*, Value* out, uint32_t kind, const char*, uint32_t flags)
{
    if (refuse) return 0;
    wrong_kind += kind != 5 || flags != 2;
    out->object = 200 + made++; fields.insert(out->object); return 1;
}
static TITLE_CALL void f_text(uint8_t* w, void*, float* size) { set_text = at<const char*>(w, 0x1B0); size[0] = 20.f * set_text.size(); size[1] = 72; }
static TITLE_CALL void f_mark(uint8_t* w, uint32_t f) // changes the widget and its screen, so it needs that screen's lock
{
    while (at<uint8_t*>(w, 0x70)) w = at<uint8_t*>(w, 0x70);
    marks += f == 0x600; trespasses += w - 0x18 != locked;
}
static TITLE_CALL void f_time(char* out, int kind, uint32_t m)
{
    if (kind == 1) snprintf(out, 64, "%d:%02d %s", m / 60 % 12 ? m / 60 % 12 : 12, m % 60, m < 720 ? morning : evening);
}
static void jump(size_t rva, void* to) { uint8_t* p = title + rva; p[0] = 0x48; p[1] = 0xB8; memcpy(p + 2, &to, 8); p[10] = 0xFF; p[11] = 0xE0; }
static std::string now_text(bool half) { time_t t = time(nullptr); char b[16]; strftime(b, sizeof b, half ? "%I:%M %p" : "%H:%M", localtime(&t)); std::string s = b;
    if (half) { if (s[0] == '0') s.erase(0, 1); for (char& c : s) c = tolower(c); } return s; }

static void minutes_later(int n) { char zone[16]; snprintf(zone, sizeof zone, "UTC-5:%02d", n); setenv("TZ", zone, 1); tzset(); }

int main(int, char** v)
{
    title = static_cast<uint8_t*>(mmap(nullptr, 0xB000000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0));
    const auto bytes = [](size_t a, std::initializer_list<int> b) { for (int one : b) title[a++] = static_cast<uint8_t>(one); };
    bytes(0x1727B20, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x80, 0xB9, 0xDF, 1, 0, 0, 0, 0x8B, 0x81, 0x4C, 1, 0, 0});
    bytes(0x19E9E60, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xCE, 0xE8, 0xC1, 0xEA, 0xF4, 0xFE});
    bytes(0x530D380, {0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x38, 0xC5, 0xF8, 0x29, 0x74, 0x24, 0x20, 0x44, 0x89, 0xC3});
    jump(0x530D6F0, (void*)f_valid); jump(0x52FCF0, (void*)f_construct); jump(0x52F3130, (void*)f_let_go); jump(0x5915B0, (void*)f_show);
    jump(0x59D8F0, (void*)f_parent); jump(0xD1A020, (void*)f_make); jump(0x7BED20, (void*)f_text); jump(0x76C100, (void*)f_mark);
    bytes(0x100BF10, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x50, 0x83, 0xFA, 2, 0x0F, 0x8F, 0x9B, 0, 0, 0, 0x44, 0x89, 0xC0}); // its start runs too, so its end has to
    jump(0x100BF10 + 19, (void*)f_time); title[0x100BF10 + 19 + 11] = 0xD0; bytes(0x100BF10 + 19 + 12, {0x48, 0x83, 0xC4, 0x50, 0x5B, 0x5F, 0x5E, 0xC3});
    static pengvin_host_api_t host{};
    host.abi_version = PENGVIN_MOD_ABI_VERSION; host.size = sizeof host;
    host.log = [](uintptr_t, pengvin_log_level_t, pengvin_utf8_t) {};
    host.events.subscribe = [](uintptr_t, pengvin_utf8_t, pengvin_event_fn, uintptr_t) -> uint64_t { return 5; };
    host.events.unsubscribe = [](uintptr_t, uint64_t) { return true; };
    host.events.emit = [](uintptr_t, pengvin_utf8_t, pengvin_utf8_t p, uint32_t) { event_text.assign((const char*)p.data, p.len); return true; };
    static int wrong_build; static uint64_t image_size = 0xB000000;
    vise_host_api_v1 h{};
    h.size = sizeof h; h.abi_major = VISE_ABI_MAJOR; h.abi_minor = VISE_ABI_MINOR;
    h.log = [](void*, vise_log_level_t, vise_str_view_t m) { logs.append(m.data, m.len); logs += '\n'; printf("      log: %.*s\n", (int)m.len, m.data); };
    h.target_image = [](void*, vise_target_image_info_v1* o) { o->base_address = (uint64_t)title; o->image_size = image_size; o->coff_timestamp = wrong_build ? 1 : 0x6AF783D4; return VISE_OK; };
    h.register_hook = [](void*, const vise_hook_desc_v1* d, vise_handle_t*) {
        if (memcmp(title + d->target_rva, d->expected, d->expected_len)) return VISE_ERR_NOT_FOUND;
        for (uint32_t i = 0; i < d->expected_len; ++i) if (d->expected[i] == 0xE8 || d->expected[i] == 0xC5) return VISE_ERR_NOT_SUPPORTED; // as PengVIn does
        detours[d->target_rva] = d->detour;
        *d->original = d->target_rva == 0x1727B20 ? (void*)g_draw : d->target_rva == 0x19E9E60 ? (void*)g_release : (void*)g_update; return VISE_OK; };
    h.unregister_hook = [](void*, vise_handle_t) { return VISE_OK; };
    void* const so = dlopen(v[1], RTLD_NOW | RTLD_LOCAL);
    if (!so) { puts(dlerror()); return 1; }
    pengvin_mod_callbacks_t callbacks{}; callbacks.size = sizeof callbacks;
    check(((pengvin_mod_entry_fn)dlsym(so, "pengvin_mod_entry"))(&host, &callbacks) && callbacks.shutdown, "PengVIn starts it");
    check(event_text.find("\"name\":\"rtc\"") != std::string::npos, "it hands itself to VISE");
    check(!dlsym(so, "vise_plugin_init"), "only PengVIn's entry is exported");
    unsigned long long init_at = 0, stop_at = 0;
    sscanf(event_text.c_str(), "{\"name\":\"rtc\",\"init\":\"0x%llx\",\"shutdown\":\"0x%llx\"}", &init_at, &stop_at);
    const auto init = (vise_plugin_entry_fn)init_at; const auto stop = (vise_plugin_shutdown_fn)stop_at;
    vise_plugin_info_v1 info{};
    wrong_build = 1; check(init(&h, &info) != VISE_OK && detours.empty(), "another title build: off, no hooks"); wrong_build = 0;
    title[0x1727B20 + 9] ^= 1; check(init(&h, &info) != VISE_OK && detours.empty(), "changed code after the first bytes: off, no hooks"); title[0x1727B20 + 9] ^= 1;
    image_size = 0x2000000; check(init(&h, &info) != VISE_OK && detours.empty(), "code outside the title's image is not read: off"); image_size = 0xB000000;
    check(init(&h, &info) == VISE_OK && detours.size() == 3, "VISE starts it, three hooks");
    auto* const draw = (TITLE_CALL void (*)(uint8_t*, Value*, uint32_t*))detours[0x1727B20];
    auto* const release = (TITLE_CALL void (*)(uint8_t*))detours[0x19E9E60];
    auto* const update_hook = (TITLE_CALL void (*)(uint8_t*, float, uint8_t, uint8_t))detours[0x530D380];
    const auto update = [&](uint8_t* view, uint8_t what = 3) { locked = view; update_hook(view, .5f, what, 1); locked = nullptr; };

    alignas(16) static uint8_t map_view[0x1350], other_view[0x1350], clock[0x200], clock2[0x200], saved[0x200];
    uint8_t* const root = map_view + 0x18;
    for (uint8_t* one : {map_view, other_view}) { at<float>(one + 0x18, 0x118) = 5160; at<float>(one + 0x18, 0x11C) = 2160; at<Value>(one + 0x18, 0xC8) = {1, 50}; }
    const auto build = [&](uint8_t* clock, uint8_t* root, uint32_t screen, const char* text) {
        memset(clock, 0, sizeof saved);
        at<uint64_t>(clock, 0) = (uint64_t)title + 0x61A2C90; at<uint8_t*>(clock, 0x70) = root; at<uint32_t>(clock, 0x80) = screen; at<Value>(clock, 0xC8) = {1, 100};
        at<float>(clock, 0x118) = 134; at<float>(clock, 0x11C) = 72.65f; at<float>(clock, 0x120) = 64; at<float>(clock, 0x124) = 64;
        at<uint32_t>(clock, 0x134) = 0x35147FA6; at<uint32_t>(clock, 0x14C) = 0xFFFFFFFF; at<uint64_t>(clock, 0x168) = 9; at<const char*>(clock, 0x190) = text; drawn.clear(); order.clear(); };
    const auto fresh = [&](uint32_t screen, const char* text) { build(clock, root, screen, text); };
    uint32_t flags = ~0u;
    fresh(0x99DEB9C4, "21:40"); draw(clock, &at<Value>(clock, 0xC8), &flags);
    check(drawn.size() == 1 && made == 0, "the HUD's clock is left alone");
    fresh(0x8646B488, "21:40"); memcpy(saved, clock, sizeof saved); at<uint32_t>(saved, 0x14C) = 0; flags = ~0u;
    std::string want = now_text(false); draw(clock, &at<Value>(clock, 0xC8), &flags);
    check(drawn.size() == 2 && drawn[0].object == 100 && drawn[0].x == 64, "the map's clock is drawn first, unchanged");
    check(drawn.size() == 2 && drawn[1].object == 200 && drawn[1].flags == ~0u, "then ours, with everything to renew");
    check(drawn[1].text == want || drawn[1].text == now_text(false), "the computer's time, 24 hours");
    check(drawn[1].x == 5160 - 64 - 100 && drawn[1].y == 64, "mirrored at the right edge, same height");
    check(!memcmp(clock, saved, sizeof saved), "the widget is exactly as the title left it");
    update(map_view); check(passed == 1 && marks == 0, "same minute: nothing asked; arguments pass through");
    fresh(0x8646B488, "6:35 am"); want = now_text(true); flags = 6; at<uint32_t>(clock, 0x14C) = 6; draw(clock, &at<Value>(clock, 0xC8), &flags);
    check(drawn[1].text == want || drawn[1].text == now_text(true), "the computer's time, 12 hours, as the title writes it"); printf("      %s\n", drawn[1].text.c_str());
    morning = "\u5348\u524d"; evening = "\u5348\u5f8c"; fresh(0x8646B488, "6:35 \u5348\u524d"); flags = 6; draw(clock, &at<Value>(clock, 0xC8), &flags);
    check(drawn[1].text.find("\u5348") != std::string::npos, "12 hours in another language: as the title writes it"); printf("      %s\n", drawn[1].text.c_str());
    check(made == 1 && (drawn[1].flags & 0x64F) == 0x64F, "the same field is used again");
    minutes_later(7); update(map_view); update(map_view);
    check(marks == 1, "another minute: asks once");
    minutes_later(17); update(other_view); update(other_view);
    check(marks == 1 && trespasses == 0, "another minute in another screen's update, on the thread that drew the clock: the map is not touched");
    update(map_view, 2); check(marks == 1, "the map's update without its widgets: not asked yet");
    std::thread([&] { update(map_view); }).join();
    check(marks == 2 && trespasses == 0, "the map's update on a thread that never drew the clock: asks");
    update(map_view); check(marks == 2, "and only once"); marks = 1;
    release(root); check(order.size() == 1, "another widget's release passes through"); order.clear(); at<Value>(root, 0xC8) = {1, 50}; release(clock);
    check(order.size() == 3 && order[1] == "ours let go" && order[2] == "title releases", "map closes: ours goes first");
    minutes_later(27); update(map_view); check(marks == 1, "map closed: nothing is touched");
    fresh(0x8646B488, "21:40"); refuse = true; flags = ~0u; draw(clock, &at<Value>(clock, 0xC8), &flags);
    check(drawn.size() == 1 && logs.find("did not make") == std::string::npos, "the title makes no field: its own clock still works"); refuse = false;
    fresh(0x8646B488, "21:40"); draw(clock, &at<Value>(clock, 0xC8), &flags); check(made == 2 && drawn.size() == 2, "map opened again: a new field");
    // A second map opens in another screen while the first is still there
    build(clock2, other_view + 0x18, 0x8646B488, "21:40"); draw(clock2, &at<Value>(clock2, 0xC8), &flags);
    check(made == 3 && drawn.size() == 2 && order.empty(), "a second map: a field of its own, the first one is not touched");
    minutes_later(37); marks = 0; update(other_view); check(marks == 1 && trespasses == 0, "each is asked in its own screen's update"); update(map_view); check(marks == 2 && trespasses == 0, "the other one too");
    order.clear(); release(clock); check(order.size() == 3 && order[1] == "ours let go", "the first map closes: its field goes");
    minutes_later(47); update(map_view); check(marks == 2, "nothing is asked for it any more"); update(other_view); check(marks == 3, "the second one goes on"); release(clock2);
    check(fields.empty(), "every field was let go");
    // A new clock in the same screen without a release of the old one
    fresh(0x8646B488, "21:40"); draw(clock, &at<Value>(clock, 0xC8), &flags); build(clock2, root, 0x8646B488, "21:40"); draw(clock2, &at<Value>(clock2, 0xC8), &flags);
    check(drawn.size() == 2 && fields.size() == 1, "another clock in the same screen: takes the place of the first"); release(clock2); check(fields.empty(), "and lets go of its field");
    // Two screens at once on two threads, each opening, renewing and closing its map
    static std::atomic<int> missing; const int before = made;
    const auto busy = [&](uint8_t* view, uint8_t* clock) {
        for (int i = 0; i < 20000; ++i) {
            uint32_t f = ~0u; build(clock, view + 0x18, 0x8646B488, "21:40"); draw(clock, &at<Value>(clock, 0xC8), &f); missing += drawn.size() != 2;
            update(view); release(clock); missing += !fields.empty();
        } };
    { std::thread a(busy, map_view, clock), b(busy, other_view, clock2); a.join(); b.join(); }
    check(made == before + 40000 && !missing && !trespasses, "two screens at once, 20000 times each: every clock has its own field and lets go of it");
    check(!wrong_kind, "always asks for the title's kind of text, visible");
    fresh(0x8646B488, "21:40"); draw(clock, &at<Value>(clock, 0xC8), &flags); const int last = made;
    stop(&h); fresh(0x8646B488, "21:40"); draw(clock, &at<Value>(clock, 0xC8), &flags); check(drawn.size() == 1, "stopped: only the title's clock");
    order.clear(); check(init(&h, &info) == VISE_OK, "started again"); draw(clock, &at<Value>(clock, 0xC8), &flags);
    check(made == last + 1 && order.empty(), "a new field, the old one is not touched");
    release(clock); stop(&h); title[0x100BF10 + 7] ^= 1; check(init(&h, &info) == VISE_OK, "started with the title's way to write a time changed");
    fresh(0x8646B488, "6:35 am"); draw(clock, &at<Value>(clock, 0xC8), &flags);
    check(drawn.size() == 2 && (drawn[1].text == now_text(false)), "it is not called: 24 hours");
    printf(failed ? "%d FAILED\n" : "all good\n", failed);
    return failed != 0;
}
