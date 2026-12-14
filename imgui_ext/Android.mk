ROOT := $(abspath $(call my-dir)/..)

include $(CLEAR_VARS)
LOCAL_PATH := $(ROOT)
LOCAL_MODULE := imgui
LOCAL_SRC_FILES := imgui/imgui.cpp imgui/imgui_draw.cpp imgui/imgui_widgets.cpp
LOCAL_C_INCLUDES := $(ROOT)/imgui
LOCAL_CPPFLAGS := -std=c++17
include $(BUILD_STATIC_LIBRARY)

include $(CLEAR_VARS)
LOCAL_PATH := $(ROOT)
LOCAL_MODULE := imgui_ext
LOCAL_SRC_FILES := imgui_ext/ImGuiFileDialog/ImGuiFileDialog.cpp
LOCAL_C_INCLUDES := $(ROOT)/imgui $(ROOT)/imgui_ext
LOCAL_CPPFLAGS := -std=c++17
LOCAL_CPP_FEATURES := exceptions rtti
include $(BUILD_STATIC_LIBRARY)
