// Loads the built library as PengVIn does, with a fake title whose functions only note what they were given.
#include <windows.h>
#include "vise.h"
#include <dlfcn.h>
#include <map>
#include <string>
#include <vector>
#include <sys/mman.h>
static int failed = 0;
static void check(bool good, const char* what) { printf("%s  %s\n", good ? "ok  " : "FAIL", what); failed += !good; }
static uint8_t* title;
static std::map<uint64_t, void*> detours;
static std::string logs, event_text;
struct Value { uint64_t type, object; };
struct Drawn { uint64_t object; std::string text; float x, y, w, h; uint32_t flags; };
static std::vector<Drawn> drawn;
static std::vector<std::string> order;
static int made, marks; static std::string set_text; static bool refuse;
template <class T> static T& at(uint8_t* w, size_t o) { return *reinterpret_cast<T*>(w + o); }
static TITLE_CALL void g_draw(uint8_t* w, Value* v, uint32_t* f)
{
    drawn.push_back({v->object, v->object == 100 ? at<const char*>(w, 0x190) : set_text, at<float>(w, 0x120), at<float>(w, 0x124), at<float>(w, 0x118), at<float>(w, 0x11C), at<uint32_t>(w, 0x14C)});
    at<uint32_t>(w, 0x14C) = 0; *f = 0;
}
static TITLE_CALL void g_release(uint8_t* w) { order.push_back("title releases"); at<Value>(w, 0xC8).object = 0; }
static TITLE_CALL uint64_t g_update(uint8_t*, float s, uint32_t a, uint8_t b) { return s == .5f && a == 3 && b == 1 ? 77 : 0; }
static TITLE_CALL uint8_t f_valid(const Value* v) { return v->object != 0; }
static TITLE_CALL Value* f_construct(Value* v) { *v = {1, 0}; return v; }
static TITLE_CALL void f_let_go(Value* v) { if (v->object) order.push_back("ours let go"); v->object = 0; }
static TITLE_CALL void f_show(Value*, uint8_t on) { order.push_back(on ? "shown" : "hidden"); }
static TITLE_CALL uint8_t* f_parent(uint8_t* w) { return w; }
static TITLE_CALL uint8_t f_make(Value*, Value* out, uint32_t kind, const char*, uint32_t flags)
{
    if (refuse) return 0;
    check(kind == 5 && flags == 2, "asks for the title's kind of text, visible");
    out->object = 200 + made++; return 1;
}
static TITLE_CALL void f_text(uint8_t* w, void*, float* size) { set_text = at<const char*>(w, 0x1B0); size[0] = 20.f * set_text.size(); size[1] = 72; }
static TITLE_CALL void f_mark(uint8_t*, uint32_t f) { marks += f == 0x600; }
static void jump(size_t rva, void* to) { uint8_t* p = title + rva; p[0] = 0x48; p[1] = 0xB8; memcpy(p + 2, &to, 8); p[10] = 0xFF; p[11] = 0xE0; }
static std::string now_text(bool half) { time_t t = time(nullptr); char b[16]; strftime(b, sizeof b, half ? "%I:%M %p" : "%H:%M", localtime(&t)); std::string s = b;
    if (half) { if (s[0] == '0') s.erase(0, 1); for (char& c : s) c = tolower(c); } return s; }

int main(int, char** v)
{
    title = static_cast<uint8_t*>(mmap(nullptr, 0xB000000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0));
    const auto bytes = [](size_t a, std::initializer_list<int> b) { for (int one : b) title[a++] = static_cast<uint8_t>(one); };
    bytes(0x1727B20, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x80, 0xB9, 0xDF, 1, 0, 0, 0, 0x8B, 0x81, 0x4C, 1, 0, 0});
    bytes(0x19E9E60, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xCE, 0xE8, 0xC1, 0xEA, 0xF4, 0xFE});
    bytes(0x530D380, {0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x38, 0xC5, 0xF8, 0x29, 0x74, 0x24, 0x20, 0x44, 0x89, 0xC3});
    jump(0x530D6F0, (void*)f_valid); jump(0x52FCF0, (void*)f_construct); jump(0x52F3130, (void*)f_let_go); jump(0x5915B0, (void*)f_show);
    jump(0x59D8F0, (void*)f_parent); jump(0xD1A020, (void*)f_make); jump(0x7BED20, (void*)f_text); jump(0x76C100, (void*)f_mark);
    static pengvin_host_api_t host{};
    host.abi_version = PENGVIN_MOD_ABI_VERSION; host.size = sizeof host;
    host.log = [](uintptr_t, pengvin_log_level_t, pengvin_utf8_t) {};
    host.events.subscribe = [](uintptr_t, pengvin_utf8_t, pengvin_event_fn, uintptr_t) -> uint64_t { return 5; };
    host.events.unsubscribe = [](uintptr_t, uint64_t) { return true; };
    host.events.emit = [](uintptr_t, pengvin_utf8_t, pengvin_utf8_t p, uint32_t) { event_text.assign((const char*)p.data, p.len); return true; };
    static int wrong_build;
    vise_host_api_v1 h{};
    h.size = sizeof h; h.abi_major = VISE_ABI_MAJOR; h.abi_minor = VISE_ABI_MINOR;
    h.log = [](void*, vise_log_level_t, vise_str_view_t m) { logs.append(m.data, m.len); logs += '\n'; printf("      log: %.*s\n", (int)m.len, m.data); };
    h.target_image = [](void*, vise_target_image_info_v1* o) { o->base_address = (uint64_t)title; o->coff_timestamp = wrong_build ? 1 : 0x6AF783D4; return VISE_OK; };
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
    check(init(&h, &info) == VISE_OK && detours.size() == 3, "VISE starts it, three hooks");
    auto* const draw = (TITLE_CALL void (*)(uint8_t*, Value*, uint32_t*))detours[0x1727B20];
    auto* const release = (TITLE_CALL void (*)(uint8_t*))detours[0x19E9E60];
    auto* const update = (TITLE_CALL uint64_t (*)(uint8_t*, float, uint32_t, uint8_t))detours[0x530D380];

    alignas(16) static uint8_t root[0x200], clock[0x200], saved[0x200];
    at<float>(root, 0x118) = 5160; at<float>(root, 0x11C) = 2160; at<Value>(root, 0xC8) = {1, 50};
    const auto fresh = [&](uint32_t screen, const char* text) {
        memset(clock, 0, sizeof clock);
        at<uint64_t>(clock, 0) = (uint64_t)title + 0x61A2C90; at<uint8_t*>(clock, 0x70) = root; at<uint32_t>(clock, 0x80) = screen; at<Value>(clock, 0xC8) = {1, 100};
        at<float>(clock, 0x118) = 134; at<float>(clock, 0x11C) = 72.65f; at<float>(clock, 0x120) = 64; at<float>(clock, 0x124) = 64;
        at<uint32_t>(clock, 0x134) = 0x35147FA6; at<uint32_t>(clock, 0x14C) = 0xFFFFFFFF; at<uint64_t>(clock, 0x168) = 9; at<const char*>(clock, 0x190) = text; drawn.clear(); order.clear(); };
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
    check(update(root, .5f, 3, 1) == 77 && marks == 0, "same minute: nothing asked; arguments and result pass through");
    fresh(0x8646B488, "6:35 am"); want = now_text(true); flags = 6; at<uint32_t>(clock, 0x14C) = 6; draw(clock, &at<Value>(clock, 0xC8), &flags);
    check(drawn[1].text == want || drawn[1].text == now_text(true), "the computer's time, 12 hours, as the title writes it"); printf("      %s\n", drawn[1].text.c_str());
    check(made == 1 && (drawn[1].flags & 0x64F) == 0x64F, "the same field is used again");
    setenv("TZ", "UTC-5:07", 1); tzset(); update(root, .5f, 3, 1); update(root, .5f, 3, 1);
    check(marks == 1, "another minute: asks once");
    release(root); check(order.size() == 1, "another widget's release passes through"); order.clear(); at<Value>(root, 0xC8) = {1, 50}; release(clock);
    check(order.size() == 3 && order[1] == "ours let go" && order[2] == "title releases", "map closes: ours goes first");
    setenv("TZ", "UTC-2:03", 1); tzset(); update(root, .5f, 3, 1); check(marks == 1, "map closed: nothing is touched");
    fresh(0x8646B488, "21:40"); refuse = true; flags = ~0u; draw(clock, &at<Value>(clock, 0xC8), &flags);
    check(drawn.size() == 1 && logs.find("did not make") == std::string::npos, "the title makes no field: its own clock still works"); refuse = false;
    fresh(0x8646B488, "21:40"); draw(clock, &at<Value>(clock, 0xC8), &flags); check(made == 2 && drawn.size() == 2, "map opened again: a new field");
    stop(&h); fresh(0x8646B488, "21:40"); draw(clock, &at<Value>(clock, 0xC8), &flags); check(drawn.size() == 1, "stopped: only the title's clock");
    order.clear(); check(init(&h, &info) == VISE_OK, "started again"); draw(clock, &at<Value>(clock, 0xC8), &flags);
    check(made == 3 && order.empty(), "a new field, the old one is not touched");
    printf(failed ? "%d FAILED\n" : "all good\n", failed);
    return failed != 0;
}
