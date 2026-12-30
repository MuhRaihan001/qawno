// This file is part of qawno.
//
// qawno is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// qawno is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with qawno. If not, see <http://www.gnu.org/licenses/>.

#include "SyntaxHighlighter.h"

SyntaxHighlighter::ColorScheme SyntaxHighlighter::defaultColorScheme = {
  Qt::darkBlue,         // defaultColor
  Qt::blue,             // keyword
  QColor(0x2B91AF),     // type
  QColor(0x795E26),     // builtin
  QColor(0x001080),     // member (after dot operator)
  Qt::darkGreen,        // cComment
  Qt::darkGreen,        // cppComment
  Qt::black,            // identifier
  Qt::darkMagenta,      // number
  Qt::darkMagenta,      // character
  Qt::darkRed,          // string
  QColor(0x906040)      // preprocessor
};

SyntaxHighlighter::ColorScheme SyntaxHighlighter::darkModeColorScheme = {
  QColor(0xABB2BF),     // defaultColor
  QColor(0x10B1FE),     // keyword
  QColor(0x4EC9B0),     // type
  QColor(0xDCDCAA),     // builtin
  QColor(0x9CDCFE),     // member (after dot operator)
  QColor(0x636D83),     // cComment
  QColor(0x636D83),     // cppComment
  QColor(0xCCCCCC),     // identifier
  QColor(0xFF78F8),     // number
  QColor(0xFF78F8),     // character
  QColor(0xF9C859),     // string
  QColor(0x9F71CA)      // preprocessor
};

SyntaxHighlighter::ColorScheme SyntaxHighlighter::modernColorScheme = {
  QColor(0x929BAA),     // defaultColor (punctuation/operators)
  QColor(0x8B9CF7),     // keyword (soft periwinkle accent)
  QColor(0x55C4B0),     // type (calm teal)
  QColor(0x7DC4E4),     // builtin (soft sky)
  QColor(0xB8C5E8),     // member (after dot operator)
  QColor(0x697384),     // cComment (muted slate)
  QColor(0x697384),     // cppComment (muted slate)
  QColor(0xD9DEE8),     // identifier (primary text)
  QColor(0xD89CE6),     // number (muted orchid)
  QColor(0xD89CE6),     // character
  QColor(0xE6B566),     // string (warm amber)
  QColor(0xE47777)      // preprocessor (soft coral)
};

SyntaxHighlighter::SyntaxHighlighter(QObject *parent)
  : QSyntaxHighlighter(parent)
{
  colorScheme_ = defaultColorScheme;

  keywords_ = {
    "@", "@foreign", "@global", "@hook", "@ptask", "@remote",
    "@return", "@task", "@test", "@timer", "_",
    "__addressof", "__emit", "__inline", "__nameof", "__pragma",
    "assert", "async", "await", "break", "case", "char", "class", "const",
    "constructor", "continue", "decl", "default", "defer",
    "defined", "delete", "destructor", "do", "else", "enum",
    "exit", "extends", "false", "final", "for", "foreach",
    "foreign", "forward", "global", "goto", "hook", "if",
    "implements", "inline", "interface", "namespace", "native", "new",
    "null", "operator", "override", "private", "ptask", "public",
    "repeat", "return", "sizeof", "sleep", "state", "static",
    "stock", "stop", "super", "switch", "tagof", "task",
    "this", "timer", "true", "using", "virtual", "while", "yield"
  };

  // Strict types & ownership annotations from modified Pawn compiler.
  types_ = {
    "int", "float", "bool", "string", "json", "any", "void", "Task",
    "owned", "borrowed", "mut", "Float"
  };

  // Built-in compiler functions (Slice, JSON, Ownership, File I/O, Async/Task).
  builtins_ = {
    "make", "append", "len", "cap", "copy",
    "move", "clone",
    "json_push", "json_parse", "json_stringify", "json_type",
    "readFile", "writeFile", "readFileAsync", "writeFileAsync",
    "delay", "task_new", "task_resolved", "task_resolve",
    "task_reject", "task_is_done", "task_is_ok", "task_error"
  };
}

SyntaxHighlighter::~SyntaxHighlighter() {
  // nothing
}

const SyntaxHighlighter::ColorScheme &SyntaxHighlighter::colorScheme() const {
  return colorScheme_;
}

void SyntaxHighlighter::setColorScheme(const ColorScheme &scheme) {
  colorScheme_ = scheme;
}

bool SyntaxHighlighter::isIdentifierFirstChar(QChar c) {
  return c.isLetter() || c == '_' || c == '@';
}

bool SyntaxHighlighter::isIdentifierChar(QChar c) {
  return isIdentifierFirstChar(c) || c.isDigit();
}

bool SyntaxHighlighter::isHexDigit(QChar c) {
  if (c.isDigit()) {
    return true;
  }
  char cc = c.toLatin1();
  return (cc >= 'a' && cc <= 'f') || (cc >= 'A' && cc <= 'F') || cc == 'x' || cc == 'X';
}

bool SyntaxHighlighter::isKeyword(const QString &s) {
  return keywords_.contains(s);
}

bool SyntaxHighlighter::isType(const QString &s) {
  return types_.contains(s);
}

bool SyntaxHighlighter::isBuiltin(const QString &s) {
  return builtins_.contains(s);
}

void SyntaxHighlighter::highlightBlock(const QString &text) {
  setFormat(0, text.length(), colorScheme_.defaultColor);

  enum State {
    Unknown = -1,
    CommentBegin,
    Comment,
    CommentEnd,
    Identifier,
    NumericLiteral,
    CharacterLiteral,
    StringLiteral,
    Preprocessor,
    PreprocessorNextLine
  };

  State state = (State)previousBlockState();
  bool afterDot = false;
  bool escaped = false;

  auto formatIdentifier = [&](int startIdx, int length) {
    QString ident = text.mid(startIdx, length);
    if (isKeyword(ident)) {
      setFormat(startIdx, length, colorScheme_.keyword);
    } else if (isType(ident)) {
      setFormat(startIdx, length, colorScheme_.type);
    } else if (isBuiltin(ident)) {
      setFormat(startIdx, length, colorScheme_.builtin);
    } else if (afterDot) {
      setFormat(startIdx, length, colorScheme_.member);
    } else {
      setFormat(startIdx, length, colorScheme_.identifier);
    }
    afterDot = false;
  };

  int identStart = -1;

  for (int i = 0; i < text.length(); ++i) {
    switch (state) {
    case Comment:
      if (text[i] == '*') {
        state = CommentEnd;
      }
      setFormat(i, 1, colorScheme_.cComment);
      break;
    case CommentBegin:
      if (text[i] == '/') {
        setFormat(i - 1, text.length() - i + 1, colorScheme_.cppComment);
        goto end;
      } else if (text[i] == '*') {
        setFormat(i - 1, 2, colorScheme_.cComment);
        state = Comment;
      } else {
        --i;
        state = Unknown;
      }
      break;
    case CommentEnd:
      setFormat(i, 1, colorScheme_.cComment);
      if (text[i] == '/') {
        state = Unknown;
      } else if (text[i] == '*') {
        state = CommentEnd;
      } else {
        state = Comment;
      }
      break;
    case Identifier:
      if (isIdentifierChar(text[i])) {
        setFormat(i, 1, afterDot ? colorScheme_.member : colorScheme_.identifier);
      } else {
        formatIdentifier(identStart, i - identStart);
        identStart = -1;
        --i;
        state = Unknown;
      }
      break;
    case NumericLiteral:
      if (text[i].isDigit() || isHexDigit(text[i]) || text[i] == '.' || text[i] == '_') {
        setFormat(i, 1, colorScheme_.number);
      } else {
        --i;
        state = Unknown;
      }
      break;
    case CharacterLiteral:
      setFormat(i, 1, colorScheme_.character);
      if (escaped) {
        escaped = false;
      } else if (text[i] == '\\') {
        escaped = true;
      } else if (text[i] == '\'') {
        state = Unknown;
      }
      break;
    case StringLiteral:
      setFormat(i, 1, colorScheme_.string);
      if (escaped) {
        escaped = false;
      } else if (text[i] == '\\') {
        escaped = true;
      } else if (text[i] == '\"') {
        state = Unknown;
      }
      break;
    case Preprocessor:
      if (text[i] == '\\') {
        state = PreprocessorNextLine;
        goto end;
      } else if (text[i].isSpace()) {
        state = Unknown;
      } else {
        setFormat(i, 1, colorScheme_.preprocessor);
      }
      break;
    case PreprocessorNextLine:
      break;
    default:
      if (text[i] == '\'') {
        afterDot = false;
        escaped = false;
        state = CharacterLiteral;
        setFormat(i, 1, colorScheme_.character);
      } else if (isIdentifierFirstChar(text[i])) {
        identStart = i;
        state = Identifier;
        setFormat(i, 1, afterDot ? colorScheme_.member : colorScheme_.identifier);
      } else if (text[i].isDigit()) {
        afterDot = false;
        setFormat(i, 1, colorScheme_.number);
        state = NumericLiteral;
      } else if (text[i] == '/') {
        afterDot = false;
        state = CommentBegin;
      } else if (text[i] == '\"') {
        afterDot = false;
        escaped = false;
        state = StringLiteral;
        setFormat(i, 1, colorScheme_.string);
      } else if (text[i] == '#') {
        afterDot = false;
        state = Preprocessor;
        setFormat(i, 1, colorScheme_.preprocessor);
      } else if (text[i] == '.') {
        // Dot operator (skip '..' and '...' range/variadic operators).
        bool isMultiDot = (i + 1 < text.length() && text[i + 1] == '.') ||
                          (i > 0 && text[i - 1] == '.');
        afterDot = !isMultiDot;
      } else if (text[i] == '<') {
        afterDot = false;
        if (text.contains("#include") || text.contains("#tryinclude")) {
          int endAngle = text.indexOf('>', i + 1);
          int count = (endAngle != -1) ? (endAngle - i + 1) : (text.length() - i);
          setFormat(i, count, colorScheme_.string);
          i += count - 1;
        }
      } else if (!text[i].isSpace()) {
        afterDot = false;
      }
      break;
    }
  }

end:
  // Some styles automatically end at the end of a line.
  switch (state) {
  case Identifier:
    if (identStart >= 0) {
      formatIdentifier(identStart, text.length() - identStart);
    }
    setCurrentBlockState((int)Unknown);
    break;
  case CommentBegin:
  case NumericLiteral:
  case Preprocessor:
  case CharacterLiteral:
    setCurrentBlockState((int)Unknown);
    break;
  case Unknown:
  case Comment:
  case CommentEnd:
  case StringLiteral:
  case PreprocessorNextLine:
    setCurrentBlockState((int)state);
    break;
  }
}
