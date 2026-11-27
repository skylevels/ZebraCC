# Self-test of the DPAPI password protection (win.cpp).
QT = core
CONFIG += console c++17
CONFIG -= app_bundle
TARGET = secret_test

HEADERS += ../win.h
SOURCES += ../win.cpp secret_test.cpp
LIBS += -lUser32 -lwinmm -lcrypt32
