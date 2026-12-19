// Loads the JSON fixture named by PET_FAKE_COMPOSITOR (cached per process).
#pragma once
#include <QJsonObject>
#include <QString>

QJsonObject loadFakeFixture(const QString &path);
