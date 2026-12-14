#include <FFTAnalysis.h>

#include <stb/stb_image_write.h>

#include <algorithm>
#include <cmath>

#ifdef HAVE_FFTW
#include <fftw3/fftw3.h>
#endif

namespace fft
{
    bool Available()
    {
#ifdef HAVE_FFTW
        return true;
#else
        return false;
#endif
    }

    std::vector<double> Luminance(const std::vector<uint8_t>& rgb, int width, int height)
    {
        std::vector<double> gray(size_t(width) * height);
        for (size_t i = 0; i < gray.size(); ++i)
            gray[i] = (0.299 * rgb[3 * i] + 0.587 * rgb[3 * i + 1] + 0.114 * rgb[3 * i + 2]) / 255.0;
        return gray;
    }

    std::vector<double> MagnitudeSpectrum(const std::vector<double>& gray, int width, int height)
    {
#ifdef HAVE_FFTW
        // A real input of height x width has a Hermitian symmetric spectrum: FFTW only computes
        // the width / 2 + 1 columns that are not redundant
        const int cols = width / 2 + 1;
        double* in = fftw_alloc_real(size_t(width) * height);
        fftw_complex* out = fftw_alloc_complex(size_t(height) * cols);
        fftw_plan plan = fftw_plan_dft_r2c_2d(height, width, in, out, FFTW_ESTIMATE);
        std::copy(gray.begin(), gray.end(), in);
        fftw_execute(plan);

        std::vector<double> spectrum(size_t(width) * height);
        const double norm = 1.0 / (double(width) * height);
        for (int v = 0; v < height; ++v)
        {
            for (int u = 0; u < width; ++u)
            {
                // fftshift: bin (u, v) holds the frequency (kx, ky) = (u - width/2, v - height/2)
                int kx = u - width / 2, ky = v - height / 2;
                // |F(-k)| = |F(k)|: negative kx come from the stored half through (-kx, -ky)
                int col = kx, row = ky;
                if (kx < 0) { col = -kx; row = -ky; }
                row = (row % height + height) % height;
                const double re = out[size_t(row) * cols + col][0];
                const double im = out[size_t(row) * cols + col][1];
                spectrum[size_t(v) * width + u] = std::sqrt(re * re + im * im) * norm;
            }
        }
        fftw_destroy_plan(plan);
        fftw_free(in);
        fftw_free(out);
        return spectrum;
#else
        (void)gray; (void)width; (void)height;
        return std::vector<double>();
#endif
    }

    double BinFrequency(int u, int v, int width, int height)
    {
        double fx = double(u - width / 2) / width;
        double fy = double(v - height / 2) / height;
        return std::sqrt(fx * fx + fy * fy);
    }

    /* energy |F|^2 of every bin except DC, collected in a histogram over the frequency radius */
    static std::vector<double> EnergyHistogram(const std::vector<double>& spectrum, int width, int height, int bins, double maxFreq)
    {
        std::vector<double> hist(bins, 0.0);
        for (int v = 0; v < height; ++v)
        {
            for (int u = 0; u < width; ++u)
            {
                if (u == width / 2 && v == height / 2) continue;  // DC
                double m = spectrum[size_t(v) * width + u];
                int b = std::min(bins - 1, int(BinFrequency(u, v, width, height) / maxFreq * bins));
                hist[b] += m * m;
            }
        }
        return hist;
    }

    double MaxSignificantFrequency(const std::vector<double>& spectrum, int width, int height, double energyFraction)
    {
        const double maxFreq = std::sqrt(0.5);  // corner of the spectrum
        const int bins = 4 * std::max(width, height);
        std::vector<double> hist = EnergyHistogram(spectrum, width, height, bins, maxFreq);
        double total = 0.0;
        for (double e : hist) total += e;
        double acc = 0.0;
        for (int b = 0; b < bins; ++b)
        {
            acc += hist[b];
            if (acc >= energyFraction * total) return (b + 1) * maxFreq / bins;
        }
        return maxFreq;
    }

    double HighFrequencyEnergyRatio(const std::vector<double>& spectrum, int width, int height, double cutoff)
    {
        double total = 0.0, high = 0.0;
        for (int v = 0; v < height; ++v)
        {
            for (int u = 0; u < width; ++u)
            {
                if (u == width / 2 && v == height / 2) continue;  // DC
                double m = spectrum[size_t(v) * width + u];
                total += m * m;
                if (BinFrequency(u, v, width, height) > cutoff) high += m * m;
            }
        }
        return total > 0.0 ? high / total : 0.0;
    }

    bool SaveSpectrumPng(const std::string& path, const std::vector<double>& spectrum, int width, int height)
    {
        // log(1 + |F|) scaled so the strongest non-DC component is white (the DC peak would hide everything else)
        double ref = 0.0;
        for (int v = 0; v < height; ++v)
            for (int u = 0; u < width; ++u)
                if (!(u == width / 2 && v == height / 2)) ref = std::max(ref, spectrum[size_t(v) * width + u]);
        // |F| is small (it is divided by the number of pixels): log(1 + k |F|) with k chosen so ref maps to a large value
        const double k = ref > 0.0 ? 1000.0 / ref : 1.0;
        const double scale = 1.0 / std::log1p(1000.0);
        std::vector<uint8_t> img(size_t(width) * height);
        for (size_t i = 0; i < img.size(); ++i)
        {
            double g = std::log1p(k * spectrum[i]) * scale;
            img[i] = uint8_t(std::min(1.0, g) * 255.0 + 0.5);
        }
        return stbi_write_png(path.c_str(), width, height, 1, img.data(), width) != 0;
    }
}
