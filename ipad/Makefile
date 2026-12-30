ARCHS = armv7
TARGET := iphone:clang:9.3:9.0
INSTALL_TARGET_PROCESSES = SevenPhases
# gzip: lo entiende cualquier versión de dpkg del iPad
THEOS_PLATFORM_DEB_COMPRESSION_TYPE = gzip

include $(THEOS)/makefiles/common.mk

APPLICATION_NAME = SevenPhases
SevenPhases_FILES = main.m SpectrumController.m SettingsPanel.m Remote.m Mic.m server.c scene.c local.cpp
SevenPhases_FRAMEWORKS = UIKit QuartzCore CoreGraphics GLKit OpenGLES AVFoundation AudioToolbox
SevenPhases_LIBRARIES = c++ c++abi
SevenPhases_CFLAGS = -Wall -O2
main.m_CFLAGS = -fobjc-arc
SpectrumController.m_CFLAGS = -fobjc-arc
SettingsPanel.m_CFLAGS = -fobjc-arc
Remote.m_CFLAGS = -fobjc-arc
Mic.m_CFLAGS = -fobjc-arc
# fast-math: en armv7 el compilador sólo usa NEON con permiso para no ser IEEE estricto
local.cpp_CFLAGS = -std=c++17 -ffast-math -fno-exceptions -fno-rtti

include $(THEOS_MAKE_PATH)/application.mk
