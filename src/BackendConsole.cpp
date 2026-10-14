#include "BackendConsole.h"
#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QRegularExpression>
#include <cstdio>
#ifdef Q_OS_UNIX
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace {
constexpr int maximumLines = 2000;
constexpr int maximumLineBytes = 8192;
}

BackendConsole::BackendConsole(const QString &path, QObject *parent)
    : QAbstractListModel(parent), m_path(path), m_reader(path)
{
#ifdef Q_OS_UNIX
    if (QDir().mkpath(QFileInfo(path).absolutePath())) {
        // Keep recent history on disk; new windows show only the current session.
        if (QFileInfo(path).size() > 5 * 1024 * 1024) {
            QFile::remove(path + QStringLiteral(".1"));
            QFile::rename(path, path + QStringLiteral(".1"));
        }
        const int output = ::open(QFile::encodeName(path).constData(),
            O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC | O_NOFOLLOW, 0600);
        if (output >= 0) {
            struct stat info {};
            if (::fstat(output, &info) == 0 && S_ISREG(info.st_mode)) {
                ::fchmod(output, 0600);
                m_originalOut = ::dup(STDOUT_FILENO);
                m_originalError = ::dup(STDERR_FILENO);
                std::fflush(stdout);
                std::fflush(stderr);
                if (m_originalOut >= 0 && m_originalError >= 0
                    && m_reader.open(QIODevice::ReadOnly)) {
                    m_reader.seek(m_reader.size());
                    m_capturing = ::dup2(output, STDOUT_FILENO) >= 0
                        && ::dup2(output, STDERR_FILENO) >= 0;
                    if (!m_capturing) {
                        ::dup2(m_originalOut, STDOUT_FILENO);
                        ::dup2(m_originalError, STDERR_FILENO);
                    } else {
                        std::setvbuf(stdout, nullptr, _IOLBF, 0);
                        std::setvbuf(stderr, nullptr, _IONBF, 0);
                    }
                }
            }
            ::close(output);
        }
    }
#endif
    append({m_capturing
        ? QStringLiteral("[Console] Capturing app + native SDK stdout/stderr. Read-only; no shell commands are executed.")
        : QStringLiteral("[ERROR] Output capture unavailable; check log-directory permissions. Original terminal logging is unchanged.")});
    m_timer.setInterval(200);
    connect(&m_timer, &QTimer::timeout, this, &BackendConsole::drain);
    if (m_capturing) m_timer.start();
}

BackendConsole::~BackendConsole()
{
    m_timer.stop();
    std::fflush(stdout);
    std::fflush(stderr);
    drain();
#ifdef Q_OS_UNIX
    if (m_capturing) {
        ::dup2(m_originalOut, STDOUT_FILENO);
        ::dup2(m_originalError, STDERR_FILENO);
    }
    if (m_originalOut >= 0) ::close(m_originalOut);
    if (m_originalError >= 0) ::close(m_originalError);
#endif
}

int BackendConsole::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_lines.size();
}

QVariant BackendConsole::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_lines.size()) return {};
    const QString &line = m_lines.at(index.row());
    if (role == LineRole) return line;
    if (role == ColorRole) {
        if (line.contains(QStringLiteral("ERROR"), Qt::CaseInsensitive)
            || line.contains(QStringLiteral("FATAL")) || line.contains(QStringLiteral("failed"), Qt::CaseInsensitive)) return QStringLiteral("#ff8b8b");
        if (line.contains(QStringLiteral("WARN"))) return QStringLiteral("#ffd580");
        return QStringLiteral("#d6e2f0");
    }
    return {};
}

QHash<int, QByteArray> BackendConsole::roleNames() const
{
    return {{LineRole, "logLine"}, {ColorRole, "logColor"}};
}

QString BackendConsole::redact(QString line)
{
    static const QRegularExpression ansi(QStringLiteral("\x1b\\[[0-?]*[ -/]*[@-~]"));
    static const QRegularExpression jwt(QStringLiteral("\\beyJ[A-Za-z0-9_-]+\\.[A-Za-z0-9_-]+\\.[A-Za-z0-9_-]+\\b"));
    static const QRegularExpression secret(QStringLiteral(
        "((?:client[_-]?secret|client[_-]?id|sdk[_-]?secret|password|passcode|jwt[_-]?token|access[_-]?token|refresh[_-]?token|authorization|userzak|zak|app_privilege_token|onbehalftoken)\\s*[\\\"']?\\s*[:=]\\s*)(?:\\\"[^\\\"]*\\\"|'[^']*'|[^\\s,;&]+)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression bearer(QStringLiteral("\\bBearer\\s+[A-Za-z0-9._~-]+"), QRegularExpression::CaseInsensitiveOption);
    line.remove(ansi);
    line.replace(bearer, QStringLiteral("Bearer [REDACTED]"));
    line.replace(jwt, QStringLiteral("[JWT REDACTED]"));
    line.replace(secret, QStringLiteral("\\1[REDACTED]"));
    return line;
}

void BackendConsole::append(QStringList lines)
{
    if (lines.isEmpty()) return;
    if (lines.size() > maximumLines) lines = lines.mid(lines.size() - maximumLines);
    const int excess = m_lines.size() + lines.size() - maximumLines;
    if (excess > 0) {
        beginRemoveRows({}, 0, excess - 1);
        m_lines.erase(m_lines.begin(), m_lines.begin() + excess);
        endRemoveRows();
    }
    const int first = m_lines.size();
    beginInsertRows({}, first, first + lines.size() - 1);
    m_lines.append(lines);
    endInsertRows();
    emit batchAppended();
}

void BackendConsole::drain()
{
    if (!m_reader.isOpen()) return;
    if (m_reader.pos() > m_reader.size()) {
        m_reader.seek(0);
        m_partial.clear();
    }
    // Bounded per-tick work even if a native library becomes very noisy.
    m_partial.append(m_reader.read(64 * 1024));
    QStringList lines;
    qsizetype newline;
    while ((newline = m_partial.indexOf('\n')) >= 0) {
        QByteArray bytes = m_partial.left(newline);
        m_partial.remove(0, newline + 1);
        if (m_discardLongLine) { m_discardLongLine = false; continue; }
        if (bytes.endsWith('\r')) bytes.chop(1);
        QString line = redact(QString::fromUtf8(bytes));
        if (line.size() > maximumLineBytes) line = line.left(maximumLineBytes) + QStringLiteral(" [line truncated]");
        if (!line.isEmpty()) lines.append(line);
    }
    if (m_partial.size() > 64 * 1024) {
        m_partial.clear();
        m_discardLongLine = true;
        lines.append(QStringLiteral("[WARN][Console] Oversized unterminated native output discarded."));
    }
    append(lines);
}

void BackendConsole::clear()
{
    beginResetModel();
    m_lines.clear();
    endResetModel();
    // Clearing the screen never removes the persisted diagnostic file.
}

void BackendConsole::copyAll()
{
    QGuiApplication::clipboard()->setText(m_lines.join(QLatin1Char('\n')));
}
