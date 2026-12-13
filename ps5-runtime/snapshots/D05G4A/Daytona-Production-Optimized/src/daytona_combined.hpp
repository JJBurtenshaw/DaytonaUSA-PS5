#pragma once
namespace combined {
struct Guard { int& order; int digit; ~Guard(){order=order*10+digit;} };
[[noreturn]] void raise(int& order);
struct Test { const char* name; bool (*run)(); };
extern const Test tests[8];
}
