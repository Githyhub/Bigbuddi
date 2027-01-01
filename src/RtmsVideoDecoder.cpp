#include "RtmsVideoDecoder.h"
#include <QBuffer>
#include <QImageReader>
extern "C" {
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
}
#include <cstring>
#include <vector>

struct RtmsVideoDecoder::Impl {
    Codec codec;
    AVCodecContext *context = nullptr;
    AVCodecParserContext *parser = nullptr;
    AVFrame *frame = av_frame_alloc();
    SwsContext *scaler = nullptr;
    explicit Impl(Codec value) : codec(value) {
        if (codec == Codec::H264) {
            const auto *decoder = avcodec_find_decoder(AV_CODEC_ID_H264);
            context = avcodec_alloc_context3(decoder);
            parser = av_parser_init(AV_CODEC_ID_H264);
            if (context) {
                context->thread_count = 1;
                if (!decoder || avcodec_open2(context, decoder, nullptr) < 0)
                    avcodec_free_context(&context);
            }
        }
    }
    ~Impl() {
        sws_freeContext(scaler);
        av_frame_free(&frame);
        av_parser_close(parser);
        avcodec_free_context(&context);
    }
    bool receive(const FrameHandler &deliver) {
        int result;
        while ((result = avcodec_receive_frame(context, frame)) >= 0) {
            if (frame->width <= 0 || frame->height <= 0 || frame->width > 4096 || frame->height > 2160)
                return false;
            scaler = sws_getCachedContext(scaler, frame->width, frame->height,
                static_cast<AVPixelFormat>(frame->format), frame->width, frame->height,
                AV_PIX_FMT_RGB24, SWS_BILINEAR, nullptr, nullptr, nullptr);
            if (!scaler) return false;
            QImage image(frame->width, frame->height, QImage::Format_RGB888);
            if (image.isNull()) return false;
            uint8_t *planes[] = {image.bits(), nullptr, nullptr, nullptr};
            int strides[] = {static_cast<int>(image.bytesPerLine()), 0, 0, 0};
            sws_scale(scaler, frame->data, frame->linesize, 0, frame->height, planes, strides);
            deliver(image); // QImage owns the pixels beyond the callback.
        }
        return result == AVERROR(EAGAIN) || result == AVERROR_EOF;
    }
    bool packet(uint8_t *data, int size, const FrameHandler &deliver) {
        AVPacket *packet = av_packet_alloc();
        if (!packet) return false;
        packet->data = data;
        packet->size = size;
        const int result = avcodec_send_packet(context, packet);
        // Parser owns packet bytes; av_packet_free must not free them.
        packet->data = nullptr;
        packet->size = 0;
        av_packet_free(&packet);
        return result >= 0 && receive(deliver);
    }
};

RtmsVideoDecoder::RtmsVideoDecoder(Codec codec) : d(std::make_unique<Impl>(codec)) {}
RtmsVideoDecoder::~RtmsVideoDecoder() = default;

bool RtmsVideoDecoder::decode(const unsigned char *data, int size, const FrameHandler &deliver)
{
    if (!data || size <= 0 || size > 16 * 1024 * 1024) return false;
    if (d->codec == Codec::Jpeg) {
        QByteArray bytes(reinterpret_cast<const char *>(data), size);
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer, "JPEG");
        const auto dimensions = reader.size();
        if (!dimensions.isValid() || dimensions.width() > 4096 || dimensions.height() > 2160)
            return false;
        const auto image = reader.read();
        if (image.isNull()) return false;
        deliver(image);
        return true;
    }
    if (!d->context || !d->parser || !d->frame) return false;
    // FFmpeg's parser requires zero padding even when input comes from an SDK callback.
    std::vector<uint8_t> padded(size + AV_INPUT_BUFFER_PADDING_SIZE, 0);
    std::memcpy(padded.data(), data, size);
    auto *cursor = padded.data();
    while (size > 0) {
        uint8_t *packet = nullptr;
        int packetSize = 0;
        const int consumed = av_parser_parse2(d->parser, d->context, &packet, &packetSize,
            cursor, size, AV_NOPTS_VALUE, AV_NOPTS_VALUE, 0);
        if (consumed < 0) return false;
        if (packetSize && !d->packet(packet, packetSize, deliver)) return false;
        if (!consumed && !packetSize) return false;
        cursor += consumed;
        size -= consumed;
    }
    return true;
}

void RtmsVideoDecoder::flush(const FrameHandler &deliver)
{
    if (!d->context || !d->parser) return;
    uint8_t *packet = nullptr;
    int size = 0;
    av_parser_parse2(d->parser, d->context, &packet, &size, nullptr, 0,
                     AV_NOPTS_VALUE, AV_NOPTS_VALUE, 0);
    if (size) d->packet(packet, size, deliver);
    avcodec_send_packet(d->context, nullptr);
    d->receive(deliver);
}
