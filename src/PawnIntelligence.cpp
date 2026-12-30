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

#include "PawnIntelligence.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTextStream>

#include <algorithm>

namespace {

bool isIdentStart(QChar c) {
  return c.isLetter() || c == '_' || c == '@';
}

bool isIdentChar(QChar c) {
  return isIdentStart(c) || c.isDigit();
}

const QSet<QString> &pawnControlKeywords() {
  static const QSet<QString> kw = {
    "if", "else", "for", "foreach", "while", "do", "switch", "case", "default",
    "return", "break", "continue", "goto", "sizeof", "tagof", "defined", "assert",
    "exit", "sleep", "state", "yield", "defer", "delete", "super", "this",
    "true", "false", "null", "new", "static", "const", "stock", "public",
    "forward", "native", "enum", "class", "interface", "extends", "implements",
    "virtual", "override", "async", "await", "namespace", "using",
    "operator", "private", "final", "constructor", "destructor", "hook",
    "timer", "task", "ptask", "inline", "__inline", "decl", "char"
  };
  return kw;
}

QString cleanDocComment(const QString &raw) {
  QString s = raw.trimmed();
  if (s.startsWith("///")) {
    s = s.mid(3).trimmed();
  } else if (s.startsWith("//")) {
    s = s.mid(2).trimmed();
  } else if (s.startsWith("/**")) {
    s = s.mid(3);
    if (s.endsWith("*/")) s.chop(2);
  } else if (s.startsWith("/*")) {
    s = s.mid(2);
    if (s.endsWith("*/")) s.chop(2);
  }
  QStringList lines = s.split('\n');
  QStringList cleaned;
  for (QString l : lines) {
    l = l.trimmed();
    if (l.startsWith('*')) {
      l = l.mid(1).trimmed();
    }
    if (!l.isEmpty()) {
      cleaned.append(l);
    }
  }
  return cleaned.join("\n");
}

QStringList splitParameterList(const QString &paramText) {
  QStringList params;
  int parenDepth = 0;
  int bracketDepth = 0;
  int angleDepth = 0;
  int start = 0;
  for (int i = 0; i < paramText.length(); ++i) {
    QChar c = paramText[i];
    if (c == '(') ++parenDepth;
    else if (c == ')' && parenDepth > 0) --parenDepth;
    else if (c == '[') ++bracketDepth;
    else if (c == ']' && bracketDepth > 0) --bracketDepth;
    else if (c == '<') ++angleDepth;
    else if (c == '>' && angleDepth > 0) --angleDepth;
    else if (c == ',' && parenDepth == 0 && bracketDepth == 0 && angleDepth == 0) {
      QString p = paramText.mid(start, i - start).trimmed();
      if (!p.isEmpty()) params.append(p);
      start = i + 1;
    }
  }
  QString tail = paramText.mid(start).trimmed();
  if (!tail.isEmpty()) params.append(tail);
  return params;
}

} // namespace

QString PawnSymbol::kindLabel(PawnSymbolKind kind) {
  switch (kind) {
  case PawnSymbolKind::Native:    return QStringLiteral("native");
  case PawnSymbolKind::Stock:     return QStringLiteral("stock function");
  case PawnSymbolKind::Public:    return QStringLiteral("public function");
  case PawnSymbolKind::Forward:   return QStringLiteral("forward");
  case PawnSymbolKind::Callback:  return QStringLiteral("callback");
  case PawnSymbolKind::Function:  return QStringLiteral("function");
  case PawnSymbolKind::Variable:  return QStringLiteral("variable");
  case PawnSymbolKind::Constant:  return QStringLiteral("constant");
  case PawnSymbolKind::Enum:      return QStringLiteral("enum");
  case PawnSymbolKind::EnumValue: return QStringLiteral("enum value");
  case PawnSymbolKind::Macro:     return QStringLiteral("macro");
  case PawnSymbolKind::Class:     return QStringLiteral("class");
  case PawnSymbolKind::Interface: return QStringLiteral("interface");
  case PawnSymbolKind::Method:    return QStringLiteral("method");
  case PawnSymbolKind::Field:     return QStringLiteral("field");
  case PawnSymbolKind::Namespace: return QStringLiteral("namespace");
  case PawnSymbolKind::Tag:       return QStringLiteral("tag");
  }
  return QStringLiteral("symbol");
}

QString PawnSymbol::kindShortTag(PawnSymbolKind kind) {
  switch (kind) {
  case PawnSymbolKind::Native:    return QStringLiteral("native");
  case PawnSymbolKind::Stock:     return QStringLiteral("stock");
  case PawnSymbolKind::Public:    return QStringLiteral("public");
  case PawnSymbolKind::Forward:   return QStringLiteral("forward");
  case PawnSymbolKind::Callback:  return QStringLiteral("callback");
  case PawnSymbolKind::Function:  return QStringLiteral("fn");
  case PawnSymbolKind::Variable:  return QStringLiteral("var");
  case PawnSymbolKind::Constant:  return QStringLiteral("const");
  case PawnSymbolKind::Enum:      return QStringLiteral("enum");
  case PawnSymbolKind::EnumValue: return QStringLiteral("enumval");
  case PawnSymbolKind::Macro:     return QStringLiteral("macro");
  case PawnSymbolKind::Class:     return QStringLiteral("class");
  case PawnSymbolKind::Interface: return QStringLiteral("iface");
  case PawnSymbolKind::Method:    return QStringLiteral("method");
  case PawnSymbolKind::Field:     return QStringLiteral("field");
  case PawnSymbolKind::Namespace: return QStringLiteral("ns");
  case PawnSymbolKind::Tag:       return QStringLiteral("tag");
  }
  return QStringLiteral("sym");
}

// ============================================================================
// PawnLexer
// ============================================================================

QVector<PawnToken> PawnLexer::tokenize(const QString &source, bool includeComments) {
  QVector<PawnToken> tokens;
  const int n = source.length();
  tokens.reserve(qMax(32, n / 6));

  int i = 0;
  int line = 1;
  int lineStart = 0;

  while (i < n) {
    QChar c = source[i];

    // Newlines
    if (c == '\r') {
      ++i;
      if (i < n && source[i] == '\n') ++i;
      ++line;
      lineStart = i;
      continue;
    }
    if (c == '\n') {
      ++i;
      ++line;
      lineStart = i;
      continue;
    }

    // Horizontal whitespace
    if (c.isSpace()) {
      ++i;
      continue;
    }

    int start = i;
    int col = i - lineStart;

    // Line comment
    if (c == '/' && i + 1 < n && source[i + 1] == '/') {
      i += 2;
      while (i < n && source[i] != '\n' && source[i] != '\r') {
        ++i;
      }
      if (includeComments) {
        tokens.append({PawnTokenType::Comment, source.mid(start, i - start), line, col, start, i - start});
      }
      continue;
    }

    // Block comment
    if (c == '/' && i + 1 < n && source[i + 1] == '*') {
      int startLine = line;
      i += 2;
      while (i < n) {
        if (source[i] == '*' && i + 1 < n && source[i + 1] == '/') {
          i += 2;
          break;
        }
        if (source[i] == '\n') {
          ++line;
          lineStart = i + 1;
        }
        ++i;
      }
      if (includeComments) {
        tokens.append({PawnTokenType::Comment, source.mid(start, i - start), startLine, col, start, i - start});
      }
      continue;
    }

    // Preprocessor directive (#...)
    if (c == '#') {
      int startLine = line;
      ++i;
      bool escapedNewline = false;
      while (i < n) {
        if (source[i] == '\\') {
          escapedNewline = true;
          ++i;
          continue;
        }
        if (source[i] == '\r' || source[i] == '\n') {
          if (escapedNewline) {
            if (source[i] == '\r' && i + 1 < n && source[i + 1] == '\n') ++i;
            ++i;
            ++line;
            lineStart = i;
            escapedNewline = false;
            continue;
          }
          break;
        }
        if (!source[i].isSpace()) {
          escapedNewline = false;
        }
        ++i;
      }
      tokens.append({PawnTokenType::Preprocessor, source.mid(start, i - start), startLine, col, start, i - start});
      continue;
    }

    // String literal
    if (c == '"') {
      int startLine = line;
      ++i;
      bool esc = false;
      while (i < n) {
        QChar sc = source[i];
        if (esc) {
          esc = false;
        } else if (sc == '\\') {
          esc = true;
        } else if (sc == '"') {
          ++i;
          break;
        } else if (sc == '\n') {
          // Unterminated string ends at newline in Pawn
          break;
        }
        ++i;
      }
      tokens.append({PawnTokenType::String, source.mid(start, i - start), startLine, col, start, i - start});
      continue;
    }

    // Character literal
    if (c == '\'') {
      int startLine = line;
      ++i;
      bool esc = false;
      while (i < n) {
        QChar sc = source[i];
        if (esc) {
          esc = false;
        } else if (sc == '\\') {
          esc = true;
        } else if (sc == '\'') {
          ++i;
          break;
        } else if (sc == '\n') {
          break;
        }
        ++i;
      }
      tokens.append({PawnTokenType::Char, source.mid(start, i - start), startLine, col, start, i - start});
      continue;
    }

    // Number literal
    if (c.isDigit()) {
      ++i;
      while (i < n && (source[i].isLetterOrNumber() || source[i] == '.' || source[i] == '_')) {
        ++i;
      }
      tokens.append({PawnTokenType::Number, source.mid(start, i - start), line, col, start, i - start});
      continue;
    }

    // Identifier
    if (isIdentStart(c)) {
      ++i;
      while (i < n && isIdentChar(source[i])) {
        ++i;
      }
      tokens.append({PawnTokenType::Identifier, source.mid(start, i - start), line, col, start, i - start});
      continue;
    }

    // Multi-char symbols (::, ==, !=, <=, >=, &&, ||, ...)
    if (i + 1 < n) {
      QChar c2 = source[i + 1];
      if ((c == ':' && c2 == ':') || (c == '=' && c2 == '=') ||
          (c == '!' && c2 == '=') || (c == '<' && c2 == '=') ||
          (c == '>' && c2 == '=') || (c == '&' && c2 == '&') ||
          (c == '|' && c2 == '|') || (c == '.' && c2 == '.')) {
        int len = 2;
        if (c == '.' && i + 2 < n && source[i + 2] == '.') len = 3;
        i += len;
        tokens.append({PawnTokenType::Symbol, source.mid(start, len), line, col, start, len});
        continue;
      }
    }

    // Single-char symbol
    ++i;
    tokens.append({PawnTokenType::Symbol, QString(c), line, col, start, 1});
  }

  return tokens;
}

// ============================================================================
// PawnIntelligence
// ============================================================================

PawnIntelligence::PawnIntelligence() = default;

QString PawnIntelligence::normalizePathKey(const QString &path) {
  if (path.isEmpty()) return QString();
  QFileInfo fi(path);
  return QDir::cleanPath(fi.absoluteFilePath()).toLower();
}

void PawnIntelligence::setProjectRoot(const QString &rootPath) {
  projectRoot_ = rootPath.isEmpty() ? QString() : QDir::cleanPath(rootPath);
}

void PawnIntelligence::setExtraIncludeDirs(const QStringList &dirs) {
  extraIncludeDirs_.clear();
  for (const QString &d : dirs) {
    QString clean = QDir::cleanPath(d);
    if (!clean.isEmpty() && !extraIncludeDirs_.contains(clean, Qt::CaseInsensitive)) {
      extraIncludeDirs_.append(clean);
    }
  }
}

QStringList PawnIntelligence::configuredIncludeDirs(const QString &activeFile) const {
  QStringList dirs;
  auto addIfValid = [&dirs](const QString &p) {
    if (p.isEmpty()) return;
    QString clean = QDir::cleanPath(p);
    if (QDir(clean).exists() && !dirs.contains(clean, Qt::CaseInsensitive)) {
      dirs.append(clean);
    }
  };

  if (!activeFile.isEmpty()) {
    QFileInfo afi(activeFile);
    addIfValid(afi.absolutePath());
    addIfValid(QDir(afi.absolutePath()).filePath("include"));
  }
  for (const QString &d : extraIncludeDirs_) {
    addIfValid(d);
  }
  if (!projectRoot_.isEmpty()) {
    addIfValid(QDir(projectRoot_).filePath("qawno/include"));
    addIfValid(QDir(projectRoot_).filePath("pawno/include"));
    addIfValid(QDir(projectRoot_).filePath("include"));
    addIfValid(QDir(projectRoot_).filePath("gamemodes"));
    addIfValid(projectRoot_);
  }
  addIfValid(QDir(QCoreApplication::applicationDirPath()).filePath("include"));
  addIfValid(QDir("./include").absolutePath());
  return dirs;
}

QString PawnIntelligence::resolveIncludePath(const QString &rawPath,
                                             bool isAngled,
                                             const QString &baseFilePath,
                                             QStringList *ambiguousOut) const {
  QString cleanName = rawPath.trimmed();
  if (cleanName.isEmpty()) return QString();

  QStringList candidates;
  candidates << cleanName;
  if (!cleanName.endsWith(".inc", Qt::CaseInsensitive) &&
      !cleanName.endsWith(".pwn", Qt::CaseInsensitive) &&
      !cleanName.endsWith(".p", Qt::CaseInsensitive)) {
    candidates << (cleanName + ".inc") << (cleanName + ".pwn");
  }

  QStringList searchDirs;
  QString baseDir = baseFilePath.isEmpty() ? QString() : QFileInfo(baseFilePath).absolutePath();
  if (!isAngled || cleanName.startsWith("./") || cleanName.startsWith("../")) {
    if (!baseDir.isEmpty()) searchDirs << baseDir;
  }
  for (const QString &d : configuredIncludeDirs(baseFilePath)) {
    if (!searchDirs.contains(d, Qt::CaseInsensitive)) {
      searchDirs << d;
    }
  }

  QStringList foundPaths;
  QSet<QString> seenKeys;
  for (const QString &dir : searchDirs) {
    QDir d(dir);
    for (const QString &cand : candidates) {
      QString full = QDir::cleanPath(d.filePath(cand));
      QFileInfo fi(full);
      if (fi.exists() && fi.isFile()) {
        QString key = normalizePathKey(fi.absoluteFilePath());
        if (!seenKeys.contains(key)) {
          seenKeys.insert(key);
          foundPaths.append(fi.absoluteFilePath());
        }
      }
    }
  }

  if (ambiguousOut) {
    *ambiguousOut = foundPaths;
  }
  return foundPaths.isEmpty() ? QString() : foundPaths.first();
}

void PawnIntelligence::parseSourceIntoEntry(const QString &filePath,
                                            const QString &content,
                                            FileIndexEntry &entry) const {
  entry.filePath = filePath;
  entry.symbols.clear();
  entry.includes.clear();

  QVector<PawnToken> tokens = PawnLexer::tokenize(content, true);
  const int n = tokens.size();

  int braceDepth = 0;
  QString currentClass;
  int classBraceDepth = -1;
  QString currentNamespace;
  int namespaceBraceDepth = -1;
  bool inEnum = false;
  int enumBraceDepth = -1;
  QString currentEnumName;

  // Track recent consecutive comments for doc comment extraction.
  QString pendingDoc;
  int pendingDocEndLine = -100;

  auto consumeDocForLine = [&](int declLine) -> QString {
    if (!pendingDoc.isEmpty() && (declLine - pendingDocEndLine) <= 2) {
      QString d = pendingDoc;
      pendingDoc.clear();
      pendingDocEndLine = -100;
      return d;
    }
    return QString();
  };

  auto currentScope = [&]() -> QString {
    if (!currentClass.isEmpty()) return currentClass;
    if (!currentNamespace.isEmpty()) return currentNamespace;
    return QString();
  };

  auto skipToMatching = [&](int openIdx, const QString &openSym, const QString &closeSym) -> int {
    int depth = 0;
    for (int k = openIdx; k < n; ++k) {
      if (tokens[k].type == PawnTokenType::Symbol) {
        if (tokens[k].text == openSym) ++depth;
        else if (tokens[k].text == closeSym) {
          --depth;
          if (depth == 0) return k;
        }
      }
    }
    return n - 1;
  };

  auto nextCodeIdx = [&](int idx) -> int {
    while (idx < n && tokens[idx].type == PawnTokenType::Comment) ++idx;
    return idx;
  };

  static const QRegularExpression incRe("^#\\s*(tryinclude|include)\\s*(<([^>]+)>|\"([^\"]+)\")");
  static const QRegularExpression defRe("^#\\s*define\\s+([A-Za-z_@][A-Za-z0-9_@]*)(\\([^)]*\\))?(?:\\s+(.*))?$");

  for (int i = 0; i < n; ++i) {
    const PawnToken &tok = tokens[i];

    // Comments: accumulate doc comments
    if (tok.type == PawnTokenType::Comment) {
      QString cleaned = cleanDocComment(tok.text);
      if (!cleaned.isEmpty()) {
        int endLine = tok.line + tok.text.count('\n');
        if (!pendingDoc.isEmpty() && (tok.line - pendingDocEndLine) <= 1) {
          pendingDoc += "\n" + cleaned;
        } else {
          pendingDoc = cleaned;
        }
        pendingDocEndLine = endLine;
      }
      continue;
    }

    // Preprocessor directives
    if (tok.type == PawnTokenType::Preprocessor) {
      QString trimmed = tok.text.trimmed();
      QRegularExpressionMatch im = incRe.match(trimmed);
      if (im.hasMatch()) {
        PawnIncludeDirective dir;
        dir.isTryInclude = (im.captured(1).compare("tryinclude", Qt::CaseInsensitive) == 0);
        dir.isAngled = !im.captured(3).isEmpty();
        dir.rawPath = dir.isAngled ? im.captured(3).trimmed() : im.captured(4).trimmed();
        dir.line = tok.line;
        QStringList ambig;
        dir.resolvedPath = resolveIncludePath(dir.rawPath, dir.isAngled, filePath, &ambig);
        dir.exists = !dir.resolvedPath.isEmpty();
        if (ambig.size() > 1) {
          dir.ambiguousPaths = ambig;
        }
        entry.includes.append(dir);
        pendingDoc.clear();
        continue;
      }

      QRegularExpressionMatch dm = defRe.match(trimmed);
      if (dm.hasMatch()) {
        PawnSymbol sym;
        sym.name = dm.captured(1);
        sym.kind = PawnSymbolKind::Macro;
        QString params = dm.captured(2);
        QString body = dm.captured(3).trimmed();
        if (!params.isEmpty()) {
          sym.parameters = splitParameterList(params.mid(1, params.length() - 2));
          sym.signature = QString("#define %1%2").arg(sym.name, params);
        } else {
          sym.signature = body.isEmpty()
            ? QString("#define %1").arg(sym.name)
            : QString("#define %1 %2").arg(sym.name, body.left(60));
        }
        sym.filePath = filePath;
        sym.line = tok.line;
        sym.column = tok.column;
        sym.docComment = consumeDocForLine(tok.line);
        entry.symbols.append(sym);
        continue;
      }

      pendingDoc.clear();
      continue;
    }

    // Track braces & scope transitions
    if (tok.type == PawnTokenType::Symbol) {
      if (tok.text == "{") {
        ++braceDepth;
        continue;
      }
      if (tok.text == "}") {
        --braceDepth;
        if (braceDepth < 0) braceDepth = 0;
        if (inEnum && braceDepth < enumBraceDepth) {
          inEnum = false;
          enumBraceDepth = -1;
          currentEnumName.clear();
        }
        if (!currentClass.isEmpty() && braceDepth < classBraceDepth) {
          currentClass.clear();
          classBraceDepth = -1;
        }
        if (!currentNamespace.isEmpty() && braceDepth < namespaceBraceDepth) {
          currentNamespace.clear();
          namespaceBraceDepth = -1;
        }
        continue;
      }
      continue;
    }

    // Inside enum body: capture enum values
    if (inEnum && braceDepth == enumBraceDepth && tok.type == PawnTokenType::Identifier) {
      QString name = tok.text;
      // Handle optional tag prefix inside enum: Float:posX
      int next = nextCodeIdx(i + 1);
      QString fieldTag;
      if (next < n && tokens[next].type == PawnTokenType::Symbol && tokens[next].text == ":") {
        int afterColon = nextCodeIdx(next + 1);
        if (afterColon < n && tokens[afterColon].type == PawnTokenType::Identifier) {
          fieldTag = name;
          name = tokens[afterColon].text;
          i = afterColon;
        }
      }
      if (!pawnControlKeywords().contains(name)) {
        PawnSymbol ev;
        ev.name = name;
        ev.kind = PawnSymbolKind::EnumValue;
        ev.returnType = fieldTag;
        ev.scope = currentEnumName;
        ev.signature = currentEnumName.isEmpty()
          ? name
          : QString("%1::%2").arg(currentEnumName, name);
        ev.filePath = filePath;
        ev.line = tok.line;
        ev.column = tok.column;
        entry.symbols.append(ev);
      }
      // Advance past initializer/array size until ',' or '}'
      while (i + 1 < n) {
        const PawnToken &t = tokens[i + 1];
        if (t.type == PawnTokenType::Symbol && (t.text == "," || t.text == "}")) break;
        ++i;
      }
      continue;
    }

    // Top-level or class/namespace member declarations
    int declDepth = (!currentClass.isEmpty() ? classBraceDepth : (!currentNamespace.isEmpty() ? namespaceBraceDepth : 0));
    if (braceDepth != declDepth || tok.type != PawnTokenType::Identifier) {
      continue;
    }

    // 1. Class or Interface declaration:
    //    class Name [extends Base] [implements I1, I2] {
    //    interface Name [extends Base1, Base2] {
    if (tok.text == "class" || tok.text == "interface") {
      bool isIface = (tok.text == "interface");
      int nameIdx = nextCodeIdx(i + 1);
      if (nameIdx < n && tokens[nameIdx].type == PawnTokenType::Identifier) {
        PawnSymbol cls;
        cls.name = tokens[nameIdx].text;
        cls.kind = isIface ? PawnSymbolKind::Interface : PawnSymbolKind::Class;
        cls.filePath = filePath;
        cls.line = tokens[nameIdx].line;
        cls.column = tokens[nameIdx].column;
        cls.scope = currentScope();
        cls.docComment = consumeDocForLine(tok.line);

        QString sig = (isIface ? "interface " : "class ") + cls.name;
        int scan = nextCodeIdx(nameIdx + 1);
        if (scan < n && tokens[scan].type == PawnTokenType::Identifier && tokens[scan].text == "extends") {
          sig += " extends ";
          scan = nextCodeIdx(scan + 1);
          QStringList bases;
          while (scan < n && tokens[scan].type == PawnTokenType::Identifier) {
            bases.append(tokens[scan].text);
            scan = nextCodeIdx(scan + 1);
            if (scan < n && tokens[scan].type == PawnTokenType::Symbol && tokens[scan].text == ",") {
              scan = nextCodeIdx(scan + 1);
            } else {
              break;
            }
          }
          sig += bases.join(", ");
        }
        if (!isIface && scan < n && tokens[scan].type == PawnTokenType::Identifier && tokens[scan].text == "implements") {
          sig += " implements ";
          scan = nextCodeIdx(scan + 1);
          QStringList ifaces;
          while (scan < n && tokens[scan].type == PawnTokenType::Identifier) {
            ifaces.append(tokens[scan].text);
            scan = nextCodeIdx(scan + 1);
            if (scan < n && tokens[scan].type == PawnTokenType::Symbol && tokens[scan].text == ",") {
              scan = nextCodeIdx(scan + 1);
            } else {
              break;
            }
          }
          sig += ifaces.join(", ");
        }
        cls.signature = sig;
        entry.symbols.append(cls);

        if (scan < n && tokens[scan].type == PawnTokenType::Symbol && tokens[scan].text == "{") {
          currentClass = cls.name;
          classBraceDepth = braceDepth + 1;
          braceDepth = classBraceDepth;
          i = scan;
        }
      }
      continue;
    }

    // 2. Namespace declaration: namespace Name {
    if (tok.text == "namespace") {
      int nameIdx = nextCodeIdx(i + 1);
      if (nameIdx < n && tokens[nameIdx].type == PawnTokenType::Identifier) {
        PawnSymbol ns;
        ns.name = tokens[nameIdx].text;
        ns.kind = PawnSymbolKind::Namespace;
        ns.signature = "namespace " + ns.name;
        ns.filePath = filePath;
        ns.line = tokens[nameIdx].line;
        ns.column = tokens[nameIdx].column;
        ns.docComment = consumeDocForLine(tok.line);
        entry.symbols.append(ns);

        int scan = nextCodeIdx(nameIdx + 1);
        if (scan < n && tokens[scan].type == PawnTokenType::Symbol && tokens[scan].text == "{") {
          currentNamespace = ns.name;
          namespaceBraceDepth = braceDepth + 1;
          braceDepth = namespaceBraceDepth;
          i = scan;
        }
      }
      continue;
    }

    // 3. Enum declaration: enum [Name] {
    if (tok.text == "enum") {
      int scan = nextCodeIdx(i + 1);
      QString enumName;
      int nameLine = tok.line;
      int nameCol = tok.column;
      if (scan < n && tokens[scan].type == PawnTokenType::Identifier) {
        enumName = tokens[scan].text;
        nameLine = tokens[scan].line;
        nameCol = tokens[scan].column;
        scan = nextCodeIdx(scan + 1);
        // Skip optional (+= 1) or (<<= 1) or :tag
        if (scan < n && tokens[scan].type == PawnTokenType::Symbol && tokens[scan].text == "(") {
          scan = nextCodeIdx(skipToMatching(scan, "(", ")") + 1);
        }
      }
      if (!enumName.isEmpty()) {
        PawnSymbol en;
        en.name = enumName;
        en.kind = PawnSymbolKind::Enum;
        en.signature = "enum " + enumName;
        en.filePath = filePath;
        en.line = nameLine;
        en.column = nameCol;
        en.scope = currentScope();
        en.docComment = consumeDocForLine(tok.line);
        entry.symbols.append(en);
      }
      if (scan < n && tokens[scan].type == PawnTokenType::Symbol && tokens[scan].text == "{") {
        inEnum = true;
        currentEnumName = enumName;
        enumBraceDepth = braceDepth + 1;
        braceDepth = enumBraceDepth;
        i = scan;
      }
      continue;
    }

    // 4. Global/Class Variables & Constants: new / static / const / stock const ...
    if (tok.text == "new" || tok.text == "const" ||
        (tok.text == "static" && nextCodeIdx(i + 1) < n &&
         tokens[nextCodeIdx(i + 1)].text != "stock" &&
         tokens[nextCodeIdx(i + 1)].type == PawnTokenType::Identifier)) {
      bool isConst = (tok.text == "const");
      bool isStatic = (tok.text == "static");
      int scan = nextCodeIdx(i + 1);
      if (scan < n && tokens[scan].type == PawnTokenType::Identifier && tokens[scan].text == "const") {
        isConst = true;
        scan = nextCodeIdx(scan + 1);
      }

      // Check if this is actually a static function (`static Foo(...)`)
      bool looksLikeFunc = false;
      if (isStatic && !isConst) {
        int probe = scan;
        // Skip optional Tag:
        if (probe + 2 < n && tokens[probe + 1].type == PawnTokenType::Symbol && tokens[probe + 1].text == ":") {
          probe = nextCodeIdx(probe + 2);
        }
        int afterName = nextCodeIdx(probe + 1);
        if (afterName < n && tokens[afterName].type == PawnTokenType::Symbol && tokens[afterName].text == "(") {
          looksLikeFunc = true;
        }
      }

      if (!looksLikeFunc && scan < n && tokens[scan].type == PawnTokenType::Identifier) {
        QString varTag;
        QString varName = tokens[scan].text;
        int varLine = tokens[scan].line;
        int varCol = tokens[scan].column;
        int after = nextCodeIdx(scan + 1);

        // Classic Pawn tag: `new Float:x` or modern type `new x: int`
        if (after < n && tokens[after].type == PawnTokenType::Symbol && tokens[after].text == ":") {
          int afterColon = nextCodeIdx(after + 1);
          if (afterColon < n && tokens[afterColon].type == PawnTokenType::Identifier) {
            QString rhs = tokens[afterColon].text;
            static const QSet<QString> modernTypes = {
              "int", "float", "bool", "string", "json", "any", "void", "Task"
            };
            if (modernTypes.contains(rhs)) {
              // Modern strict type: `new x: int` or `new x: json<owned>`
              varTag = rhs;
              int afterType = nextCodeIdx(afterColon + 1);
              if (afterType < n && tokens[afterType].type == PawnTokenType::Symbol && tokens[afterType].text == "<") {
                int endAngle = skipToMatching(afterType, "<", ">");
                varTag = content.mid(tokens[afterColon].offset,
                                     tokens[endAngle].offset + tokens[endAngle].length - tokens[afterColon].offset);
              }
            } else {
              // Classic Pawn tag: `new Float:x`
              varTag = varName;
              varName = rhs;
              varLine = tokens[afterColon].line;
              varCol = tokens[afterColon].column;
            }
          }
        }

        if (!pawnControlKeywords().contains(varName)) {
          PawnSymbol vs;
          vs.name = varName;
          vs.kind = !currentClass.isEmpty()
            ? PawnSymbolKind::Field
            : (isConst ? PawnSymbolKind::Constant : PawnSymbolKind::Variable);
          vs.returnType = varTag;
          vs.scope = currentScope();
          vs.signature = varTag.isEmpty()
            ? QString("%1 %2").arg(isConst ? "const" : "new", varName)
            : QString("%1 %2: %3").arg(isConst ? "const" : "new", varName, varTag);
          vs.filePath = filePath;
          vs.line = varLine;
          vs.column = varCol;
          vs.docComment = consumeDocForLine(tok.line);
          entry.symbols.append(vs);
        }

        // Advance to ';' at current brace depth
        int innerBrace = 0;
        for (int k = scan; k < n; ++k) {
          if (tokens[k].type == PawnTokenType::Symbol) {
            if (tokens[k].text == "{") ++innerBrace;
            else if (tokens[k].text == "}") {
              if (innerBrace > 0) --innerBrace;
              else { i = k - 1; break; }
            } else if (tokens[k].text == ";" && innerBrace == 0) {
              i = k;
              break;
            }
          }
        }
        continue;
      }
    }

    // 5. Functions / Natives / Stocks / Publics / Forwards / Methods / Callbacks
    int startIdx = i;
    bool isNative = false;
    bool isStock = false;
    bool isPublic = false;
    bool isForward = false;
    bool isStatic = false;
    bool isPrivate = false;
    bool isAsync = false;
    int scan = i;

    while (scan < n && tokens[scan].type == PawnTokenType::Identifier) {
      const QString &w = tokens[scan].text;
      if (w == "native") isNative = true;
      else if (w == "stock") isStock = true;
      else if (w == "public") isPublic = true;
      else if (w == "forward") isForward = true;
      else if (w == "static") isStatic = true;
      else if (w == "private") isPrivate = true;
      else if (w == "async") isAsync = true;
      else if (w == "virtual" || w == "override" || w == "const" || w == "final") { /* qualifier */ }
      else break;
      scan = nextCodeIdx(scan + 1);
    }

    if (scan >= n || tokens[scan].type != PawnTokenType::Identifier) {
      continue;
    }

    // Skip Qawno native #Heading() markers
    if (isNative && tokens[scan].text.startsWith('#')) {
      continue;
    }

    QString retTag;
    QString funcName = tokens[scan].text;
    int nameLine = tokens[scan].line;
    int nameCol = tokens[scan].column;
    int afterName = nextCodeIdx(scan + 1);

    // Classic Pawn return tag: `Float:GetPlayerHealth(...)`
    if (afterName < n && tokens[afterName].type == PawnTokenType::Symbol && tokens[afterName].text == ":") {
      int realNameIdx = nextCodeIdx(afterName + 1);
      if (realNameIdx < n && tokens[realNameIdx].type == PawnTokenType::Identifier) {
        retTag = funcName;
        funcName = tokens[realNameIdx].text;
        nameLine = tokens[realNameIdx].line;
        nameCol = tokens[realNameIdx].column;
        afterName = nextCodeIdx(realNameIdx + 1);
      }
    }

    // Must be followed by '('
    if (afterName >= n || tokens[afterName].type != PawnTokenType::Symbol || tokens[afterName].text != "(") {
      // Could be a class field declaration like `private int x;`
      if (!currentClass.isEmpty() && !pawnControlKeywords().contains(funcName)) {
        // Keep scanning normally
      }
      continue;
    }

    if (pawnControlKeywords().contains(funcName) && funcName != "constructor" && funcName != "destructor") {
      continue;
    }

    int closeParen = skipToMatching(afterName, "(", ")");
    if (closeParen <= afterName || closeParen >= n) {
      continue;
    }

    QString paramRaw = content.mid(tokens[afterName].offset + 1,
                                   tokens[closeParen].offset - (tokens[afterName].offset + 1)).simplified();

    // Check optional modern return type after ')': `func(a): int` or `func(): json<owned>`
    int postParen = nextCodeIdx(closeParen + 1);
    if (postParen < n && tokens[postParen].type == PawnTokenType::Symbol && tokens[postParen].text == ":") {
      int typeIdx = nextCodeIdx(postParen + 1);
      if (typeIdx < n && tokens[typeIdx].type == PawnTokenType::Identifier) {
        int typeEnd = typeIdx;
        int maybeAngle = nextCodeIdx(typeIdx + 1);
        if (maybeAngle < n && tokens[maybeAngle].type == PawnTokenType::Symbol && tokens[maybeAngle].text == "<") {
          typeEnd = skipToMatching(maybeAngle, "<", ">");
        }
        retTag = content.mid(tokens[typeIdx].offset,
                             tokens[typeEnd].offset + tokens[typeEnd].length - tokens[typeIdx].offset).simplified();
        postParen = nextCodeIdx(typeEnd + 1);
      }
    }

    // Verify this is actually a declaration/definition (followed by '{', ';', or '=' for native alias)
    bool validDecl = isNative || isForward || isStock || isPublic || isStatic || isPrivate || isAsync || !currentClass.isEmpty();
    if (!validDecl && postParen < n && tokens[postParen].type == PawnTokenType::Symbol) {
      if (tokens[postParen].text == "{") {
        validDecl = true;
      }
    }
    if (!validDecl) {
      continue;
    }

    PawnSymbol sym;
    sym.name = funcName;
    sym.returnType = retTag;
    sym.parameters = splitParameterList(paramRaw);
    sym.filePath = filePath;
    sym.line = nameLine;
    sym.column = nameCol;
    sym.scope = currentScope();
    sym.docComment = consumeDocForLine(tokens[startIdx].line);
    sym.isForward = isForward;

    if (isNative) {
      sym.kind = PawnSymbolKind::Native;
    } else if (!currentClass.isEmpty()) {
      sym.kind = PawnSymbolKind::Method;
    } else if (isForward) {
      sym.kind = PawnSymbolKind::Forward;
    } else if (isPublic) {
      sym.kind = funcName.startsWith("On") ? PawnSymbolKind::Callback : PawnSymbolKind::Public;
    } else if (isStock) {
      sym.kind = PawnSymbolKind::Stock;
    } else {
      sym.kind = PawnSymbolKind::Function;
    }

    // Build clean signature
    QString sig;
    if (!retTag.isEmpty()) {
      sig = QString("%1(%2): %3").arg(funcName, paramRaw, retTag);
    } else {
      sig = QString("%1(%2)").arg(funcName, paramRaw);
    }
    sym.signature = sig;

    entry.symbols.append(sym);
    i = closeParen;
  }
}

void PawnIntelligence::rebuildNameLookup() {
  nameToFileKeys_.clear();
  for (auto it = files_.constBegin(); it != files_.constEnd(); ++it) {
    const QString &fileKey = it.key();
    QSet<QString> addedInFile;
    for (const PawnSymbol &sym : it.value().symbols) {
      QString lowerName = sym.name.toLower();
      if (!addedInFile.contains(lowerName)) {
        addedInFile.insert(lowerName);
        nameToFileKeys_[lowerName].append(fileKey);
      }
    }
  }
}

void PawnIntelligence::updateNameLookupForFile(const QString &fileKey,
                                               const QVector<PawnSymbol> &oldSymbols,
                                               const QVector<PawnSymbol> &newSymbols) {
  QSet<QString> oldNames;
  for (const PawnSymbol &s : oldSymbols) oldNames.insert(s.name.toLower());
  QSet<QString> newNames;
  for (const PawnSymbol &s : newSymbols) newNames.insert(s.name.toLower());

  for (const QString &name : oldNames) {
    if (!newNames.contains(name)) {
      auto it = nameToFileKeys_.find(name);
      if (it != nameToFileKeys_.end()) {
        it->removeAll(fileKey);
        if (it->isEmpty()) nameToFileKeys_.erase(it);
      }
    }
  }
  for (const QString &name : newNames) {
    if (!oldNames.contains(name)) {
      QVector<QString> &vec = nameToFileKeys_[name];
      if (!vec.contains(fileKey)) {
        vec.append(fileKey);
      }
    }
  }
}

bool PawnIntelligence::updateFile(const QString &filePath, const QString &content) {
  if (filePath.isEmpty()) return false;
  QString key = normalizePathKey(filePath);
  uint h = qHash(content);

  auto it = files_.find(key);
  if (it != files_.end() && it->contentHash == h) {
    return false;
  }

  QVector<PawnSymbol> oldSyms = (it != files_.end()) ? it->symbols : QVector<PawnSymbol>();

  FileIndexEntry entry;
  entry.contentHash = h;
  QFileInfo fi(filePath);
  if (fi.exists()) {
    entry.lastModified = fi.lastModified();
  }
  parseSourceIntoEntry(fi.absoluteFilePath(), content, entry);
  files_.insert(key, entry);
  updateNameLookupForFile(key, oldSyms, entry.symbols);
  return true;
}

bool PawnIntelligence::indexSingleFileIfNeeded(const QString &filePath) {
  QFileInfo fi(filePath);
  if (!fi.exists() || !fi.isFile() || fi.size() > 300 * 1024) return false;
  QString key = normalizePathKey(fi.absoluteFilePath());
  QVector<PawnSymbol> oldSyms = files_.contains(key) ? files_.value(key).symbols : QVector<PawnSymbol>();
  if (indexFileFromDisk(fi.absoluteFilePath())) {
    updateNameLookupForFile(key, oldSyms, files_.value(key).symbols);
    return true;
  }
  return false;
}

bool PawnIntelligence::indexFileFromDisk(const QString &filePath) {
  QFileInfo fi(filePath);
  if (!fi.exists() || !fi.isFile()) return false;

  QString key = normalizePathKey(fi.absoluteFilePath());
  auto it = files_.constFind(key);
  if (it != files_.constEnd() && it->lastModified == fi.lastModified() && it->contentHash != 0) {
    return false;
  }

  QFile f(fi.absoluteFilePath());
  if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
    return false;
  }
  QString content = QString::fromLocal8Bit(f.readAll());
  FileIndexEntry entry;
  entry.contentHash = qHash(content);
  entry.lastModified = fi.lastModified();
  parseSourceIntoEntry(fi.absoluteFilePath(), content, entry);
  files_.insert(key, entry);
  return true;
}

void PawnIntelligence::removeFile(const QString &filePath) {
  QString key = normalizePathKey(filePath);
  if (files_.remove(key) > 0) {
    rebuildNameLookup();
  }
}

void PawnIntelligence::renameFile(const QString &oldPath, const QString &newPath) {
  QString oldKey = normalizePathKey(oldPath);
  auto it = files_.find(oldKey);
  if (it != files_.end()) {
    FileIndexEntry entry = it.value();
    files_.erase(it);
    QFileInfo fi(newPath);
    entry.filePath = fi.absoluteFilePath();
    for (PawnSymbol &s : entry.symbols) {
      s.filePath = entry.filePath;
    }
    files_.insert(normalizePathKey(newPath), entry);
    rebuildNameLookup();
  }
}

void PawnIntelligence::indexIncludesRecursive(const QString &entryFile,
                                              const QString &entryContent,
                                              int maxDepth) {
  if (entryFile.isEmpty()) return;
  QSet<QString> visited;
  indexIncludesRecursiveInternal(entryFile, entryContent, visited, 0, maxDepth);
  rebuildNameLookup();
}

void PawnIntelligence::indexIncludesRecursiveInternal(const QString &filePath,
                                                      const QString &content,
                                                      QSet<QString> &visited,
                                                      int depth,
                                                      int maxDepth) {
  if (depth > maxDepth || filePath.isEmpty() || visited.size() >= 45) return;
  QString key = normalizePathKey(filePath);
  if (visited.contains(key)) return;
  visited.insert(key);

  if (!content.isEmpty()) {
    uint h = qHash(content);
    auto it = files_.find(key);
    if (it == files_.end() || it->contentHash != h) {
      FileIndexEntry entry;
      entry.contentHash = h;
      QFileInfo fi(filePath);
      if (fi.exists()) entry.lastModified = fi.lastModified();
      parseSourceIntoEntry(fi.absoluteFilePath(), content, entry);
      files_.insert(key, entry);
    }
  } else {
    QFileInfo fi(filePath);
    if (fi.exists() && fi.size() <= 200 * 1024) {
      indexFileFromDisk(filePath);
    } else {
      return;
    }
  }

  auto it = files_.constFind(key);
  if (it == files_.constEnd()) return;

  QVector<PawnIncludeDirective> incs = it->includes;
  for (const PawnIncludeDirective &inc : incs) {
    if (visited.size() >= 45) break;
    if (inc.exists && !inc.resolvedPath.isEmpty()) {
      indexIncludesRecursiveInternal(inc.resolvedPath, QString(), visited, depth + 1, maxDepth);
    }
  }
}

void PawnIntelligence::indexNativeDirectory(const QString &includeDir) {
  QDir dir(includeDir, "*.inc", QDir::IgnoreCase, QDir::Files | QDir::Readable);
  if (!dir.exists()) return;
  bool anyChanged = false;
  for (const QFileInfo &fi : dir.entryInfoList()) {
    if (indexFileFromDisk(fi.absoluteFilePath())) {
      anyChanged = true;
    }
  }
  if (anyChanged) {
    rebuildNameLookup();
  }
}

QVector<PawnSymbol> PawnIntelligence::symbolsInFile(const QString &filePath) const {
  QString key = normalizePathKey(filePath);
  auto it = files_.constFind(key);
  if (it == files_.constEnd()) return {};
  return it->symbols;
}

QVector<PawnSymbol> PawnIntelligence::findDefinitions(const QString &symbolName,
                                                      const QString &contextFile) const {
  QVector<PawnSymbol> results;
  QString lower = symbolName.toLower();
  auto fileListIt = nameToFileKeys_.constFind(lower);
  if (fileListIt == nameToFileKeys_.constEnd()) {
    return results;
  }

  for (const QString &fk : fileListIt.value()) {
    auto fit = files_.constFind(fk);
    if (fit == files_.constEnd()) continue;
    for (const PawnSymbol &sym : fit->symbols) {
      if (sym.name.compare(symbolName, Qt::CaseInsensitive) == 0) {
        results.append(sym);
      }
    }
  }

  QString ctxKey = normalizePathKey(contextFile);
  QString projKey = normalizePathKey(projectRoot_);

  auto score = [&](const PawnSymbol &s) -> int {
    int sc = 0;
    QString sk = normalizePathKey(s.filePath);
    if (!ctxKey.isEmpty() && sk == ctxKey) sc += 100;
    else if (!projKey.isEmpty() && sk.startsWith(projKey)) sc += 50;
    if (s.name == symbolName) sc += 20; // exact case match
    if (!s.isForward) sc += 15;         // prefer implementation over forward
    if (s.kind != PawnSymbolKind::Native) sc += 5;
    return sc;
  };

  std::sort(results.begin(), results.end(), [&](const PawnSymbol &a, const PawnSymbol &b) {
    int sa = score(a);
    int sb = score(b);
    if (sa != sb) return sa > sb;
    if (a.filePath != b.filePath) return a.filePath < b.filePath;
    return a.line < b.line;
  });

  return results;
}

bool PawnIntelligence::firstSymbolInfo(const QString &symbolName,
                                       PawnSymbolKind &kindOut,
                                       QString &signatureOut) const {
  auto fileListIt = nameToFileKeys_.constFind(symbolName.toLower());
  if (fileListIt == nameToFileKeys_.constEnd() || fileListIt->isEmpty()) {
    return false;
  }
  for (const QString &fk : fileListIt.value()) {
    auto fit = files_.constFind(fk);
    if (fit == files_.constEnd()) continue;
    for (const PawnSymbol &sym : fit->symbols) {
      if (sym.name.compare(symbolName, Qt::CaseInsensitive) == 0) {
        kindOut = sym.kind;
        signatureOut = sym.signature;
        return true;
      }
    }
  }
  return false;
}

QVector<PawnSymbol> PawnIntelligence::allNatives() const {
  QVector<PawnSymbol> natives;
  for (auto it = files_.constBegin(); it != files_.constEnd(); ++it) {
    for (const PawnSymbol &sym : it->symbols) {
      if (sym.kind == PawnSymbolKind::Native) {
        natives.append(sym);
      }
    }
  }
  std::sort(natives.begin(), natives.end(), [](const PawnSymbol &a, const PawnSymbol &b) {
    if (a.filePath != b.filePath) return a.filePath < b.filePath;
    return a.line < b.line;
  });
  return natives;
}

QVector<PawnSymbol> PawnIntelligence::searchSymbols(const QString &prefix,
                                                    const QString &contextFile,
                                                    int maxResults) const {
  QVector<PawnSymbol> matches;
  QString lowerPrefix = prefix.toLower();
  QString ctxKey = normalizePathKey(contextFile);
  QString projKey = normalizePathKey(projectRoot_);

  QHash<QString, PawnSymbol> bestByName;
  QHash<QString, int> bestScore;

  for (auto it = files_.constBegin(); it != files_.constEnd(); ++it) {
    const QString &fk = it.key();
    int fileRank = 0;
    if (!ctxKey.isEmpty() && fk == ctxKey) fileRank = 60;
    else if (!projKey.isEmpty() && fk.startsWith(projKey)) fileRank = 30;

    for (const PawnSymbol &sym : it->symbols) {
      if (sym.isForward && bestByName.contains(sym.name)) continue;
      if (!lowerPrefix.isEmpty() && !sym.name.toLower().startsWith(lowerPrefix)) {
        continue;
      }
      int sc = fileRank;
      if (sym.name.startsWith(prefix, Qt::CaseSensitive)) sc += 15;
      if (!sym.isForward) sc += 10;
      if (!bestByName.contains(sym.name) || sc > bestScore.value(sym.name)) {
        bestByName.insert(sym.name, sym);
        bestScore.insert(sym.name, sc);
      }
    }
  }

  for (auto it = bestByName.constBegin(); it != bestByName.constEnd(); ++it) {
    matches.append(it.value());
  }

  std::sort(matches.begin(), matches.end(), [&](const PawnSymbol &a, const PawnSymbol &b) {
    int sa = bestScore.value(a.name);
    int sb = bestScore.value(b.name);
    if (sa != sb) return sa > sb;
    return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
  });

  if (matches.size() > maxResults) {
    matches.resize(maxResults);
  }
  return matches;
}

QVector<PawnReference> PawnIntelligence::findReferences(const QString &symbolName,
                                                        const QHash<QString, QString> &openBuffers) const {
  QVector<PawnReference> refs;
  if (symbolName.isEmpty()) return refs;

  // Build declaration map (fileKey:line -> true) so declarations are clearly marked.
  QSet<QString> declKeys;
  for (const PawnSymbol &def : findDefinitions(symbolName)) {
    declKeys.insert(QString("%1:%2").arg(normalizePathKey(def.filePath)).arg(def.line));
  }

  // Collect files to scan: all indexed project files + open buffers.
  QHash<QString, QString> filesToScan; // normalizedKey -> absoluteFilePath
  QString projKey = normalizePathKey(projectRoot_);

  for (auto it = openBuffers.constBegin(); it != openBuffers.constEnd(); ++it) {
    if (!it.key().isEmpty()) {
      filesToScan.insert(normalizePathKey(it.key()), it.key());
    }
  }
  for (auto it = files_.constBegin(); it != files_.constEnd(); ++it) {
    // Scan project files and files that define the symbol (skip scanning 100+ unrelated global includes unless they define it)
    bool inProject = projKey.isEmpty() || it.key().startsWith(projKey);
    bool hasDef = nameToFileKeys_.value(symbolName.toLower()).contains(it.key());
    if (inProject || hasDef) {
      filesToScan.insert(it.key(), it->filePath);
    }
  }

  for (auto it = filesToScan.constBegin(); it != filesToScan.constEnd(); ++it) {
    const QString &absPath = it.value();
    QString content;
    if (openBuffers.contains(absPath)) {
      content = openBuffers.value(absPath);
    } else {
      QFile f(absPath);
      if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) continue;
      content = QString::fromLocal8Bit(f.readAll());
    }

    // Fast pre-filter before lexing
    if (!content.contains(symbolName, Qt::CaseSensitive)) {
      continue;
    }

    QStringList lines = content.split('\n');
    QVector<PawnToken> tokens = PawnLexer::tokenize(content, false);
    for (const PawnToken &tok : tokens) {
      if (tok.type == PawnTokenType::Identifier && tok.text == symbolName) {
        PawnReference ref;
        ref.filePath = absPath;
        ref.line = tok.line;
        ref.column = tok.column;
        ref.length = tok.length;
        if (tok.line >= 1 && tok.line <= lines.size()) {
          ref.preview = lines[tok.line - 1].trimmed();
        }
        ref.isDeclaration = declKeys.contains(QString("%1:%2").arg(it.key()).arg(tok.line));
        refs.append(ref);
      }
    }
  }

  std::sort(refs.begin(), refs.end(), [](const PawnReference &a, const PawnReference &b) {
    if (a.isDeclaration != b.isDeclaration) return a.isDeclaration > b.isDeclaration;
    if (a.filePath != b.filePath) return a.filePath < b.filePath;
    if (a.line != b.line) return a.line < b.line;
    return a.column < b.column;
  });

  return refs;
}

QVector<PawnIncludeDirective> PawnIntelligence::includesInFile(const QString &filePath) const {
  QString key = normalizePathKey(filePath);
  auto it = files_.constFind(key);
  if (it == files_.constEnd()) return {};
  return it->includes;
}

QVector<PawnIncludeDirective> PawnIntelligence::extractIncludesFast(const QString &filePath,
                                                                    const QString &content) const {
  static const QRegularExpression incRe("^\\s*#\\s*(tryinclude|include)\\s*(<([^>]+)>|\"([^\"]+)\")");
  QVector<PawnIncludeDirective> result;
  QStringList lines = content.split('\n');
  for (int i = 0; i < lines.size(); ++i) {
    const QString &line = lines[i];
    if (!line.contains('#')) continue;
    QRegularExpressionMatch im = incRe.match(line);
    if (!im.hasMatch()) continue;

    PawnIncludeDirective dir;
    dir.isTryInclude = (im.captured(1).compare("tryinclude", Qt::CaseInsensitive) == 0);
    dir.isAngled = !im.captured(3).isEmpty();
    dir.rawPath = dir.isAngled ? im.captured(3).trimmed() : im.captured(4).trimmed();
    dir.line = i + 1;
    QStringList ambig;
    dir.resolvedPath = resolveIncludePath(dir.rawPath, dir.isAngled, filePath, &ambig);
    dir.exists = !dir.resolvedPath.isEmpty();
    if (ambig.size() > 1) {
      dir.ambiguousPaths = ambig;
    }
    result.append(dir);
  }
  return result;
}

PawnIncludeNode PawnIntelligence::buildIncludeGraph(const QString &entryFile,
                                                    const QString &entryContent) const {
  PawnIncludeNode root;
  root.displayName = entryFile.isEmpty() ? QStringLiteral("(unsaved)") : QFileInfo(entryFile).fileName();
  root.resolvedPath = entryFile;
  root.exists = !entryFile.isEmpty() && QFileInfo::exists(entryFile);
  root.isDirect = true;
  root.line = 1;

  QSet<QString> ancestors;
  QSet<QString> expandedFiles;
  int totalNodes = 0;
  buildIncludeGraphRecursive(entryFile, entryContent, ancestors, expandedFiles, totalNodes, 0, root);
  return root;
}

void PawnIntelligence::buildIncludeGraphRecursive(const QString &currentFile,
                                                  const QString &overrideContent,
                                                  QSet<QString> &ancestors,
                                                  QSet<QString> &expandedFiles,
                                                  int &totalNodes,
                                                  int depth,
                                                  PawnIncludeNode &outNode) const {
  if (depth >= 5 || totalNodes >= 350 || currentFile.isEmpty()) return;
  QString key = normalizePathKey(currentFile);
  ancestors.insert(key);
  expandedFiles.insert(key);

  QVector<PawnIncludeDirective> incs;
  if (!overrideContent.isEmpty()) {
    incs = extractIncludesFast(currentFile, overrideContent);
  } else {
    auto it = files_.constFind(key);
    if (it != files_.constEnd()) {
      incs = it->includes;
    } else {
      auto cit = fastIncludeCache_.constFind(key);
      if (cit != fastIncludeCache_.constEnd()) {
        incs = cit.value();
      } else if (QFileInfo::exists(currentFile)) {
        QFile f(currentFile);
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
          incs = extractIncludesFast(currentFile, QString::fromLocal8Bit(f.readAll()));
          fastIncludeCache_.insert(key, incs);
        }
      }
    }
  }

  for (const PawnIncludeDirective &inc : incs) {
    if (totalNodes >= 350) break;
    ++totalNodes;

    PawnIncludeNode child;
    child.displayName = inc.rawPath;
    child.resolvedPath = inc.resolvedPath;
    child.exists = inc.exists;
    child.isDirect = (depth == 0);
    child.line = inc.line;
    child.ambiguousPaths = inc.ambiguousPaths;

    if (inc.exists && !inc.resolvedPath.isEmpty()) {
      QString childKey = normalizePathKey(inc.resolvedPath);
      if (ancestors.contains(childKey)) {
        child.isCircular = true;
      } else if (expandedFiles.contains(childKey)) {
        child.isAlreadyExpanded = true;
      } else {
        buildIncludeGraphRecursive(inc.resolvedPath, QString(), ancestors, expandedFiles, totalNodes, depth + 1, child);
      }
    }
    outNode.children.append(child);
  }

  ancestors.remove(key);
}

QStringList PawnIntelligence::findPossiblyUnusedIncludes(const QString &entryFile,
                                                         const QString &entryContent) const {
  QStringList unused;
  if (entryFile.isEmpty() || entryContent.isEmpty()) return unused;

  // Tokenize entry file to collect all referenced identifier tokens (excluding comments/strings).
  QSet<QString> usedIdentifiers;
  QVector<PawnToken> tokens = PawnLexer::tokenize(entryContent, false);
  for (const PawnToken &t : tokens) {
    if (t.type == PawnTokenType::Identifier) {
      usedIdentifiers.insert(t.text);
    }
  }

  QVector<PawnIncludeDirective> incs = includesInFile(entryFile);
  for (const PawnIncludeDirective &inc : incs) {
    if (!inc.exists || inc.resolvedPath.isEmpty()) continue;
    QVector<PawnSymbol> syms = symbolsInFile(inc.resolvedPath);
    // Conservative: only flag if the include actually exports symbols we can check
    // and none of them appear in the entry file.
    if (syms.isEmpty()) continue;

    bool anyUsed = false;
    for (const PawnSymbol &s : syms) {
      if (usedIdentifiers.contains(s.name)) {
        anyUsed = true;
        break;
      }
    }
    if (!anyUsed) {
      unused.append(inc.rawPath);
    }
  }
  return unused;
}

QVector<PawnProblem> PawnIntelligence::parseCompilerOutput(const QString &outputText,
                                                           const QString &baseDir) {
  QVector<PawnProblem> problems;
  if (outputText.isEmpty()) return problems;

  // Classic Pawn: path(line) : error 017: msg  OR  path(line) : fatal error 100: msg  OR  warning 203: msg
  static const QRegularExpression classicRe(
    "^(.+?)\\((\\d+)\\)\\s*:\\s*((?:fatal\\s+)?error|warning)\\s+(\\d+)\\s*:\\s*(.+)$",
    QRegularExpression::CaseInsensitiveOption);

  // Modern compiler: path:line:col: error|warning: msg
  static const QRegularExpression modernRe(
    "^((?:[A-Za-z]:)?[^:\\s]+\\.(?:pwn|inc|p|pawn)):(\\d+):(\\d+):\\s*(error|warning)\\s*:\\s*(.+)$",
    QRegularExpression::CaseInsensitiveOption);

  QStringList lines = outputText.split('\n');
  for (const QString &rawLine : lines) {
    QString line = rawLine.trimmed();
    if (line.isEmpty()) continue;

    PawnProblem p;
    QRegularExpressionMatch cm = classicRe.match(line);
    if (cm.hasMatch()) {
      p.filePath = cm.captured(1).trimmed();
      p.line = cm.captured(2).toInt();
      p.isWarning = (cm.captured(3).compare("warning", Qt::CaseInsensitive) == 0);
      p.code = cm.captured(4).trimmed();
      p.message = cm.captured(5).trimmed();
    } else {
      QRegularExpressionMatch mm = modernRe.match(line);
      if (!mm.hasMatch()) continue;
      p.filePath = mm.captured(1).trimmed();
      p.line = mm.captured(2).toInt();
      p.column = qMax(0, mm.captured(3).toInt() - 1);
      p.isWarning = (mm.captured(4).compare("warning", Qt::CaseInsensitive) == 0);
      p.message = mm.captured(5).trimmed();
    }

    QFileInfo fi(p.filePath);
    if (fi.isRelative() && !baseDir.isEmpty()) {
      fi = QFileInfo(QDir(baseDir).filePath(p.filePath));
    }
    p.filePath = QDir::cleanPath(fi.absoluteFilePath());
    problems.append(p);
  }
  return problems;
}

QString PawnIntelligence::formatHoverHtml(const PawnSymbol &sym,
                                          bool isDark,
                                          bool isModern) {
  QString accent = isModern ? "#8B9CF7" : (isDark ? "#4FC1FF" : "#005FB8");
  QString muted = isModern ? "#929BAA" : (isDark ? "#9DA5B4" : "#555555");
  QString codeBg = isModern ? "#17191F" : (isDark ? "#1E2227" : "#EAEAEA");
  QString primary = isModern ? "#D9DEE8" : (isDark ? "#E0E0E0" : "#1E1E1E");

  QString html;
  html += QString("<div style='font-family:Segoe UI, sans-serif; color:%1;'>").arg(primary);
  html += QString("<span style='color:%1; font-weight:600;'>[%2]</span> ")
            .arg(accent, PawnSymbol::kindLabel(sym.kind).toHtmlEscaped());
  html += QString("<b>%1</b>").arg(sym.name.toHtmlEscaped());
  if (!sym.scope.isEmpty()) {
    html += QString(" <span style='color:%1;'>in %2</span>").arg(muted, sym.scope.toHtmlEscaped());
  }
  html += "<br/>";

  if (!sym.signature.isEmpty()) {
    html += QString("<div style='margin-top:4px; padding:3px 6px; background:%1; font-family:Consolas, monospace;'>%2</div>")
              .arg(codeBg, sym.signature.toHtmlEscaped());
  }

  if (!sym.returnType.isEmpty()) {
    html += QString("<div style='margin-top:3px; color:%1;'>Returns: <b>%2</b></div>")
              .arg(muted, sym.returnType.toHtmlEscaped());
  }

  if (!sym.docComment.isEmpty()) {
    QString docHtml = sym.docComment.toHtmlEscaped().replace("\n", "<br/>");
    html += QString("<div style='margin-top:5px;'>%1</div>").arg(docHtml);
  }

  if (!sym.filePath.isEmpty()) {
    QString src = QString("%1:%2").arg(QFileInfo(sym.filePath).fileName()).arg(sym.line);
    html += QString("<div style='margin-top:5px; color:%1; font-size:11px;'>Declared in %2</div>")
              .arg(muted, src.toHtmlEscaped());
  }

  html += "</div>";
  return html;
}
