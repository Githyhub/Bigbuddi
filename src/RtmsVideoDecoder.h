#pragma once
#include <QImage>
#include <functional>
#include <memory>

// RTMS supplies encoded data, not the Meeting SDK's I420 buffers.
class RtmsVideoDecoder final
{
public:
    enum class Codec { Jpeg, H264 };
    using FrameHandler = std::function<void(const QImage &)>;
    explicit RtmsVideoDecoder(Codec codec);
    ~RtmsVideoDecoder();
    bool decode(const unsigned char *data, int size, const FrameHandler &deliver);
    void flush(const FrameHandler &deliver);
private:
    struct Impl;
    std::unique_ptr<Impl> d;
};
