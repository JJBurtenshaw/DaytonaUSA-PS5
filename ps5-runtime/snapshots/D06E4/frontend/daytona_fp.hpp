#pragma once
#include <cstdint>
namespace fp_probe {
struct State { unsigned mxcsr, x87; };
struct Stats { State before{}, after{}, worker{}; std::uint64_t elapsed_ms=0, worst_us=0; unsigned virtual_ticks=0, live_ticks=0; };
extern Stats stats;
State read_state();
void normalize();
struct Test { const char* name; bool (*run)(); };
extern const Test tests[8];
}
