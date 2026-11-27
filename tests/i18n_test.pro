# Checks that the texts of the main window have Russian translations (see i18n_test.cpp).
QT = core
CONFIG += console c++17
CONFIG -= app_bundle
TARGET = i18n_test

SOURCES += i18n_test.cpp
