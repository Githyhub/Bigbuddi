#include "MeetingVideoProvider.h"

#include <QColor>
#include <QReadLocker>
#include <QWriteLocker>

MeetingVideoProvider::MeetingVideoProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage MeetingVideoProvider::requestImage(const QString &id,
                                          QSize *size,
                                          const QSize &requestedSize)
{
    bool validId = false;
    const quint32 userId = id.section(QLatin1Char('?'), 0, 0).toUInt(&validId);

    QImage frame;
    if (validId) {
        QReadLocker locker(&m_lock);
        frame = m_frames.value(userId);
    }

    if (frame.isNull()) {
        frame = QImage(16, 9, QImage::Format_RGB32);
        frame.fill(QColor(QStringLiteral("#111827")));
    }

    if (size) {
        *size = frame.size();
    }
    if (requestedSize.isValid() && frame.size() != requestedSize) {
        return frame.scaled(requestedSize, Qt::KeepAspectRatio, Qt::FastTransformation);
    }
    return frame;
}

void MeetingVideoProvider::updateFrame(quint32 userId, const QImage &frame)
{
    if (userId == 0 || frame.isNull()) {
        return;
    }
    QWriteLocker locker(&m_lock);
    m_frames.insert(userId, frame);
}

void MeetingVideoProvider::removeFrame(quint32 userId)
{
    QWriteLocker locker(&m_lock);
    m_frames.remove(userId);
}

void MeetingVideoProvider::clear()
{
    QWriteLocker locker(&m_lock);
    m_frames.clear();
}
