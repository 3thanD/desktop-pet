// Feature commands owned by the features agent (frozen; see docs/WINDOWS-PORT.md).
// Each prints exactly one JSON object (same shape as scripts/helper.py) to stdout
// and returns the process exit code.
#pragma once
#include <QStringList>

int cmdDockInfo(const QStringList &args);
int cmdDockSteal(const QStringList &args);   // args[0] = "move" | "hide"; visual only
int cmdDockRestore(const QStringList &args);
int cmdTalk(const QStringList &args);        // args[0] = JSON event
