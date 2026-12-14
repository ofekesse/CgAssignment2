#include <FFTBonus.h>

#include <FFTAnalysis.h>
#include <RayTracer.h>
#include <Scene.h>

#include <stb/stb_image_write.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <vector>

namespace
{
    /* Averages factor x factor blocks of an RGB image (what shooting factor x factor rays per pixel would give) */
    std::vector<double> DownsampleLuminance(const std::vector<double>& gray, int width, int height, int factor)
    {
        int w = width / factor, h = height / factor;
        std::vector<double> out(size_t(w) * h, 0.0);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                double sum = 0.0;
                for (int dy = 0; dy < factor; ++dy)
                    for (int dx = 0; dx < factor; ++dx)
                        sum += gray[size_t(y * factor + dy) * width + (x * factor + dx)];
                out[size_t(y) * w + x] = sum / (factor * factor);
            }
        return out;
    }

    double RootMeanSquareError(const std::vector<double>& a, const std::vector<double>& b)
    {
        double sum = 0.0;
        for (size_t i = 0; i < a.size(); ++i) sum += (a[i] - b[i]) * (a[i] - b[i]);
        return std::sqrt(sum / a.size());
    }

    bool SavePng(const std::string& path, const std::vector<uint8_t>& rgb, int w, int h)
    {
        return stbi_write_png(path.c_str(), w, h, 3, rgb.data(), w * 3) != 0;
    }
}

int RunFFTBonus(const std::string& scenePath, const FFTBonusOptions& opt)
{
    if (!fft::Available())
    {
        std::cerr << "This build has no FFTW3 support. Install the library (Linux: sudo apt install libfftw3-dev,\n"
                     "macOS: brew install fftw) and rebuild with: make clean all ENABLE_FFTW=true" << std::endl;
        return 1;
    }

    Scene scene;
    if (!scene.Load(scenePath)) return 1;
    scene.SetCheckerScale(opt.checkerScale);
    RayTracer tracer(scene);

    const int W = opt.width;
    const int H = int(W * scene.camera.GetScreenHeight() / scene.camera.GetScreenWidth() + 0.5f);
    const int A = std::max(2, opt.analysisFactor);

    std::cout << "=== FFT bonus: sampling and reconstruction ===\n"
              << "scene " << scenePath << ", image " << W << "x" << H << ", checkerboard square size " << opt.checkerScale << "\n"
              << "significant frequency = radius holding " << 100.0 * opt.energyFraction << "% of the spectrum energy (DC excluded)\n\n";

    // 1) Ray trace at 1 ray per pixel
    std::vector<uint8_t> rgb1;
    tracer.Render(W, H, rgb1, 1);
    SavePng(opt.prefix + "1_render_1x1.png", rgb1, W, H);
    std::vector<double> gray1 = fft::Luminance(rgb1, W, H);
    std::cout << "1) rendered with 1 ray/pixel -> " << opt.prefix << "1_render_1x1.png\n";

    // 2) FFT of that image
    std::vector<double> spec1 = fft::MagnitudeSpectrum(gray1, W, H);
    fft::SaveSpectrumPng(opt.prefix + "2_spectrum_1x1.png", spec1, W, H);
    const double fmax1 = fft::MaxSignificantFrequency(spec1, W, H, opt.energyFraction);
    std::cout << "2) 2D FFT -> " << opt.prefix << "2_spectrum_1x1.png\n"
              << "   max significant frequency seen in the 1 ray/pixel image: " << fmax1 << " cycles/pixel (the image can only hold up to 0.5 per axis)\n";

    // The 1 ray/pixel image cannot show frequencies above its own Nyquist limit: they fold back onto lower ones
    // (aliasing). To find the real maximum frequency, the same scene is also measured on an image rendered at
    // A times the resolution (its Nyquist limit is A times higher)
    std::cout << "   the image holds no frequencies above 0.5 cycles/pixel, so the true maximum is measured on a " << A << "x oversampled render...\n";
    std::vector<uint8_t> rgbA;
    tracer.Render(W * A, H * A, rgbA, 1);
    std::vector<double> grayA = fft::Luminance(rgbA, W * A, H * A);
    std::vector<double> specA = fft::MagnitudeSpectrum(grayA, W * A, H * A);
    const double fmaxA = fft::MaxSignificantFrequency(specA, W * A, H * A, opt.energyFraction) * A;  // cycles per ORIGINAL pixel
    const double nyquistRate = 2.0 * fmaxA;                        // samples per pixel needed (Nyquist: >= 2 f_max)
    const int k = std::max(1, int(std::ceil(nyquistRate)));        // k x k rays per pixel give k samples per pixel along each axis
    std::cout << "   max significant frequency of the scene: " << fmaxA << " cycles/pixel\n"
              << "   Nyquist sampling rate: 2 * " << fmaxA << " = " << nyquistRate << " samples/pixel  ->  k = " << k << " (" << k << "x" << k << " rays/pixel)\n";
    if (fmaxA > 0.9 * A * std::sqrt(0.5))
        std::cout << "   WARNING: f_max is close to the limit of the oversampled render, use a larger --fft-analysis\n";

    // 3) Ray trace at the Nyquist rate
    std::vector<uint8_t> rgbK;
    tracer.Render(W, H, rgbK, k);
    char name[64];
    std::snprintf(name, sizeof(name), "3_render_%dx%d.png", k, k);
    SavePng(opt.prefix + name, rgbK, W, H);
    std::vector<double> grayK = fft::Luminance(rgbK, W, H);
    std::cout << "3) rendered with " << k << "x" << k << " rays/pixel -> " << opt.prefix << name << "\n";

    // 4) FFT of the supersampled image
    std::vector<double> specK = fft::MagnitudeSpectrum(grayK, W, H);
    std::snprintf(name, sizeof(name), "4_spectrum_%dx%d.png", k, k);
    fft::SaveSpectrumPng(opt.prefix + name, specK, W, H);
    std::cout << "4) 2D FFT -> " << opt.prefix << name << "\n";

    // 5) Comparison. Reference = the oversampled render averaged down to W x H (the best available reconstruction)
    std::vector<double> ref = DownsampleLuminance(grayA, W * A, H * A, A);
    std::vector<double> specRef = fft::MagnitudeSpectrum(ref, W, H);
    SavePng(opt.prefix + "reference.png", [&] {
        std::vector<uint8_t> v(ref.size() * 3);
        for (size_t i = 0; i < ref.size(); ++i) for (int c = 0; c < 3; ++c) v[3 * i + c] = uint8_t(std::min(1.0, ref[i]) * 255.0 + 0.5);
        return v; }(), W, H);

    struct Row { const char* label; const std::vector<double>* gray; const std::vector<double>* spec; };
    char labK[32];
    std::snprintf(labK, sizeof(labK), "%dx%d rays/pixel", k, k);
    Row rows[] = { { "1x1 rays/pixel", &gray1, &spec1 }, { labK, &grayK, &specK }, { "reference (oversampled)", &ref, &specRef } };

    std::cout << "\n5) comparison (frequencies in cycles/pixel, high frequency = above " << opt.cutoff << ")\n"
              << "   image                      samples/px  f_max   HF energy   RMS error vs reference\n";
    for (const Row& r : rows)
    {
        double fm = fft::MaxSignificantFrequency(*r.spec, W, H, opt.energyFraction);
        double hf = fft::HighFrequencyEnergyRatio(*r.spec, W, H, opt.cutoff);
        double err = RootMeanSquareError(*r.gray, ref);
        int s = (r.gray == &gray1) ? 1 : (r.gray == &grayK ? k : A);
        std::printf("   %-26s %6d     %.3f   %6.2f%%     %.4f\n", r.label, s, fm, 100.0 * hf, err);
    }
    double hf1 = fft::HighFrequencyEnergyRatio(spec1, W, H, opt.cutoff);
    double hfK = fft::HighFrequencyEnergyRatio(specK, W, H, opt.cutoff);
    // The reference keeps the real high-frequency content of the checkerboard edges; whatever a render has above it is aliasing
    double hfRef = fft::HighFrequencyEnergyRatio(specRef, W, H, opt.cutoff);
    double extra1 = hf1 - hfRef, extraK = hfK - hfRef;
    std::printf("\n   high-frequency energy: %.2f%% (1x1) -> %.2f%% (%dx%d), reference %.2f%%\n"
                "   spurious (aliased) high-frequency energy above the reference: %.2f%% -> %.2f%% (reduced %.1fx)\n",
                100.0 * hf1, 100.0 * hfK, k, k, 100.0 * hfRef, 100.0 * extra1, 100.0 * extraK,
                extraK > 1e-9 ? extra1 / extraK : 0.0);
    std::cout << "   Files written: " << opt.prefix << "1_render_1x1.png, 2_spectrum_1x1.png, 3_render_*.png, 4_spectrum_*.png, reference.png (all with that prefix)\n";
    return 0;
}
