
load(configure)

TARGET = qtmedia_mtkradio
QT += multimedia-private

PLUGIN_TYPE = mediaservice
PLUGIN_CLASS_NAME = FMRadioServicePlugin
load(qt_plugin)

SOURCES += \
    fmradioserviceplugin.cpp \
    fmradiodatacontrol.cpp \
    fmradioservice.cpp \
    fmradiotunercontrol.cpp \
    fmradiomtkcontrol.cpp

HEADERS += \
    fmradioserviceplugin.h \
    fmradiodatacontrol.h \
    fmradioservice.h \
    fmradiotunercontrol.h \
    fmradiomtkcontrol.h \
    mtkradio-commands.h
