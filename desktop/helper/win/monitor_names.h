// QWindowsScreenData::name for a monitor, as the linked Qt version computes it.
#pragma once
#include <QString>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

QString qtBaseScreenName(const MONITORINFOEXW &info);
