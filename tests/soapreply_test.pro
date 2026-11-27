# Self-test of the Zimbra answer parser and of the web client links:
#   qmake && mingw32-make && release\soapreply_test.exe
QT = core network
CONFIG += console c++17
CONFIG -= app_bundle
TARGET = soapreply_test

HEADERS += ../soapreply.h ../soaprequest.h
SOURCES += ../soapreply.cpp ../soaprequest.cpp soapreply_test.cpp
