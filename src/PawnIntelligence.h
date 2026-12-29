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

#ifndef PAWNINTELLIGENCE_H
#define PAWNINTELLIGENCE_H

#include <QDateTime>
#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

enum class PawnTokenType {
  Identifier,
  Number,
  String,
  Char,
  Preprocessor,
  Comment,
  Symbol,
  EndOfFile
};

struct PawnToken {
  PawnTokenType type = PawnTokenType::EndOfFile;
  QString text;
  int line = 1;     // 1-based
  int column = 0;   // 0-based
  int offset = 0;
  int length = 0;
};

enum class PawnSymbolKind {
  Native,
  Stock,
  Public,
  Forward,
  Callback,
  Function,
  Variable,
  Constant,
  Enum,
  EnumValue,
  Macro,
  Class,
  Interface,
  Method,
  Field,
  Namespace,
  Tag
};

struct PawnSymbol {
  QString name;
  PawnSymbolKind kind = PawnSymbolKind::Function;
  QString returnType;
  QString signature;
  QStringList parameters;
  QString filePath;
  int line = 1;       // 1-based
  int column = 0;     // 0-based
  QString scope;      // empty for global, or class/namespace/enum/function name
  QString docComment; // extracted from preceding comments; empty if none
  bool isForward = false;

  static QString kindLabel(PawnSymbolKind kind);
  static QString kindShortTag(PawnSymbolKind kind);
};

struct PawnIncludeDirective {
  QString rawPath;
  bool isAngled = true;
  bool isTryInclude = false;
  int line = 1;
  QString resolvedPath;
  bool exists = false;
  QStringList ambiguousPaths;
};

struct PawnIncludeNode {
  QString displayName;
  QString resolvedPath;
  bool exists = false;
  bool isCircular = false;
  bool isAlreadyExpanded = false;
  bool isDirect = true;
  int line = 1;
  QStringList ambiguousPaths;
  QVector<PawnIncludeNode> children;
};

struct PawnReference {
  QString filePath;
  int line = 1;
  int column = 0;
  int length = 0;
  QString preview;
  bool isDeclaration = false;
};

struct PawnProblem {
  QString filePath;
  int line = 1;
  int column = 0;
  bool isWarning = false;
  QString code;
  QString message;
};

class PawnLexer {
 public:
  static QVector<PawnToken> tokenize(const QString &source, bool includeComments = true);
};

class PawnIntelligence {
 public:
  PawnIntelligence();

  void setProjectRoot(const QString &rootPath);
  QString projectRoot() const { return projectRoot_; }

  void setExtraIncludeDirs(const QStringList &dirs);
  QStringList configuredIncludeDirs(const QString &activeFile = QString()) const;

  // Incremental file indexing. Returns true if the file was re-parsed.
  bool updateFile(const QString &filePath, const QString &content);
  bool indexFileFromDisk(const QString &filePath);
  void removeFile(const QString &filePath);
  void renameFile(const QString &oldPath, const QString &newPath);

  void indexIncludesRecursive(const QString &entryFile,
                              const QString &entryContent,
                              int maxDepth = 5);
  void indexNativeDirectory(const QString &includeDir);
  bool indexSingleFileIfNeeded(const QString &filePath);

  // Queries
  QVector<PawnSymbol> symbolsInFile(const QString &filePath) const;
  QVector<PawnSymbol> findDefinitions(const QString &symbolName,
                                      const QString &contextFile = QString()) const;
  bool firstSymbolInfo(const QString &symbolName,
                       PawnSymbolKind &kindOut,
                       QString &signatureOut) const;
  QVector<PawnSymbol> allNatives() const;
  QVector<PawnSymbol> searchSymbols(const QString &prefix,
                                    const QString &contextFile = QString(),
                                    int maxResults = 60) const;
  QVector<PawnReference> findReferences(const QString &symbolName,
                                        const QHash<QString, QString> &openBuffers) const;

  PawnIncludeNode buildIncludeGraph(const QString &entryFile,
                                    const QString &entryContent = QString()) const;
  QVector<PawnIncludeDirective> includesInFile(const QString &filePath) const;
  QStringList findPossiblyUnusedIncludes(const QString &entryFile,
                                         const QString &entryContent) const;

  // Resolution helper
  QString resolveIncludePath(const QString &rawPath,
                             bool isAngled,
                             const QString &baseFilePath,
                             QStringList *ambiguousOut = nullptr) const;

  // Compiler output diagnostic parser (classic + modern Pawn formats)
  static QVector<PawnProblem> parseCompilerOutput(const QString &outputText,
                                                  const QString &baseDir);

  // Hover tooltip HTML builder (only displays verified metadata)
  static QString formatHoverHtml(const PawnSymbol &sym,
                                 bool isDark,
                                 bool isModern);

  static QString normalizePathKey(const QString &path);

 private:
  struct FileIndexEntry {
    QString filePath;
    uint contentHash = 0;
    QDateTime lastModified;
    QVector<PawnSymbol> symbols;
    QVector<PawnIncludeDirective> includes;
  };

  void parseSourceIntoEntry(const QString &filePath,
                            const QString &content,
                            FileIndexEntry &entry) const;
  void rebuildNameLookup();
  void updateNameLookupForFile(const QString &fileKey,
                               const QVector<PawnSymbol> &oldSymbols,
                               const QVector<PawnSymbol> &newSymbols);
  void buildIncludeGraphRecursive(const QString &currentFile,
                                  const QString &overrideContent,
                                  QSet<QString> &ancestors,
                                  QSet<QString> &expandedFiles,
                                  int &totalNodes,
                                  int depth,
                                  PawnIncludeNode &outNode) const;
  QVector<PawnIncludeDirective> extractIncludesFast(const QString &filePath,
                                                    const QString &content) const;
  void indexIncludesRecursiveInternal(const QString &filePath,
                                      const QString &content,
                                      QSet<QString> &visited,
                                      int depth,
                                      int maxDepth);

  QString projectRoot_;
  QStringList extraIncludeDirs_;
  QHash<QString, FileIndexEntry> files_;
  mutable QHash<QString, QVector<PawnIncludeDirective>> fastIncludeCache_;
  QHash<QString, QVector<QString>> nameToFileKeys_;
};

#endif // PAWNINTELLIGENCE_H
