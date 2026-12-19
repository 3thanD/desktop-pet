// Test-only fake terminal adapter, configured by the "terminals" section of the
// PET_FAKE_COMPOSITOR fixture. When that section exists it replaces terminalAdapters().
#pragma once
#include <QList>
#include <QStringList>

class TerminalAdapter;

bool fakeTerminalsActive();
QList<TerminalAdapter *> fakeTerminalAdapters();
QStringList fakeKnownUnsupported();
