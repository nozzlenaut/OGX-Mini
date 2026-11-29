#pragma once
#include <cstdint>

namespace hybrid_oled {
// USB output IDs are defined in DeviceDriverTypes.h; this pure logic can be
// tested with a regular desktop compiler and uses no hardware APIs.
struct Mode { uint8_t id; const char* name; };
static constexpr Mode MODES[] = {
    {1,"XBOX OG"}, {4,"XINPUT 360"}, {5,"PS3"},
    {15,"PS4"}, {8,"SWITCH"}, {9,"WII U"},
    {6,"DINPUT"}, {7,"PS CLASSIC"}, {16,"STEAM"}
};
static constexpr unsigned MODE_COUNT = sizeof(MODES)/sizeof(MODES[0]);
enum class Page : uint8_t { Main, Output };
enum class Action : uint8_t { None, Save, RestartBluetooth, WebApp };

class MenuLogic {
public:
    void begin(uint8_t saved) {
        saved_ = saved; cursor_=0; page_=Page::Main; mode_=0;
        for(unsigned i=0;i<MODE_COUNT;++i)
            if(MODES[i].id == saved_) { mode_=i; break; }
    }
    Page page() const { return page_; }
    unsigned choice() const { return cursor_; }
    uint8_t output() const { return MODES[mode_].id; }
    const char* output_name() const { return MODES[mode_].name; }
    bool changed() const { return output()!=saved_; }
    void next() {
        if(page_==Page::Output) mode_=(mode_+1)%MODE_COUNT;
        else cursor_=(cursor_+1)%4;
    }
    Action select() {
        if(page_==Page::Output) { page_=Page::Main; return Action::None; }
        switch(cursor_) {
            case 0: page_=Page::Output; return Action::None;
            case 1: return Action::Save;
            case 2: return Action::RestartBluetooth;
            default: return Action::WebApp;
        }
    }
private:
    uint8_t saved_=1;
    unsigned cursor_=0,mode_=0;
    Page page_=Page::Main;
};
} // namespace hybrid_oled
