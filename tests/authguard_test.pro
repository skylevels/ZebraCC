# Self-test of the rejected sign-in counter (authguard.cpp).
QT = core
CONFIG += console c++17
CONFIG -= app_bundle
TARGET = authguard_test

HEADERS += ../authguard.h
SOURCES += ../authguard.cpp authguard_test.cpp
