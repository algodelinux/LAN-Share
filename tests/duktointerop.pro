QT += core gui network testlib

TARGET = tst_duktointerop
TEMPLATE = app
CONFIG += console c++17 testcase
CONFIG -= app_bundle

INCLUDEPATH += ../src

SOURCES += \
    tst_duktointerop.cpp \
    ../src/settings.cpp \
    ../src/util.cpp \
    ../src/model/device.cpp \
    ../src/model/devicelistmodel.cpp \
    ../src/model/transferinfo.cpp \
    ../src/transfer/transfer.cpp \
    ../src/transfer/sender.cpp \
    ../src/transfer/receiver.cpp \
    ../src/transfer/devicebroadcaster.cpp \
    ../src/transfer/transferserver.cpp

HEADERS += \
    ../src/settings.h \
    ../src/util.h \
    ../src/model/device.h \
    ../src/model/devicelistmodel.h \
    ../src/model/transferinfo.h \
    ../src/transfer/transfer.h \
    ../src/transfer/sender.h \
    ../src/transfer/receiver.h \
    ../src/transfer/devicebroadcaster.h \
    ../src/transfer/transferserver.h
