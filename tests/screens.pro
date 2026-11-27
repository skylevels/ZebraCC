# Draws every window into PNG files, light and dark (see screens.cpp).
QT = core gui widgets svg
CONFIG += console c++17
CONFIG -= app_bundle
TARGET = screens

INCLUDEPATH += ..
HEADERS += ../alarm.h ../apptmodel.h ../inf.h ../messages.h ../messmodel.h ../tabledelegate.h \
           ../theme.h ../toggleswitch.h ../settingsui.h ../listroles.h ../elidedlabel.h \
           ../notificationpopup.h ../appsettings.h
SOURCES += ../alarm.cpp ../apptmodel.cpp ../inf.cpp ../messages.cpp ../messmodel.cpp ../tabledelegate.cpp \
           ../theme.cpp ../toggleswitch.cpp ../settingsui.cpp ../elidedlabel.cpp \
           ../notificationpopup.cpp ../appsettings.cpp screens.cpp
FORMS += ../zebra.ui ../alarm.ui ../messages.ui
RESOURCES += ../systray.qrc
