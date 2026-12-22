// AetherVM - Lift. Instrument. Emulate. Recover.
// Copyright (c) 2026 Jesse Liu <neoliu2011@gmail.com>
// SPDX-License-Identifier: Apache License, Version 2.0
// See LICENSE file in the root directory for full license text.

#include "WrapperStub.h"
#include "Orchestrator.h"

#include <array>
#include <mutex>

namespace aether {

#if AETHER_ARCH_ARM64
#define AETHER_STUB "adr x16, .\nb " HOST_CALL_PREFIX "wrapper_entry\n"
#else
#define AETHER_STUB "lea (%rip), %r11\njmp " HOST_CALL_PREFIX "wrapper_entry\n"
#endif

#include <generated/WrapperEntryStub.cpp>

namespace {
// Match tool/wrapper_entry_generator.cc and the native instruction pairs above.
constexpr size_t kMaxStubs = 100000;
#if AETHER_ARCH_ARM64
constexpr size_t kStride = 8;
#else
constexpr size_t kStride = 12;
#endif

struct WrapperTarget {
  WrapperStubs *stubs = nullptr;
  uint64_t entry = 0;
};

struct StubPool {
  std::mutex mutex;
  std::array<WrapperTarget, kMaxStubs> targets{};
  size_t next = 0;
};

StubPool pool;

uintptr_t stubBase() {
  return reinterpret_cast<uintptr_t>(&wrapper_entry_stub);
}
} // namespace

const void *WrapperStubs::get(uint64_t entry) {
  std::lock_guard lock(pool.mutex);
  if (state == State::Closing)
    return nullptr;
  auto found = indices.find(entry);
  if (found == indices.end()) {
    // Rotate through the pool rather than immediately recycling a retired stub.
    const auto start = pool.next;
    while (pool.targets[pool.next].stubs) {
      pool.next = (pool.next + 1) % kMaxStubs;
      if (pool.next == start)
        return nullptr;
    }
    found = indices.emplace(entry, pool.next).first;
    pool.targets[pool.next] = {this, entry};
    pool.next = (pool.next + 1) % kMaxStubs;
  }
  return reinterpret_cast<const void *>(stubBase() + found->second * kStride);
}

void WrapperStubs::enable() {
  std::lock_guard lock(pool.mutex);
  state = State::Enabled;
}

void WrapperStubs::close() {
  std::unique_lock lock(pool.mutex);
  state = State::Closing;
  idle.wait(lock, [this] { return active == 0; });
  for (auto &[entry, index] : indices)
    pool.targets[index] = {};
  indices.clear();
  state = State::Loading;
}

WrapperCall::WrapperCall(uintptr_t stub) {
  const auto offset = stub - stubBase();
  if (offset >= kMaxStubs * kStride || offset % kStride)
    return;

  // Lookup and admission must be atomic with respect to close(). Never hold
  // the pool mutex while executing guest code (which can reenter a stub).
  std::lock_guard lock(pool.mutex);
  const auto &target = pool.targets[offset / kStride];
  if (!target.stubs || target.stubs->state != WrapperStubs::State::Enabled)
    return;
  stubs = target.stubs;
  address = target.entry;
  ++stubs->active;
}

WrapperCall::~WrapperCall() {
  if (!stubs)
    return;
  std::lock_guard lock(pool.mutex);
  if (--stubs->active == 0 && stubs->state == WrapperStubs::State::Closing)
    stubs->idle.notify_all();
}

} // namespace aether
