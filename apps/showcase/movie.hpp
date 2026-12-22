#pragma once

#include <memory>
#include <string>

// Optional showcase adapter. The caller owns the transport clock, including
// pause, rate, seek, end-of-media, and loop policy. Use from the UI thread.
class Movie {
public:
  Movie();
  ~Movie();
  bool open(const std::string &path);
  double duration() const;
  int width() const;
  int height() const;
  bool hasAudio() const;
  const std::string &error() const;

  // Tightly packed RGBA8, valid until the next call. Null means no new frame.
  // Volume is linear [0, 1]. A zero volume keeps the audio clock running.
  const unsigned char *update(double positionSeconds, bool playing, float speed, float volume);

private:
  struct Impl;
  std::unique_ptr<Impl> impl;
};
