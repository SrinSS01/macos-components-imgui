#include "movie.hpp"
#include <SDL3/SDL.h>
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <filesystem>
#include <vector>

namespace {
// Keep independent demux positions so audio can queue ahead without retaining
// a potentially large number of decoded video frames, even when scrubbing.
struct Track {
  AVIOContext *file = nullptr;
  AVFormatContext *format = nullptr;
  AVCodecContext *codec = nullptr;
  AVStream *stream = nullptr;
  AVPacket *packet = av_packet_alloc();
  AVFrame *frame = av_frame_alloc();
  double origin = 0, pts = 0, next = 0;
  bool ready = false, eof = false;

  ~Track() {
    av_packet_free(&packet);
    av_frame_free(&frame);
    avcodec_free_context(&codec);
    avformat_close_input(&format);
    avio_closep(&file);
  }

  bool open(const std::string &url, AVMediaType type) {
    if (!packet || !frame || avio_open(&file, url.c_str(), AVIO_FLAG_READ) < 0)
      return false;
    format = avformat_alloc_context();
    if (!format)
      return false;
    format->pb = file;
    format->flags |= AVFMT_FLAG_CUSTOM_IO;
    // Permit single-file containers only. Do not let demuxers open referenced
    // files, network streams, playlists, or image sequences.
    format->io_open = [](AVFormatContext *, AVIOContext **, const char *, int,
                         AVDictionary **) { return AVERROR(EPERM); };
    AVDictionary *options = nullptr;
    av_dict_set(&options, "format_whitelist",
                "mov,mp4,m4a,3gp,3g2,mj2,matroska,webm,avi,mpegts,mpeg,flv,ogg", 0);
    int status = avformat_open_input(&format, url.c_str(), nullptr, &options);
    av_dict_free(&options);
    if (status < 0 || avformat_find_stream_info(format, nullptr) < 0)
      return false;
    const AVCodec *decoder = nullptr;
    int index = av_find_best_stream(format, type, -1, -1, &decoder, 0);
    if (index < 0)
      return false;
    stream = format->streams[index];
    codec = avcodec_alloc_context3(decoder);
    if (!codec || avcodec_parameters_to_context(codec, stream->codecpar) < 0)
      return false;
    codec->pkt_timebase = stream->time_base;
    codec->thread_count = 2;
    if (avcodec_open2(codec, decoder, nullptr) < 0)
      return false;
    if (format->start_time != AV_NOPTS_VALUE)
      origin = double(format->start_time) / AV_TIME_BASE;
    return true;
  }

  bool seek(double seconds) {
    int64_t timestamp = std::llround((seconds + origin) / av_q2d(stream->time_base));
    if (av_seek_frame(format, stream->index, timestamp, AVSEEK_FLAG_BACKWARD) < 0)
      return false;
    avcodec_flush_buffers(codec);
    av_frame_unref(frame);
    ready = eof = false;
    next = seconds;
    return true;
  }

  // Leave the next presentation frame available until explicitly consumed.
  bool peek() {
    if (ready || eof)
      return ready;
    int status;
    while ((status = avcodec_receive_frame(codec, frame)) == AVERROR(EAGAIN)) {
      while ((status = av_read_frame(format, packet)) >= 0 &&
             packet->stream_index != stream->index)
        av_packet_unref(packet);
      status = avcodec_send_packet(codec, status < 0 ? nullptr : packet);
      av_packet_unref(packet);
      if (status < 0)
        break;
    }
    if (status < 0) {
      eof = true;
      return false;
    }
    pts = frame->best_effort_timestamp == AV_NOPTS_VALUE
              ? next
              : frame->best_effort_timestamp * av_q2d(stream->time_base) - origin;
    next = pts + frame->duration * av_q2d(stream->time_base);
    ready = true;
    return true;
  }
};

struct Audio {
  Track track;
  SwrContext *converter = nullptr;
  SDL_AudioStream *output = nullptr;
  std::vector<float> samples;
  bool initialized = false, active = false;
  double tail = 0;

  ~Audio() {
    if (output)
      SDL_DestroyAudioStream(output);
    if (initialized)
      SDL_QuitSubSystem(SDL_INIT_AUDIO);
    swr_free(&converter);
  }

  bool open(const std::string &url) {
    if (!track.open(url, AVMEDIA_TYPE_AUDIO))
      return false;
    auto *codec = track.codec;
    AVChannelLayout stereo = AV_CHANNEL_LAYOUT_STEREO;
    if (swr_alloc_set_opts2(&converter, &stereo, AV_SAMPLE_FMT_FLT, codec->sample_rate,
                            &codec->ch_layout, codec->sample_fmt, codec->sample_rate, 0,
                            nullptr) < 0 ||
        swr_init(converter) < 0)
      return false;
    initialized = SDL_InitSubSystem(SDL_INIT_AUDIO);
    if (!initialized)
      return false;
    SDL_AudioSpec spec{SDL_AUDIO_F32, 2, codec->sample_rate};
    output =
        SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    return output != nullptr;
  }

  void update(double position, bool play, float speed, float gain) {
    if (!play) {
      if (active) {
        SDL_PauseAudioStreamDevice(output);
        SDL_ClearAudioStream(output);
        active = false;
      }
      return;
    }
    SDL_SetAudioStreamGain(output, std::clamp(gain, 0.f, 1.f));
    SDL_SetAudioStreamFrequencyRatio(output, speed);
    int rate = track.codec->sample_rate;
    double queued = SDL_GetAudioStreamQueued(output) / (2. * sizeof(float) * rate);
    // Queue duration is measured in source samples, before SDL's rate conversion.
    // Resynchronize after seeks or a late render frame.
    if (!active || std::abs(tail - queued - position) > .1 * speed) {
      SDL_ClearAudioStream(output);
      if (!track.seek(position))
        return;
      tail = position;
    }
    const double goal = position + .2 * speed;
    while (tail < goal && track.peek()) {
      AVFrame *frame = track.frame;
      int count = frame->nb_samples;
      if (track.pts > tail + .002) {
        // Preserve presentation gaps and delayed audio tracks.
        int gap = int(std::round((std::min(goal, track.pts) - tail) * rate));
        if (!gap)
          break;
        samples.assign(2 * gap, 0.f);
        SDL_PutAudioStreamData(output, samples.data(), 2 * gap * sizeof(float));
        tail += double(gap) / rate;
        continue;
      }
      track.ready = false;
      if (track.pts + double(count) / rate <= tail)
        continue;
      samples.resize(2 * count);
      auto *dst = reinterpret_cast<uint8_t *>(samples.data());
      int converted = swr_convert(converter, &dst, count,
                                  const_cast<const uint8_t **>(frame->extended_data), count);
      if (converted <= 0)
        continue;
      int skip = std::clamp(int(std::round((tail - track.pts) * rate)), 0, converted);
      int bytes = (converted - skip) * 2 * sizeof(float);
      SDL_PutAudioStreamData(output, samples.data() + 2 * skip, bytes);
      tail += double(converted - skip) / rate;
    }
    if (!active)
      active = SDL_ResumeAudioStreamDevice(output);
  }
};
} // namespace

struct Movie::Impl {
  Track video;
  std::unique_ptr<Audio> audio;
  AVFrame *current = av_frame_alloc();
  SwsContext *scaler = nullptr;
  std::vector<unsigned char> pixels;
  std::string error;
  double duration = 0, last = 0;
  int width = 0, height = 0;

  ~Impl() {
    av_frame_free(&current);
    sws_freeContext(scaler);
  }

  bool open(const std::string &path) {
    std::error_code ec;
    std::filesystem::path input(std::u8string(path.begin(), path.end()));
    if (path.find('\0') != std::string::npos || path.find("://") != std::string::npos ||
        path.starts_with("//") || path.starts_with("\\\\")) {
      error = "Choose a local movie file.";
      return false;
    }
    auto local = std::filesystem::canonical(input, ec);
    if (ec || !std::filesystem::is_regular_file(local, ec)) {
      error = "Choose a local movie file.";
      return false;
    }
    auto utf8 = local.u8string();
    auto url = "file:" + std::string(utf8.begin(), utf8.end());
    if (!current || !video.open(url, AVMEDIA_TYPE_VIDEO) || !video.peek()) {
      error = "Cannot decode this movie.";
      return false;
    }
    auto *stream = video.stream;
    duration = stream->duration > 0 ? stream->duration * av_q2d(stream->time_base)
                                    : double(video.format->duration) / AV_TIME_BASE;
    if (duration <= 0 || stream->disposition & AV_DISPOSITION_ATTACHED_PIC) {
      error = "A finite video track is required.";
      return false;
    }
    AVRational sar = av_guess_sample_aspect_ratio(video.format, stream, video.frame);
    double w = video.frame->width * (sar.num > 0 && sar.den > 0 ? av_q2d(sar) : 1.);
    double h = video.frame->height;
    double scale = std::min({1., 1280. / w, 720. / h});
    width = std::max(1, int(std::round(w * scale)));
    height = std::max(1, int(std::round(h * scale)));
    pixels.resize(width * height * 4 + AV_INPUT_BUFFER_PADDING_SIZE);
    audio = std::make_unique<Audio>();
    if (!audio->open(url))
      audio.reset();
    return true;
  }

  const unsigned char *update(double position, bool playing, float speed, float volume) {
    if (!error.empty() || duration <= 0)
      return nullptr;
    position = std::clamp(position, 0., duration);
    if (audio)
      audio->update(position, playing && position < duration && speed > 0, speed, volume);
    if (position < last || position > last + .5) {
      if (!video.seek(position)) {
        error = "Cannot seek in this movie.";
        return nullptr;
      }
      av_frame_unref(current);
    }
    last = position;
    // Convert only the most recent frame due at the requested time.
    bool changed = false;
    while (video.peek() && (video.pts <= position + 1e-6 || !current->data[0])) {
      av_frame_unref(current);
      av_frame_move_ref(current, video.frame);
      video.ready = false;
      changed = true;
    }
    if (!changed)
      return nullptr;
    scaler = sws_getCachedContext(scaler, current->width, current->height,
                                  static_cast<AVPixelFormat>(current->format), width, height,
                                  AV_PIX_FMT_RGBA, SWS_BILINEAR, nullptr, nullptr, nullptr);
    if (scaler && (current->colorspace == AVCOL_SPC_BT709 ||
                   current->colorspace == AVCOL_SPC_SMPTE170M)) {
      auto *matrix = sws_getCoefficients(current->colorspace);
      sws_setColorspaceDetails(scaler, matrix, current->color_range == AVCOL_RANGE_JPEG, matrix,
                               1, 0, 1 << 16, 1 << 16);
    }
    uint8_t *dst[] = {pixels.data(), nullptr, nullptr, nullptr};
    int stride[] = {width * 4, 0, 0, 0};
    if (!scaler || sws_scale(scaler, current->data, current->linesize, 0, current->height, dst,
                             stride) != height) {
      error = "Cannot convert video to RGBA.";
      return nullptr;
    }
    return pixels.data();
  }
};

Movie::Movie() : impl(std::make_unique<Impl>()) {}
Movie::~Movie() = default;
bool Movie::open(const std::string &path) {
  impl = std::make_unique<Impl>();
  return impl->open(path);
}
double Movie::duration() const { return impl->duration; }
int Movie::width() const { return impl->width; }
int Movie::height() const { return impl->height; }
bool Movie::hasAudio() const { return impl->audio != nullptr; }
const std::string &Movie::error() const { return impl->error; }
const unsigned char *Movie::update(double seconds, bool playing, float speed, float volume) {
  return impl->update(seconds, playing, speed, volume);
}
