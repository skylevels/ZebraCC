HEADERS += \
    zebra.h \
    win.h \
    alarm.h \
    apptmodel.h \
    inf.h \
    tabledelegate.h \
    messages.h \
    messmodel.h \
    soapreply.h \
    soaprequest.h \
    authguard.h \
    listroles.h \
    theme.h \
    toggleswitch.h \
    settingsui.h \
    singleinstance.h \
    elidedlabel.h \
    notificationpopup.h \
    appsettings.h \
    browsertabs.h \
    version.h

SOURCES += \
    zebra.cpp \
    main.cpp \
    win.cpp \
    alarm.cpp \
    apptmodel.cpp \
    inf.cpp \
    tabledelegate.cpp \
    messages.cpp \
    messmodel.cpp \
    soapreply.cpp \
    soaprequest.cpp \
    authguard.cpp \
    theme.cpp \
    toggleswitch.cpp \
    settingsui.cpp \
    singleinstance.cpp \
    elidedlabel.cpp \
    notificationpopup.cpp \
    appsettings.cpp \
    browsertabs.cpp

FORMS += \
    zebra.ui \
    alarm.ui \
    messages.ui

RESOURCES += \
    systray.qrc

# Qt 6. core5compat is there only for QRegExp (the sender filters keep their syntax).
QT += core gui widgets network svg core5compat

CONFIG += c++17

RC_FILE = zebra.rc

TRANSLATIONS = zebra_ru_RU.ts

# user32: browser window lookup, winmm: PlaySound, crypt32: DPAPI,
# advapi32: the per-user single-copy lock (SIDs, security descriptors),
# ole32/oleaut32: UI Automation for the browser tabs (browsertabs.cpp)
LIBS += -lUser32 -lwinmm -lcrypt32 -ladvapi32 -lole32 -loleaut32

CONFIG(release, debug|release):DEFINES += QT_NO_DEBUG_OUTPUT
# Keep the symbol table (function names, no debug info): an offset from a crash line
# in the ZEBRA_LOG file can then be turned into a function name with nm (see main.cpp).
QMAKE_LFLAGS_RELEASE -= -Wl,-s
