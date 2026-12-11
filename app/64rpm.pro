# SPDX-License-Identifier: MIT
QT += quick quickcontrols2 sql
CONFIG += c++20 warn_on
TEMPLATE = app
TARGET = rpm64-editor
VERSION = 1.0.1

# Memory-safety hardening for the release editor.
QMAKE_CXXFLAGS += -fstack-protector-strong
unix: QMAKE_LFLAGS += -Wl,-z,relro,-z,now
win32: QMAKE_LFLAGS += -Wl,--dynamicbase -Wl,--nxcompat -Wl,--high-entropy-va

sanitize {
    QMAKE_CXXFLAGS += -fsanitize=address,undefined -fno-omit-frame-pointer
    QMAKE_LFLAGS += -fsanitize=address,undefined
}

SOURCES += \
    src/main.cpp \
    src/backend.cpp \
    src/genredb.cpp \
    src/project.cpp

HEADERS += \
    src/backend.h \
    src/genredb.h \
    src/project.h

RESOURCES += qml.qrc
