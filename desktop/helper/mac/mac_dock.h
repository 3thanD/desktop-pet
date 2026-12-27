// Reads which apps are kept in the Dock. Read-only: the Dock is never changed.
#pragma once
#include <QList>
#include <QPair>
#include <QString>

QList<QPair<QString, QString>> macDockApps();   // (name, /path/to/App.app)
