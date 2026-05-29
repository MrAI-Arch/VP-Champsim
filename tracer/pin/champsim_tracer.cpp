/*
 *    Copyright 2023 The ChampSim Contributors
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/*! @file
 *  This is an example of the PIN tool that demonstrates some basic PIN APIs
 *  and could serve as the starting point for developing your first PIN tool
 */

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdlib.h>
#include <string>

#include "../../inc/trace_instruction.h"
#include "pin.H"

#if defined(PINPLAY)
#include "sde-init.H"
#include "sde-pinplay-supp.H"
#endif

using trace_instr_format_t = vp_input_instr;

#if defined(PINPLAY)
#define CHAMPSIM_OUTPUT_KNOB "champsim-out"
#define CHAMPSIM_SKIP_KNOB "champsim-skip"
#define CHAMPSIM_TRACE_KNOB "champsim-trace"
#else
#define CHAMPSIM_OUTPUT_KNOB "o"
#define CHAMPSIM_SKIP_KNOB "s"
#define CHAMPSIM_TRACE_KNOB "t"
#endif

/* ================================================================== */
// Global variables
/* ================================================================== */

UINT64 instrCount = 0;
UINT64 writtenInstrCount = 0;
BOOL traceCurrentInstruction = false;

std::ofstream outfile;

trace_instr_format_t curr_instr;

/* ===================================================================== */
// Command line switches
/* ===================================================================== */
KNOB<std::string> KnobOutputFile(KNOB_MODE_WRITEONCE, "pintool", CHAMPSIM_OUTPUT_KNOB, "champsim.trace", "specify file name for Champsim tracer output");

KNOB<UINT64> KnobSkipInstructions(KNOB_MODE_WRITEONCE, "pintool", CHAMPSIM_SKIP_KNOB, "0", "How many instructions to skip before tracing begins");

KNOB<UINT64> KnobTraceInstructions(KNOB_MODE_WRITEONCE, "pintool", CHAMPSIM_TRACE_KNOB, "1000000", "How many instructions to trace");

KNOB<BOOL> KnobCopyLoadValues(KNOB_MODE_WRITEONCE, "pintool", "champsim-copy-load-values", "1", "Copy load bytes into the VP trace");

/* ===================================================================== */
// Utilities
/* ===================================================================== */

/*!
 *  Print out help message.
 */
INT32 Usage()
{
  std::cerr << "This tool creates a register and memory access trace" << std::endl
            << "Specify the output trace file with -" << CHAMPSIM_OUTPUT_KNOB << std::endl
            << "Specify the number of instructions to skip before tracing with -" << CHAMPSIM_SKIP_KNOB << std::endl
            << "Specify the number of instructions to trace with -" << CHAMPSIM_TRACE_KNOB << std::endl
            << std::endl;

  std::cerr << KNOB_BASE::StringKnobSummary() << std::endl;

  return -1;
}

/* ===================================================================== */
// Analysis routines
/* ===================================================================== */

void ResetCurrentInstruction(ADDRINT ip, UINT32 instr_type)
{
  curr_instr = {};
  curr_instr.ip = static_cast<unsigned long long>(ip);
  curr_instr.instr_type = static_cast<unsigned char>(instr_type);

  ++instrCount;
  traceCurrentInstruction =
      (instrCount > KnobSkipInstructions.Value()) && (instrCount <= (KnobTraceInstructions.Value() + KnobSkipInstructions.Value()));
}

BOOL ShouldWrite()
{
  return traceCurrentInstruction;
}

void WriteCurrentInstruction()
{
  typename decltype(outfile)::char_type buf[sizeof(trace_instr_format_t)];
  std::memcpy(buf, &curr_instr, sizeof(trace_instr_format_t));
  outfile.write(buf, sizeof(trace_instr_format_t));
  ++writtenInstrCount;
}

void BranchOrNot(UINT32 taken)
{
  curr_instr.is_branch = 1;
  curr_instr.branch_taken = static_cast<unsigned char>(taken != 0);
}

template <typename T>
void WriteToSet(T* begin, T* end, UINT32 r)
{
  if (r == 0)
    return;

  auto set_end = std::find(begin, end, 0);
  auto found_reg = std::find(begin, set_end, static_cast<T>(r)); // check to see if this register is already in the list
  if (found_reg == set_end && set_end != end)
    *set_end = static_cast<T>(r);
}

void RecordLoad(UINT32 slot, ADDRINT addr, UINT32 size)
{
  if (slot >= NUM_INSTR_SOURCES)
    return;

  curr_instr.num_loads = std::max<unsigned char>(curr_instr.num_loads, static_cast<unsigned char>(slot + 1));
  curr_instr.source_memory[slot] = static_cast<unsigned long long>(addr);
  curr_instr.load_size[slot] = static_cast<unsigned short>(std::min<UINT32>(size, std::numeric_limits<unsigned short>::max()));

  if (!traceCurrentInstruction || !KnobCopyLoadValues.Value())
    return;

  auto bytes_to_copy = std::min<UINT32>(size, MAX_INSTR_LOAD_VALUE_BYTES);
  auto bytes_copied = PIN_SafeCopy(curr_instr.load_value_bytes[slot], reinterpret_cast<const VOID*>(addr), bytes_to_copy);
  curr_instr.load_value_copied[slot] = static_cast<unsigned short>(std::min<std::size_t>(bytes_copied, std::numeric_limits<unsigned short>::max()));

  unsigned long long value = 0;
  std::memcpy(&value, curr_instr.load_value_bytes[slot], std::min<std::size_t>(bytes_copied, sizeof(value)));
  curr_instr.load_value_le[slot] = value;
}

void RecordStore(UINT32 slot, ADDRINT addr, UINT32 size)
{
  if (slot >= NUM_INSTR_DESTINATIONS)
    return;

  curr_instr.num_stores = std::max<unsigned char>(curr_instr.num_stores, static_cast<unsigned char>(slot + 1));
  curr_instr.destination_memory[slot] = static_cast<unsigned long long>(addr);
  curr_instr.store_size[slot] = static_cast<unsigned short>(std::min<UINT32>(size, std::numeric_limits<unsigned short>::max()));
}

/* ===================================================================== */
// Instrumentation callbacks
/* ===================================================================== */

// Is called for every instruction and instruments reads and writes
VOID Instruction(INS ins, VOID* v)
{
  const UINT32 memOperands = INS_MemoryOperandCount(ins);

  bool has_load = false;
  bool has_store = false;
  for (UINT32 memOp = 0; memOp < memOperands; memOp++) {
    has_load = has_load || INS_MemoryOperandIsRead(ins, memOp);
    has_store = has_store || INS_MemoryOperandIsWritten(ins, memOp);
  }

  UINT32 instr_type = 0;
  const bool is_branch = INS_IsBranch(ins);
  if (has_load)
    instr_type |= VP_INSTR_LOAD;
  if (has_store)
    instr_type |= VP_INSTR_STORE;
  if (is_branch)
    instr_type |= VP_INSTR_BRANCH;
  if (!has_load && !has_store && !is_branch)
    instr_type |= VP_INSTR_ALU;

  // begin each instruction with this function
  INS_InsertCall(ins, IPOINT_BEFORE, (AFUNPTR)ResetCurrentInstruction, IARG_INST_PTR, IARG_UINT32, instr_type, IARG_END);

  // instrument branch instructions
  if (is_branch)
    INS_InsertCall(ins, IPOINT_BEFORE, (AFUNPTR)BranchOrNot, IARG_BRANCH_TAKEN, IARG_END);

  // instrument register reads
  UINT32 readRegCount = INS_MaxNumRRegs(ins);
  for (UINT32 i = 0; i < readRegCount; i++) {
    UINT32 regNum = INS_RegR(ins, i);
    INS_InsertCall(ins, IPOINT_BEFORE, (AFUNPTR)WriteToSet<unsigned char>, IARG_PTR, curr_instr.source_registers, IARG_PTR,
                   curr_instr.source_registers + NUM_INSTR_SOURCES, IARG_UINT32, regNum, IARG_END);
  }

  // instrument register writes
  UINT32 writeRegCount = INS_MaxNumWRegs(ins);
  for (UINT32 i = 0; i < writeRegCount; i++) {
    UINT32 regNum = INS_RegW(ins, i);
    INS_InsertCall(ins, IPOINT_BEFORE, (AFUNPTR)WriteToSet<unsigned char>, IARG_PTR, curr_instr.destination_registers, IARG_PTR,
                   curr_instr.destination_registers + NUM_INSTR_DESTINATIONS, IARG_UINT32, regNum, IARG_END);
  }

  // Iterate over each memory operand of the instruction.
  UINT32 load_slot = 0;
  UINT32 store_slot = 0;
  for (UINT32 memOp = 0; memOp < memOperands; memOp++) {
    const auto size = INS_MemoryOperandSize(ins, memOp);
    if (INS_MemoryOperandIsRead(ins, memOp)) {
      INS_InsertPredicatedCall(ins, IPOINT_BEFORE, (AFUNPTR)RecordLoad, IARG_UINT32, load_slot, IARG_MEMORYOP_EA, memOp, IARG_UINT32, size, IARG_END);
      ++load_slot;
    }
    if (INS_MemoryOperandIsWritten(ins, memOp)) {
      INS_InsertPredicatedCall(ins, IPOINT_BEFORE, (AFUNPTR)RecordStore, IARG_UINT32, store_slot, IARG_MEMORYOP_EA, memOp, IARG_UINT32, size, IARG_END);
      ++store_slot;
    }
  }

  // finalize each instruction with this function
  INS_InsertIfCall(ins, IPOINT_BEFORE, (AFUNPTR)ShouldWrite, IARG_END);
  INS_InsertThenCall(ins, IPOINT_BEFORE, (AFUNPTR)WriteCurrentInstruction, IARG_END);
}

/*!
 * Print out analysis results.
 * This function is called when the application exits.
 * @param[in]   code            exit code of the application
 * @param[in]   v               value specified by the tool in the
 *                              PIN_AddFiniFunction function call
 */
VOID Fini(INT32 code, VOID* v)
{
  outfile.close();
  std::cerr << "ChampSim tracer fini: exit_code=" << code << " seen_instructions=" << instrCount << " written_instructions=" << writtenInstrCount
            << std::endl;
}

/*!
 * The main procedure of the tool.
 * This function is called when the application image is loaded but not yet started.
 * @param[in]   argc            total number of elements in the argv array
 * @param[in]   argv            array of command line arguments,
 *                              including pin -t <toolname> -- ...
 */
int main(int argc, char* argv[])
{
  // Initialize PIN / SDE support and parse tool knobs.
  // The SDE replay path registers extra knobs such as -work-dir and -replay:*.
#if defined(PINPLAY)
  PIN_InitSymbols();
  sde_pin_init(argc, argv);
  sde_tracing_flags(argc, argv);
  sde_init();
  sde_tracing_activate(argc, argv);
  sde_isimpoint_activate(argc, argv);
#else
  // Initialize PIN library. Print help message if -h(elp) is specified
  // in the command line or the command line is invalid.
  if (PIN_Init(argc, argv))
    return Usage();
#endif

  outfile.open(KnobOutputFile.Value().c_str(), std::ios_base::binary | std::ios_base::trunc);
  if (!outfile) {
    std::cout << "Couldn't open output trace file. Exiting." << std::endl;
    exit(1);
  }

  // Register function to be called to instrument instructions
  INS_AddInstrumentFunction(Instruction, 0);

  // Register function to be called when the application exits
  PIN_AddFiniFunction(Fini, 0);

  // Start the program, never returns
  PIN_StartProgram();

  return 0;
}
