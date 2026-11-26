#ifndef WFSPROJECTDOCUMENT_H
#define WFSPROJECTDOCUMENT_H
#include "projectrules.h"
#include <QByteArray>
#include <QString>
#include <QStringList>

namespace WfsProject {
// The project contains references, never media bytes. Parsing never mutates output on error.
bool decode(const QByteArray &json, const QString &projectPath, Document *out, QString *error);
QByteArray encode(const Document &doc, const QString &projectPath);
bool read(const QString &path, Document *out, QString *error);
bool write(const QString &path, const Document &doc, QString *error);
QStringList missingSources(const Document &doc);
QByteArray contentFingerprint(Document doc); // Excludes selection/navigation, not clip edits.
}
#endif
