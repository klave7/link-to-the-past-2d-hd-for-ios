LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)

LOCAL_MODULE := main

SDL_PATH := ../SDL2
SDL_MIXER_PATH := ../SDL2_mixer

LOCAL_CPPFLAGS := -std=c++17
# Keep the debug/diagnostic app and its assertions, but optionally use
# normal native optimization for the game and renderer (no fast-math).
ifeq ($(THOR_NATIVE_OPTIM),1)
  LOCAL_CFLAGS += -O2 -fno-fast-math
  LOCAL_CPPFLAGS += -O2 -fno-fast-math
endif
LOCAL_C_INCLUDES := $(LOCAL_PATH) $(LOCAL_PATH)/$(SDL_PATH)/include $(LOCAL_PATH)/$(SDL_MIXER_PATH)/include 

# Add your application source files here...
LOCAL_SRC_FILES := $(wildcard $(LOCAL_PATH)/src/*.c $(LOCAL_PATH)/src/platform/android/*.c $(LOCAL_PATH)/snes/*.c $(LOCAL_PATH)/hd2d/*.c $(LOCAL_PATH)/hd2d/*.cpp) third_party/gl_core/gl_core_3_1.c third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c

LOCAL_SHARED_LIBRARIES := SDL2 SDL2_mixer

LOCAL_LDLIBS := -lGLESv1_CM -lGLESv2 -lGLESv3 -lOpenSLES -llog -landroid

include $(BUILD_SHARED_LIBRARY)
