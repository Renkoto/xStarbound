#include "StarSignalHandler.hpp"

#include "StarLogging.hpp"

#include <signal.h>
#include <dlfcn.h>
#include <cstdint>

namespace Star {

struct SignalHandlerImpl {
  bool handlingFatal;
  bool handlingInterrupt;
  bool interrupted;

  SignalHandlerImpl() : handlingFatal(false), handlingInterrupt(false), interrupted(false) {}

  ~SignalHandlerImpl() {
    setHandleFatal(false);
    setHandleInterrupt(false);
  }

  void setHandleFatal(bool b) {
    handlingFatal = b;
    if (handlingFatal) {
      // SA_SIGINFO gives the address of the faulting instruction, which the plain backtrace loses.
      struct sigaction action = {};
      action.sa_sigaction = handleFatal;
      action.sa_flags = SA_SIGINFO;
      sigemptyset(&action.sa_mask);
      sigaction(SIGSEGV, &action, nullptr);
      sigaction(SIGILL, &action, nullptr);
      sigaction(SIGFPE, &action, nullptr);
      sigaction(SIGBUS, &action, nullptr);
    } else {
      signal(SIGSEGV, SIG_DFL);
      signal(SIGILL, SIG_DFL);
      signal(SIGFPE, SIG_DFL);
      signal(SIGBUS, SIG_DFL);
    }
  }

  void setHandleInterrupt(bool b) {
    handlingInterrupt = b;
    if (handlingInterrupt)
      signal(SIGINT, handleInterrupt);
    else
      signal(SIGINT, SIG_DFL);
  }

  static void handleFatal(int signum, siginfo_t* info, void*) {
    // For SIGILL and SIGFPE si_addr is the faulting instruction; for SIGSEGV and SIGBUS it is the accessed address.
    void* faultAddress = info ? info->si_addr : nullptr;
    if (faultAddress) {
      Dl_info dl = {};
      if (signum == SIGILL && dladdr(faultAddress, &dl) && dl.dli_fbase) {
        Logger::error("Fault at {} in {} (module offset {:#x}), nearest symbol {} + {:#x}",
            faultAddress, dl.dli_fname ? dl.dli_fname : "?", (unsigned long long)((uintptr_t)faultAddress - (uintptr_t)dl.dli_fbase),
            dl.dli_sname ? dl.dli_sname : "?", dl.dli_saddr ? (unsigned long long)((uintptr_t)faultAddress - (uintptr_t)dl.dli_saddr) : 0ull);
      } else {
        Logger::error("Fault address {}", faultAddress);
      }
    }
    if (signum == SIGSEGV)
      fatalError("Segfault Encountered!", true);
    else if (signum == SIGILL)
      fatalError("Illegal Instruction Encountered!", true);
    else if (signum == SIGFPE)
      fatalError("Floating Point Exception Encountered!", true);
    else if (signum == SIGBUS)
      fatalError("Bus Error Encountered!", true);
  }

  static void handleInterrupt(int) {
    if (SignalHandler::s_singleton)
      SignalHandler::s_singleton->interrupted = true;
  }
};

SignalHandlerImplUPtr SignalHandler::s_singleton;

SignalHandler::SignalHandler() {
  if (s_singleton)
    throw StarException("Singleton SignalHandler has been constructed twice!");

  s_singleton = make_unique<SignalHandlerImpl>();
}

SignalHandler::~SignalHandler() {
  s_singleton.reset();
}

void SignalHandler::setHandleFatal(bool handleFatal) {
  s_singleton->setHandleFatal(handleFatal);
}

bool SignalHandler::handlingFatal() const {
  return s_singleton->handlingFatal;
}

void SignalHandler::setHandleInterrupt(bool handleInterrupt) {
  s_singleton->setHandleInterrupt(handleInterrupt);
}

bool SignalHandler::handlingInterrupt() const {
  return s_singleton->handlingInterrupt;
}

bool SignalHandler::interruptCaught() const {
  return s_singleton->interrupted;
}

}
