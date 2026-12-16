#pragma once

#include <QString>

namespace easycode {

/// Formats EasyScript source in place-preserving style.
///
/// Rules (deterministic and idempotent - formatting twice changes nothing):
///   - 4 spaces per indentation level, tracked from real brace tokens only
///     (braces inside strings and comments are ignored);
///   - lines starting with "}" are dedented one level;
///   - runs of spaces/tabs outside strings and comments collapse to one;
///   - binary operators get one space on each side, unary "-" / "+" / "!"
///     stays attached to its operand;
///   - no space after "(" or "[", before ")" / "]" / ",", and after "," one
///     space; function calls stay "name(" while "if (...)" keeps its space;
///   - text inside double-quoted strings and comments is never changed;
///   - CRLF becomes LF, trailing whitespace goes, runs of blank lines collapse
///     to one, leading/trailing blank lines are removed and the file ends with
///     one newline (an empty file stays empty).
///
/// It never reorders or splits lines: it is a formatter, not a rewriter.
QString formatEasyScript(const QString &source);

} // namespace easycode
