#ifndef WFS_PROCESS_READ_H
#define WFS_PROCESS_READ_H

#include <QByteArray>
#include <QProcess>

namespace WfsProcessRead {
// A process which has never started (or whose device has been closed)
// must not be read. Do NOT test state()==Running: QProcess deliberately
// retains readable output after a child finishes, including nonzero exits.
// As with QProcess itself, call these only on the process's owning thread.
inline QByteArray standardOutput(QProcess &process)
{
    return process.isReadable() ? process.readAllStandardOutput() : QByteArray{};
}
inline QByteArray standardError(QProcess &process)
{
    return process.isReadable() ? process.readAllStandardError() : QByteArray{};
}
inline void discard(QProcess &process)
{
    standardOutput(process);
    standardError(process);
}
}
#endif
