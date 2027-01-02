#include "SdlVideoDecoder.h"

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
#include <libswscale/swscale.h>
}

#include <algorithm>
#include <cstdint>
#include <limits>
#include <vector>

struct SdlVideoDecoder::Impl
{
    SDL_Renderer* renderer = nullptr;
    AVFormatContext* format = nullptr;
    AVCodecContext* codec = nullptr;
    AVPacket* packet = nullptr;
    AVFrame* frame = nullptr;
    SwsContext* scaler = nullptr;
    SDL_Texture* output = nullptr;
    int streamIndex = -1;
    AVRational timeBase{0, 1};
    std::int64_t firstPts = AV_NOPTS_VALUE;
    std::int64_t lastPts = AV_NOPTS_VALUE;
    std::int64_t pendingTimeMs = 0;
    std::int64_t loopOffsetMs = 0;
    std::int64_t durationMs = 0;
    std::uint64_t startedAt = 0;
    bool demuxEnded = false;
    bool pending = false;
    std::string error;

    explicit Impl(SDL_Renderer* value) : renderer(value) {}
    ~Impl() { close(); }

    void close() noexcept
    {
        if (output) SDL_DestroyTexture(output);
        output = nullptr;
        if (scaler) sws_freeContext(scaler);
        scaler = nullptr;
        if (packet) av_packet_free(&packet);
        if (frame) av_frame_free(&frame);
        if (codec) avcodec_free_context(&codec);
        if (format) avformat_close_input(&format);
        streamIndex = -1;
        pending = false;
    }

    bool rewind() noexcept
    {
        AVStream* stream = format->streams[streamIndex];
        const auto target = stream->start_time == AV_NOPTS_VALUE ? 0 : stream->start_time;
        if (av_seek_frame(format, streamIndex, target, AVSEEK_FLAG_BACKWARD) < 0)
            return false;
        avcodec_flush_buffers(codec);
        demuxEnded = false;
        return true;
    }

    bool decodeNext() noexcept
    {
        for (;;)
        {
            int result = avcodec_receive_frame(codec, frame);
            if (result == 0)
            {
                const auto pts = frame->best_effort_timestamp;
                if (pts != AV_NOPTS_VALUE && lastPts != AV_NOPTS_VALUE && pts < lastPts)
                    loopOffsetMs += std::max<std::int64_t>(
                        durationMs, av_rescale_q(lastPts - firstPts, timeBase, AVRational{1, 1000}) + 33);
                if (firstPts == AV_NOPTS_VALUE)
                    firstPts = pts == AV_NOPTS_VALUE ? 0 : pts;
                lastPts = pts == AV_NOPTS_VALUE ? lastPts : pts;
                pendingTimeMs = pts == AV_NOPTS_VALUE
                    ? loopOffsetMs + (lastPts == AV_NOPTS_VALUE ? 0 :
                        av_rescale_q(lastPts - firstPts, timeBase, AVRational{1, 1000}))
                    : loopOffsetMs + av_rescale_q(pts - firstPts, timeBase, AVRational{1, 1000});
                pending = true;
                return true;
            }
            if (result == AVERROR_EOF)
            {
                if (!rewind()) return false;
                continue;
            }
            if (result != AVERROR(EAGAIN))
                return false;

            bool submitted = false;
            while (av_read_frame(format, packet) >= 0)
            {
                if (packet->stream_index == streamIndex)
                {
                    result = avcodec_send_packet(codec, packet);
                    av_packet_unref(packet);
                    if (result < 0) return false;
                    submitted = true;
                    break;
                }
                av_packet_unref(packet);
            }
            if (!submitted)
            {
                if (demuxEnded) return false;
                demuxEnded = true;
                if (avcodec_send_packet(codec, nullptr) < 0)
                    return false;
            }
        }
    }

    bool uploadFrame() noexcept
    {
        const int width = codec->width;
        const int height = codec->height;
        std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width) * height * 4);
        std::uint8_t* planes[] = {pixels.data(), nullptr, nullptr, nullptr};
        int strides[] = {width * 4, 0, 0, 0};
        if (sws_scale(scaler, frame->data, frame->linesize, 0, height,
                      planes, strides) <= 0)
            return false;
        return SDL_UpdateTexture(output, nullptr, pixels.data(), width * 4);
    }
};

SdlVideoDecoder::SdlVideoDecoder(SDL_Renderer* renderer)
    : m_impl(std::make_unique<Impl>(renderer))
{
}

SdlVideoDecoder::~SdlVideoDecoder() = default;

bool SdlVideoDecoder::open(const std::filesystem::path& path)
{
    auto& d = *m_impl;
    d.error.clear();
    if (!d.renderer)
    {
        d.error = "SDL renderer is not configured";
        return false;
    }
    const auto encoded = path.u8string();
    const char* filename = reinterpret_cast<const char*>(encoded.c_str());
    if (avformat_open_input(&d.format, filename, nullptr, nullptr) < 0
        || avformat_find_stream_info(d.format, nullptr) < 0)
    {
        d.error = "Unable to open video or inspect its streams";
        d.close();
        return false;
    }

    const AVCodec* decoder = nullptr;
    d.streamIndex = av_find_best_stream(
        d.format, AVMEDIA_TYPE_VIDEO, -1, -1, &decoder, 0);
    if (d.streamIndex < 0 || !decoder)
    {
        d.error = "Video file has no decodable video stream";
        d.close();
        return false;
    }
    AVStream* stream = d.format->streams[d.streamIndex];
    d.timeBase = stream->time_base;
    if (stream->duration != AV_NOPTS_VALUE)
        d.durationMs = av_rescale_q(stream->duration, stream->time_base, AVRational{1, 1000});
    else if (d.format->duration != AV_NOPTS_VALUE)
        d.durationMs = d.format->duration / 1000;

    d.codec = avcodec_alloc_context3(decoder);
    if (!d.codec
        || avcodec_parameters_to_context(d.codec, stream->codecpar) < 0
        || avcodec_open2(d.codec, decoder, nullptr) < 0)
    {
        d.error = "Unable to initialize video decoder";
        d.close();
        return false;
    }
    d.packet = av_packet_alloc();
    d.frame = av_frame_alloc();
    if (!d.packet || !d.frame)
    {
        d.error = "Unable to allocate video decode buffers";
        d.close();
        return false;
    }
    if (!d.decodeNext())
    {
        d.error = "Video contains no decodable frames";
        d.close();
        return false;
    }
    const int width = d.codec->width;
    const int height = d.codec->height;
    if (width <= 0 || height <= 0)
    {
        d.error = "Video frame dimensions are invalid";
        d.close();
        return false;
    }
    d.output = SDL_CreateTexture(
        d.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, width, height);
    d.scaler = sws_getContext(
        width, height, static_cast<AVPixelFormat>(d.frame->format), width, height, AV_PIX_FMT_RGBA,
        SWS_BILINEAR, nullptr, nullptr, nullptr);
    if (!d.output || !d.scaler || !d.uploadFrame())
    {
        d.error = "Unable to create or populate video texture";
        d.close();
        return false;
    }
    d.startedAt = SDL_GetTicks();
    av_frame_unref(d.frame);
    d.pending = false;
    if (!d.decodeNext())
    {
        d.error = "Unable to decode the next video frame";
        d.close();
        return false;
    }
    return true;
}

void SdlVideoDecoder::update() noexcept
{
    auto& d = *m_impl;
    if (!d.pending || !d.output) return;
    const auto now = SDL_GetTicks();
    const auto elapsed = now >= d.startedAt ? now - d.startedAt : 0;
    for (int count = 0; count < 8 && d.pending; ++count)
    {
        if (d.pendingTimeMs > static_cast<std::int64_t>(elapsed))
            break;
        if (!d.uploadFrame())
        {
            d.error = "Unable to upload decoded video frame";
            d.pending = false;
            break;
        }
        av_frame_unref(d.frame);
        d.pending = false;
        if (!d.decodeNext())
        {
            d.error = "Video decoding stopped unexpectedly";
            break;
        }
    }
}

SDL_Texture* SdlVideoDecoder::texture() const noexcept { return m_impl->output; }
const std::string& SdlVideoDecoder::lastError() const noexcept { return m_impl->error; }
