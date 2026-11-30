#ifndef VERSION_H
#define VERSION_H

// The version of Zebra, in one place: the About page, the name the program gives the
// mail server, the version resource of zebra.exe and of setup.exe, and the installers
// (tools\build-msi.ps1 reads ZEBRA_VERSION from here). Also included by .rc files:
// macros only.
#define ZEBRA_VERSION_MAJOR 1
#define ZEBRA_VERSION_MINOR 0
#define ZEBRA_VERSION_PATCH 2
#define ZEBRA_VERSION "1.0.2"

#endif // VERSION_H
