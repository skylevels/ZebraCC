# Self-test of the browser tab lookup (browsertabs.cpp).
QT = core
CONFIG += console c++17
CONFIG -= app_bundle
TARGET = browsertabs_test

HEADERS += ../browsertabs.h
SOURCES += ../browsertabs.cpp browsertabs_test.cpp
LIBS += -lUser32 -lole32 -loleaut32
