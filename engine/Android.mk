ROOT := $(abspath $(call my-dir)/..)

# GL_BACKEND: nanogl (default, GLES1) or gl4es (GLES3/GLES2).  Usage: ndk-build GL_BACKEND=gl4es
GL_BACKEND ?= nanogl

ifeq ($(GL_BACKEND),gl4es)
GL4ES_LIB := $(ROOT)/gl4es_prebuilt/$(TARGET_ARCH_ABI)/libgl4es.a
ifeq ($(wildcard $(GL4ES_LIB)),)
$(error gl4es library not found: $(GL4ES_LIB))
endif
include $(CLEAR_VARS)
LOCAL_MODULE := gl4es
LOCAL_SRC_FILES := $(GL4ES_LIB)
include $(PREBUILT_STATIC_LIBRARY)
endif

include $(CLEAR_VARS)
LOCAL_PATH := $(ROOT)
LOCAL_MODULE := xash
LOCAL_SRC_FILES := \
  engine/common/avikit.c \
  engine/common/build.c \
  engine/common/base_cmd.c \
  engine/common/cfgscript.c \
  engine/common/cmd.c \
  engine/common/common.c \
  engine/common/con_utils.c \
  engine/common/crclib.c \
  engine/common/crtlib.c \
  engine/common/cvar.c \
  engine/common/filesystem.c \
  engine/common/host.c \
  engine/common/hpak.c \
  engine/common/infostring.c \
  engine/common/identification.c \
  engine/common/masterlist.c \
  engine/common/mathlib.c \
  engine/common/matrixlib.c \
  engine/common/mod_studio.c \
  engine/common/model.c \
  engine/common/net_buffer.c \
  engine/common/net_chan.c \
  engine/common/net_encode.c \
  engine/common/net_huff.c \
  engine/common/network.c \
  engine/common/pm_surface.c \
  engine/common/pm_trace.c \
  engine/common/random.c \
  engine/common/sys_con.c \
  engine/common/system.c \
  engine/common/titles.c \
  engine/common/world.c \
  engine/common/zone.c \
  engine/common/crashhandler.c \
  engine/common/imagelib/img_bmp.c \
  engine/common/imagelib/img_main.c \
  engine/common/imagelib/img_quant.c \
  engine/common/imagelib/img_tga.c \
  engine/common/imagelib/img_utils.c \
  engine/common/imagelib/img_wad.c \
  engine/common/imagelib/img_dds.c \
  engine/common/soundlib/snd_main.c \
  engine/common/soundlib/snd_mp3.c \
  engine/common/soundlib/snd_utils.c \
  engine/common/soundlib/snd_wav.c \
  engine/common/soundlib/libmpg/dct36.c \
  engine/common/soundlib/libmpg/dct64.c \
  engine/common/soundlib/libmpg/format.c \
  engine/common/soundlib/libmpg/frame.c \
  engine/common/soundlib/libmpg/index.c \
  engine/common/soundlib/libmpg/layer3.c \
  engine/common/soundlib/libmpg/libmpg.c \
  engine/common/soundlib/libmpg/mpg123.c \
  engine/common/soundlib/libmpg/parse.c \
  engine/common/soundlib/libmpg/reader.c \
  engine/common/soundlib/libmpg/synth.c \
  engine/common/soundlib/libmpg/tabinit.c \
  engine/common/Sequence.c \
  engine/common/IceKey.cpp \
  engine/common/mod_decryptor.cpp \
  engine/server/sv_client.c \
  engine/server/sv_cmds.c \
  engine/server/sv_custom.c \
  engine/server/sv_frame.c \
  engine/server/sv_filter.c \
  engine/server/sv_game.c \
  engine/server/sv_init.c \
  engine/server/sv_main.c \
  engine/server/sv_log.c \
  engine/server/sv_move.c \
  engine/server/sv_phys.c \
  engine/server/sv_pmove.c \
  engine/server/sv_save.c \
  engine/server/sv_world.c \
  engine/client/cl_cmds.c \
  engine/client/cl_demo.c \
  engine/client/cl_events.c \
  engine/client/cl_frame.c \
  engine/client/cl_game.c \
  engine/client/cl_main.c \
  engine/client/cl_menu.c \
  engine/client/cl_mobile.c \
  engine/client/cl_parse.c \
  engine/client/cl_pmove.c \
  engine/client/cl_remap.c \
  engine/client/cl_scrn.c \
  engine/client/cl_tent.c \
  engine/client/cl_video.c \
  engine/client/cl_view.c \
  engine/client/cl_netgraph.c \
  engine/client/gl_backend.c \
  engine/client/gl_beams.c \
  engine/client/gl_cull.c \
  engine/client/gl_decals.c \
  engine/client/gl_draw.c \
  engine/client/gl_image.c \
  engine/client/gl_mirror.c \
  engine/client/gl_refrag.c \
  engine/client/gl_rlight.c \
  engine/client/gl_rmain.c \
  engine/client/gl_rmath.c \
  engine/client/gl_rmisc.c \
  engine/client/gl_rpart.c \
  engine/client/gl_rsurf.c \
  engine/client/gl_rstrobe.c \
  engine/client/gl_sprite.c \
  engine/client/gl_studio.c \
  engine/client/vid_common.c \
  engine/client/gl_warp.c \
  engine/client/joyinput.c \
  engine/client/input.c \
  engine/client/keys.c \
  engine/client/input_evdevkey.c \
  engine/client/console.c \
  engine/client/touch.c \
  engine/client/gamma.c \
  engine/client/s_dsp.c \
  engine/client/s_load.c \
  engine/client/s_main.c \
  engine/client/s_mix.c \
  engine/client/s_mouth.c \
  engine/client/s_stream.c \
  engine/client/s_utils.c \
  engine/client/s_vox.c \
  engine/client/vgui/vgui_draw.c \
  engine/client/imgui_impl_xash.cpp \
  engine/client/imgui_lcsm_warning.cpp \
  engine/client/imgui_console.cpp \
  engine/client/imgui_imewindow.cpp \
  engine/client/imgui_sprview.cpp \
  engine/common/library_static.c \
  engine/platform/android/vid_android.c \
  engine/platform/android/android_nosdl.c \
  engine/platform/android/snd_opensles.c \
  engine/platform/ime_stub.cpp \

ifeq ($(GL_BACKEND),gl4es)
LOCAL_SRC_FILES += engine/platform/android/gl4es_loader.c
else
LOCAL_SRC_FILES += nanogl/eglwrap.cpp nanogl/nanoWrap.cpp nanogl/nanogl.cpp
endif

LOCAL_C_INCLUDES := $(addprefix $(ROOT)/,engine engine/common engine/common/imagelib engine/common/soundlib engine/client engine/client/vgui engine/server common pm_shared nanogl nanogl/GL imgui imgui_ext)
LOCAL_CFLAGS := -DXASH_STATIC_GAMELIB=1 -DXASH_IMGUI=1 -DXASH_NANOGL -D__MULTITEXTURE_SUPPORT__ -DXASH_FORCEINLINE -DVECTORIZE_SINCOS -DCOLORIZE_CONSOLE
LOCAL_CONLYFLAGS := -fvisibility=hidden
LOCAL_CPPFLAGS := -std=c++17 -Wno-register
LOCAL_CPP_FEATURES := exceptions rtti
LOCAL_DISABLE_FORMAT_STRING_CHECKS := true
LOCAL_STATIC_LIBRARIES := xashmenu client server imgui_ext imgui
ifeq ($(GL_BACKEND),gl4es)
LOCAL_CFLAGS += -DXASH_GL4ES
LOCAL_STATIC_LIBRARIES += gl4es
LOCAL_LDLIBS := -llog -ldl -lOpenSLES -landroid -lEGL -lGLESv3
else
LOCAL_LDLIBS := -llog -ldl -lOpenSLES -landroid -lEGL -lGLESv1_CM
endif
include $(BUILD_SHARED_LIBRARY)
