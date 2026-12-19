#include "textgrid.h"
#include <QtTest>

using namespace petterm;

class TestTextGrid : public QObject {
    Q_OBJECT
private slots:
    void rowsArePaddedAndTruncated()
    {
        const QStringList r = toRows(QStringLiteral("hello\r\nworld\nextra\n"), 2, 80);
        QCOMPARE(r, (QStringList{QStringLiteral("hello"), QStringLiteral("world")}));
        const QStringList r2 = toRows(QStringLiteral("a"), 3, 80);
        QCOMPARE(r2.size(), 3);
        QCOMPARE(r2.at(1), QString());
    }
    void wideCharsTakeTwoColumns()
    {
        // "日本ab": each CJK char is 2 cells, so 'a' sits at column 4.
        const QString row = normalizeRow(QString::fromUtf8("\xE6\x97\xA5\xE6\x9C\xAC" "ab"), 0);
        QCOMPARE(row.size(), 6);
        QCOMPARE(row.indexOf(QLatin1Char('a')), 4);
    }
    void controlCharsBecomeSpacesAndColsTruncate()
    {
        QCOMPARE(normalizeRow(QStringLiteral("a\tb\x01" "c"), 0), QStringLiteral("a b c"));
        QCOMPARE(normalizeRow(QStringLiteral("abcdef"), 3), QStringLiteral("abc"));
    }
};

QTEST_APPLESS_MAIN(TestTextGrid)
#include "test_textgrid.moc"
