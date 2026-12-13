// In-process LLD 21 entry for the PS5 build app. Everything else in this
// object (all of LLVM 21) is made local after a partial link, so it cannot
// clash with the LLVM 18 that clang uses.
#include "lld/Common/Driver.h"
#include "llvm/Support/raw_ostream.h"
#include <string>
#include <vector>
#include <cstring>

LLD_HAS_DRIVER(elf)

extern "C" int ps5_lld_link(int argc, const char** argv, char* errbuf, unsigned long errcap) {
  std::string out, err;
  llvm::raw_string_ostream so(out), se(err);
  std::vector<const char*> args(argv, argv + argc);
  lld::Result r = lld::lldMain(args, so, se, {{lld::Gnu, &lld::elf::link}});
  so.flush(); se.flush();
  if (errbuf && errcap) {
    std::string all = err + out;
    size_t n = all.size() < errcap - 1 ? all.size() : errcap - 1;
    std::memcpy(errbuf, all.data(), n); errbuf[n] = 0;
  }
  return r.retCode;
}
