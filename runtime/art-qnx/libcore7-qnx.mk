# Standalone Android 7.1.2 libcore JNI build for BB10/QNX ARM.
# This builds the AOSP libjavacore + libopenjdk native sources against the
# QNX 6.5 sysroot. It is intentionally separate from the Android 6 makefile.
#
# Usage from WSL:
#   source /home/z240/toolchain-downloads/toolchain/playbook-gcc9/env.sh
#   make -f /mnt/d/ToolAI/bb10-apk/passport-android-port/runtime/art-qnx/libcore7-qnx.mk
#   make -f ... stage

AOSP_ROOT ?= /home/z240/src/passport-android7/aosp
TOOLCHAIN_ROOT ?= /home/z240/toolchain-downloads/toolchain/playbook-gcc9
STAGE_DIR ?= /home/z240/src/passport-android7/art7-stage
ART7_SO ?= $(STAGE_DIR)/lib/libart7-runtime-probe.so
OUT ?= /tmp/passport-art7-libcore-qnx
PORT_ROOT := $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
LIBCORE := $(AOSP_ROOT)/libcore
ART := $(AOSP_ROOT)/art
CORE := $(AOSP_ROOT)/system/core
NATIVEHELPER := $(AOSP_ROOT)/libnativehelper
SYSROOT := $(TOOLCHAIN_ROOT)/qnx650/arm-blackberry-qnx8eabi
ICU56_PREFIX ?= /home/z240/src/passport-android7/icu56-qnx-arm/install
ICU56_LIBDIR := $(ICU56_PREFIX)/lib

CC := arm-blackberry-qnx8eabi-gcc
CXX := arm-blackberry-qnx8eabi-g++

COMPAT := $(PORT_ROOT)/compat/android-7.1.2/art7_qnx_compat.h
COMMON_INCLUDES := \
  -I$(PORT_ROOT)/compat \
  -I$(PORT_ROOT)/compat/android-7.1.2 \
  -I$(LIBCORE)/include \
  -I$(LIBCORE)/luni/src/main/native \
  -I$(LIBCORE)/ojluni/src/main/native \
  -I$(LIBCORE)/dalvik/src/main/native \
  -I$(NATIVEHELPER) \
  -I$(NATIVEHELPER)/include/nativehelper \
  -I$(CORE)/include \
  -I$(CORE)/libcutils/include \
  -I$(CORE)/liblog/include \
  -I$(CORE)/libutils/include \
  -I$(CORE)/base/include \
  -I$(CORE)/libziparchive/include \
  -I$(AOSP_ROOT)/external/fdlibm \
  -I$(AOSP_ROOT)/external/expat/lib \
  -I$(AOSP_ROOT)/external/icu/icu4c/source/common \
  -I$(AOSP_ROOT)/external/icu/icu4c/source/i18n \
  -I$(AOSP_ROOT)/external/openssl/include \
  -I$(AOSP_ROOT)/external/zlib \
  -I$(ART)/runtime \
  -I$(ART) \
  -I$(ART)/runtime/openjdkjvm \
  -I$(AOSP_ROOT)/bionic/libc/kernel/uapi

CPPFLAGS += $(COMMON_INCLUDES) -D_FILE_OFFSET_BITS=64
LIBCORE_CPPFLAGS := $(CPPFLAGS) -include $(PORT_ROOT)/compat/android-7.1.2/libcore_qnx_compat.h
NATIVEHELPER_CPPFLAGS := $(LIBCORE_CPPFLAGS) -D__SIGRTMIN=SIGRTMIN
CFLAGS += -O2 -g -fPIC -std=gnu11 -fno-strict-aliasing -Wno-unused-parameter
CXXFLAGS += -O2 -g -fPIC -std=gnu++11 -fno-strict-aliasing \
  -Wno-unused-parameter -Wno-unused-variable -Wno-format -Wno-sign-compare
ART_CXXFLAGS := $(CXXFLAGS) -DART_TARGET -DART_DEFAULT_GC_TYPE_IS_CMS \
  -DBUILDING_LIBART -DIMT_SIZE=64 -include $(COMPAT)

# AOSP libcore/luni/src/main/native/sub.mk + dalvik/src/main/native/sub.mk.
JAVACORE_CXX := \
  ExecStrings.cpp IcuUtilities.cpp JniException.cpp NetworkUtilities.cpp \
  Register.cpp ZipUtilities.cpp android_system_OsConstants.cpp \
  canonicalize_path.cpp cbigint.cpp java_lang_StringToReal.cpp \
  java_math_NativeBN.cpp java_util_regex_Matcher.cpp java_util_regex_Pattern.cpp \
  libcore_icu_ICU.cpp libcore_icu_NativeConverter.cpp libcore_icu_TimeZoneNames.cpp \
  libcore_io_AsynchronousCloseMonitor.cpp libcore_io_Memory.cpp libcore_io_Posix.cpp \
  libcore_util_NativeAllocationRegistry.cpp org_apache_harmony_xml_ExpatParser.cpp \
  readlink.cpp sun_misc_Unsafe.cpp valueOf.cpp \
  org_apache_harmony_dalvik_NativeTestTarget.cpp
JAVACORE_SRCS := $(addprefix libcore/luni/src/main/native/,$(JAVACORE_CXX))
JAVACORE_SRCS += libcore/dalvik/src/main/native/org_apache_harmony_dalvik_NativeTestTarget.cpp
JAVACORE_SRCS := $(filter-out libcore/luni/src/main/native/org_apache_harmony_dalvik_NativeTestTarget.cpp,$(JAVACORE_SRCS))
JAVACORE_EXTRA := \
  system/core/libutils/FileMap.cpp \
  system/core/libziparchive/zip_archive.cc \
  system/core/libziparchive/zip_archive_stream_entry.cc \
  system/core/base/file.cpp system/core/base/strings.cpp \
  system/core/base/stringprintf.cpp \
  system/core/base/errors_unix.cpp
JAVACORE_OBJS := $(patsubst %.cpp,$(OUT)/%.o,$(filter %.cpp,$(JAVACORE_SRCS) $(JAVACORE_EXTRA)))
JAVACORE_OBJS += $(patsubst %.cc,$(OUT)/%.o,$(filter %.cc,$(JAVACORE_EXTRA)))
JAVACORE_OBJS += $(OUT)/port/loglib_qnx.o

# Android 7.1.2 libnativehelper target sources from libnativehelper/Android.mk.
# Keep these in one QNX shared library so JNI constants and close-monitor state
# are shared by libjavacore and libopenjdk, as in the AOSP dependency graph.
NATIVEHELPER_SRCS := \
  libnativehelper/JNIHelp.cpp libnativehelper/JniConstants.cpp \
  libnativehelper/toStringArray.cpp libnativehelper/JniInvocation.cpp \
  libnativehelper/AsynchronousCloseMonitor.cpp
NATIVEHELPER_OBJS := $(patsubst %.cpp,$(OUT)/%.o,$(NATIVEHELPER_SRCS))

# AOSP libcore/ojluni/src/main/native/openjdksub.mk source set.
OPENJDK_C := \
  java_util_zip_ZipFile.c java_util_zip_Inflater.c java_util_zip_Deflater.c \
  java_util_zip_CRC32.c Adler32.c zip_util.c jni_util.c jni_util_md.c \
  io_util.c canonicalize_md.c FileDescriptor_md.c DatagramChannelImpl.c \
  DatagramDispatcher.c Console_md.c IOUtil.c PollArrayWrapper.c InheritedChannel.c \
  SocketChannelImpl.c FileChannelImpl.c FileDispatcherImpl.c FileOutputStream_md.c \
  FileInputStream.c FileSystemPreferences.c io_util_md.c NativeThread.c FileKey.c \
  UnixFileSystem_md.c FileSystem_md.c ObjectStreamClass.c ObjectOutputStream.c \
  ObjectInputStream.c InetAddress.c net_util.c net_util_md.c Net.c MappedByteBuffer.c \
  Inet6Address.c Inet4Address.c linux_close.cpp PlainSocketImpl.c \
  PlainDatagramSocketImpl.c NetworkInterface.c DatagramPacket.c Inet4AddressImpl.c \
  Inet6AddressImpl.c ServerSocketChannelImpl.c SocketInputStream.c \
  SocketOutputStream.c Float.c Double.c StrictMath.c Math.c ProcessEnvironment_md.c \
  System.c Runtime.c Shutdown.c UNIXProcess_md.c Bits.c Character.cpp Register.cpp \
  socket_tagger_util.cpp
OPENJDK_SRCS := $(addprefix libcore/ojluni/src/main/native/,$(OPENJDK_C))
OPENJDK_OBJS := $(patsubst %.c,$(OUT)/%.o,$(filter %.c,$(OPENJDK_SRCS)))
OPENJDK_OBJS += $(patsubst %.cpp,$(OUT)/%.o,$(filter %.cpp,$(OPENJDK_SRCS)))
OPENJDK_OBJS += $(OUT)/port/libcore_qnx_net.o

FDLIBM_SRCS := $(patsubst $(AOSP_ROOT)/%,%,$(wildcard $(AOSP_ROOT)/external/fdlibm/*.c))
FDLIBM_OBJS := $(patsubst %.c,$(OUT)/%.o,$(FDLIBM_SRCS))
OPENJDKJVM_SRC := art/runtime/openjdkjvm/OpenjdkJvm.cc
LIBCORE_QNX_PATCHES := \
  $(PORT_ROOT)/patches/android-7.1.2/0005-libcore-qnx-pow-overloads.patch \
  $(PORT_ROOT)/patches/android-7.1.2/0006-qnx-readdir64.patch
OPENJDKJVM_OBJ := $(OUT)/$(OPENJDKJVM_SRC:.cc=.o)
LOCKLEVEL_OBJ := $(OUT)/port/locklevel_qnx.o

LIBDIRS := -L$(SYSROOT)/usr/lib -L$(TOOLCHAIN_ROOT)/qnx650/arm-blackberry-qnx8eabi/usr/lib
ICU56_LIBS := -L$(ICU56_LIBDIR) -licui18n -licuuc -licudata
# Keep non-ICU platform dependencies static where PIC archives are available.
STATIC_PLATFORM_LIBS := \
  $(SYSROOT)/usr/lib/libcryptoS.a $(SYSROOT)/usr/lib/libsslS.a \
  $(SYSROOT)/usr/lib/libexpatS.a $(SYSROOT)/usr/lib/libzS.a

.PHONY: all patches stage check clean
all: $(OUT)/libnativehelper.so $(OUT)/libjavacore.so $(OUT)/libopenjdkjvm.so $(OUT)/libopenjdk.so

patches:
	@set -e; for patch_file in $(LIBCORE_QNX_PATCHES); do \
	  if (cd $(AOSP_ROOT) && patch -p1 --dry-run < $$patch_file >/dev/null 2>&1); then \
	    (cd $(AOSP_ROOT) && patch -p1 < $$patch_file); \
	    echo "Applied $$(basename $$patch_file)"; \
	  elif (cd $(AOSP_ROOT) && patch -p1 -R --dry-run < $$patch_file >/dev/null 2>&1); then \
	    echo "Already applied $$(basename $$patch_file)"; \
	  else echo "Cannot apply $$patch_file" >&2; exit 1; fi; \
	done

$(JAVACORE_OBJS) $(OPENJDK_OBJS) $(NATIVEHELPER_OBJS) $(FDLIBM_OBJS) $(OPENJDKJVM_OBJ): | patches

$(OUT)/libnativehelper.so: $(NATIVEHELPER_OBJS) $(OUT)/port/loglib_qnx.o
	@mkdir -p $(dir $@)
	$(CXX) -shared -Wl,-soname,libnativehelper.so -o $@ $(NATIVEHELPER_OBJS) $(OUT)/port/loglib_qnx.o \
	  $(LIBDIRS) -lsocket -lm -lgcc -Wl,--no-undefined

$(OUT)/libjavacore.so: $(JAVACORE_OBJS) $(FDLIBM_OBJS) $(ART7_SO) $(OUT)/libnativehelper.so
	@mkdir -p $(dir $@)
	$(CXX) -shared -Wl,-soname,libjavacore.so -o $@ $(JAVACORE_OBJS) $(FDLIBM_OBJS) \
	  -L$(dir $(ART7_SO)) -lart7-runtime-probe -L$(OUT) -lnativehelper \
	  $(ICU56_LIBS) $(STATIC_PLATFORM_LIBS) $(LIBDIRS) -lsocket -lm -lgcc -Wl,--no-undefined

$(OUT)/libopenjdkjvm.so: $(OPENJDKJVM_OBJ) $(LOCKLEVEL_OBJ) $(ART7_SO)
	@mkdir -p $(dir $@)
	$(CXX) -shared -Wl,-soname,libopenjdkjvm.so -o $@ $(OPENJDKJVM_OBJ) $(LOCKLEVEL_OBJ) \
	  -L$(dir $(ART7_SO)) -lart7-runtime-probe $(LIBDIRS) -lsocket -lm -lgcc \
	  -Wl,--no-undefined

$(OUT)/libopenjdk.so: $(OPENJDK_OBJS) $(FDLIBM_OBJS) $(OUT)/libopenjdkjvm.so $(OUT)/libnativehelper.so
	@mkdir -p $(dir $@)
	$(CXX) -shared -Wl,-soname,libopenjdk.so -o $@ $(OPENJDK_OBJS) $(FDLIBM_OBJS) \
	  -L$(OUT) -lopenjdkjvm -lnativehelper $(ICU56_LIBS) $(STATIC_PLATFORM_LIBS) $(LIBDIRS) -lsocket -lm -lgcc \
	  -Wl,--no-undefined

$(OUT)/port/loglib_qnx.o: $(PORT_ROOT)/src/loglib_qnx.cc
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(OUT)/port/libcore_qnx_net.o: $(PORT_ROOT)/src/libcore_qnx_net.cc
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(OUT)/libcore/luni/src/main/native/%.o: $(LIBCORE)/luni/src/main/native/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(LIBCORE_CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(OUT)/libcore/dalvik/src/main/native/%.o: $(LIBCORE)/dalvik/src/main/native/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(LIBCORE_CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(OUT)/libcore/ojluni/src/main/native/%.o: $(LIBCORE)/ojluni/src/main/native/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(LIBCORE_CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(OUT)/libcore/ojluni/src/main/native/%.o: $(LIBCORE)/ojluni/src/main/native/%.c
	@mkdir -p $(dir $@)
	$(CC) $(LIBCORE_CPPFLAGS) $(CFLAGS) -c $< -o $@
$(OUT)/libnativehelper/%.o: $(NATIVEHELPER)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(NATIVEHELPER_CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(OUT)/system/core/%.o: $(CORE)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(LIBCORE_CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(OUT)/system/core/%.o: $(CORE)/%.cc
	@mkdir -p $(dir $@)
	$(CXX) $(LIBCORE_CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(OUT)/art/runtime/openjdkjvm/%.o: $(ART)/runtime/openjdkjvm/%.cc
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(ART_CXXFLAGS) -c $< -o $@
$(LOCKLEVEL_OBJ): $(PORT_ROOT)/src/locklevel_qnx.cc
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(ART_CXXFLAGS) -c $< -o $@
$(OUT)/external/fdlibm/%.o: $(AOSP_ROOT)/external/fdlibm/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -D_IEEE_LIBM -D__LITTLE_ENDIAN -c $< -o $@

stage: all
	mkdir -p $(STAGE_DIR)/lib
	cp $(OUT)/libjavacore.so $(OUT)/libopenjdk.so $(OUT)/libopenjdkjvm.so \
	  $(OUT)/libnativehelper.so $(ICU56_LIBDIR)/libicuuc.so.56 \
	  $(ICU56_LIBDIR)/libicui18n.so.56 $(ICU56_LIBDIR)/libicudata.so.56 $(STAGE_DIR)/lib/
	mkdir -p $(STAGE_DIR)/system/usr/icu
	cp $(ICU56_PREFIX)/share/icu/56.1/icudt56l.dat $(STAGE_DIR)/system/usr/icu/
	$(TOOLCHAIN_ROOT)/qnx650/bin/arm-blackberry-qnx8eabi-strip --strip-debug \
	  $(STAGE_DIR)/lib/libjavacore.so $(STAGE_DIR)/lib/libopenjdk.so \
	  $(STAGE_DIR)/lib/libopenjdkjvm.so $(STAGE_DIR)/lib/libnativehelper.so \
	  $(STAGE_DIR)/lib/libicuuc.so.56 $(STAGE_DIR)/lib/libicui18n.so.56 \
	  $(STAGE_DIR)/lib/libicudata.so.56

check: all
	$(TOOLCHAIN_ROOT)/qnx650/bin/arm-blackberry-qnx8eabi-readelf -h $(OUT)/libjavacore.so | grep -q "Machine:.*ARM"
	$(TOOLCHAIN_ROOT)/qnx650/bin/arm-blackberry-qnx8eabi-readelf -h $(OUT)/libopenjdk.so | grep -q "Machine:.*ARM"
	$(TOOLCHAIN_ROOT)/qnx650/bin/arm-blackberry-qnx8eabi-nm -D $(OUT)/libjavacore.so | grep -q "JNI_OnLoad"
	$(TOOLCHAIN_ROOT)/qnx650/bin/arm-blackberry-qnx8eabi-nm -D $(OUT)/libopenjdk.so | grep -q "JNI_OnLoad"
	$(TOOLCHAIN_ROOT)/qnx650/bin/arm-blackberry-qnx8eabi-nm -D $(OUT)/libopenjdk.so | grep -q "JVM_Timeout"
	$(TOOLCHAIN_ROOT)/qnx650/bin/arm-blackberry-qnx8eabi-nm -D $(OUT)/libopenjdk.so | grep -q "JVM_Accept"
	$(TOOLCHAIN_ROOT)/qnx650/bin/arm-blackberry-qnx8eabi-nm -D $(OUT)/libopenjdk.so | grep -q "JVM_RecvFrom"
	$(TOOLCHAIN_ROOT)/qnx650/bin/arm-blackberry-qnx8eabi-nm -D $(OUT)/libopenjdk.so | grep -q "JVM_SendTo"
	$(TOOLCHAIN_ROOT)/qnx650/bin/arm-blackberry-qnx8eabi-nm -D $(OUT)/libnativehelper.so | grep -q "jniRegisterNativeMethods"
	$(TOOLCHAIN_ROOT)/qnx650/bin/arm-blackberry-qnx8eabi-readelf -d $(OUT)/libjavacore.so | grep -q "libicuuc.so.56"
	! $(TOOLCHAIN_ROOT)/qnx650/bin/arm-blackberry-qnx8eabi-nm -D --undefined-only $(OUT)/libopenjdk.so | grep -Eq "JVM_(Timeout|Accept|RecvFrom|SendTo)|readdir64_r"

clean:
	rm -rf $(OUT)
