#pragma once

#include <QHash>
#include <QImage>
#include <QQuickImageProvider>
#include <QReadWriteLock>

class MeetingVideoProvider final : public QQuickImageProvider
{
public:
    MeetingVideoProvider();

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

    void updateFrame(quint32 userId, const QImage &frame);
    void removeFrame(quint32 userId);
    void clear();

private:
    mutable QReadWriteLock m_lock;
    QHash<quint32, QImage> m_frames;
};
