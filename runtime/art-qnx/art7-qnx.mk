# Android 7.1.2 ART cross-compile harness for QNX armle-v7.
# This is deliberately separate from art-qnx.mk, which remains the Android 6 baseline.
# Keep the AOSP checkout on Linux storage; override AOSP_ROOT if needed.
#
# Usage:
#   source /path/to/playbook-gcc9/env.sh
#   make -f art7-qnx.mk check
#   make -f art7-qnx.mk -k runtime-objects

AOSP_ROOT ?= /home/z240/src/passport-android7/aosp
ART_ROOT ?= $(AOSP_ROOT)/art
CORE_ROOT ?= $(AOSP_ROOT)/system/core
ZIPARCHIVE_ROOT ?= $(CORE_ROOT)/libziparchive
LZ4_ROOT ?= $(AOSP_ROOT)/external/lz4/lib
LIBNATIVE ?= $(AOSP_ROOT)/libnativehelper
SHIMS ?= $(abspath .)
QNX_SHIMS ?= $(abspath ../qnx-shims)
OUT ?= build/android-7.1.2
PATCH_DIR := $(abspath patches/android-7.1.2)
PATCH_FILE := $(PATCH_DIR)/0001-qnx-use-pthread-locks-not-futex.patch
ART_COMPAT_PATCH := $(PATCH_DIR)/0002-art-qnx-runtime-compat.patch
CORE_COMPAT_PATCH := $(PATCH_DIR)/0003-system-core-qnx-backtrace-context.patch
LIBCORE_NETWORK_PATCH := $(PATCH_DIR)/0004-libcore-qnx-networking.patch

CXXFLAGS := -O0 -g -std=gnu++11 -fno-rtti -fno-exceptions -DNDEBUG \
  -DART_TARGET -DART_DEFAULT_GC_TYPE_IS_CMS -DIMT_SIZE=64 \
  -DART_BASE_ADDRESS=0x70000000 \
  -DART_BASE_ADDRESS_MIN_DELTA=-0x1000000 -DART_BASE_ADDRESS_MAX_DELTA=0x1000000 \
  -DBUILDING_LIBART -DDEFFILEMODE=0666 -DMADV_WILLNEED=3 \
  -include $(abspath compat/android-7.1.2/art7_qnx_compat.h) \
  -Wno-unused-parameter -Wno-sign-compare -Wno-missing-field-initializers \
  -I$(ART_ROOT)/runtime -I$(ART_ROOT) \
  -I$(ART_ROOT)/cmdline -I$(ART_ROOT)/sigchainlib \
  -I$(CORE_ROOT)/include -I$(CORE_ROOT)/liblog/include \
  -I$(CORE_ROOT)/libnativeloader/include \
  -I$(LZ4_ROOT) \
  -I$(ZIPARCHIVE_ROOT)/include \
  -I$(CORE_ROOT)/base/include \
  -I$(CORE_ROOT)/libutils/include \
  -I$(CORE_ROOT)/libutils \
  -I$(LIBNATIVE)/include/nativehelper \
  -I$(abspath compat/android-7.1.2) \
  -I$(SHIMS)/qnx-shims -I$(abspath compat) -I$(ART_ROOT)/compiler

CORE_CHECK_SRCS := $(ART_ROOT)/runtime/base/mutex.cc \
                   $(ART_ROOT)/runtime/thread_list.cc \
                   $(ART_ROOT)/runtime/thread.cc
CORE_CHECK_OBJS := $(patsubst $(ART_ROOT)/%.cc,$(OUT)/%.o,$(CORE_CHECK_SRCS))

RUNTIME_SRCS := $(filter-out %_test.cc,$(shell find $(ART_ROOT)/runtime -name "*.cc" \
                | grep -v "/arch/arm64/" | grep -v "/arch/mips/" \
                | grep -v "/arch/mips64/" | grep -v "/arch/x86/" \
                | grep -v "/arch/x86_64/" | grep -v "/simulator/" \
                | grep -v "/runtime_android.cc" | grep -v "/runtime_linux.cc" \
                | grep -v "/os_linux.cc" \
                | grep -v "/thread_linux.cc" | grep -v "/thread_android.cc" \
                | grep -v "/monitor_android.cc" | grep -v "/monitor_linux.cc" \
                | grep -v "/monitor_pool.cc" | grep -v "/mterp_stub.cc"))
RUNTIME_OBJS := $(patsubst $(ART_ROOT)/%.cc,$(OUT)/%.o,$(RUNTIME_SRCS))

# Existing QNX platform support used by the Android 6 build, compiled here
# with ART7's headers and defines for an initial integrated link attempt.
QNX_PLATFORM_SRCS := $(SHIMS)/src/os_qnx.cc $(SHIMS)/src/thread_qnx.cc \
                     $(SHIMS)/src/runtime_qnx.cc $(SHIMS)/src/misc_stubs.cc \
                     $(SHIMS)/src/atrace_stubs.cc $(SHIMS)/src/log_stubs.cc \
                     $(SHIMS)/src/native_bridge_stubs.cc $(SHIMS)/src/backtrace_stubs.cc \
                     $(SHIMS)/src/debug_operators.cc
QNX_PLATFORM_OBJS := $(patsubst $(SHIMS)/src/%.cc,$(OUT)/qnx/%.o,$(QNX_PLATFORM_SRCS))
SUPPORT_SRCS := $(ART_ROOT)/sigchainlib/sigchain.cc \
                $(ART_ROOT)/runtime/arch/arm/instruction_set_features_assembly_tests.S \
                $(CORE_ROOT)/base/file.cpp \
                $(CORE_ROOT)/libutils/FileMap.cpp \
                $(ART_ROOT)/runtime/arch/arm64/instruction_set_features_arm64.cc \
                $(ART_ROOT)/runtime/arch/mips/instruction_set_features_mips.cc \
                $(ART_ROOT)/runtime/arch/mips64/instruction_set_features_mips64.cc \
                $(ART_ROOT)/runtime/arch/x86/instruction_set_features_x86.cc \
                $(LIBNATIVE)/JNIHelp.cpp $(LIBNATIVE)/JniConstants.cpp \
                $(LIBNATIVE)/toStringArray.cpp \
                $(CORE_ROOT)/libnativeloader/native_loader.cpp \
                $(ZIPARCHIVE_ROOT)/zip_archive.cc \
                $(ZIPARCHIVE_ROOT)/zip_archive_stream_entry.cc \
                $(LZ4_ROOT)/lz4.c
SUPPORT_OBJS := $(patsubst $(ART_ROOT)/%.cc,$(OUT)/support/%.o,$(filter $(ART_ROOT)/%.cc,$(SUPPORT_SRCS))) \
                $(patsubst $(ART_ROOT)/%.S,$(OUT)/support/%.S.o,$(filter $(ART_ROOT)/%.S,$(SUPPORT_SRCS))) \
                $(patsubst $(LIBNATIVE)/%.cpp,$(OUT)/support/%.o,$(filter $(LIBNATIVE)/%.cpp,$(SUPPORT_SRCS))) \
                $(patsubst $(CORE_ROOT)/%.cpp,$(OUT)/support/%.o,$(filter $(CORE_ROOT)/%.cpp,$(SUPPORT_SRCS))) \
                $(patsubst $(ZIPARCHIVE_ROOT)/%.cc,$(OUT)/support/ziparchive/%.o,$(filter $(ZIPARCHIVE_ROOT)/%,$(SUPPORT_SRCS))) \
                $(patsubst $(LZ4_ROOT)/%.c,$(OUT)/support/lz4/%.o,$(filter $(LZ4_ROOT)/%,$(SUPPORT_SRCS)))
SHIM_C_SRCS := $(SHIMS)/src/aeabi_compare.c $(QNX_SHIMS)/proc.c $(CORE_ROOT)/libcutils/process_name.c
SHIM_C_OBJS := $(patsubst $(SHIMS)/src/%.c,$(OUT)/qnx/%.o,$(filter $(SHIMS)/src/%,$(SHIM_C_SRCS))) \
               $(patsubst $(QNX_SHIMS)/%.c,$(OUT)/support/qnx-shims/%.o,$(filter $(QNX_SHIMS)/%,$(SHIM_C_SRCS))) \
               $(patsubst $(CORE_ROOT)/%.c,$(OUT)/support/system-core/%.o,$(filter $(CORE_ROOT)/%,$(SHIM_C_SRCS)))
ARM_ASM_SRCS := $(ART_ROOT)/runtime/interpreter/mterp/out/mterp_arm.S \
                $(ART_ROOT)/runtime/arch/arm/asm_support_arm.S \
                $(ART_ROOT)/runtime/arch/arm/jni_entrypoints_arm.S \
                $(ART_ROOT)/runtime/arch/arm/memcmp16_arm.S \
                $(ART_ROOT)/runtime/arch/arm/quick_entrypoints_arm.S
ARM_ASM_OBJS := $(patsubst $(ART_ROOT)/%.S,$(OUT)/%.S.o,$(ARM_ASM_SRCS))

.PHONY: all check runtime-objects link-probe patches clean
all: check

patches:
	@set -e; apply_patch() { repo="$$1"; patchfile="$$2"; \
	  if (cd "$$repo" && patch -p1 --dry-run < "$$patchfile" >/dev/null 2>&1); then \
	    (cd "$$repo" && patch -p1 < "$$patchfile"); echo "Applied $$(basename "$$patchfile")"; \
	  elif (cd "$$repo" && patch -p1 -R --dry-run < "$$patchfile" >/dev/null 2>&1); then \
	    echo "Already applied $$(basename "$$patchfile")"; \
	  else echo "Patch does not apply cleanly: $$patchfile" >&2; exit 1; fi; }; \
	apply_patch "$(AOSP_ROOT)" "$(PATCH_FILE)"; \
	apply_patch "$(AOSP_ROOT)/art" "$(ART_COMPAT_PATCH)"; \
	apply_patch "$(AOSP_ROOT)/system/core" "$(CORE_COMPAT_PATCH)"; \
	apply_patch "$(AOSP_ROOT)/libcore" "$(LIBCORE_NETWORK_PATCH)"

check: patches $(CORE_CHECK_OBJS)
	@echo "Android 7 QNX core compile checks passed"

runtime-objects: patches $(RUNTIME_OBJS)
	@echo "Android 7 QNX runtime translation units compiled"

link-probe: patches $(RUNTIME_OBJS) $(QNX_PLATFORM_OBJS) $(SUPPORT_OBJS) $(SHIM_C_OBJS) $(ARM_ASM_OBJS)
	$(CXX) -shared -o $(OUT)/libart7-runtime-probe.so $(RUNTIME_OBJS) $(QNX_PLATFORM_OBJS) $(SUPPORT_OBJS) $(SHIM_C_OBJS) $(ARM_ASM_OBJS) -Wl,--no-undefined -lz -lgcc > $(OUT)/link.log 2>&1 || { \
	  grep -vE "DWARF error" $(OUT)/link.log | head -80; false; \
	}

$(OUT)/qnx/%.o: $(SHIMS)/src/%.cc
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@ 2> $@.err || { \
	  echo "FAILED: $<"; grep -E "fatal error:|error:" $@.err | head -12; false; \
	}

$(OUT)/support/%.o: $(ART_ROOT)/%.cc
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -DART_QNX_COMPILING_SIGCHAIN=1 -c $< -o $@ 2> $@.err || { echo "FAILED: $<"; grep -E "fatal error:|error:" $@.err | head -12; false; }

$(OUT)/support/sigchainlib/%.o: $(ART_ROOT)/sigchainlib/%.cc
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -DART_QNX_ANDROID_7=1 -DART_QNX_COMPILING_SIGCHAIN=1 -c $< -o $@ 2> $@.err || { echo "FAILED: $<"; grep -E "fatal error:|error:" $@.err | head -12; false; }

$(OUT)/support/%.o: $(CORE_ROOT)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -I$(CORE_ROOT)/include -I$(CORE_ROOT)/base/include -I$(CORE_ROOT)/libnativeloader/include -I$(LIBNATIVE)/include -c $< -o $@ 2> $@.err || { echo "FAILED: $<"; grep -E "fatal error:|error:" $@.err | head -12; false; }

$(OUT)/support/%.o: $(LIBNATIVE)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -I$(LIBNATIVE)/include -c $< -o $@ 2> $@.err || { echo "FAILED: $<"; grep -E "fatal error:|error:" $@.err | head -12; false; }

$(OUT)/support/ziparchive/%.o: $(ZIPARCHIVE_ROOT)/%.cc
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -DZLIB_CONST -I$(CORE_ROOT)/base/include -I$(CORE_ROOT)/libutils/include -I$(ZIPARCHIVE_ROOT)/include -c $< -o $@ 2> $@.err || { echo "FAILED: $<"; grep -E "fatal error:|error:" $@.err | head -12; false; }

$(OUT)/support/lz4/%.o: $(LZ4_ROOT)/%.c
	@mkdir -p $(dir $@)
	$(CC) -O2 -I$(LZ4_ROOT) -c $< -o $@ 2> $@.err || { echo "FAILED: $<"; grep -E "fatal error:|error:" $@.err | head -12; false; }

$(OUT)/qnx/%.o: $(SHIMS)/src/%.c
	@mkdir -p $(dir $@)
	$(CC) -O2 -c $< -o $@ 2> $@.err || { echo "FAILED: $<"; grep -E "fatal error:|error:" $@.err | head -12; false; }

$(OUT)/support/qnx-shims/%.o: $(QNX_SHIMS)/%.c
	@mkdir -p $(dir $@)
	$(CC) -O2 -I$(QNX_SHIMS) -c $< -o $@ 2> $@.err || { echo "FAILED: $<"; grep -E "fatal error:|error:" $@.err | head -12; false; }

$(OUT)/support/system-core/%.o: $(CORE_ROOT)/%.c
	@mkdir -p $(dir $@)
	$(CC) -O2 -I$(CORE_ROOT)/include -c $< -o $@ 2> $@.err || { echo "FAILED: $<"; grep -E "fatal error:|error:" $@.err | head -12; false; }

$(OUT)/support/%.S.o: $(ART_ROOT)/%.S
	@mkdir -p $(dir $@)
	$(CXX) -x assembler-with-cpp -DART_TARGET -DART_DEFAULT_GC_TYPE_IS_CMS $(filter -I%,$(CXXFLAGS)) $(filter -D%,$(CXXFLAGS)) -c $< -o $@ 2> $@.err || { echo "FAILED: $<"; grep -E "fatal error:|error:" $@.err | head -12; false; }

$(OUT)/%.S.o: $(ART_ROOT)/%.S
	@mkdir -p $(dir $@)
	$(CXX) -x assembler-with-cpp -DART_TARGET -DART_DEFAULT_GC_TYPE_IS_CMS \
	  $(filter -I%,$(CXXFLAGS)) $(filter -D%,$(CXXFLAGS)) -c $< -o $@ 2> $@.err || { \
	  echo "FAILED: $<"; grep -E "fatal error:|error:" $@.err | head -12; false; \
	}

$(OUT)/%.o: $(ART_ROOT)/%.cc
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(if $(filter $(ART_ROOT)/runtime/monitor.cc,$<),-O2) -c $< -o $@ 2> $@.err || { \
	  echo "FAILED: $<"; \
	  grep -E "fatal error:|error:" $@.err | head -12; \
	  false; \
	}

clean:
	rm -rf $(OUT)
