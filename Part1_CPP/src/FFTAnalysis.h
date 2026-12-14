#pragma once

#include <cstdint>
#include <string>
#include <vector>

/* 2D Fourier analysis of rendered images (uses FFTW3, see the Makefile: ENABLE_FFTW) */
namespace fft
{
    /* true when the program was built with FFTW3 (HAVE_FFTW) */
    bool Available();

    /* Gray (luminance) image of an RGB buffer, values 0..1, row-major (height x width) */
    std::vector<double> Luminance(const std::vector<uint8_t>& rgb, int width, int height);

    /* Magnitude spectrum |F(kx, ky)| / (width * height) of a real image, using fftw_plan_dft_r2c_2d.
       The result is the full height x width array with the DC component shifted to the center
       (index (width / 2, height / 2)); the half of the spectrum that FFTW does not store is filled in
       with the Hermitian symmetry F(-k) = conj(F(k)). Empty when FFTW is not available */
    std::vector<double> MagnitudeSpectrum(const std::vector<double>& gray, int width, int height);

    /* Frequency of a bin of the centered spectrum, in cycles per pixel (0.5 is the Nyquist limit of the image) */
    double BinFrequency(int u, int v, int width, int height);

    /* Maximum significant frequency (cycles per pixel): the smallest radius that contains `energyFraction`
       (for example 0.99) of the spectrum energy |F|^2, not counting the DC component */
    double MaxSignificantFrequency(const std::vector<double>& spectrum, int width, int height, double energyFraction);

    /* Part of the energy (not counting DC, 0..1) at frequencies above `cutoff` cycles per pixel */
    double HighFrequencyEnergyRatio(const std::vector<double>& spectrum, int width, int height, double cutoff);

    /* Saves the spectrum as a log scaled gray .png (DC in the center) */
    bool SaveSpectrumPng(const std::string& path, const std::vector<double>& spectrum, int width, int height);
}
