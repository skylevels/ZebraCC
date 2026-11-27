# Builds zebra.ico from an SVG:  makeico.exe icons\tray-ok.svg zebra.ico
QT = core gui svg
CONFIG += console c++17
CONFIG -= app_bundle
TARGET = makeico
SOURCES += makeico.cpp
