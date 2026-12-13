#pragma once
#include "ps5_rumble_policy.hpp"
#include "ps5_controller_manager.hpp"
namespace ps5::input {
class RumbleBank {
    struct Slot { RumblePolicy policy; int32_t id=-1; bool failed=false; };
    std::array<Slot,Slots::capacity> slots_{};
    static SDL_GameController* attached(ControllerManager& c,unsigned i) {
        auto* p=c.handle(i); return p&&SDL_GameControllerGetAttached(p)?p:nullptr;
    }
    void sync(ControllerManager& c,unsigned i) {
        const auto id=attached(c,i)?c.state(i).id:-1;
        if(slots_[i].id!=id) { slots_[i]=Slot{}; slots_[i].id=id; }
    }
public:
    bool supported(ControllerManager& c,unsigned i) {
        if(i>=slots_.size()) return false;
        sync(c,i); auto* p=attached(c,i);
        return p&&!slots_[i].failed&&SDL_GameControllerHasRumble(p)==SDL_TRUE;
    }
    bool running(unsigned i) const { return i<slots_.size()&&slots_[i].policy.active; }
    void stop(ControllerManager& c,unsigned i) {
        if(i>=slots_.size()) return;
        sync(c,i); auto& s=slots_[i]; auto* p=attached(c,i);
        if(p&&s.policy.active&&SDL_GameControllerRumble(p,0,0,0)!=0) s.failed=true;
        s.policy.stop();
    }
    void stop_all(ControllerManager& c) { for(unsigned i=0;i<slots_.size();++i) stop(c,i); }
    void start(ControllerManager& c,unsigned i,int low,int high,uint32_t ms,bool sustained=false) {
        if(i>=slots_.size()) return;
        stop(c,i); if(!supported(c,i)) return;
        slots_[i].policy.start(low,high,SDL_GetTicks64(),ms,sustained);
    }
    void service(ControllerManager& c) {
        const auto now=SDL_GetTicks64();
        for(unsigned i=0;i<slots_.size();++i) {
            sync(c,i); auto& s=slots_[i]; auto& r=s.policy;
            if(r.expired(now)) { stop(c,i); continue; }
            if(!r.due(now)) continue;
            auto* p=attached(c,i);
            if(!p || SDL_GameControllerRumble(p,r.low,r.high,r.request_ms(now))!=0) { s.failed=true; r.stop(); }
            else r.mark(now);
        }
    }
};
}
