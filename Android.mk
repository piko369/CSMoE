TOP := $(call my-dir)
include $(addprefix $(TOP)/,$(addsuffix /Android.mk,dlls cl_dll mainui_cpp engine imgui_ext))
