# Anonymous transport check against a real server:  probe.exe mail.example.com
QT = core network
CONFIG += console c++17
CONFIG -= app_bundle
TARGET = probe

HEADERS += ../soapreply.h ../soaprequest.h
SOURCES += ../soapreply.cpp ../soaprequest.cpp probe.cpp
