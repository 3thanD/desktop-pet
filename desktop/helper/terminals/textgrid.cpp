#include "textgrid.h"

namespace petterm {

bool isWideBmp(char16_t c)
{
    return (c >= 0x1100 && c <= 0x115F) || (c >= 0x2E80 && c <= 0x303E) || (c >= 0x3041 && c <= 0x33FF)
        || (c >= 0x3400 && c <= 0x4DBF) || (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0xA000 && c <= 0xA4CF)
        || (c >= 0xAC00 && c <= 0xD7A3) || (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFE30 && c <= 0xFE4F)
        || (c >= 0xFF00 && c <= 0xFF60) || (c >= 0xFFE0 && c <= 0xFFE6);
}

QString normalizeRow(const QString &row, int cols)
{
    QString out;
    out.reserve(row.size());
    for (QChar ch : row) {
        if (cols > 0 && out.size() >= cols)
            break;
        const char16_t u = ch.unicode();
        if (u == '\r' || u == '\n')
            continue;
        if (u < 0x20 || u == 0x7F) {
            out += QLatin1Char(' ');
        } else if (isWideBmp(u)) {
            out += ch;
            out += QLatin1Char(' ');
        } else {
            out += ch;
        }
    }
    if (cols > 0 && out.size() > cols)
        out.truncate(cols);
    return out;
}

QStringList toRows(const QString &text, int rows, int cols)
{
    QString t = text;
    t.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    t.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    const QStringList raw = t.split(QLatin1Char('\n'));
    QStringList out;
    for (int r = 0; r < rows; ++r)
        out << (r < raw.size() ? normalizeRow(raw.at(r), cols) : QString());
    return out;
}

} // namespace petterm
