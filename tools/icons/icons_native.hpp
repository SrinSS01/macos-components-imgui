#pragma once
#include <string>

// Render only on the user's Mac. The index contains identifiers, never artwork.
// Output is straight RGBA, with white RGB for tintable templates.
bool renderNativeIcon(const std::string &source, const std::string &key, int weight,
                      unsigned char *rgba, int side, bool &tintable);
