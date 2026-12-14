#pragma once

#include <string>

/* Options of the "Ray Tracing, Sampling and Reconstruction" experiment */
struct FFTBonusOptions
{
    int width = 256;               // width of the rendered images (the height follows the scene's screen)
    float checkerScale = 0.05f;    // checkerboard square size used in the experiment
    int analysisFactor = 8;        // the frequency content is measured on an image rendered at this many times the resolution
    double energyFraction = 0.95;  // "significant" frequencies: the smallest radius holding this part of the spectrum energy
    double cutoff = 0.25;          // frequency (cycles per pixel) above which energy counts as "high frequency"
    std::string prefix = "fft_";   // prefix of the output files
};

/* Runs the experiment on a checkerboard-only scene and writes the images and spectra (.png) to the current directory.
   Returns 0 on success */
int RunFFTBonus(const std::string& scenePath, const FFTBonusOptions& options);
