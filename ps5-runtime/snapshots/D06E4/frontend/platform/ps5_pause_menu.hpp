#pragma once
namespace ps5::menu {
enum class Key { up, down, accept, cancel };
enum class Action { none, resume, restart, diagnostics, exit, settings };
class PauseMenu {
    unsigned selected_=0;
    bool open_=false, confirm_=false;
public:
    static constexpr unsigned count=5;
    bool open() const { return open_; }
    bool confirming() const { return confirm_; }
    unsigned selected() const { return selected_; }
    void enter() { open_=true; confirm_=false; selected_=0; }
    void close() { open_=false; confirm_=false; }
    Action key(Key k) {
        if (!open_) return Action::none;
        if (confirm_) {
            if(k==Key::cancel) confirm_=false;
            else if(k==Key::accept) { close(); return Action::exit; }
            return Action::none;
        }
        if(k==Key::cancel) { close(); return Action::resume; }
        if(k==Key::up) selected_=(selected_+count-1)%count;
        if(k==Key::down) selected_=(selected_+1)%count;
        if(k==Key::accept) {
            if(selected_==4) { confirm_=true; return Action::none; }
            const Action a=selected_==0?Action::resume:selected_==1?Action::settings:selected_==2?Action::restart:Action::diagnostics;
            if(a!=Action::settings) close();
            return a;
        }
        return Action::none;
    }
};
}
