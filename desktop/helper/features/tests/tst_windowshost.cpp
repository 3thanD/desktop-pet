// WindowsHost.qml: property surface, palette-driven light/dark + accent, live
// updates, and that Sprites.js understands its colorsRaw / theme names.
#include <QColor>
#include <QGuiApplication>
#include <QPalette>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QtTest>

class TstWindowsHost : public QObject {
    Q_OBJECT
    QQmlEngine engine;
    QObject *probe = nullptr;

    void setScheme(bool dark, const QColor &accent)
    {
        QPalette p = QGuiApplication::palette();
        p.setColor(QPalette::Window, dark ? QColor("#202020") : QColor("#f0f0f0"));
        p.setColor(QPalette::Highlight, accent);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
        p.setColor(QPalette::Accent, accent);
#endif
        QGuiApplication::setPalette(p);
        QCoreApplication::processEvents();
    }
    QVariant hp(const char *n) { return probe->property("host").value<QObject *>()->property(n); }

private slots:
    void initTestCase()
    {
        const QByteArray qml =
            "import QtQuick\n"
            "import \"file://" PET_REPO_ROOT "/desktop/app/hosts\"\n"
            "import \"file://" PET_REPO_ROOT "/Sprites.js\" as Sprites\n"
            "Item {\n"
            "  property alias host: h\n"
            "  WindowsHost { id: h }\n"
            "  readonly property var tc: Sprites.themeColors(h.colorsRaw, { accent: String(h.accent),"
            "     foreground: String(h.foreground), background: String(h.background) })\n"
            "  readonly property var info: Sprites.themeInfo(h.themeName)\n"
            "  readonly property var acc: Sprites.accessoriesFor(h.themeName, 'auto')\n"
            "}\n";
        QQmlComponent c(&engine);
        c.setData(qml, QUrl("file://" PET_REPO_ROOT "/probe.qml"));
        probe = c.create();
        if (!probe) qWarning() << c.errors();
        QVERIFY(probe);
    }

    void surface()
    {
        for (const char *n : {"accent", "background", "foreground", "colorsRaw", "themeName", "uiFont",
                              "popupBg", "popupFg", "popupBorder", "selBg", "selFg", "radius"})
            QVERIFY2(hp(n).isValid(), n);
        QVERIFY(QMetaObject::invokeMethod(probe->property("host").value<QObject *>(), "reload"));
        QCOMPARE(hp("uiFont").toString(), QString("Segoe UI"));
    }

    void darkMode()
    {
        setScheme(true, QColor("#0078d4"));
#if QT_VERSION < QT_VERSION_CHECK(6, 5, 0)
        QCOMPARE(hp("themeName").toString(), QString("windows-dark"));
#endif
        if (hp("themeName").toString() != "windows-dark")
            QSKIP("platform color scheme overrides the palette here");
        QCOMPARE(hp("accent").value<QColor>(), QColor("#0078d4"));
        QCOMPARE(hp("background").value<QColor>(), QColor("#202020"));
        const QVariantMap tc = probe->property("tc").toMap();
        QCOMPARE(tc["mode"].toString(), QString("dark"));
        QCOMPARE(tc["accent"].toString(), QString("#0078d4"));
        QCOMPARE(tc["red"].toString(), QString("#e74856"));
        QCOMPARE(tc["bright_green"].toString(), QString("#4ee34e"));
        QCOMPARE(probe->property("info").toMap()["fallback"].toBool(), true);
        QCOMPARE(probe->property("acc").toStringList(), QStringList{"bow"});
    }

    void liveSwitchToLight()
    {
        setScheme(false, QColor("#c30052"));
        if (hp("themeName").toString() != "windows-light")
            QSKIP("platform color scheme overrides the palette here");
        QCOMPARE(hp("accent").value<QColor>(), QColor("#c30052"));
        QCOMPARE(hp("foreground").value<QColor>(), QColor("#1b1b1b"));
        const QVariantMap tc = probe->property("tc").toMap();
        QCOMPARE(tc["mode"].toString(), QString("light"));
        QCOMPARE(tc["background"].toString(), QString("#f3f3f3"));
        QCOMPARE(tc["accent"].toString(), QString("#c30052"));
    }

    void unreadableAccentIsAdjusted()
    {
        setScheme(true, QColor("#101010"));   // near-black accent on dark
        if (hp("themeName").toString() != "windows-dark") QSKIP("scheme override");
        QVERIFY(hp("accent").value<QColor>().lightnessF() > QColor("#101010").lightnessF());
    }
};

QTEST_MAIN(TstWindowsHost)
#include "tst_windowshost.moc"
