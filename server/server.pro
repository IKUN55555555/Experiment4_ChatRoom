QT += core gui widgets network

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

TARGET = ChatServer
TEMPLATE = app
CONFIG += c++11

INCLUDEPATH += ../common

SOURCES += \
    main.cpp \
    serverwindow.cpp \
    chatserver.cpp \
    clientsession.cpp

HEADERS += \
    serverwindow.h \
    chatserver.h \
    clientsession.h \
    ../common/protocol.h \
    ../common/style.h

win32-g++ {
    QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8
}
