#ifndef VP_CVP1_UNLIMITED_CVP_H
#define VP_CVP1_UNLIMITED_CVP_H

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstddef>
#include <tuple>
#include <utility>

enum InstClass {
  undefInstClass = 0,
  aluInstClass,
  fpInstClass,
  slowAluInstClass,
  loadInstClass,
  storeInstClass,
  condBranchInstClass,
  uncondIndirectBranchInstClass,
  uncondDirectBranchInstClass
};

enum Cvp1DebugSource {
  cvp1_debug_none = 0,
  cvp1_debug_stride,
  cvp1_debug_hcvp,
  cvp1_debug_vsep,
  cvp1_debug_vtage
};

struct Cvp1DebugState {
  bool predicted = false;
  bool predstride = false;
  bool predhcvp = false;
  bool predvsep = false;
  bool predvtage = false;
  Cvp1DebugSource winner = cvp1_debug_none;
  uint64_t predicted_value = 0;
  uint64_t vsep_value = 0;
  uint64_t pc = 0;
  uint64_t gpath0 = 0;
  uint64_t gtargeth = 0;
  int safe_stride = 0;
  int last_misp_hcvp = 0;
  int last_misp_vsep = 0;
  int last_misp_vt = 0;
  int sthit = -1;
  int hit_bank = -1;
  int vhit_bank = -1;
  int hcvp_predictions = 0;
  int vtage_predictions = 0;
  int vsep_predictions = 0;
  int stride_predictions = 0;
  int hcvp_mispredictions = 0;
  int vtage_mispredictions = 0;
  int vsep_mispredictions = 0;
  int stride_mispredictions = 0;
};

struct Cvp1DebugStorageSizes {
  std::size_t str = 0;
  std::size_t vtage = 0;
  std::size_t vsep = 0;
  std::size_t lcvt = 0;
  std::size_t update = 0;
};

void cvp1_debug_reset();
Cvp1DebugState cvp1_debug_state(uint64_t seq_no);
const Cvp1DebugStorageSizes& cvp1_debug_storage_sizes();
const char* cvp1_debug_source_name(Cvp1DebugSource source);

#endif
