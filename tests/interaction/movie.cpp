#include "movie.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>

// Fixture: three seconds of 1920x1080 testsrc2 at 24 fps plus sine audio.
// Run under SDL_AUDIO_DRIVER=dummy for machines without an audio device.
int main(int argc, char **argv) {
  Movie movie;
  if (argc != 2 || movie.open("https://example.invalid/movie.mp4") || movie.error().empty() ||
      !movie.open(argv[1]) || !movie.hasAudio() || movie.width() != 1280 ||
      movie.height() != 720 || std::abs(movie.duration() - 3.) > .05) {
    std::cerr << "Movie setup failed: " << movie.error() << '\n';
    return 1;
  }
  auto *pixels = movie.update(0, false, 1, 1);
  if (!pixels || movie.update(0, false, 1, 1))
    return 2;
  std::vector<unsigned char> first(pixels, pixels + movie.width() * movie.height() * 4);
  pixels = movie.update(1.6, true, 1.5, 0);
  if (!pixels || std::equal(first.begin(), first.end(), pixels))
    return 3;
  movie.update(1.61, true, 1, .5);
  if (movie.update(1.61, false, 1, .5))
    return 4;
  pixels = movie.update(movie.duration(), true, 1, 1);
  if (!pixels || movie.update(movie.duration(), false, 1, 1))
    return 5;
  pixels = movie.update(0, true, 1, 1);
  if (!pixels || !std::equal(first.begin(), first.end(), pixels) || !movie.error().empty())
    return 6;
}
