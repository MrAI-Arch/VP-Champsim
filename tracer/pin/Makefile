CONFIG_ROOT := $(PIN_ROOT)/source/tools/Config
TOOL_ROOTS := champsim_tracer

include $(CONFIG_ROOT)/makefile.config

TOOL_CXXFLAGS := $(filter-out -Wno-dangling-pointer,$(TOOL_CXXFLAGS))
TOOL_CXXFLAGS_NOOPT := $(filter-out -Wno-dangling-pointer,$(TOOL_CXXFLAGS_NOOPT))

ifeq ($(SDE_ENABLE),1)
SDE_ROOT := $(PIN_ROOT)/sde-example
PINPLAY_ROOT := $(PIN_ROOT)/pinplay
TOOL_CXXFLAGS += -DSDE_INIT -DPINPLAY
TOOL_CXXFLAGS += -DPIN_RT -D_LIBCPP_HAS_MUSL_LIBC -DPIN_DISABLE_CRT_REG_DEF
TOOL_CXXFLAGS += -I$(SDE_ROOT)/include -I$(PINPLAY_ROOT)/include
TOOL_CXXFLAGS += -Wno-sign-compare
TOOL_LPATHS += -L$(SDE_ROOT)/lib/$(TARGET) -L$(PINPLAY_ROOT)/$(TARGET)
TOOL_LPATHS += -lpinplay -lsde -lpinplay -lsde -lbz2 -lzlib
endif

include $(TOOLS_ROOT)/Config/makefile.default.rules
