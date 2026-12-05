#include <lwip/tcpip.h>

extern "C" void __real_dns_clear_cache();

extern "C" void __wrap_dns_clear_cache() {
  // Arduino NetworkManager clears this cache from its calling task.
  // Pending DNS callbacks can call lwIP functions that require the core lock.
  LOCK_TCPIP_CORE();
  __real_dns_clear_cache();
  UNLOCK_TCPIP_CORE();
}
