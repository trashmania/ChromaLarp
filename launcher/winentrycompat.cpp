// SPDX-License-Identifier: GPL-3.0-only
/*
 *  ChromaLarp - Minecraft Launcher
 *
 *  MinGW-w64 14 CRT import libraries do not export the __argc data import
 *  that Qt 6's Qt6EntryPoint expects on Windows. Provide it via the CRT's
 *  __p___argc() accessor so Windows GUI executables link and receive their
 *  real command-line arguments.
 */

#if defined(_WIN32) && defined(__MINGW32__)
extern "C" int* __p___argc(void);
extern "C" int* __imp___argc = __p___argc();
#endif
