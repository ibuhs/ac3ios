// Assassin's Creed III, scimitar_final.xex (disc 1). Hooks into the translated code, added as the
// port needs them.
#include "ac3_pch.h"

#include <array>
#include <atomic>
#include <chrono>
#include <mutex>

#include <rex/logging/log_category.h>

namespace {

// sub_8245BE08 switches a state machine: r3 is the object, +96 its state, +100 the state before,
// +132 the state asked for (9: none). It calls the leave function of the current state from the
// table at 0x83E9E12C, then the enter function of the new one from the table at 0x83E9E0EC.
// Callers such as sub_82627020 ask for a state and switch on the job threads without a lock. On
// the Duo two job threads switched the same object at once as the opening movies handed over to
// play: one stored the "none" value 9 as the state, and the next switch called "leave state 9",
// past the end of the table (a call to 0x591567F2 on two threads in the same millisecond). The
// switch now runs under a lock for its object, and a state out of range is logged and not called
// through.
constexpr u32 kNoState = 9;
constexpr u32 kEnterTable = 0x83E9E0EC;

std::array<std::recursive_timed_mutex, 1024> g_state_locks;
std::atomic<u32> g_state_waits{0};
std::atomic<u32> g_state_bad{0};

std::recursive_timed_mutex& StateLock(u32 object) { return g_state_locks[(object >> 4) & 1023]; }

}  // namespace

REX_EXTERN(__imp__sub_8245BE08);
REX_HOOK_RAW(sub_8245BE08) {
  const u32 object = ctx.r3.u32;
  std::recursive_timed_mutex& lock = StateLock(object);
  bool locked = lock.try_lock();
  if (!locked) {
    // Another thread is switching this object (or one sharing its lock). A wait that does not end
    // goes on without the lock rather than hang the game.
    locked = lock.try_lock_for(std::chrono::milliseconds(100));
    const u32 waits = ++g_state_waits;
    if (waits <= 20 || waits % 1000 == 0) {
      REXLOG_INFO("State switch: object {:08X} was being switched by another thread ({} times){}",
                  object, waits, locked ? "" : ", went on without the lock after 100 ms");
    }
  }

  const u32 next = REX_LOAD_U32(object + 132);
  const u32 current = REX_LOAD_U32(object + 96);
  if (next != kNoState && (next > kNoState || current >= kNoState)) {
    const u32 bad = ++g_state_bad;
    if (bad <= 20 || bad % 1000 == 0) {
      REXLOG_WARN("State switch: object {:08X} in state {} asked for {}: out of range ({} times)",
                  object, current, next, bad);
    }
    REX_STORE_U32(object + 132, kNoState);
    if (next < kNoState) {
      // No state to leave: enter the one asked for, as the original does after leaving.
      REX_STORE_U32(object + 96, next);
      REX_STORE_U32(object + 100, current);
      ctx.r3.u64 = object;
      ctx.lr = 0x8245BE7C;
      REX_CALL_INDIRECT_FUNC(REX_LOAD_U32(kEnterTable + next * 4));
    }
  } else {
    __imp__sub_8245BE08(ctx, base);
  }
  if (locked) {
    lock.unlock();
  }
}
