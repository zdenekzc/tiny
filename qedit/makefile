# makefile - qedit (editor from qview) for the host Linux, Qt 5
#
#   make            # qedit.bin (editor, no C-- compiler)
#   make USE_CMM=1  # qedit.bin with C-- integration (requires TOP=/path/to/compiler)
#
# The GUI sources and the compiler-independent support files are in this tree.
# USE_CMM additionally needs the compiler tree; plain qedit has no external
# source-tree dependency.

TOP ?= $(CURDIR)/support
BUILD = ../_build/qedit

CXX = g++
CXXFLAGS = -g -w -fPIC -std=gnu++11 -fpermissive $(QT_CFLAGS) $(INCLUDES) $(DEFINES)

DEFINES = -DUSE_AREA -DUSE_FILES -DUSE_GREP
INCLUDES = -I . -I $(TOP)/qview -I $(TOP)/utils -I $(TOP)/gram -I $(TOP)/cmm -I $(TOP)/cminirt

QT_CFLAGS = $(shell pkg-config --cflags Qt5Widgets Qt5Gui Qt5Core)
QT_LIBS = $(shell pkg-config --libs Qt5Widgets Qt5Gui Qt5Core)
MOC = /usr/lib64/qt5/bin/moc
MOC_FLAGS = $(DEFINES) $(INCLUDES)

ifeq ($(USE_CMM),1)
   DEFINES += -DUSE_CMM
   SUPPORT_SRC = opt code-utils code-tree code-comp code-import
   CMM_LIB = $(TOP)/qview/libcmm.a $(TOP)/asm/libpasm.a
   CMM_LDFLAGS = -ldl
else
   SUPPORT_SRC = opt code-utils
   CMM_LIB =
   CMM_LDFLAGS =
endif

SUPPORT_DIR = $(TOP)/qview
UTILS_SRC = conv str inf textio envio

GUI_SRC = view-main view edit tree prop info colorbutton toolbutton area files grep
MOC_HDR = view edit tree prop info area files grep

all: qedit.bin

OBJS = \
   $(foreach s,$(GUI_SRC),$(BUILD)/$(s).o) \
   $(foreach s,$(SUPPORT_SRC),$(BUILD)/$(s).o) \
   $(foreach s,$(UTILS_SRC),$(BUILD)/u_$(s).o) \
   $(foreach s,$(MOC_HDR),$(BUILD)/moc/$(s)_moc.o)

$(BUILD)/%.o: %.cc
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/%.o: $(SUPPORT_DIR)/%.cc
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/u_%.o: $(TOP)/utils/%.cc
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/moc/%_moc.cpp: %.h
	@mkdir -p $(@D)
	$(MOC) $(MOC_FLAGS) $< -o $@

$(BUILD)/moc/%_moc.o: $(BUILD)/moc/%_moc.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

qedit.bin: $(OBJS) $(CMM_LIB)
	$(CXX) $(CXXFLAGS) $(OBJS) $(CMM_LIB) $(QT_LIBS) $(CMM_LDFLAGS) -lm -rdynamic -o $@

clean:
	rm -rf $(BUILD) qedit.bin

-include $(OBJS:.o=.d)

.PHONY: all clean
