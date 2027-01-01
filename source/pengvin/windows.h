// The few Windows calls the mod uses, on Linux and PengVIn. Not a general replacement: only what is needed.
#pragma once
#include "pengvin_mod.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <sys/syscall.h>
#include <unistd.h>

// Functions of the title use the Windows calling convention, and so must everything the title calls
#define TITLE_CALL __attribute__((ms_abi))

using WORD = uint16_t;
using DWORD = uint32_t;
struct SYSTEMTIME { WORD wYear, wMonth, wDay, wHour, wMinute, wSecond, wMilliseconds; };
inline void GetLocalTime(SYSTEMTIME* s)
{
    timespec t;
    clock_gettime(CLOCK_REALTIME, &t);
    tm l;
    localtime_r(&t.tv_sec, &l);
    *s = {WORD(l.tm_year + 1900), WORD(l.tm_mon + 1), WORD(l.tm_mday), WORD(l.tm_hour), WORD(l.tm_min), WORD(l.tm_sec), WORD(t.tv_nsec / 1000000)};
}
inline DWORD GetCurrentThreadId() { return static_cast<DWORD>(syscall(SYS_gettid)); }
