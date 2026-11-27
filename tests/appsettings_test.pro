# Self-test of first-run defaults, the filter migration, the filter fields and the
# server and domain set for the PC (appsettings.cpp).
QT = core core5compat
CONFIG += console c++17
CONFIG -= app_bundle
TARGET = appsettings_test

HEADERS += ../appsettings.h
SOURCES += ../appsettings.cpp appsettings_test.cpp
