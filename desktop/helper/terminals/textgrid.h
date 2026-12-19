// Turning terminal text into one string per row whose QString indices are cell columns.
#pragma once
#include <QString>
#include <QStringList>

namespace petterm {

// True for BMP code points that a terminal draws two cells wide (CJK, Hangul,
// full-width forms). Characters outside the BMP are already two QChars (surrogate
// pair) and most of them (emoji) are two cells wide, so they line up for free.
bool isWideBmp(char16_t c);

// One row: control chars and tabs -> spaces, wide chars followed by a filler space so
// each QChar is one cell; truncated to `cols` (no padding).
QString normalizeRow(const QString &row, int cols);

// Split terminal text (\n or \r\n) and return exactly `rows` normalized rows
// (missing rows are empty strings, extra rows dropped).
QStringList toRows(const QString &text, int rows, int cols);

} // namespace petterm
