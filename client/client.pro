QT += core gui widgets network

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

TARGET = ChatClient
TEMPLATE = app
CONFIG += c++11

INCLUDEPATH += ../common

SOURCES += \
    main.cpp \
    clientwindow.cpp \
    chatclient.cpp

HEADERS += \
    clientwindow.h \
    chatclient.h \
    ../common/protocol.h \
    ../common/style.h

win32-g++ {
    QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8
}
