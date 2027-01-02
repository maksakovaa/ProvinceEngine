#include "SdlVideoDecoder.h"

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
#include <libswscale/swscale.h>
}

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

struct SdlVideoDecoder::Impl
{
    struct DecodedFrame
    {
        std::vector<std::uint8_t> pixels;
        std::int64_t timestampMs = 0;
    };

    SDL_Renderer* renderer = nullptr;
    SDL_Texture* output = nullptr;
    int width = 0;
    int height = 0;
    std::thread worker;
    mutable std::mutex mutex;
    std::condition_variable changed;
    std::deque<DecodedFrame> frames;
    std::string error;
    bool stopping = false;
    bool finished = false;
    bool ready = false;
    std::uint64_t startedAt = 0;
    static constexpr std::size_t MaxQueuedFrames = 4;

    explicit Impl(SDL_Renderer* value) : renderer(value) {}
    ~Impl() { close(); }

    void setError(std::string value)
    {
        std::lock_guard lock(mutex);
        if (error.empty())
            error = std::move(value);
        finished = true;
        changed.notify_all();
    }

    bool isStopping()
    {
        std::lock_guard lock(mutex);
        return stopping;
    }

    void close() noexcept
    {
        {
            std::lock_guard lock(mutex);
            stopping = true;
        }
        changed.notify_all();
        if (worker.joinable())
            worker.join();
        if (output)
            SDL_DestroyTexture(output);
        output = nullptr;
        std::lock_guard lock(mutex);
        frames.clear();
        finished = false;
        ready = false;
        stopping = false;
        width = 0;
        height = 0;
    }

    void decode(const std::filesystem::path& path) noexcept
    {
        AVFormatContext* format = nullptr;
        AVCodecContext* codec = nullptr;
        AVPacket* packet = nullptr;
        AVFrame* frame = nullptr;
        SwsContext* scaler = nullptr;
        int streamIndex = -1;

        auto cleanup = [&] {
            if (scaler) sws_freeContext(scaler);
            if (packet) av_packet_free(&packet);
            if (frame) av_frame_free(&frame);
            if (codec) avcodec_free_context(&codec);
            if (format) avformat_close_input(&format);
        };

        const auto encoded = path.u8string();
        const char* filename = reinterpret_cast<const char*>(encoded.c_str());
        if (avformat_open_input(&format, filename, nullptr, nullptr) < 0
            || avformat_find_stream_info(format, nullptr) < 0)
        {
            cleanup();
            setError("Unable to open video or inspect its streams");
            return;
        }

        const AVCodec* decoder = nullptr;
        streamIndex = av_find_best_stream(
            format, AVMEDIA_TYPE_VIDEO, -1, -1, &decoder, 0);
        if (streamIndex < 0 || !decoder)
        {
            cleanup();
            setError("Video file has no decodable video stream");
            return;
        }

        AVStream* stream = format->streams[streamIndex];
        codec = avcodec_alloc_context3(decoder);
        if (!codec
            || avcodec_parameters_to_context(codec, stream->codecpar) < 0
            || avcodec_open2(codec, decoder, nullptr) < 0)
        {
            cleanup();
            setError("Unable to initialize video decoder");
            return;
        }

        packet = av_packet_alloc();
        frame = av_frame_alloc();
        if (!packet || !frame || codec->width <= 0 || codec->height <= 0)
        {
            cleanup();
            setError("Unable to allocate video decode buffers");
            return;
        }

        const int frameWidth = codec->width;
        const int frameHeight = codec->height;
        {
            std::lock_guard lock(mutex);
            width = frameWidth;
            height = frameHeight;
            ready = true;
        }
        changed.notify_all();

        const auto streamDuration = stream->duration != AV_NOPTS_VALUE
            ? av_rescale_q(stream->duration, stream->time_base, AVRational{1, 1000})
            : (format->duration != AV_NOPTS_VALUE ? format->duration / 1000 : 0);
        const auto firstPts = stream->start_time == AV_NOPTS_VALUE ? 0 : stream->start_time;
        std::int64_t loopOffset = 0;
        std::int64_t lastRelativeMs = 0;
        bool sentFlush = false;
        while (!isStopping())
        {
            int result = avcodec_receive_frame(codec, frame);
            if (result == 0)
            {
                const auto pts = frame->best_effort_timestamp;
                const auto relativeMs = pts == AV_NOPTS_VALUE
                    ? lastRelativeMs
                    : av_rescale_q(pts - firstPts, stream->time_base, AVRational{1, 1000});
                lastRelativeMs = std::max(lastRelativeMs, relativeMs);
                if (!scaler)
                {
                    scaler = sws_getContext(
                        frame->width, frame->height,
                        static_cast<AVPixelFormat>(frame->format),
                        frameWidth, frameHeight, AV_PIX_FMT_RGBA,
                        SWS_BILINEAR, nullptr, nullptr, nullptr);
                    if (!scaler)
                    {
                        cleanup();
                        setError("Unable to initialize video frame conversion");
                        return;
                    }
                }
                if (frame->width != frameWidth || frame->height != frameHeight)
                {
                    cleanup();
                    setError("Video changes frame dimensions during playback");
                    return;
                }

                DecodedFrame decoded;
                decoded.timestampMs = loopOffset + std::max<std::int64_t>(0, relativeMs);
                decoded.pixels.resize(static_cast<std::size_t>(frameWidth)
                                      * static_cast<std::size_t>(frameHeight) * 4);
                std::uint8_t* planes[] = {decoded.pixels.data(), nullptr, nullptr, nullptr};
                int strides[] = {frameWidth * 4, 0, 0, 0};
                if (sws_scale(scaler, frame->data, frame->linesize, 0, frameHeight,
                              planes, strides) <= 0)
                {
                    cleanup();
                    setError("Unable to convert decoded video frame");
                    return;
                }

                {
                    std::unique_lock lock(mutex);
                    changed.wait(lock, [&] {
                        return stopping || frames.size() < MaxQueuedFrames;
                    });
                    if (stopping)
                        break;
                    frames.push_back(std::move(decoded));
                }
                changed.notify_all();
                av_frame_unref(frame);
                continue;
            }

            if (result == AVERROR_EOF)
            {
                const auto seekTarget = stream->start_time == AV_NOPTS_VALUE ? 0 : stream->start_time;
                if (av_seek_frame(format, streamIndex, seekTarget, AVSEEK_FLAG_BACKWARD) < 0)
                {
                    cleanup();
                    setError("Unable to rewind video stream");
                    return;
                }
                avcodec_flush_buffers(codec);
                const auto fallbackDuration = std::max<std::int64_t>(lastRelativeMs + 1, 1);
                loopOffset += streamDuration > 0 ? streamDuration : fallbackDuration;
                lastRelativeMs = 0;
                sentFlush = false;
                continue;
            }

            if (result != AVERROR(EAGAIN))
            {
                cleanup();
                setError("Video decoder failed while receiving a frame");
                return;
            }

            bool submitted = false;
            while (!isStopping() && av_read_frame(format, packet) >= 0)
            {
                if (packet->stream_index == streamIndex)
                {
                    result = avcodec_send_packet(codec, packet);
                    av_packet_unref(packet);
                    if (result < 0)
                    {
                        cleanup();
                        setError("Unable to submit video packet to decoder");
                        return;
                    }
                    submitted = true;
                    break;
                }
                av_packet_unref(packet);
            }

            if (!submitted && !sentFlush)
            {
                avcodec_send_packet(codec, nullptr);
                sentFlush = true;
            }
        }

        cleanup();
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
    d.close();
    if (!d.renderer)
    {
        std::lock_guard lock(d.mutex);
        d.error = "SDL renderer is not configured";
        return false;
    }

    {
        std::lock_guard lock(d.mutex);
        d.error.clear();
        d.stopping = false;
        d.finished = false;
        d.ready = false;
    }

    d.worker = std::thread([&d, path] { d.decode(path); });

    {
        std::unique_lock lock(d.mutex);
        d.changed.wait(lock, [&] {
            return d.ready || d.finished || d.stopping;
        });
        if (!d.ready)
        {
            const auto message = d.error.empty()
                ? "Video decoder could not be started" : d.error;
            lock.unlock();
            d.close();
            std::lock_guard errorLock(d.mutex);
            d.error = message;
            return false;
        }
    }

    d.output = SDL_CreateTexture(
        d.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING,
        d.width, d.height);
    if (!d.output)
    {
        d.close();
        std::lock_guard lock(d.mutex);
        d.error = "Unable to create SDL video texture";
        return false;
    }

    {
        std::unique_lock lock(d.mutex);
        d.changed.wait(lock, [&] {
            return !d.frames.empty() || d.finished || d.stopping;
        });
        if (d.frames.empty())
        {
            const auto message = d.error.empty()
                ? "Video contains no decodable frames" : d.error;
            lock.unlock();
            d.close();
            std::lock_guard errorLock(d.mutex);
            d.error = message;
            return false;
        }
        const auto& first = d.frames.front();
        if (!SDL_UpdateTexture(d.output, nullptr, first.pixels.data(), d.width * 4))
        {
            lock.unlock();
            d.close();
            std::lock_guard errorLock(d.mutex);
            d.error = "Unable to upload initial video frame";
            return false;
        }
        d.frames.pop_front();
        d.startedAt = SDL_GetTicks();
    }
    d.changed.notify_all();
    return true;
}

void SdlVideoDecoder::update() noexcept
{
    auto& d = *m_impl;
    if (!d.output)
        return;

    const auto now = SDL_GetTicks();
    const auto elapsed = now >= d.startedAt ? now - d.startedAt : 0;
    std::unique_lock lock(d.mutex);
    while (!d.frames.empty()
           && d.frames.front().timestampMs <= static_cast<std::int64_t>(elapsed))
    {
        auto frame = std::move(d.frames.front());
        d.frames.pop_front();
        if (!SDL_UpdateTexture(d.output, nullptr, frame.pixels.data(), d.width * 4))
        {
            if (d.error.empty())
                d.error = "Unable to upload decoded video frame";
            d.finished = true;
            break;
        }
    }
    lock.unlock();
    d.changed.notify_all();
}

SDL_Texture* SdlVideoDecoder::texture() const noexcept
{
    return m_impl->output;
}

std::string SdlVideoDecoder::lastError() const
{
    std::lock_guard lock(m_impl->mutex);
    return m_impl->error;
}
