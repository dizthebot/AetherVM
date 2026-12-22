// AetherVM - Lift. Instrument. Emulate. Recover.
// Copyright (c) 2026 Jesse Liu <neoliu2011@gmail.com>
// SPDX-License-Identifier: Apache License, Version 2.0
// See LICENSE file in the root directory for full license text.

#pragma once

#include "Handler.h"
#include "IMetaData.h"
#include "OpcodeEngine.h"

#include <llvm/MC/MCInst.h>

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace aether {

struct RuntimeMetaData {
  std::string path; // path to the original binary

  const IMetaData *metadata; // pointer to the read-only mapped metadata
  size_t mdsize;             // size of the metadata binary

  const IMetaData::InsnMeta *insns; // pointer to the instruction metadata array

  // for OHT_Remill instruction type
  const Handler *remillhandlers;

  // for OHT_MCInst instruction type
  std::vector<llvm::MCInst> mcinsts;

  // for OHT_Prebuilt* instruction type for iOS
  std::vector<OpcodeHandler<uint32_t>> prebuiltinsts;

  // the next instruction index cache for each instruction
  mutable std::vector<uint32_t> nexticache;

  uint64_t rtbase, rtend; // runtime memory range of the original binary
  uint64_t rttextend;     // the end of the text segment in the runtime memory

  // the wrapped function addresses passed to the system runtime
  // <vm, wrapped host>
  std::map<uint64_t, uint64_t> wrapfns;

  RuntimeMetaData(const RuntimeMetaData &) = delete;
  RuntimeMetaData &operator=(const RuntimeMetaData &) = delete;
  RuntimeMetaData(std::string_view path, std::string_view aevmpath,
                  uint64_t rtbase, uint64_t rtend);
  ~RuntimeMetaData();

  const IMetaData::InsnMeta *find(uint64_t addr) const;

  bool contain(uint64_t addr) const { return addr >= rtbase && addr < rtend; }
  bool containText(uint64_t addr) const {
    return addr >= rtbase && addr < rttextend;
  }
};

struct InterpMetaData {
  // Keep each mapping at a stable address as new modules are registered.
  std::map<uint64_t, RuntimeMetaData> runtimes;
  std::string_view cacheRoot;

  std::string add(std::string_view path, uint64_t rtbase, uint64_t rtend);
  bool registerWrappers(class WrapperStubs &wrappers);
  void reset();

  const RuntimeMetaData *find(uint64_t addr,
                              const IMetaData::InsnMeta **insn = nullptr) const;

  int main(uint64_t entry, int argc, const char *argv[]);
  void executeWrapper(uint64_t entry, uintptr_t origsp);

private:
  void vmEntry(const RuntimeMetaData *rt, const IMetaData::InsnMeta *insn);
  void interpRemill(const IMetaData::Handler *handler,
                    const IMetaData::Operand *operands,
                    const IMetaData::Expression *expressions);
  uint64_t callHost(const RuntimeMetaData *rt, uint64_t pc);
};

} // namespace aether
