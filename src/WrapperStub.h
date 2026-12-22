// AetherVM - Lift. Instrument. Emulate. Recover.
// Copyright (c) 2026 Jesse Liu <neoliu2011@gmail.com>
// SPDX-License-Identifier: Apache License, Version 2.0
// See LICENSE file in the root directory for full license text.

#pragma once

#include <Common.h>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace aether {

struct BinaryEngineImpl;

// Each engine owns its registrations in the process-wide native stub pool.
class WrapperStubs {
public:
  explicit WrapperStubs(BinaryEngineImpl &owner) : owner(owner) {}
  const void *get(uint64_t entry);
  void enable();
  void close();

private:
  friend class WrapperCall;
  BinaryEngineImpl &owner;
  std::unordered_map<uint64_t, size_t> indices;
  std::condition_variable idle;
  size_t active = 0;
  enum class State { Loading, Enabled, Closing };
  State state = State::Loading;
};

// A successful lookup pins the engine and its guest mappings until return.
class WrapperCall {
public:
  explicit WrapperCall(uintptr_t stub);
  ~WrapperCall();
  WrapperCall(const WrapperCall &) = delete;
  WrapperCall &operator=(const WrapperCall &) = delete;

  explicit operator bool() const { return stubs != nullptr; }
  BinaryEngineImpl &owner() const { return stubs->owner; }
  uint64_t entry() const { return address; }

private:
  WrapperStubs *stubs = nullptr;
  uint64_t address = 0;
};

} // namespace aether
